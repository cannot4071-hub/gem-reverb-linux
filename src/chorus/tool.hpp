// Gem 60 Chorus's view of one chorus in the patch that Gem DJ runs. Shared by GTK, Qt and TUI.
#pragma once
#include "../link.hpp"

struct ChorusTool {
  Link link;
  int slot = SPARE;
  ChorusTool() { slot = pickSlot(*link.m, P_CHORUS, -1); }
  ~ChorusTool() { savePatch(*link.m); }
  Plugin &plug() { return link.m->plug[slot]; }
  bool follow(int want) { // true if it changed
    want = pickSlot(*link.m, P_CHORUS, want);
    if (want == slot) return false;
    slot = want;
    return true;
  }
  float get(int i) { return plug().ch[i]; }
  bool on(int i) { return get(i) > 0.5f; }
  void set(int i, float v) { plug().ch[i] = chorusSnap(i, v); }
  void flip(int i) { set(i, on(i) ? 0 : 1); }
  void reset(int i) { set(i, CHP[i].def); }
  std::string status() { return toolStatus(link, slot, P_CHORUS); }
};
