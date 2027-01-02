// EQ state: factory and user presets, files, and the editing tools all three front ends share.
#pragma once
#include <array>
#include <cstdlib>
#include "../core.hpp"
#include "eq.h"

struct EqState { float v[EQ_N]; };
struct EqKnob { const char *name, *unit; float lo, hi, def, step; };
static const EqKnob EQK[EQ_KNOBS] = {
  {"Morph", "", 1, 8, 1, 0.1f}, {"Shift", "bands", -15, 15, 0, 0.25f}, {"Mix", "%", -100, 100, 100, 1},
  {"Smooth", "%", 0, 100, 20, 1}, {"Volume", "dB", -24, 12, 0, 0.5f}, {"Bandwidth", "%", 0, 100, 35, 1}};

inline std::string eqText(int i, float v) { char b[32]; std::snprintf(b, sizeof b, "%.*f %s", i <= EQ_SHIFT || i == EQ_VOL ? 1 : 0, v, EQK[i].unit); return b; }
inline std::string eqHz(int b) { char s[16]; float f = EQ_HZ[b];
  if (f >= 1000) std::snprintf(s, sizeof s, "%gk", f / 1000); else std::snprintf(s, sizeof s, "%g", f); return s; }

inline void eqClamp(EqState &s) {
  for (int i = 0; i < EQ_N; i++) {
    unsigned bits; std::memcpy(&bits, &s.v[i], 4); // -ffast-math makes isfinite() unreliable
    if ((bits & 0x7f800000u) == 0x7f800000u) s.v[i] = 0;
    float lo, hi;
    if (i < EQ_KNOBS) lo = EQK[i].lo, hi = EQK[i].hi;
    else if (i < EQ_PANAT(0, 0)) lo = -EQ_RANGE, hi = EQ_RANGE;
    else if (i < EQ_STAT(0)) lo = -1, hi = 1;
    else lo = EQ_OFF, hi = EQ_ON;
    s.v[i] = std::max(lo, std::min(hi, s.v[i]));
  }
}
inline EqState eqFlat() {
  EqState s{};
  for (int i = 0; i < EQ_KNOBS; i++) s.v[i] = EQK[i].def;
  for (int b = 0; b < EQ_BANDS; b++) s.v[EQ_STAT(b)] = EQ_ON;
  return s;
}
// Factory shapes: dB at ten octave points (31 Hz .. 16 kHz), written into bank 1
struct EqShape { const char *name; float db[10]; };
static const EqShape EQSHAPES[] = {
  {"Flat", {0,0,0,0,0,0,0,0,0,0}}, {"Bass boost", {7,6,4,2,0,0,0,0,0,0}}, {"Treble boost", {0,0,0,0,0,0,2,4,6,6}},
  {"Loudness", {6,4,1,0,-2,-2,0,2,4,5}}, {"Vocal presence", {-4,-3,-2,0,2,3,4,3,0,-1}}, {"Warm", {2,3,3,1,0,0,-1,-2,-3,-4}},
  {"Electronic", {6,5,1,0,-2,0,1,2,4,5}}, {"Rock", {4,3,2,0,-1,-1,1,3,4,4}}, {"Acoustic", {3,3,2,1,1,1,2,3,2,1}},
  {"Night mode", {-9,-6,-3,0,1,2,2,0,-2,-4}}};
static const int EQ_NFACTORY = sizeof EQSHAPES / sizeof *EQSHAPES;

