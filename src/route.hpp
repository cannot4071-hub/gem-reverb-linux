// Editing the patch (after FL Studio's Patcher). Included by link.hpp.
#pragma once

inline bool nodeAlive(const Live &m, int n) { return n == NODE_IN || n == NODE_OUT || (n > 0 && n <= PLUGS && m.plug[n - 1].type != P_NONE); }
inline std::string nodeName(const Live &m, int n) {
  if (n == NODE_IN) return "Input";
  if (n == NODE_OUT) return "Output";
  const Plugin &p = m.plug[n - 1];
  return std::string(p.type == P_EQ ? "EQ " : "Reverb ") + std::to_string(p.num.load());
}
// true if signal from node `from` can arrive at node `to`
inline bool reaches(const Live &m, int from, int to) {
  unsigned seen = 1u << from;
  for (int pass = 0; pass < NODES; pass++)
    for (int d = 0; d < NODES; d++) if (m.route[d] & seen) seen |= 1u << d;
  return seen >> to & 1;
}
inline bool wired(const Live &m, int from, int to) { return m.route[to] >> from & 1; }
inline void disconnect(Live &m, int from, int to) { m.route[to] &= ~(1u << from); }
inline bool connect(Live &m, int from, int to) { // refuses loops
  if (from == to || from == NODE_OUT || to == NODE_IN || !nodeAlive(m, from) || !nodeAlive(m, to) || reaches(m, to, from)) return false;
  m.route[to] |= 1u << from;
  return true;
}
inline void unplug(Live &m, int n) { // every wire of one node
  m.route[n] = 0;
  for (auto &r : m.route) r &= ~(1u << n);
}
inline void pluginDefaults(Plugin &p) {
  for (int i = 0; i < NP; i++) p.rv[i] = FACTORY[0].v[i];
  const EqState flat = eqFlat();
  for (int i = 0; i < EQ_N; i++) p.eq[i] = flat.v[i];
  p.on = true; p.wetOn = true; p.bypass = p.freeze = p.eqBypass = p.analyze = false;
}
inline std::vector<int> slotsOf(const Live &m, int type) { // in the order of their numbers
  std::vector<int> r;
  for (int num = 1; num <= PLUGS; num++)
    for (int i = 0; i < PLUGS; i++) if (m.plug[i].type == type && m.plug[i].num == num) r.push_back(i);
  return r;
}
// Returns the new slot, or -1 when all are used. The new plugin has no wires yet.
inline int addPlugin(Live &m, int type) {
  int i = 0;
  while (i < PLUGS && m.plug[i].type != P_NONE) i++;
  if (i == PLUGS) return -1;
  int num = 1;
  for (int s : slotsOf(m, type)) if (m.plug[s].num == num) num++;
  Plugin &p = m.plug[i];
  unplug(m, i + 1);
  pluginDefaults(p);
  p.num = num; p.gen++;
  p.x = 0.25f + 0.17f * (i % 4); p.y = 0.08f + 0.23f * (i / 4);
  p.type = type; // last: now the engine and the tools see it
  return i;
}
inline void removePlugin(Live &m, int slot) { unplug(m, slot + 1); m.plug[slot].type = P_NONE; }
// The slot a tool should show: the current one while it exists, else the first of its kind
inline int pickSlot(const Live &m, int type, int current) {
  if (current >= 0 && current < PLUGS && m.plug[current].type == type) return current;
  auto all = slotsOf(m, type);
  return all.empty() ? SPARE : all[0];
}
inline int nextSlot(const Live &m, int type, int current) {
  auto all = slotsOf(m, type);
  for (size_t i = 0; i < all.size(); i++) if (all[i] == current) return all[(i + 1) % all.size()];
  return pickSlot(m, type, current);
}

