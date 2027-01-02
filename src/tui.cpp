#include <chrono>
#include <clocale>
#include <langinfo.h>
#include <unistd.h>
#include "state.hpp" // before curses.h, whose names would clash with the standard headers
#define NCURSES_NOMACROS
#include <curses.h>

// braille_avx2.S, braille_sse2.S
typedef uint32_t braille_fn(const uint8_t *cells, wchar_t *out);
#ifdef __x86_64__
extern "C" braille_fn braille_avx2, braille_sse2;
static braille_fn *brailleRow() { return __builtin_cpu_supports("avx2") ? braille_avx2 : braille_sse2; }
#else
static uint32_t braille_c(const uint8_t *cells, wchar_t *out) {
  uint32_t lit = 0;
  for (int k = 0; k < 32; k++) { out[k] = 0x2800 + cells[k]; lit |= (uint32_t)(cells[k] != 0) << k; }
  return lit;
}
static braille_fn *brailleRow() { return braille_c; }
#endif

static Audio *audio;
static AB ab;
static float val[NP]; // what the sliders show; the engine's copy differs while WET is off
static int sel = 0, preIdx = 0, devIdx = 0;
static bool wetOn = true, bypass = false, freeze = false, showScope = false, shown[3] = {true, true, true};
static std::vector<Preset> list;
static Preset loaded = FACTORY[0]; // reset goes back to this
static std::vector<std::string> devs;
static std::string status = "No output device found";
static ScopeClock scopeClock;
static bool braille = false; // needs UTF-8 and a font that has it; block characters otherwise
struct Area { int y, x, w, key; };
enum { ACCENT = 1, LEVEL, ALERT }; // colour pairs; plain text on terminals without colour
static Area rows[SIDE]; // slider bars, for the mouse
static std::vector<Area> buttons;

static void apply() {
  for (int i = 0; i < NP; i++) audio->p[i] = i == WET && !wetOn ? -60.f : val[i];
  audio->bypass = bypass; audio->freeze = freeze;
}
static void load(int n) { preIdx = n; loaded = list[n]; std::copy(loaded.v, loaded.v + NP, val); }
static int find(const std::string &name) {
  for (size_t i = 0; i < list.size(); i++) if (list[i].name == name) return i;
  return -1;
}
static void nudge(int i, int d) { val[i] = toVal(i, std::max(0, std::min(1000, toPos(i, val[i]) + d))); }
static void reconnect() {
  devs = outputs(); // devices may have been plugged in or out
  if (devs.empty()) { audio->stop(); status = "No output device found"; return; }
  devIdx %= devs.size();
  status = audio->start(devs[devIdx]);
}

