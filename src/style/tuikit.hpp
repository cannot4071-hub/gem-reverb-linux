// Terminal pieces shared by every Gem app. Include after the standard headers.
#pragma once
#include <string>
#define NCURSES_NOMACROS
#include <curses.h>

enum { ACCENT = 1, LEVEL, ALERT }; // colour pairs; plain text on terminals without colour

inline void silent(const char *, int, const char *, int, const char *, ...) {} // ALSA messages would garble the screen
inline void startScreen() {
  initscr(); raw(); noecho(); keypad(stdscr, TRUE); curs_set(0); set_escdelay(25);
  if (has_colors() && !std::getenv("NO_COLOR")) {
    start_color();
    short bg = use_default_colors() == OK ? -1 : COLOR_BLACK; // keep the terminal's background
    init_pair(ACCENT, COLOR_CYAN, bg); init_pair(LEVEL, COLOR_GREEN, bg); init_pair(ALERT, COLOR_RED, bg);
  }
}
inline void titleBar(const char *title) {
  attron(A_REVERSE | COLOR_PAIR(ACCENT)); mvhline(0, 0, ' ', COLS); mvaddnstr(0, 1, title, COLS - 2); attroff(A_REVERSE | COLOR_PAIR(ACCENT));
}
inline void helpBar(const char *a, const char *b) {
  attron(A_REVERSE | COLOR_PAIR(ACCENT));
  mvhline(LINES - 2, 0, ' ', COLS); mvhline(LINES - 1, 0, ' ', COLS);
  mvaddnstr(LINES - 2, 1, a, COLS - 2); mvaddnstr(LINES - 1, 1, b, COLS - 2);
  attroff(A_REVERSE | COLOR_PAIR(ACCENT));
}
inline void panel(int y, int x, int h, int w, const char *title) {
  mvhline(y, x, ACS_HLINE, w); mvhline(y + h - 1, x, ACS_HLINE, w);
  mvvline(y, x, ACS_VLINE, h); mvvline(y, x + w - 1, ACS_VLINE, h);
  mvaddch(y, x, ACS_ULCORNER); mvaddch(y, x + w - 1, ACS_URCORNER);
  mvaddch(y + h - 1, x, ACS_LLCORNER); mvaddch(y + h - 1, x + w - 1, ACS_LRCORNER);
  attron(A_BOLD | COLOR_PAIR(ACCENT)); mvprintw(y, x + 2, " %s ", title); attroff(A_BOLD | COLOR_PAIR(ACCENT));
}
// One line of input on the status row; Esc cancels.
inline bool ask(const char *question, std::string &s) {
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
inline bool confirm(const char *question) { std::string a; return ask(question, a) && (a == "y" || a == "Y"); }
inline bool askPath(const char *question, std::string &path) {
  path = "presets.json";
  if (!ask(question, path)) return false;
  const char *home = std::getenv("HOME");
  if (home && !path.compare(0, 2, "~/")) path.replace(0, 1, home);
  return true;
}