inline std::string patchPath() { std::string p = djPath(); return p.substr(0, p.rfind('/')) + "/patch.txt"; }
inline void savePatch(const Live &m) {
  std::ostringstream o;
  for (int i = 0; i < PLUGS; i++) {
    const Plugin &p = m.plug[i];
    if (p.type == P_NONE) continue;
    o << "plugin " << i << ' ' << p.type << ' ' << p.num << ' ' << p.on << ' ' << p.x << ' ' << p.y;
    if (p.type == P_REVERB) for (auto &v : p.rv) o << ' ' << v;
    else for (auto &v : p.eq) o << ' ' << v;
    o << '\n';
  }
  for (int d = 0; d < NODES; d++) if (m.route[d]) o << "route " << d << ' ' << m.route[d] << '\n';
  o << "end\n"; // also marks a patch with nothing in it as saved on purpose
  eqWriteFile(patchPath(), o.str());
}
// A saved patch, or on first use: Input -> Reverb -> EQ -> Output with the settings used so far
inline void loadPatch(Live &m) {
  pluginDefaults(m.plug[SPARE]);
  std::ifstream f(patchPath());
  bool saved = false;
  for (std::string line; std::getline(f, line);) {
    std::istringstream in(line);
    std::string key; in >> key;
    if (key == "plugin") {
      int i, type, num; bool on; float x, y, v;
      if (!(in >> i >> type >> num >> on >> x >> y) || i < 0 || i >= PLUGS || (type != P_REVERB && type != P_EQ)) continue;
      Plugin &p = m.plug[i];
      pluginDefaults(p);
      for (int k = 0; k < (type == P_REVERB ? NP : EQ_N) && in >> v; k++) (type == P_REVERB ? p.rv[k] : p.eq[k]) = v;
      p.type = type; p.num = num; p.on = on; p.x = x; p.y = y;
    } else if (key == "route") {
      int d; unsigned mask;
      if (in >> d >> mask && d > 0 && d < NODES) m.route[d] = mask;
    } else if (key == "end") saved = true;
  }
  if (saved) return;
  const int r = addPlugin(m, P_REVERB), e = addPlugin(m, P_EQ);
  const Settings s = loadState(); const EqState q = eqLoad();
  for (int i = 0; i < NP; i++) m.plug[r].rv[i] = s.v[i];
  for (int i = 0; i < EQ_N; i++) m.plug[e].eq[i] = q.v[i];
  m.plug[r].x = 0.3f; m.plug[e].x = 0.6f; m.plug[r].y = m.plug[e].y = 0.5f;
  connect(m, NODE_IN, r + 1); connect(m, r + 1, e + 1); connect(m, e + 1, NODE_OUT);
}

// The Route window's geometry and mouse handling, shared by GTK and Qt
struct RouteView {
  static constexpr double W = 120, H = 46, PORT = 9;
  Live &m;
  int drag = 0, node = -1; // drag: 1 = moving a node, 2 = pulling a wire from `node`
  double mx = 0, my = 0, dx = 0, dy = 0;
  explicit RouteView(Live &live) : m(live) {}
  void origin(int n, double w, double h, double &x, double &y) const {
    if (n == NODE_IN) { x = 10; y = (h - H) / 2; }
    else if (n == NODE_OUT) { x = w - W - 10; y = (h - H) / 2; }
    else { x = m.plug[n - 1].x * (w - W); y = m.plug[n - 1].y * (h - H); }
  }
  void port(int n, bool out, double w, double h, double &x, double &y) const { origin(n, w, h, x, y); if (out) x += W; y += H / 2; }
  int wireAt(double px, double py, double w, double h, int &from) const { // returns the destination node or -1
    for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
      if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
      double ax, ay, bx, by; port(s, true, w, h, ax, ay); port(d, false, w, h, bx, by);
      double vx = bx - ax, vy = by - ay, t = std::max(0.0, std::min(1.0, ((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy + 1e-9)));
      if (std::hypot(px - ax - t * vx, py - ay - t * vy) < 6) { from = s; return d; }
    }
    return -1;
  }
  void press(double px, double py, int button, double w, double h) {
    mx = px; my = py; drag = 0;
    for (int n = NODES - 1; n >= 0; n--) {
      if (!nodeAlive(m, n)) continue;
      double x, y, ox, oy; origin(n, w, h, x, y);
      if (button == 1 && n != NODE_OUT) { port(n, true, w, h, ox, oy); if (std::hypot(px - ox, py - oy) < PORT) { drag = 2; node = n; return; } }
      if (button == 1 && n != NODE_IN) { // pull a wire off an input to move or drop it
        port(n, false, w, h, ox, oy);
        if (std::hypot(px - ox, py - oy) < PORT) {
          for (int s = 0; s < NODES; s++) if (wired(m, s, n)) { disconnect(m, s, n); drag = 2; node = s; return; }
          return;
        }
      }
      if (px < x || px > x + W || py < y || py > y + H) continue;
      if (button == 3) { unplug(m, n); return; }
      if (n == NODE_IN || n == NODE_OUT) return;
      if (px > x + W - 20 && py < y + 20) removePlugin(m, n - 1);
      else if (px < x + 22 && py < y + 20) m.plug[n - 1].on = !m.plug[n - 1].on;
      else { drag = 1; node = n; dx = px - x; dy = py - y; }
      return;
    }
    // not on a box: a right-click removes the wire under the pointer
    if (button == 3) { int from, d = wireAt(px, py, w, h, from); if (d >= 0) disconnect(m, from, d); }
  }
  void motion(double px, double py, double w, double h) {
    mx = px; my = py;
    if (drag == 1 && nodeAlive(m, node)) {
      m.plug[node - 1].x = std::max(0.0, std::min(1.0, (px - dx) / (w - W)));
      m.plug[node - 1].y = std::max(0.0, std::min(1.0, (py - dy) / (h - H)));
    }
  }
  void release(double px, double py, double w, double h) {
    if (drag == 2) for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n) || n == NODE_IN) continue;
      double x, y; origin(n, w, h, x, y);
      if (px >= x - PORT && px <= x + W && py >= y && py <= y + H) { connect(m, node, n); break; }
    }
    drag = 0;
  }
};
static const char *const ROUTE_HELP = "Drag from a right dot to a box to wire it. Right-click a wire or box to unwire. Box corners: on/off, remove.";