static void panel(int y, int x, int h, int w, const char *title) {
  mvhline(y, x, ACS_HLINE, w); mvhline(y + h - 1, x, ACS_HLINE, w);
  mvvline(y, x, ACS_VLINE, h); mvvline(y, x + w - 1, ACS_VLINE, h);
  mvaddch(y, x, ACS_ULCORNER); mvaddch(y, x + w - 1, ACS_URCORNER);
  mvaddch(y + h - 1, x, ACS_LLCORNER); mvaddch(y + h - 1, x + w - 1, ACS_LRCORNER);
  attron(A_BOLD | COLOR_PAIR(ACCENT)); mvprintw(y, x + 2, " %s ", title); attroff(A_BOLD | COLOR_PAIR(ACCENT));
}
static void button(const char *label, bool on, int key) {
  int y, x; getyx(stdscr, y, x);
  if (on) attron(A_REVERSE | COLOR_PAIR(LEVEL));
  printw("[%s %s]", label, on ? "ON" : "OFF");
  attroff(A_REVERSE | COLOR_PAIR(LEVEL));
  buttons.push_back({y, x, getcurx(stdscr) - x, key});
  addstr("  ");
}
// Smallest and largest sample in slice x of `parts` across the 2 s on screen
static void range(const Scope &s, int t, int x, int parts, float &lo, float &hi) {
  int N = Scope::COLS;
  lo = hi = 0;
  for (int c = x * N / parts; c <= ((x + 1) * N - 1) / parts; c++) {
    unsigned i = (scopeClock.end - N + c) % Scope::RING;
    lo = std::min(lo, s.lo[t][i].load()); hi = std::max(hi, s.hi[t][i].load());
  }
  lo = std::max(-1.f, lo); hi = std::min(1.f, hi);
}
// Row (0 at the top) of a sample value in a trace `rows` high
static int level(float v, int rows) { return (1 - v) * 0.5f * (rows - 1) + 0.5f; }
// One trace, h text rows from row y. A braille character is a grid of 2 x 4 dots,
// so this has twice the horizontal and four times the vertical detail of blocks.
static void drawTrace(const Scope &s, int t, int y, int h) {
  static const int DOT[2][4] = {{0x01, 0x02, 0x04, 0x40}, {0x08, 0x10, 0x20, 0x80}};
  // Mark only the lit cells, then let Assembly find them 32 at a time and write each run in one call.
  // Braille has 2 x 4 dots per cell; block characters have one.
  static std::vector<uint8_t> cells;
  static braille_fn *convert = brailleRow();
  int dots = braille ? 2 : 1, tall = braille ? 4 : 1;
  size_t stride = (COLS + 31) & ~31;
  cells.assign(h * stride, 0);
  for (int x = 0; x < COLS; x++)
    for (int k = 0; k < dots; k++) {
      float lo, hi;
      range(s, t, dots * x + k, dots * COLS, lo, hi);
      for (int d = level(hi, tall * h), last = level(lo, tall * h); d <= last; d++)
        cells[(d / tall) * stride + x] |= braille ? DOT[k][d % 4] : 1;
    }
  attron(COLOR_PAIR(LEVEL));
  for (int row = 0; row < h; row++)
    for (int x = 0; x < COLS; x += 32) {
      wchar_t text32[32];
      for (uint32_t lit = convert(&cells[row * stride + x], text32); lit;) {
        int from = __builtin_ctz(lit);
        uint32_t gaps = ~(lit >> from);
        int n = gaps ? __builtin_ctz(gaps) : 32;
        if (braille) mvaddnwstr(y + row, x + from, text32 + from, n);
        else mvhline(y + row, x + from, ACS_CKBOARD, n);
        lit = from + n < 32 ? lit & (~0u << (from + n)) : 0;
      }
    }
  attroff(COLOR_PAIR(LEVEL));
}
// The visible traces share all of `height`: hiding one makes the others taller.
static void drawScope(const Scope &s, int top, int height) {
  const char *names[3] = {"DRY", "WET", "MIX"};
  int count = shown[0] + shown[1] + shown[2];
  for (int t = 0, slot = 0; t < 3; t++) {
    if (!shown[t]) continue;
    int y = top + (slot * height + count - 1) / count, h = top + ((slot + 1) * height + count - 1) / count - y;
    slot++;
    if (h < 1) continue;
    drawTrace(s, t, y, h);
    attron(A_BOLD); mvaddstr(y, 1, names[t]); attroff(A_BOLD);
  }
}
static void draw() {
  erase(); buttons.clear();
  if (COLS < 80 || LINES < 22) { mvaddstr(0, 0, "Enlarge the terminal to 80x22 (q quits)"); return; }
  attron(A_REVERSE | COLOR_PAIR(ACCENT)); mvhline(0, 0, ' ', COLS); mvaddstr(0, 1, "Gem Reverb Linux"); attroff(A_REVERSE | COLOR_PAIR(ACCENT));
  mvprintw(1, 1, "Preset: %s", preIdx < 0 ? "-" : list[preIdx].name.c_str());
  mvprintw(1, COLS / 2, "Output: %s", devs.empty() ? "-" : devs[devIdx].c_str());
  move(2, 1);
  button("w WET", wetOn, 'w'); button("b Bypass", bypass, 'b'); button("f Freeze", freeze, 'f');
  button("m Side", val[SIDE] > 0.5f, 'm'); button("o Scope", showScope, 'o');
  printw("%c", ab.cur ? 'B' : 'A');
  for (int g = 0; g < 4; g++) {
    int w = COLS / 2, x = g % 2 * w, y = 3 + g / 2 * 7;
    panel(y, x, 7, w, GROUPS[g]);
    for (int i = GSTART[g]; i < GSTART[g+1]; i++) {
      int row = y + 1 + i - GSTART[g], bx = x + 17, bw = w - 28, fill = (toPos(i, val[i]) * bw + 500) / 1000;
      if (i == sel) attron(A_REVERSE);
      mvprintw(row, x + 2, "%-14s", P[i].name);
      attroff(A_REVERSE);
      mvhline(row, bx, '.', bw);
      attron(COLOR_PAIR(LEVEL)); mvhline(row, bx, ACS_CKBOARD, fill); attroff(COLOR_PAIR(LEVEL));
      std::string t = i == WET && !wetOn ? "muted" : text(i, val[i]);
      int len = std::count_if(t.begin(), t.end(), [](char c) { return (c & 0xC0) != 0x80; }); // UTF-8 columns
      if (i == WET && !wetOn) attron(COLOR_PAIR(ALERT));
      mvaddstr(row, x + w - 1 - len, t.c_str());
      attroff(COLOR_PAIR(ALERT));
      rows[i] = {row, bx, bw, i};
    }
  }
  int top = 17, height = LINES - 20;
  if (showScope) drawScope(audio->scope, top, height);
  else {
    float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
    float span = std::max(1.f, v[PRE] / 1000 + v[DEC]);
    for (int x = 0; x < COLS; x++) {
      int h = shape(v, span * x / COLS) * height + 0.5f;
      attron(COLOR_PAIR(ACCENT));
      if (h) mvvline(top + height - h, x, ACS_CKBOARD, h);
      attroff(COLOR_PAIR(ACCENT));
    }
  }
  mvaddstr(LINES - 3, 1, audio->dead ? "Audio stopped: press d to reconnect" : status.c_str());
  attron(A_REVERSE | COLOR_PAIR(ACCENT));
  mvhline(LINES - 2, 0, ' ', COLS); mvhline(LINES - 1, 0, ' ', COLS);
  mvaddnstr(LINES - 2, 1, "Up/Down select  Left/Right adjust (, . fine  PgUp/Dn coarse)  r reset  q quit", COLS - 2);
  mvaddnstr(LINES - 1, 1, "p/P preset  s save  x delete  i import  e export  d output  1/2/3 traces  a A/B  c copy", COLS - 2);
  attroff(A_REVERSE | COLOR_PAIR(ACCENT));
}
// One line of input on the status row; Esc cancels.
static bool ask(const char *question, std::string &s) {
  timeout(-1); curs_set(1);
  int c;
  for (;;) {
    move(LINES - 3, 0); clrtoeol(); mvaddstr(LINES - 3, 1, question); addstr(s.c_str());
    c = getch();
    if (c == 27 || c == '\n' || c == '\r' || c == KEY_ENTER) break;
    if (c == KEY_BACKSPACE || c == 127 || c == 8) {
      while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();
      if (!s.empty()) s.pop_back();
    } else if (c >= 32 && c < 256) s += (char)c;
  }
  curs_set(0);
  return c != 27 && !s.empty();
}
static bool confirm(const char *question) { std::string a; return ask(question, a) && (a == "y" || a == "Y"); }
static bool askPath(const char *question, std::string &path) {
  path = "presets.json";
  if (!ask(question, path)) return false;
  const char *home = std::getenv("HOME");
  if (home && !path.compare(0, 2, "~/")) path.replace(0, 1, home);
  return true;
}
static int mouse() { // returns the key a click stands for
  MEVENT e;
  if (getmouse(&e) != OK) return ERR;
  mmask_t click = BUTTON1_CLICKED | BUTTON1_PRESSED;
  for (auto &b : buttons) if ((e.bstate & click) && e.y == b.y && e.x >= b.x && e.x < b.x + b.w) return b.key;
  for (auto &r : rows) {
    if (e.y != r.y || e.x < r.x - 15 || e.x >= r.x + r.w + 9) continue;
    sel = r.key;
    if (e.bstate & BUTTON1_DOUBLE_CLICKED) val[sel] = loaded.v[sel];
    else if (e.bstate & BUTTON4_PRESSED) nudge(sel, 10);
    else if (e.bstate & BUTTON5_PRESSED) nudge(sel, -10);
    else if ((e.bstate & click) && e.x >= r.x && e.x < r.x + r.w) val[sel] = toVal(sel, (e.x - r.x) * 1000 / (r.w - 1));
  }
  return ERR;
}
static bool handle(int key) { // false: quit
  std::string s;
  switch (key) {
    case 'q': case 3: return false;
    case KEY_UP: sel = (sel + SIDE - 1) % SIDE; break;
    case KEY_DOWN: sel = (sel + 1) % SIDE; break;
    case '\t': for (int g = 1; g <= 4; g++) if (GSTART[g] > sel) { sel = GSTART[g] % SIDE; break; } break;
    case KEY_LEFT: nudge(sel, -10); break;
    case KEY_RIGHT: nudge(sel, 10); break;
    case ',': nudge(sel, -1); break;
    case '.': nudge(sel, 1); break;
    case KEY_NPAGE: nudge(sel, -100); break;
    case KEY_PPAGE: nudge(sel, 100); break;
    case 'r': val[sel] = loaded.v[sel]; break;
    case 'a': ab_flip(&ab, val); status = ab.cur ? "Slot B" : "Slot A"; break;
    case 'c': ab_copy(&ab, val); status = ab.cur ? "Copied B to A" : "Copied A to B"; break;
    case 'w': wetOn = !wetOn; break;
    case 'b': bypass = !bypass; break;
    case 'f': freeze = !freeze; break;
    case 'm': val[SIDE] = val[SIDE] > 0.5f ? 0 : 1; break;
    case 'o': showScope = !showScope; break;
    case '1': case '2': case '3': shown[key - '1'] = !shown[key - '1']; break;
    case 'p': load((preIdx + 1) % list.size()); break;
    case 'P': load(preIdx > 0 ? preIdx - 1 : list.size() - 1); break;
    case 'd': devIdx++; reconnect(); break;
    case 's':
      if (preIdx >= NFACTORY) s = list[preIdx].name;
      if (!ask("Save as: ", s)) break;
      if (storePreset(s, val)) { list = presets(); load(find(s)); status = "Preset saved"; }
      else status = "Enter a name that is not a built-in preset";
      break;
    case 'x':
      if (preIdx < NFACTORY) status = "Select one of your own presets to delete";
      else if (confirm("Delete this preset? (y/n) ") && storePreset(list[preIdx].name, nullptr)) {
        list = presets(); preIdx = -1; status = "Preset deleted";
      }
      break;
    case 'i':
      if (askPath("Import from: ", s)) {
        int n = importPresets(s);
        if (n > 0) { list = presets(); preIdx = find(loaded.name); if (preIdx >= 0) loaded = list[preIdx]; }
        status = n < 0 ? "Not a valid preset file" : "Imported presets: " + std::to_string(n);
      }
      break;
    case 'e':
      if (askPath("Export to: ", s) && (access(s.c_str(), F_OK) || confirm("Overwrite the file? (y/n) ")))
        status = exportPresets(s) ? "Presets exported" : "Export failed: save a preset first and check the folder";
      break;
  }
  return true;
}
static void silent(const char *, int, const char *, int, const char *, ...) {} // ALSA messages would garble the screen

