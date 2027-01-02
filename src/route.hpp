// Editing the patch (after FL Studio's Patcher). Included by link.hpp.
#pragma once

inline bool nodeAlive(const Live &m, int n) { return n == NODE_IN || n == NODE_OUT || (n > 0 && n <= PLUGS && m.plug[n - 1].type != P_NONE); }
inline std::string nodeName(const Live &m, int n) {
  if (n == NODE_IN) return "Input";
  if (n == NODE_OUT) return "Output";
  const Plugin &p = m.plug[n - 1];
  return std::string(p.type == P_EQ ? "EQ " : p.type == P_CHORUS ? "Chorus " : "Reverb ") + std::to_string(p.num.load());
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
  for (int i = 0; i < CH_N; i++) p.ch[i] = CHP[i].def;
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
    else if (p.type == P_CHORUS) for (auto &v : p.ch) o << ' ' << v;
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
      if (!(in >> i >> type >> num >> on >> x >> y) || i < 0 || i >= PLUGS || (type != P_REVERB && type != P_EQ && type != P_CHORUS)) continue;
      Plugin &p = m.plug[i];
      pluginDefaults(p);
      std::atomic<float> *to = type == P_REVERB ? p.rv : type == P_EQ ? p.eq : p.ch;
      const int count = type == P_REVERB ? NP : type == P_EQ ? EQ_N : CH_N;
      for (int k = 0; k < count && in >> v; k++) to[k] = type == P_CHORUS ? chorusSnap(k, v) : v;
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

// The Route window's view and mouse handling, shared by GTK and Qt.
// The canvas has no edges: a plugin's x, y are in units of UX, UY pixels, and the view pans over them.
struct RouteView {
  static constexpr double H = 38, PAD = 8, GAP = 6, MARK = 18, ICON = 24, PORT = 9, UX = 640, UY = 400, OUT_X = 720;
  Live &m;
  int drag = 0, node = -1; // drag: 1 = moving a node, 2 = pulling a wire from `node`, 3 = panning
  double mx = 0, my = 0, dx = 0, dy = 0, panx = 0, pany = 0;
  double wide[NODES]; // block widths, measured by the toolkit with its own font
  bool placed = false;
  explicit RouteView(Live &live) : m(live) { std::fill(wide, wide + NODES, 80.0); }
  static bool isPlugin(int n) { return n != NODE_IN && n != NODE_OUT; }
  void fit(int n, double text) { wide[n] = isPlugin(n) ? 2 * (PAD + MARK + GAP) + text : 2 * PAD + ICON; }
  void world(int n, double &x, double &y) const {
    if (n == NODE_IN) { x = 0; y = UY / 2; }
    else if (n == NODE_OUT) { x = OUT_X; y = UY / 2; }
    else { x = m.plug[n - 1].x * UX; y = m.plug[n - 1].y * UY; }
  }
  void origin(int n, double &x, double &y) const { world(n, x, y); x += panx; y += pany; }
  void port(int n, bool out, double &x, double &y) const { origin(n, x, y); if (out) x += wide[n]; y += H / 2; }
  void center(int n, double w, double h) {
    double x, y; world(n, x, y);
    panx = std::round(w / 2 - x - wide[n] / 2); pany = std::round(h / 2 - y - H / 2);
  }
  void start(double w, double h) { // first paint: show Input and Output around the middle
    if (placed) return;
    placed = true;
    panx = std::round((w - OUT_X - wide[NODE_OUT]) / 2); pany = std::round((h - UY - H) / 2);
  }
  void add(int type, double w, double h) { // new plugins appear in the middle of what is on screen
    const int i = addPlugin(m, type);
    if (i < 0) return;
    m.plug[i].x = (w / 2 - panx - 40 + 14 * (i % 4)) / UX;
    m.plug[i].y = (h / 2 - pany - H / 2 + 14 * (i % 4)) / UY;
  }
  void pan(double x, double y) { panx += x; pany += y; }
  int wireAt(double px, double py, int &from) const { // returns the destination node or -1
    for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
      if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
      double ax, ay, bx, by; port(s, true, ax, ay); port(d, false, bx, by);
      double vx = bx - ax, vy = by - ay, t = std::max(0.0, std::min(1.0, ((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy + 1e-9)));
      if (std::hypot(px - ax - t * vx, py - ay - t * vy) < 6) { from = s; return d; }
    }
    return -1;
  }
  void press(double px, double py, int button) {
    mx = px; my = py; drag = 0;
    if (button == 2) { drag = 3; return; }
    for (int n = NODES - 1; n >= 0; n--) {
      if (!nodeAlive(m, n)) continue;
      double x, y, ox, oy; origin(n, x, y);
      if (button == 1 && n != NODE_OUT) { port(n, true, ox, oy); if (std::hypot(px - ox, py - oy) < PORT) { drag = 2; node = n; return; } }
      if (button == 1 && n != NODE_IN) { // pull a wire off an input to move or drop it
        port(n, false, ox, oy);
        if (std::hypot(px - ox, py - oy) < PORT) {
          for (int s = 0; s < NODES; s++) if (wired(m, s, n)) { disconnect(m, s, n); drag = 2; node = s; return; }
          return;
        }
      }
      if (px < x || px > x + wide[n] || py < y || py > y + H) continue;
      if (button == 3) { unplug(m, n); return; }
      if (!isPlugin(n)) return;
      if (px > x + wide[n] - PAD - MARK) removePlugin(m, n - 1);
      else if (px < x + PAD + MARK) m.plug[n - 1].on = !m.plug[n - 1].on;
      else { drag = 1; node = n; dx = px - x; dy = py - y; }
      return;
    }
    // not on a box
    if (button == 1) drag = 3;
    else if (button == 3) { int from, d = wireAt(px, py, from); if (d >= 0) disconnect(m, from, d); }
  }
  void motion(double px, double py) {
    if (drag == 3) pan(px - mx, py - my);
    mx = px; my = py;
    if (drag == 1 && nodeAlive(m, node)) {
      m.plug[node - 1].x = (px - dx - panx) / UX;
      m.plug[node - 1].y = (py - dy - pany) / UY;
    }
  }
  void release(double px, double py) {
    if (drag == 2) for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n) || n == NODE_IN) continue;
      double x, y; origin(n, x, y);
      if (px >= x - PORT && px <= x + wide[n] && py >= y && py <= y + H) { connect(m, node, n); break; }
    }
    drag = 0;
  }
};
static const char *const ROUTE_HELP = "Drag empty space or scroll to move around. Drag from a right dot to a box to wire it. Right-click a wire or box to unwire.";
