#pragma once
#include <alsa/asoundlib.h>
#include <csignal>
#include <sys/stat.h>
#include <unistd.h>
#include <pthread.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <sstream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <string>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

enum { HCUT, LCUT, PRE, SIZE, DIFF, MOD, SPEED, SEND, DEC, DAMP, BASS, CROSS, DRY, ER, WET, SEP, DUCK, SIDE, NP };
struct Param { const char *name, *unit; float lo, hi; bool log; };
static const Param P[SIDE] = {
  {"High cut","Hz",500,20000,true}, {"Low cut","Hz",20,2000,true}, {"Pre-delay","ms",0,500,false},
  {"Size","%",1,100,false}, {"Diffusion","%",0,100,false}, {"Modulation","%",0,100,false}, {"Mod speed","Hz",0.05f,5,true},
  {"Early to tail","%",0,100,false},
  {"Decay","s",0.1f,20,true}, {"High damping","Hz",500,20000,true}, {"Bass multiply","x",0.25f,3,true}, {"Bass crossover","Hz",50,2000,true},
  {"Dry","dB",-60,6,false}, {"Early","dB",-60,6,false}, {"Wet","dB",-60,6,false}, {"Width","%",0,200,false}, {"Ducking","%",0,100,false}};
static const char *GROUPS[4] = {"Input", "Room", "Tail", "Mix"};
static const int GSTART[5] = {0, 3, 8, 12, 17};
inline float toVal(int i, int pos) { float t = pos / 1000.f; const Param &p = P[i];
  return p.log ? p.lo * std::pow(p.hi / p.lo, t) : p.lo + (p.hi - p.lo) * t; }
inline int toPos(int i, float v) { const Param &p = P[i];
  return (int)std::lround(1000 * (p.log ? std::log(v / p.lo) / std::log(p.hi / p.lo) : (v - p.lo) / (p.hi - p.lo))); }
inline std::string text(int i, float v) { char b[32];
  if (std::fabs(v) < 0.05f && i != SPEED) v = 0;
  if ((i == DAMP && v > 19900) || (i >= DRY && i <= WET && v <= -59.9f)) return "Off";
  std::snprintf(b, sizeof b, "%.*f\xc2\xa0%s", std::fabs(v) < 10 ? 2 : 0, v, P[i].unit); return b; }
inline float gain(float db) { return db <= -59.9f ? 0.f : std::pow(10.f, db / 20); }
// Height (0..1 over a 60 dB range) of the response at t seconds, for the graph
inline float shape(const float *v, float t) {
  float s = t - v[PRE] / 1000;
  if (s < 0) return 0;
  float tail = v[WET] <= -59.9f ? 0 : 1 + v[WET] / 60 - s / v[DEC];
  float early = (s < 0.1f * (0.3f + v[SIZE] / 70) && v[ER] > -59.9f) ? 1 + v[ER] / 60 : 0;
  return std::min(1.f, std::max({0.f, tail, early}));
}