static void startScreen() {
  initscr(); raw(); noecho(); keypad(stdscr, TRUE); curs_set(0); set_escdelay(25);
  if (has_colors() && !std::getenv("NO_COLOR")) {
    start_color();
    short bg = use_default_colors() == OK ? -1 : COLOR_BLACK; // keep the terminal's background
    init_pair(ACCENT, COLOR_CYAN, bg); init_pair(LEVEL, COLOR_GREEN, bg); init_pair(ALERT, COLOR_RED, bg);
  }
}

static void drawOsc(const Scope &s, const char *source) {
  erase();
  if (COLS < 52 || LINES < 8) { mvaddstr(0, 0, "Enlarge the terminal (q quits)"); return; }
  attron(A_REVERSE | COLOR_PAIR(ACCENT));
  mvhline(0, 0, ' ', COLS); mvaddnstr(0, 1, "Gem Reverb Linux - Oscilloscope", COLS - 2);
  mvhline(LINES - 1, 0, ' ', COLS);
  move(LINES - 1, 1);
  printw("1 DRY %s  2 WET %s  3 MIX %s  d output  q quit", shown[0] ? "on" : "off", shown[1] ? "on" : "off", shown[2] ? "on" : "off");
  attroff(A_REVERSE | COLOR_PAIR(ACCENT));
  mvaddnstr(1, 1, source, COLS - 2);
  if (shown[0] || shown[1] || shown[2]) drawScope(s, 2, LINES - 3);
  else mvaddstr(LINES / 2, 1, "All traces are hidden: press 1, 2 or 3");
}
// gem-osc: only the oscilloscope. It draws the running Gem Reverb if there is one,
// and otherwise runs the audio itself with the Default preset.
static void oscilloscope(Audio &a) {
  ScopeShare link;
  bool own = !link.other(); // true while the audio is meant to run here
  if (own) reconnect();
  startScreen();
  auto last = std::chrono::steady_clock::now();
  for (int key = ERR;;) {
    if (key == 'q' || key == 3) break;
    if (key >= '1' && key <= '3') shown[key - '1'] = !shown[key - '1'];
    bool running = own && status == "Running" && !a.dead;
    const Scope *other = running ? nullptr : link.other();
    if (other) own = false;
    if (key == 'd' && !other) { // change output, or take over after the other app closed
      if (own) devIdx++;
      own = true; reconnect();
    }
    std::string source;
    if (other) source = "Source: the running Gem Reverb";
    else if (!own) source = "Gem Reverb closed. Press d to run the audio here";
    else if (a.dead) source = "Audio stopped: press d to reconnect";
    else if (status != "Running") source = status + " (press d to retry)";
    else source = "Source: gem-osc, Default preset, output " + devs[devIdx];
    const Scope &s = other ? *other : a.scope;
    auto now = std::chrono::steady_clock::now();
    scopeClock.advance(s.pos, std::chrono::duration<double>(now - last).count());
    last = now;
    drawOsc(s, source.c_str());
    timeout(33);
    key = getch();
  }
  endwin();
}

