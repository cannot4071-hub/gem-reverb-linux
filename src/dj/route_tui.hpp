// The Route screen, terminal: pick a source with Space, then press Enter on where it should go.
#pragma once

inline void routeScreen(Dj &dj) {
  Live &m = *dj.link.m;
  int sel = NODE_IN, from = -1;
  std::string note;
  for (int key = ERR;;) {
    std::vector<int> nodes;
    for (int n = 0; n < NODES; n++) if (nodeAlive(m, n)) nodes.push_back(n);
    auto found = std::find(nodes.begin(), nodes.end(), sel);
    int at = found == nodes.end() ? 0 : found - nodes.begin();
    if (key == 'q' || key == 'o' || key == 27 || key == 3) break;
    if (key == KEY_UP) at = (at + nodes.size() - 1) % nodes.size();
    if (key == KEY_DOWN) at = (at + 1) % nodes.size();
    sel = nodes[at];
    const bool plugin = sel != NODE_IN && sel != NODE_OUT;
    if (key == ' ' && sel != NODE_OUT) { from = sel; note = "From " + nodeName(m, from) + ": move to the destination and press Enter"; }
    if ((key == '\n' || key == KEY_ENTER) && from >= 0 && nodeAlive(m, from)) {
      if (wired(m, from, sel)) { disconnect(m, from, sel); note = "Wire removed"; }
      else note = connect(m, from, sel) ? "Wired" : "That wire is not possible (it would make a loop or go backwards)";
    }
    if (key == 'r' || key == 'e' || key == 'c') note = addPlugin(m, key == 'e' ? P_EQ : key == 'c' ? P_CHORUS : P_REVERB) < 0 ? "All 16 slots are used" : "Added. It has no wires yet";
    if (key == 'x' && plugin) { removePlugin(m, sel - 1); from = -1; note = "Removed"; }
    if (key == 'n' && plugin) m.plug[sel - 1].on = !m.plug[sel - 1].on;
    if (key == 'u') { unplug(m, sel); note = "Unwired"; }
    if (key == 'r' || key == 'e' || key == 'c' || key == 'x') { key = ERR; continue; } // rebuild the list first
    dj.tick();
    erase();
    titleBar("Gem DJ Linux - Route");
    const int rows = std::max(1, LINES - 5), first = std::max(0, at - rows + 1);
    for (int i = first; i < (int)nodes.size() && i - first < rows; i++) {
      const int n = nodes[i];
      std::string line = (n == from ? "* " : "  ") + nodeName(m, n);
      if (n != NODE_IN && n != NODE_OUT && !m.plug[n - 1].on) line += " (off)";
      line.resize(20, ' ');
      line += "<- ";
      for (int s : nodes) if (wired(m, s, n)) line += nodeName(m, s) + "  ";
      if (i == at) attron(A_REVERSE);
      mvaddnstr(2 + i - first, 1, line.c_str(), COLS - 2);
      attroff(A_REVERSE);
    }
    mvaddnstr(LINES - 3, 1, note.c_str(), COLS - 2);
    helpBar("Space from   Enter wire/unwire   u unwire all   n on/off   q back", "r add Reverb   e add EQ   c add Chorus   x remove");
    timeout(200);
    key = getch();
  }
}