struct EqPreset { std::string name; EqState s; };
inline EqState eqShape(int n) {
  EqState s = eqFlat();
  for (int b = 0; b < EQ_BANDS; b++) {
    float pos = std::max(0.f, std::min(9.f, std::log2(EQ_HZ[b] / 31.25f))); int i = std::min(8, (int)pos);
    s.v[EQ_VOLAT(1, b)] = EQSHAPES[n].db[i] + (pos - i) * (EQSHAPES[n].db[i + 1] - EQSHAPES[n].db[i]);
  }
  return s;
}
inline std::string eqDir() {
  presetDir(); // makes the config base
  std::string d = presetDir(); d.resize(d.rfind('/'));
  d += "/gem-eq-linux"; mkdir(d.c_str(), 0700); return d;
}
inline bool eqRead(std::istream &in, EqState &s) {
  for (float &x : s.v) if (!(in >> x)) return false;
  eqClamp(s); return true;
}
inline std::vector<EqPreset> eqPresets() {
  std::vector<EqPreset> r;
  for (int i = 0; i < EQ_NFACTORY; i++) r.push_back({EQSHAPES[i].name, eqShape(i)});
  std::ifstream f(eqDir() + "/presets.txt");
  for (std::string line; std::getline(f, line);) {
    auto tab = line.find('\t'); if (tab == std::string::npos || !tab) continue;
    EqPreset p{line.substr(0, tab), {}}; std::istringstream in(line.substr(tab + 1));
    if (eqRead(in, p.s)) r.push_back(p);
  }
  return r;
}
inline bool eqWriteFile(const std::string &path, const std::string &text) {
  std::string tmp = path + ".tmp"; std::ofstream f(tmp); f << text; f.close();
  return f && !std::rename(tmp.c_str(), path.c_str());
}
// s == nullptr deletes. Factory names are protected.
inline bool eqStore(std::string name, const EqState *s) {
  for (char &c : name) if (c == '\t' || c == '\n') c = ' ';
  if (name.empty()) return false;
  for (auto &p : EQSHAPES) if (name == p.name) return false;
  auto all = eqPresets(); std::ostringstream out;
  auto put = [&](const std::string &n, const EqState &x) { out << n << '\t'; for (float v : x.v) out << v << ' '; out << '\n'; };
  for (size_t i = EQ_NFACTORY; i < all.size(); i++) if (all[i].name != name) put(all[i].name, all[i].s);
  if (s) put(name, *s);
  return eqWriteFile(eqDir() + "/presets.txt", out.str());
}
// JSON: [{"name": "...", "data": [...]}]
inline bool eqExport(const std::string &path) {
  auto all = eqPresets(); if (all.size() == (size_t)EQ_NFACTORY) return false;
  std::ofstream f(path); f << '[';
  for (size_t n = EQ_NFACTORY; n < all.size(); n++) {
    f << (n > (size_t)EQ_NFACTORY ? ",\n" : "\n") << " {\"name\": \"";
    for (char c : all[n].name) { if (c == '"' || c == '\\') f << '\\'; f << ((unsigned char)c < 32 ? ' ' : c); }
    f << "\", \"data\": [";
    for (int i = 0; i < EQ_N; i++) f << (i ? "," : "") << all[n].s.v[i];
    f << "]}";
  }
  f << "\n]\n"; f.close(); return (bool)f;
}
inline int eqImport(const std::string &path) {
  std::ifstream s(path); std::vector<EqPreset> r;
  if (!jsonEat(s, '[')) return -1;
  if (!jsonEat(s, ']')) {
    do {
      EqPreset p{"", eqFlat()}; std::string key;
      if (!jsonEat(s, '{')) return -1;
      do {
        if (!jsonString(s, key) || !jsonEat(s, ':')) return -1;
        if (key == "name") { if (!jsonString(s, p.name)) return -1; }
        else if (key == "data") {
          if (!jsonEat(s, '[')) return -1;
          for (int i = 0; i < EQ_N; i++) if ((i && !jsonEat(s, ',')) || !(s >> p.s.v[i])) return -1;
          if (!jsonEat(s, ']')) return -1;
        } else return -1;
      } while (jsonEat(s, ','));
      if (!jsonEat(s, '}')) return -1;
      eqClamp(p.s); r.push_back(p);
    } while (jsonEat(s, ','));
    if (!jsonEat(s, ']')) return -1;
  }
  int n = 0; for (auto &p : r) n += eqStore(p.name, &p.s);
  return n;
}
// The last used state and preset name
inline EqState eqLoad(std::string *preset = nullptr) {
  std::ifstream f(eqDir() + "/settings.txt"); std::string name; EqState s;
  if (!std::getline(f, name) || !eqRead(f, s)) { s = eqShape(0); name = "Flat"; }
  if (preset) *preset = name;
  return s;
}
inline void eqSave(const EqState &s, const std::string &preset) {
  std::ostringstream o; o << preset << '\n'; for (float v : s.v) o << v << ' ';
  eqWriteFile(eqDir() + "/settings.txt", o.str());
}