int main(int, char **argv) {
  std::setlocale(LC_ALL, "");
  // The bare Linux console's usual fonts have no braille. GEM_BRAILLE=0 or 1 overrides the guess.
  const char *term = std::getenv("TERM"), *force = std::getenv("GEM_BRAILLE");
  braille = !std::strcmp(nl_langinfo(CODESET), "UTF-8") &&
            (force ? std::strcmp(force, "0") != 0 : !term || std::strcmp(term, "linux") != 0);
  snd_lib_error_set_handler(silent);
  Audio a; audio = &a;
  const char *slash = std::strrchr(argv[0], '/'), *name = slash ? slash + 1 : argv[0];
  if (!std::strcmp(name, "gem-osc") || !std::strcmp(name, "gem-oscillator")) {
    oscilloscope(a);
    a.stop();
    return 0;
  }
  Settings st = loadState();
  list = presets();
  int saved = find(st.preset);
  load(saved < 0 ? 0 : saved);
  std::copy(st.v, st.v + NP, val);
  ab_init(&ab, val);
  showScope = st.scope_open;
  for (int k = 0; k < 3; k++) shown[k] = st.traces[k];
  devs = outputs();
  for (size_t i = 0; i < devs.size(); i++) if (devs[i] == st.device) devIdx = i;
  apply();
  reconnect();
  startScreen();
  mousemask(ALL_MOUSE_EVENTS, nullptr); mouseinterval(300);
  auto last = std::chrono::steady_clock::now();
  for (int key = ERR;;) {
    if (key == KEY_MOUSE) key = mouse();
    if (!handle(key)) break;
    apply();
    auto now = std::chrono::steady_clock::now();
    scopeClock.advance(a.scope.pos, std::chrono::duration<double>(now - last).count());
    last = now;
    draw();
    timeout(showScope ? 33 : 250); // redraw fast only when something moves
    key = getch();
  }
  endwin();
  a.stop();
  std::copy(val, val + NP, st.v);
  if (!devs.empty()) std::snprintf(st.device, sizeof st.device, "%s", devs[devIdx].c_str());
  std::snprintf(st.preset, sizeof st.preset, "%s", preIdx < 0 ? "" : list[preIdx].name.c_str());
  st.scope_open = showScope;
  for (int k = 0; k < 3; k++) st.traces[k] = shown[k];
  saveState(st);
}
