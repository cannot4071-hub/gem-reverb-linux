#include <clocale>
#include "dj.hpp"
#include "../style/tuikit.hpp"
#include "route_tui.hpp"

int main() {
  std::setlocale(LC_ALL, "");
  snd_lib_error_set_handler(silent);
  Dj dj;
  Live &m = *dj.link.m;
  startScreen();
  mousemask(ALL_MOUSE_EVENTS, nullptr);
  for (int key = ERR;;) {
    if (key == KEY_MOUSE) {
      MEVENT e;
      key = getmouse(&e) != OK ? ERR : e.y >= 2 && e.y <= 4 ? ' ' : e.y == 6 ? 'r' : e.y == 7 ? 'e' : e.y == 8 ? 'c' : e.y == 9 ? 'd' : e.y == 11 ? 'o' : ERR;
    }
    if (key == 'q' || key == 3) break;
    if (key == 'o') routeScreen(dj);
    if (key == ' ') m.power = !m.power;
    if (key == 'r') m.reverbOn = !m.reverbOn;
    if (key == 'e') m.eqOn = !m.eqOn;
    if (key == 'c') m.chorusOn = !m.chorusOn;
    if (key == 'd') {
      dj.rescan();
      if (!dj.devs.empty()) {
        size_t i = std::find(dj.devs.begin(), dj.devs.end(), dj.device()) - dj.devs.begin();
        dj.select(dj.devs[(i + 1) % dj.devs.size()]);
      }
    }
    dj.tick();
    erase();
    titleBar("Gem DJ Linux");
    panel(2, 2, 3, 24, "Power");
    attron(A_BOLD | A_REVERSE | COLOR_PAIR(m.power ? LEVEL : ALERT));
    mvaddstr(3, 4, m.power ? "         ON         " : "        OFF         ");
    attroff(A_BOLD | A_REVERSE | COLOR_PAIR(m.power ? LEVEL : ALERT));
    mvprintw(6, 2, "[r] Gem Reverb  %s", m.reverbOn ? "ON" : "OFF");
    mvprintw(7, 2, "[e] Gem EQ      %s", m.eqOn ? "ON" : "OFF");
    mvprintw(8, 2, "[c] Gem 60 Chorus %s", m.chorusOn ? "ON" : "OFF");
    mvprintw(9, 2, "[d] Output      %s", m.device[0] ? m.device : "-");
    mvaddstr(11, 2, "[o] Route");
    mvaddstr(LINES - 3, 1, dj.status().c_str());
    helpBar("Space on/off   r reverb   e EQ   c chorus   o route   d output   q quit", "Keep Gem DJ open while you listen.");
    timeout(200);
    key = getch();
  }
  endwin();
}
