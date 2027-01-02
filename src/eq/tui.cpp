#include <clocale>
#include "editor.hpp"
#include "../style/tuikit.hpp"

static const int TOP = 5;
static int sel = 14, knobSel = 0;
static bool listening = false;

static void draw(EqUi &ui) {
  erase();
  if (COLS < 80 || LINES < 22) { mvaddstr(0, 0, "Enlarge the terminal to 80x22 (q quits)"); return; }
  int cw = COLS / EQ_BANDS, h = LINES - TOP - 10, mid = TOP + h / 2;
  titleBar("Gem EQ Linux");
  mvprintw(1, 1, "Preset: %s", ui.preset.empty() ? "-" : ui.preset.c_str());
  mvprintw(1, COLS / 2, "Bank: %s  %s  Slot %c  Bypass %s", BANKS[ui.bank], ui.pan ? "PAN" : "VOL", ui.cur ? 'B' : 'A', ui.plug().eqBypass ? "ON" : "OFF");
  mvaddstr(2, COLS / 2, ui.slot == SPARE ? "-" : nodeName(*ui.link.m, ui.slot + 1).c_str());
  mvprintw(2, 1, "Band %s Hz: %+.2f %s", eqHz(sel).c_str(), ui.value(sel), ui.pan ? "pan" : "dB");
  mvhline(mid, 0, ACS_HLINE, cw * EQ_BANDS);
  for (int b = 0; b < EQ_BANDS; b++) {
    int x = b * cw, n = std::lround(ui.value(b) / ui.range() * (h / 2)), s = ui.stateOf(b);
    mvaddch(TOP - 1, x, s == EQ_ON ? 'o' : s == EQ_LOCKED ? 'L' : '-');
    attron(COLOR_PAIR(b == sel ? ALERT : LEVEL));
    if (n > 0) mvvline(mid - n, x, ACS_CKBOARD, n);
    else if (n < 0) mvvline(mid + 1, x, ACS_CKBOARD, -n);
    else mvaddch(mid, x, ACS_BLOCK);
    attroff(COLOR_PAIR(ALERT)); attroff(COLOR_PAIR(LEVEL));
    if (b == sel) mvaddch(TOP + h + 1, x, '^' | A_BOLD);
  }
  for (int b = 2; b < EQ_BANDS; b += 5) mvaddstr(TOP + h + 2, b * cw, eqHz(b).c_str());
  for (int i = 0; i < EQ_KNOBS; i++) {
    if (i == knobSel) attron(A_REVERSE);
    mvprintw(TOP + h + 3 + i / 2, 1 + i % 2 * (COLS / 2), "%-10s %s", EQK[i].name, eqText(i, ui.plug().eq[i]).c_str());
    attroff(A_REVERSE);
  }
  mvaddnstr(LINES - 3, 1, ui.status().c_str(), COLS - 2);
  helpBar("Arrows band  PgUp/Dn coarse  Tab knob  -/+ turn  r reset  [ ] bank  v vol/pan  q quit",
          "l lock  z flat  g random  y interp  n analyze  b bypass  a A/B  c copy  p/P s x i e t next");
}

int main() {
  std::setlocale(LC_ALL, "");
  EqUi ui;
  startScreen();
  mousemask(ALL_MOUSE_EVENTS, nullptr);
  for (int key = ERR;;) {
    std::string s;
    float step = ui.pan ? 0.1f : 0.5f;
    if (key == 'q' || key == 3) break;
    if (ui.follow(ui.slot)) listening = false;
    switch (key) {
      case 't': if (ui.follow(nextSlot(*ui.link.m, P_EQ, ui.slot))) listening = false; break;
      case KEY_LEFT: sel = (sel + EQ_BANDS - 1) % EQ_BANDS; break;
      case KEY_RIGHT: sel = (sel + 1) % EQ_BANDS; break;
      case KEY_UP: ui.set(sel, ui.value(sel) + step); break;
      case KEY_DOWN: ui.set(sel, ui.value(sel) - step); break;
      case KEY_PPAGE: ui.set(sel, ui.value(sel) + 6 * step); break;
      case KEY_NPAGE: ui.set(sel, ui.value(sel) - 6 * step); break;
      case '\t': knobSel = (knobSel + 1) % EQ_KNOBS; break;
      case '-': ui.knob(knobSel, ui.plug().eq[knobSel] - EQK[knobSel].step); break;
      case '+': case '=': ui.knob(knobSel, ui.plug().eq[knobSel] + EQK[knobSel].step); break;
      case 'r': ui.resetBand(sel); ui.resetKnob(knobSel); break;
      case '[': ui.selectBank((ui.bank + EQ_BANKS - 1) % EQ_BANKS); break;
      case ']': ui.selectBank((ui.bank + 1) % EQ_BANKS); break;
      case 'v': ui.pan = !ui.pan; break;
      case 'l': ui.cycle(sel); break;
      case 'z': ui.flat(); break;
      case 'g': ui.random(); break;
      case 'y': ui.interpolate(); break;
      case 'n': listening = !listening; ui.analyze(listening); break; // a terminal has no key release
      case 'b': ui.plug().eqBypass = !ui.plug().eqBypass; break;
      case 'a': ui.flip(); break;
      case 'c': ui.copy(); break;
      case 'p': ui.load((ui.find(ui.preset) + 1) % ui.list.size()); break;
      case 'P': { int n = ui.find(ui.preset); ui.load(n > 0 ? n - 1 : ui.list.size() - 1); break; }
      case 's': if (ui.find(ui.preset) >= EQ_NFACTORY) s = ui.preset; if (ask("Save as: ", s)) ui.save(s); break;
      case 'x': if (confirm("Delete this preset? (y/n) ")) ui.remove(ui.preset); break;
      case 'i': if (askPath("Import from: ", s)) ui.import(s); break;
      case 'e': if (askPath("Export to: ", s) && (access(s.c_str(), F_OK) || confirm("Overwrite the file? (y/n) "))) ui.export_(s); break;
      case KEY_MOUSE: {
        MEVENT e;
        if (getmouse(&e) != OK || !(e.bstate & (BUTTON1_CLICKED | BUTTON1_PRESSED))) break;
        int b = e.x / std::max(1, COLS / EQ_BANDS), h = LINES - TOP - 10;
        if (b >= EQ_BANDS || h < 2) break;
        if (e.y == TOP - 1) ui.cycle(b);
        else if (e.y >= TOP && e.y < TOP + h) { sel = b; ui.set(b, (float)(TOP + h / 2 - e.y) / (h / 2) * ui.range()); }
      }
    }
    draw(ui);
    timeout(200);
    key = getch();
  }
  endwin();
}