struct Preset { std::string name; float v[NP]; };
static const Preset FACTORY[] = {
  {"Default", {9000,150,20,50,80,20,.8,20,1.8,6000,1.1,300,0,-14,-12,100,0,0}},
  {"Small room", {10000,180,5,15,75,10,1,40,.5,7000,1,300,0,-9,-14,90,0,0}},
  {"Drum room", {12000,100,2,22,90,8,1.2,50,.8,8000,.9,250,0,-7,-13,110,0,0}},
  {"Studio chamber", {9500,160,12,35,95,18,.9,35,1.2,7000,1.1,350,0,-12,-13,105,0,0}},
  {"Vocal plate", {12000,220,30,35,100,30,1.2,10,1.6,9000,.8,400,0,-24,-11,120,0,0}},
  {"Bright plate", {18000,300,15,30,100,35,1.5,0,2.4,14000,.7,500,0,-30,-12,130,0,0}},
  {"Ducked vocal", {10000,200,40,50,95,25,.8,15,2.8,7000,.9,350,0,-20,-9,120,60,0}},
  {"Snare plate", {11000,250,8,25,100,15,1.4,20,1.1,9000,.8,400,0,-16,-11,110,0,0}},
  {"Warm hall", {6000,90,28,70,90,25,.6,25,2.8,4000,1.4,350,0,-16,-12,120,0,0}},
  {"Large hall", {7500,100,35,80,85,25,.6,25,3.8,5000,1.3,350,0,-16,-12,130,0,0}},
  {"Cathedral", {6000,80,60,100,90,30,.4,20,8,4000,1.4,400,-2,-18,-11,140,0,0}},
  {"Lush chorus", {9000,150,25,65,100,90,1.8,10,4.5,7000,1.1,300,-2,-24,-11,160,0,0}},
  {"Dark ambience", {3500,60,10,45,100,40,.3,60,2,2500,1.5,300,0,-10,-14,140,0,0}},
  {"Endless pad", {8000,200,80,100,100,70,.25,10,20,6000,1.1,300,-6,-40,-12,170,30,0}},
  {"Movie scene", {11000,70,45,85,90,35,.5,30,5.5,6500,1.3,250,0,-15,-13,150,35,0}},
  {"Speech clarity", {8000,300,8,20,80,8,.8,45,.6,5500,.7,400,0,-14,-20,70,20,0}},
};
static const int NFACTORY = sizeof FACTORY / sizeof *FACTORY;
inline std::string presetDir() {
  const char *x = std::getenv("XDG_CONFIG_HOME"), *h = std::getenv("HOME");
  std::string base = x && *x ? x : std::string(h ? h : ".") + "/.config";
  mkdir(base.c_str(), 0700);
  base += "/gem-reverb-linux"; mkdir(base.c_str(), 0700);
  return base;
}
// factory presets followed by the user's own: one "name<TAB>values" line each
inline std::vector<Preset> presets() {
  std::vector<Preset> r(FACTORY, FACTORY + NFACTORY);
  std::ifstream f(presetDir() + "/presets.txt");
  for (std::string line; std::getline(f, line);) {
    auto tab = line.find('\t'); if (tab == std::string::npos || !tab) continue;
    Preset p{line.substr(0, tab), {}}; std::istringstream s(line.substr(tab + 1));
    int i = 0; while (i < NP && s >> p.v[i]) i++;
    if (i < NP) continue;
    for (i = 0; i < SIDE; i++) p.v[i] = std::max(P[i].lo, std::min(P[i].hi, p.v[i]));
    r.push_back(p);
  }
  return r;
}
// v == nullptr deletes. Factory names are protected.
inline bool storePreset(std::string name, const float *v) {
  for (char &c : name) if (c == '\t' || c == '\n') c = ' ';
  if (name.empty()) return false;
  for (auto &p : FACTORY) if (p.name == name) return false;
  auto all = presets(); std::string path = presetDir() + "/presets.txt", tmp = path + ".tmp";
  std::ofstream f(tmp);
  auto put = [&](const std::string &n, const float *x) { f << n << '\t'; for (int i = 0; i < NP; i++) f << x[i] << ' '; f << '\n'; };
  for (size_t i = NFACTORY; i < all.size(); i++) if (all[i].name != name) put(all[i].name, all[i].v);
  if (v) put(name, v);
  f.close();
  return f && !std::rename(tmp.c_str(), path.c_str());
}

// JSON presets: [{"name": "...", "High cut": 9000, ..., "Side": 0}, ...]
inline bool exportPresets(const std::string &path) { // the user's own presets
  auto all = presets(); if (all.size() == NFACTORY) return false;
  std::ofstream f(path); f << '[';
  for (size_t n = NFACTORY; n < all.size(); n++) {
    f << (n > NFACTORY ? ",\n" : "\n") << " {\"name\": \"";
    for (char c : all[n].name) { if (c == '"' || c == '\\') f << '\\'; f << ((unsigned char)c < 32 ? ' ' : c); }
    f << '"';
    for (int i = 0; i < NP; i++) f << ", \"" << (i < SIDE ? P[i].name : "Side") << "\": " << all[n].v[i];
    f << '}';
  }
  f << "\n]\n"; f.close(); return (bool)f;
}
inline bool jsonEat(std::istream &s, char c) { if ((s >> std::ws).peek() != c) return false; s.get(); return true; }
inline bool jsonString(std::istream &s, std::string &out) {
  if (!jsonEat(s, '"')) return false;
  out.clear(); unsigned hi = 0;
  for (char c; s.get(c);) {
    if (c == '"') return true;
    if (c != '\\') { out += c; continue; }
    if (!s.get(c)) break;
    if (c != 'u') { out += std::strchr("bfnrt", c) ? ' ' : c; continue; }
    char h[5] = {}; s.read(h, 4); unsigned u = std::strtoul(h, nullptr, 16);
    if (u >= 0xD800 && u < 0xDC00) { hi = u; continue; } // surrogate pair
    if (u >= 0xDC00 && u < 0xE000) u = 0x10000 + ((hi - 0xD800) << 10) + (u - 0xDC00);
    if (u < 0x80) { out += u < 32 ? ' ' : (char)u; continue; }
    int n = u < 0x800 ? 1 : u < 0x10000 ? 2 : 3; // UTF-8
    out += (char)((0xF00 >> (n + 1)) | (u >> 6 * n));
    while (n--) out += (char)(0x80 | ((u >> 6 * n) & 63));
  }
  return false;
}
// Returns the number of presets stored (same names are replaced), or -1 for a bad file.
inline int importPresets(const std::string &path) {
  std::ifstream s(path); std::vector<Preset> r;
  if (!jsonEat(s, '[')) return -1;
  if (!jsonEat(s, ']')) {
    do {
      if (!jsonEat(s, '{')) return -1;
      Preset p = FACTORY[0]; p.name.clear(); // missing values come from Default
      do {
        std::string key, str; float x;
        if (!jsonString(s, key) || !jsonEat(s, ':')) return -1;
        if ((s >> std::ws).peek() == '"') {
          if (!jsonString(s, str)) return -1;
          if (key == "name") p.name = str;
        } else {
          if (!(s >> x)) return -1;
          for (int i = 0; i < NP; i++) if (key == (i < SIDE ? P[i].name : "Side")) p.v[i] = x;
        }
      } while (jsonEat(s, ','));
      if (!jsonEat(s, '}')) return -1;
      r.push_back(p);
    } while (jsonEat(s, ','));
    if (!jsonEat(s, ']')) return -1;
  }
  int n = 0; for (auto &p : r) n += storePreset(p.name, p.v);
  return n;
}

