#include <clocale>
#include "tool.hpp"
#include "../style/tuikit.hpp"

static void button(int y, int x, const char *label, bool on) {
  if (on) attron(A_BOLD | A_REVERSE | COLOR_PAIR(LEVEL));
  mvprintw(y, x, " %s ", label);
  attroff(A_BOLD | A_REVERSE | COLOR_PAIR(LEVEL));
}
static void slider(ChorusTool &ui, int y, int i, const char *name, bool selected) {
  const int width = std::max(10, std::min(40, COLS - 28));
  const int at = std::lround((ui.get(i) - CHP[i].lo) / (CHP[i].hi - CHP[i].lo) * (width - 1));
  if (selected) attron(A_BOLD);
  mvprintw(y, 2, "%c %-7s", selected ? '>' : ' ', name);
  mvhline(y, 12, ACS_HLINE, width);
  mvaddch(y, 12 + at, ACS_BLOCK);
  mvaddstr(y, 14 + width, chorusText(i, ui.get(i)).c_str());
  attroff(A_BOLD);
}
int main() {
  std::setlocale(LC_ALL, "");
  ChorusTool ui;
  startScreen();
  int sel = CH_SPEED;
  for (int key = ERR;;) {
    if (key == 'q' || key == 3) break;
    ui.follow(ui.slot);
    switch (key) {
      case 't': ui.follow(nextSlot(*ui.link.m, P_CHORUS, ui.slot)); break;
      case ' ': ui.flip(CH_ON); break;
      case '1': ui.set(CH_TYPE, 0); break;
      case '2': ui.set(CH_TYPE, 1); break;
      case 'm': ui.flip(CH_MONO); break;
      case 's': ui.flip(CH_SPEEDON); break;
      case 'l': ui.flip(CH_LEVEL); break;
      case '\t': case KEY_DOWN: sel = sel == CH_SPEED ? CH_MIX : sel == CH_MIX ? CH_OUT : CH_SPEED; break;
      case KEY_UP: sel = sel == CH_SPEED ? CH_OUT : sel == CH_OUT ? CH_MIX : CH_SPEED; break;
      case KEY_LEFT: case '-': if (sel != CH_SPEED || ui.on(CH_SPEEDON)) ui.set(sel, ui.get(sel) - CHP[sel].step); break;
      case KEY_RIGHT: case '+': case '=': if (sel != CH_SPEED || ui.on(CH_SPEEDON)) ui.set(sel, ui.get(sel) + CHP[sel].step); break;
      case 'r': ui.reset(sel); break;
    }
    if (!ui.on(CH_LEVEL)) sel = CH_SPEED; // MIX and OUTPUT are hidden
    erase();
    titleBar("Gem 60 Chorus DJ-Linux");
    button(2, 2, "Power", ui.on(CH_ON));
    button(4, 2, "Level", ui.on(CH_LEVEL));
    button(4, 12, "I", !ui.on(CH_TYPE));
    button(4, 16, "II", ui.on(CH_TYPE));
    button(4, 21, "MONO", ui.on(CH_MONO));
    slider(ui, 6, CH_SPEED, "Speed", sel == CH_SPEED);
    mvaddstr(7, 12, ui.on(CH_SPEEDON) ? "speed on" : "speed off (1.0x)");
    if (ui.on(CH_LEVEL)) {
      slider(ui, 9, CH_MIX, "MIX", sel == CH_MIX);
      slider(ui, 10, CH_OUT, "OUTPUT", sel == CH_OUT);
    }
    mvaddnstr(LINES - 3, 1, ui.status().c_str(), COLS - 2);
    helpBar("Space power   1/2 type   m mono   s speed on/off   l level   t next", "Up/Down pick   Left/Right change   r reset   q quit");
    timeout(200);
    key = getch();
  }
  endwin();
}
