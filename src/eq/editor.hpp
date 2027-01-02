// Everything the EQ front ends do, so GTK, Qt and TUI behave the same.
#pragma once
#include "../link.hpp"

enum { DRAW_PENCIL, DRAW_LINE, DRAW_CURVE };
static const char *DRAWS[3] = {"Pencil", "Line", "Curve"};
static const char *BANKS[EQ_BANKS] = {"M", "1", "2", "3", "4", "5", "6", "7", "8"};

struct EqUi {
  Link link;
  int slot = pickSlot(*link.m, P_EQ, -1);
  int bank = 1, mode = DRAW_PENCIL, cur = 0; bool pan = false;
  std::vector<EqPreset> list = eqPresets();
  std::string preset, note;
  EqState ab[2], loaded, before; int from = 0; float fromVal = 0;
  EqUi() {
    eqLoad(&preset);
    ab[0] = ab[1] = loaded = state();
  }
  ~EqUi() {
    eqSave(state(), preset); savePatch(*link.m);
    for (auto &p : link.m->plug) p.analyze = p.eqBypass = false;
  }
  Plugin &plug() const { return link.m->plug[slot]; }
  // Show another EQ (or the first one left, if this one was removed). true if it changed.
  bool follow(int want) {
    want = pickSlot(*link.m, P_EQ, want);
    if (want == slot) return false;
    plug().analyze = false; slot = want; preset.clear(); ab[0] = ab[1] = loaded = state(); cur = 0;
    return true;
  }
  EqState state() const { return link.eq(slot); }
  float range() const { return pan ? 1.f : EQ_RANGE; }
  int at(int b) const { return pan ? EQ_PANAT(bank, b) : EQ_VOLAT(bank, b); }
  float value(int b) const { return plug().eq[at(b)]; }
  int stateOf(int b) const { return (int)plug().eq[EQ_STAT(b)]; }
  void set(int b, float v) { if (stateOf(b) == EQ_ON) plug().eq[at(b)] = std::max(-range(), std::min(range(), v)); }
  // what is heard: both channels' curves after morph, shift, mix and master
  EqTarget target() const { EqState s = state(); EqTarget t; eq_target(s.v, &t); return t; }
  void selectBank(int k) { bank = k; if (k) plug().eq[EQ_MORPH] = k; } // hear what you draw
  void cycle(int b) { plug().eq[EQ_STAT(b)] = (stateOf(b) + 2) % 3; } // on -> locked -> off
  void knob(int i, float v) { plug().eq[i] = std::max(EQK[i].lo, std::min(EQK[i].hi, v)); }
  void resetKnob(int i) { knob(i, loaded.v[i]); }
  void resetBand(int b) { set(b, loaded.v[at(b)]); }
  void press(int b, float v) { before = state(); from = b; fromVal = v; drag(b, v); }
  void drag(int b, float v) {
    if (mode == DRAW_CURVE) { // a smooth brush, 3 bands to each side
      for (int i = std::max(0, b - 3); i <= std::min(EQ_BANDS - 1, b + 3); i++) {
        float w = 0.5f + 0.5f * std::cos(3.14159265f * (i - b) / 4);
        set(i, value(i) + w * (v - value(i)));
      }
      return;
    }
    if (mode == DRAW_LINE) for (int i = 0; i < EQ_BANDS; i++) set(i, before.v[at(i)]); // redraw from the start point
    int lo = std::min(from, b), hi = std::max(from, b);
    for (int i = lo; i <= hi; i++) set(i, hi == lo ? v : fromVal + (v - fromVal) * (i - from) / (b - from));
    if (mode == DRAW_PENCIL) { from = b; fromVal = v; }
  }
  void flat() { for (int b = 0; b < EQ_BANDS; b++) set(b, 0); }
  void random() {
    float v = 0;
    for (int b = 0; b < EQ_BANDS; b++) {
      v = 0.6f * v + (std::rand() / (float)RAND_MAX - 0.5f) * range();
      set(b, v * (pan ? 0.8f : 0.6f));
    }
  }
  void interpolate() { // banks 2..7 become the steps from 1 to 8
    for (int b = 0; b < EQ_BANDS; b++) for (int k = 2; k < 8; k++) for (int p = 0; p < 2; p++) {
      auto where = [&](int bk) { return p ? EQ_PANAT(bk, b) : EQ_VOLAT(bk, b); };
      float a = plug().eq[where(1)], z = plug().eq[where(8)];
      if (stateOf(b) == EQ_ON) plug().eq[where(k)] = a + (z - a) * (k - 1) / 7;
    }
    note = "Banks 2-7 interpolated from 1 to 8";
  }
  // Hold to listen; on release the current bank becomes the curve that flattens what was heard.
  void analyze(bool on) {
    Plugin &m = plug();
    if (on) { for (auto &e : m.energy) e = 0; m.frames = 0; m.analyze = true; note = "Analyzing..."; return; }
    if (!m.analyze) return;
    m.analyze = false;
    float db[EQ_BANDS], top = -300, sum = 0; int count = 0;
    for (int b = 4; b < EQ_BANDS; b++) { db[b] = 10 * std::log10(m.energy[b] / std::max(1u, (unsigned)m.frames) + 1e-20f); top = std::max(top, db[b]); }
    if (!m.frames || top < -90) { note = "Nothing heard: play sound with Gem DJ ON"; return; }
    for (int b = 4; b < EQ_BANDS; b++) if (db[b] > top - 60) { sum += db[b]; count++; } // 40 Hz and below are left alone
    bool wasPan = pan; pan = false;
    for (int b = 4; b < EQ_BANDS; b++) set(b, db[b] > top - 60 ? std::max(-12.f, std::min(12.f, sum / count - db[b])) : 0);
    pan = wasPan; note = "Analyzed. Mix below 0 turns cuts into boosts.";
  }
  void flip() { ab[cur] = state(); cur ^= 1; link.setEq(slot, ab[cur]); note = cur ? "Slot B" : "Slot A"; }
  void copy() { ab[cur ^ 1] = state(); note = cur ? "Copied B to A" : "Copied A to B"; }
  int find(const std::string &n) const { for (size_t i = 0; i < list.size(); i++) if (list[i].name == n) return i; return -1; }
  void load(int n) { if (n < 0 || n >= (int)list.size()) return; preset = list[n].name; loaded = list[n].s; link.setEq(slot, loaded); }
  bool save(const std::string &n) {
    EqState s = state(); bool ok = eqStore(n, &s);
    if (ok) { list = eqPresets(); preset = n; loaded = s; }
    note = ok ? "Preset saved" : "Enter a name that is not a built-in preset"; return ok;
  }
  bool remove(const std::string &n) {
    bool ok = find(n) >= EQ_NFACTORY && eqStore(n, nullptr);
    if (ok) { list = eqPresets(); preset.clear(); }
    note = ok ? "Preset deleted" : "Select one of your own presets to delete"; return ok;
  }
  void import(const std::string &p) { int n = eqImport(p); list = eqPresets(); note = n < 0 ? "Not a valid preset file" : "Imported presets: " + std::to_string(n); }
  void export_(const std::string &p) { note = eqExport(p) ? "Presets exported" : "Export failed: save a preset first and check the folder"; }
  std::string status() const { std::string s = toolStatus(link, slot, P_EQ); return note.empty() ? s : note + "  |  " + s; }
};
