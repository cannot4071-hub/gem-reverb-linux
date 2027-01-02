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

// The scope of whichever build is running the audio, in shared memory, so that another
// process (gem-osc) can draw it. The writer holds a file lock for as long as it is
// publishing; the kernel drops it if the program exits or crashes.
struct SharedScope { std::atomic<unsigned> magic; Scope scope; };
static constexpr unsigned SHARE_MAGIC = 0x47454d31; // "GEM1"; change it if the layout changes

class ScopeShare {
  int fd = -1; SharedScope *m = nullptr; unsigned done = 0;
  bool map(int flags, int prot) {
    std::string name = "/gem-reverb-linux-" + std::to_string(getuid());
    fd = shm_open(name.c_str(), flags, 0600);
    if (fd < 0) return false;
    struct stat st;
    bool ok = !fstat(fd, &st) && st.st_uid == getuid();
    if (ok && (flags & O_CREAT)) ok = !ftruncate(fd, sizeof(SharedScope));
    else if (ok) ok = st.st_size == (off_t)sizeof(SharedScope);
    void *p = ok ? mmap(nullptr, sizeof(SharedScope), prot, MAP_SHARED, fd, 0) : MAP_FAILED;
    if (p == MAP_FAILED) { close(fd); fd = -1; return false; }
    m = static_cast<SharedScope *>(p);
    return true;
  }
public:
  ScopeShare() = default;
  ScopeShare(const ScopeShare &) = delete;
  ~ScopeShare() { if (m) munmap(m, sizeof *m); if (fd >= 0) close(fd); }
  // Writer side. Does nothing if another process is already publishing.
  void publish(const Scope &s) {
    if (!map(O_RDWR | O_CREAT, PROT_READ | PROT_WRITE)) return;
    struct flock l{}; l.l_type = F_WRLCK; l.l_whence = SEEK_SET;
    if (fcntl(fd, F_OFD_SETLK, &l)) { munmap(m, sizeof *m); close(fd); m = nullptr; fd = -1; return; }
    for (int t = 0; t < 3; t++) for (int c = 0; c < Scope::RING; c++) m->scope.lo[t][c] = m->scope.hi[t][c] = 0;
    done = s.pos; m->scope.pos = done; m->magic = SHARE_MAGIC;
  }
  void mirror(const Scope &s) { // copy the columns written since the last call
    if (!m) return;
    unsigned end = s.pos;
    for (; done != end; done++) {
      unsigned c = done % Scope::RING;
      for (int t = 0; t < 3; t++) { m->scope.lo[t][c] = s.lo[t][c].load(); m->scope.hi[t][c] = s.hi[t][c].load(); }
    }
    m->scope.pos = end;
  }
  // Reader side: the scope of another running instance, or nullptr if there is none.
  const Scope *other() {
    if (!m && !map(O_RDONLY, PROT_READ)) return nullptr;
    struct flock l{}; l.l_type = F_RDLCK; l.l_whence = SEEK_SET;
    if (fcntl(fd, F_OFD_GETLK, &l) || l.l_type == F_UNLCK || m->magic != SHARE_MAGIC) return nullptr;
    return &m->scope;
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

// Temporary ALSA route: while it exists, "default" playback goes into the loopback.
// ALSA reads ~/.config/alsa/asoundrc after ~/.asoundrc, so it wins without touching that file.
// It is a link to a file in the runtime directory, so after a reboot it points nowhere and does nothing.
static char routeLink[512], routeFile[512];
inline void unroute() {
  if (routeLink[0]) { unlink(routeLink); unlink(routeFile); routeLink[0] = 0; }
}
inline void unrouteOnSignal(int sig) { unroute(); signal(sig, SIG_DFL); raise(sig); }
inline bool route() {
  const char *run = getenv("XDG_RUNTIME_DIR"), *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
  if (!run || !*run || !home) return false;
  std::string dir = xdg && *xdg ? std::string(xdg) : std::string(home) + "/.config";
  mkdir(dir.c_str(), 0700); dir += "/alsa"; mkdir(dir.c_str(), 0700);
  std::string link = dir + "/asoundrc", file = std::string(run) + "/gem-reverb-linux.conf";
  if (link.size() >= sizeof routeLink || file.size() >= sizeof routeFile) return false;
  struct stat st; char to[512];
  if (!lstat(link.c_str(), &st)) { // replace only a link we made, never the user's own file
    ssize_t n = readlink(link.c_str(), to, sizeof to - 1);
    if (n < 0 || std::string(to, n).find("/gem-reverb-linux.conf") == std::string::npos) return false;
    unlink(link.c_str());
  }
  FILE *f = fopen(file.c_str(), "w");
  if (!f) return false;
  fputs("pcm.!gemloop { type dmix ipc_key 5138001\n"
        "  slave { pcm \"hw:CARD=Loopback,DEV=0,SUBDEV=0\" format S32_LE rate 48000 channels 2\n"
        "    period_size 420 buffer_size 1680 } }\n"
        "pcm.!default { type plug slave.pcm \"gemloop\" }\n", f);
  if (fclose(f) || symlink(file.c_str(), link.c_str())) { unlink(file.c_str()); return false; }
  strcpy(routeLink, link.c_str()); strcpy(routeFile, file.c_str());
  for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGSEGV, SIGABRT}) {
    auto old = signal(sig, unrouteOnSignal);
    if (old != SIG_DFL) signal(sig, old); // keep handlers the program already has
  }
  return true;
}