// History as min/max columns; written by the audio thread, read by the UI.
// The ring is far longer than the 2 s on screen, so new audio never lands on columns being drawn.
struct Scope {
  static constexpr int COLS = 500, PER = 192, RING = 4096; // shown: 500 x 192 samples = 2 s at 48 kHz
  static constexpr int HOLD = 25; // 0.1 s of nothing at all before the scope pauses
  std::atomic<float> lo[3][RING] = {}, hi[3][RING] = {}; // 0 dry, 1 wet, 2 mix
  std::atomic<unsigned> pos{0}; // columns written
  float mn[3] = {}, mx[3] = {}; int count = 0, quiet = HOLD; bool heard = false;
  void add(int t, float l, float r) { mn[t] = std::min({mn[t], l, r}); mx[t] = std::max({mx[t], l, r}); }
  void tick(bool audio) {
    heard = heard || audio;
    if (++count < PER) return;
    column();
  }
  // Same result as add() and tick() per frame, but in vectorised runs up to each column end.
  // trace: dry, wet, mix as interleaved stereo; in: the untouched input
  void block(const float *const trace[3], const float *in, int n) {
    for (int f = 0; f < n;) {
      const int c = std::min(n - f, PER - count);
      for (int t = 0; t < 3; t++) {
        float a = mn[t], b = mx[t]; const float *x = trace[t] + 2 * f;
        for (int j = 0; j < 2 * c; j++) { a = std::min(a, x[j]); b = std::max(b, x[j]); }
        mn[t] = a; mx[t] = b;
      }
      float dry = 0, wet = 0;
      for (int j = 2 * f; j < 2 * (f + c); j++) { dry = std::max(dry, std::fabs(in[j])); wet = std::max(wet, std::fabs(trace[2][j])); }
      heard = heard || dry > 0 || wet >= 1.f / 8388608;
      f += c; count += c;
      if (count >= PER) column();
    }
  }
  void column() {
    quiet = heard ? 0 : std::min(quiet + 1, HOLD);
    if (quiet < HOLD) {
      unsigned c = pos % RING;
      for (int t = 0; t < 3; t++) { lo[t][c] = mn[t]; hi[t][c] = mx[t]; }
      pos++;
    }
    for (int t = 0; t < 3; t++) mn[t] = mx[t] = 0;
    count = 0; heard = false;
  }
};

// Scroll position for the UI. Audio arrives in bursts, so move at the real 250 columns/s
// and stay a few columns (about 24 ms) behind the newest one.
struct ScopeClock {
  static constexpr double RATE = 48000.0 / Scope::PER, LAG = 6, MAXLAG = 30;
  double head = 0; unsigned end = 0; // end: one past the rightmost column to draw
  bool advance(unsigned written, double dt) { // true if the picture moved
    head += dt * RATE;
    double ahead = written - head;
    if (ahead < 0) head = written; // never run past the data (this is also the pause)
    else if (ahead > MAXLAG) head = written - LAG; // fell behind: catch up at once
    else head += (ahead - LAG) * std::min(1.0, dt * 4);
    unsigned e = (unsigned)head;
    if (e == end) return false;
    end = e; return true;
  }
};

#ifdef GEM_REFERENCE_ENGINE // tests/latency.sh compares against the C++ engine
#include "../tests/reference/reverb.hpp"
#else
#include "reverb.hpp"
#endif

inline std::vector<std::string> outputs() {
  std::vector<std::string> r; void **h;
  if (snd_device_name_hint(-1, "pcm", &h) < 0) return r;
  for (void **p = h; *p; p++) {
    char *n = snd_device_name_get_hint(*p, "NAME"), *io = snd_device_name_get_hint(*p, "IOID");
    if (n && !strncmp(n, "plughw:", 7) && !strstr(n, "Loopback") && !(io && !strcmp(io, "Input"))) r.push_back(n);
    free(n); free(io);
  }
  snd_device_name_free_hint(h);
  return r;
}