class Audio {
  bool routed = false;
  snd_pcm_t *in = nullptr, *out = nullptr;
  std::thread th; std::atomic<bool> run{false};
  static int open(snd_pcm_t **h, const char *name, snd_pcm_stream_t s, snd_pcm_format_t fmt) {
    int e = snd_pcm_open(h, name, s, SND_PCM_NONBLOCK); // a busy device must fail, not hang the window
    if (e < 0) return e;
    snd_pcm_nonblock(*h, 0);
    // Explicit sizes: wake every 256 frames. A roomy capture buffer adds no delay while it is kept drained.
    bool play = s == SND_PCM_STREAM_PLAYBACK;
    snd_pcm_uframes_t period = 256, size = play ? 2048 : 8192;
    unsigned rate = 48000;
    snd_pcm_hw_params_t *hw; snd_pcm_hw_params_alloca(&hw);
    snd_pcm_sw_params_t *sw; snd_pcm_sw_params_alloca(&sw);
    if ((e = snd_pcm_hw_params_any(*h, hw)) < 0 ||
        (e = snd_pcm_hw_params_set_access(*h, hw, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0 ||
        (e = snd_pcm_hw_params_set_format(*h, hw, fmt)) < 0 ||
        (e = snd_pcm_hw_params_set_channels(*h, hw, 2)) < 0 ||
        (e = snd_pcm_hw_params_set_rate_near(*h, hw, &rate, 0)) < 0 ||
        (e = snd_pcm_hw_params_set_period_size_near(*h, hw, &period, 0)) < 0 ||
        (e = snd_pcm_hw_params_set_buffer_size_near(*h, hw, &size)) < 0 ||
        (e = snd_pcm_hw_params(*h, hw)) < 0) return e;
    if (rate != 48000) return -EINVAL;
    snd_pcm_sw_params_current(*h, sw);
    snd_pcm_sw_params_set_avail_min(*h, sw, period);
    if (play) snd_pcm_sw_params_set_start_threshold(*h, sw, size < 1024 ? size : 1024);
    return snd_pcm_sw_params(*h, sw);
  }
  // Queue 768 silent frames so a late wake-up does not run the output dry.
  void prime() {
    static const float zero[1536] = {};
    snd_pcm_writei(out, zero, 768);
  }
  void loop() {
#ifdef __SSE__
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | 0x8040); // no denormal CPU spikes
#endif
    sched_param sp{}; sp.sched_priority = 10;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp); // best effort
    Reverb rv; float buf[512], v[NP]; int32_t raw[512];
    ScopeShare share; share.publish(scope); // released when this thread ends
    prime();
    snd_pcm_start(in);
    while (run) {
      if (snd_pcm_wait(in, 100) == 0) continue;
      snd_pcm_sframes_t n = snd_pcm_readi(in, raw, 256);
      if (n < 0) { fprintf(stderr, "gem-reverb: input xrun\n"); if (snd_pcm_recover(in, n, 1) < 0) break; snd_pcm_start(in); continue; }
      // The two devices run on different clocks: if input piles up, skip one block.
      if (snd_pcm_avail_update(in) > 2048) continue;
      for (snd_pcm_sframes_t i = 0; i < 2 * n; i++) buf[i] = raw[i] / 2147483648.f;
      for (int i = 0; i < NP; i++) v[i] = p[i];
      rv.process(buf, n, v, bypass, freeze, &scope);
      share.mirror(scope);
      for (snd_pcm_sframes_t done = 0; done < n && run;) {
        snd_pcm_sframes_t w = snd_pcm_writei(out, buf + 2 * done, n - done);
        if (w >= 0) { done += w; continue; }
        fprintf(stderr, "gem-reverb: output xrun\n");
        if (snd_pcm_recover(out, w, 1) < 0) { dead = true; unroute(); return; }
        prime();
      }
    }
    if (run) { dead = true; unroute(); } // never leave sound pointed at a dead app
  }
public:
  Scope scope;
  std::atomic<float> p[NP]; std::atomic<bool> bypass{false}, freeze{false}, dead{false};
  Audio() { for (int i = 0; i < SIDE; i++) p[i] = FACTORY[0].v[i]; p[SIDE] = 0; }
  ~Audio() { stop(); }
  std::string start(const std::string &dev) {
    stop();
    // Both ends of a loopback cable must use one format and rate. Use hw: so that
    // this matches the temporary dmix route no matter which side opens first.
    int e = open(&in, "hw:CARD=Loopback,DEV=1,SUBDEV=0", SND_PCM_STREAM_CAPTURE, SND_PCM_FORMAT_S32_LE);
    if (e < 0) { stop(); return std::string("Loopback input: ") + snd_strerror(e); }
    e = open(&out, dev.c_str(), SND_PCM_STREAM_PLAYBACK, SND_PCM_FORMAT_FLOAT_LE);
    if (e == -EBUSY && !dev.compare(0, 7, "plughw:")) { // something else is playing: share the card
      if (out) snd_pcm_close(out);
      out = nullptr;
      e = open(&out, ("plug:'dmix:" + dev.substr(7) + "'").c_str(), SND_PCM_STREAM_PLAYBACK, SND_PCM_FORMAT_FLOAT_LE);
    }
    if (e < 0) { stop(); return std::string("Output: ") + snd_strerror(e); }
    run = true; dead = false; th = std::thread(&Audio::loop, this);
    routed = route();
    if (!routed) { stop(); return "Cannot create the audio route (check ~/.config/alsa/asoundrc)"; }
    return "Running";
  }
  void stop() {
    if (routed) { unroute(); routed = false; } // only remove a route this instance made
    run = false; if (th.joinable()) th.join();
    if (in) snd_pcm_close(in);
    if (out) snd_pcm_close(out);
    in = out = nullptr;
  }
};
