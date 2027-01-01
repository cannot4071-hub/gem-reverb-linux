#pragma once
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

enum { HCUT, LCUT, PRE, SIZE, DIFF, MOD, SPEED, DEC, DAMP, BASS, CROSS, DRY, ER, WET, SEP, SIDE, NP };
struct Param { const char *name, *unit; float lo, hi; bool log; };
static const Param P[SIDE] = {
  {"High cut","Hz",500,20000,true}, {"Low cut","Hz",20,2000,true}, {"Pre-delay","ms",0,500,false},
  {"Size","%",1,100,false}, {"Diffusion","%",0,100,false}, {"Modulation","%",0,100,false}, {"Mod speed","Hz",0.05f,5,true},
  {"Decay","s",0.1f,20,true}, {"High damping","Hz",500,20000,true}, {"Bass multiply","x",0.25f,3,true}, {"Bass crossover","Hz",50,2000,true},
  {"Dry","dB",-60,6,false}, {"Early","dB",-60,6,false}, {"Wet","dB",-60,6,false}, {"Width","%",0,200,false}};
static const char *GROUPS[4] = {"Input", "Room", "Tail", "Mix"};
static const int GSTART[5] = {0, 3, 7, 11, 15};
static const char *PRESET_NAMES[] = {"Default", "Small room", "Vocal plate", "Large hall", "Cathedral"};
static const float PRESETS[5][SIDE] = {
  {9000,150,20,50,80,20,0.8f,1.8f,6000,1.1f,300, 0,-14,-12,100},
  {10000,180,5,15,75,10,1.0f,0.5f,7000,1.0f,300, 0,-9,-14,90},
  {12000,220,30,35,100,30,1.2f,1.6f,9000,0.8f,400, 0,-24,-11,120},
  {7500,100,35,80,85,25,0.6f,3.8f,5000,1.3f,350, 0,-16,-12,130},
  {6000,80,60,100,90,30,0.4f,8.0f,4000,1.4f,400, -2,-18,-11,140}};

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

struct Line {
  std::vector<float> b; unsigned w = 0, m;
  explicit Line(unsigned n = 16384) : b(n, 0.f), m(n - 1) {}
  void push(float x) { b[w++ & m] = x; }
  float at(unsigned d) const { return b[(w - d) & m]; }
  float frac(float d) const { unsigned i = (unsigned)d; float a = at(i); return a + (d - i) * (at(i + 1) - a); }
};

class Reverb {
  static constexpr float FS = 48000, TAU = 6.2831853f;
  Line pre{65536}, ap[4], fdn[8];
  float len[8] = {}, lo[8] = {}, hf[8] = {}, lp[2] = {}, hp[2] = {}, g[4] = {}, phase = 0;
  static float coef(float hz) { return 1 - std::exp(-TAU * hz / FS); }
public:
  // io: interleaved stereo, processed in place, at most 256 frames
  void process(float *io, int n, const float *v, bool bypass) {
    static const int base[8] = {1559,1931,2333,2791,3209,3671,4177,4759}, apl[4] = {142,107,379,277};
    static const float erms[8] = {4.3f,7.9f,12.7f,17.9f,23.3f,31.1f,41.9f,53.7f};
    float scale = 0.3f + v[SIZE] / 70, step[8], gl[8], gh[8];
    phase = std::fmod(phase + TAU * v[SPEED] * n / FS, TAU);
    for (int i = 0; i < 8; i++) {
      float target = base[i] * scale + v[MOD] * 0.24f * (1 + std::sin(phase + i * TAU / 8));
      if (len[i] == 0) len[i] = target;
      step[i] = std::max(-0.25f, std::min(0.25f, (target - len[i]) / n)); // glide, no clicks
      gh[i] = std::pow(10.f, -3 * len[i] / (FS * v[DEC]));
      gl[i] = std::pow(10.f, -3 * len[i] / (FS * v[DEC] * v[BASS]));
    }
    float ahc = coef(v[HCUT]), alc = coef(v[LCUT]), ax = coef(v[CROSS]);
    float ad = v[DAMP] > 19900 ? 1 : coef(v[DAMP]), diff = 0.0075f * v[DIFF];
    float want[4] = {bypass ? 1 : gain(v[DRY]), bypass ? 0 : gain(v[ER]), bypass ? 0 : gain(v[WET]), v[SEP] / 100};
    unsigned pd = (unsigned)(v[PRE] * FS / 1000) + 1;

    for (int f = 0; f < n; f++) {
      float L = io[2*f], R = io[2*f+1];
      float x = 0.5f * (v[SIDE] > 0.5f ? L - R : L + R);
      for (float &s : lp) { s += ahc * (x - s); x = s; }
      for (float &s : hp) { s += alc * (x - s); x -= s; }
      pre.push(x);
      float el = 0, er = 0;
      for (int i = 0; i < 8; i++) {
        float t = pre.at(pd + (unsigned)(erms[i] * scale * FS / 1000)) * (0.6f - 0.06f * i);
        (i & 1 ? er : el) += t;
      }
      float d = pre.at(pd);
      for (int i = 0; i < 4; i++) {
        float z = ap[i].at(apl[i]), y = d - diff * z;
        ap[i].push(y); d = z + diff * y;
      }
      float o[8], wl = 0, wr = 0;
      for (int i = 0; i < 8; i++) {
        len[i] += step[i];
        float s = fdn[i].frac(len[i]);
        lo[i] += ax * (s - lo[i]);
        s = gl[i] * lo[i] + gh[i] * (s - lo[i]);
        hf[i] += ad * (s - hf[i]);
        o[i] = hf[i];
        wl += (i & 1 ? -o[i] : o[i]);
        wr += (i & 2 ? -o[i] : o[i]);
      }
      for (int h = 1; h < 8; h <<= 1) // fast Hadamard feedback matrix
        for (int i = 0; i < 8; i++)
          if (!(i & h)) { float a = o[i], b = o[i+h]; o[i] = a + b; o[i+h] = a - b; }
      for (int i = 0; i < 8; i++) fdn[i].push(o[i] * 0.35355339f + (i % 3 ? -d : d) * 0.35f);

      for (int k = 0; k < 4; k++) g[k] += 0.002f * (want[k] - g[k]);
      float ml = g[1] * el + g[2] * wl * 0.45f, mr = g[1] * er + g[2] * wr * 0.45f;
      float mid = 0.5f * (ml + mr), side = 0.5f * (ml - mr) * g[3];
      float out[2] = {g[0] * L + mid + side, g[0] * R + mid - side};
      for (int c = 0; c < 2; c++) { // transparent below 0.9, soft knee above
        float a = std::fabs(out[c]);
        io[2*f+c] = a <= 0.9f ? out[c] : std::copysign(0.9f + 0.1f * std::tanh((a - 0.9f) * 10), out[c]);
      }
    }
  }
};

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

class Audio {
  snd_pcm_t *in = nullptr, *out = nullptr;
  std::thread th; std::atomic<bool> run{false};
  static int open(snd_pcm_t **h, const char *name, snd_pcm_stream_t s, snd_pcm_format_t fmt) {
    int e = snd_pcm_open(h, name, s, SND_PCM_NONBLOCK); // a busy device must fail, not hang the window
    if (e < 0) return e;
    snd_pcm_nonblock(*h, 0);
    return snd_pcm_set_params(*h, fmt, SND_PCM_ACCESS_RW_INTERLEAVED, 2, 48000, 1, s == SND_PCM_STREAM_CAPTURE ? 80000 : 30000);
  }
  void loop() {
#ifdef __SSE__
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | 0x8040); // no denormal CPU spikes
#endif
    sched_param sp{}; sp.sched_priority = 10;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp); // best effort
    Reverb rv; float buf[512], v[NP]; int32_t raw[512];
    snd_pcm_start(in);
    while (run) {
      if (snd_pcm_wait(in, 100) == 0) continue;
      snd_pcm_sframes_t n = snd_pcm_readi(in, raw, 256);
      if (n < 0) { if (snd_pcm_recover(in, n, 1) < 0) break; snd_pcm_start(in); continue; }
      for (snd_pcm_sframes_t i = 0; i < 2 * n; i++) buf[i] = raw[i] / 2147483648.f;
      for (int i = 0; i < NP; i++) v[i] = p[i];
      rv.process(buf, n, v, bypass);
      for (snd_pcm_sframes_t done = 0; done < n && run;) {
        snd_pcm_sframes_t w = snd_pcm_writei(out, buf + 2 * done, n - done);
        if (w >= 0) done += w; else if (snd_pcm_recover(out, w, 1) < 0) { dead = true; return; }
      }
    }
    if (run) dead = true;
  }
public:
  std::atomic<float> p[NP]; std::atomic<bool> bypass{false}, dead{false};
  Audio() { for (int i = 0; i < SIDE; i++) p[i] = PRESETS[0][i]; p[SIDE] = 0; }
  ~Audio() { stop(); }
  std::string start(const std::string &dev) {
    stop();
    // Both ends of a loopback cable must use one format and rate. Use hw: so that
    // this matches the dmix in .asoundrc no matter which side opens first.
    int e = open(&in, "hw:CARD=Loopback,DEV=1,SUBDEV=0", SND_PCM_STREAM_CAPTURE, SND_PCM_FORMAT_S32_LE);
    if (e < 0) { stop(); return std::string("Loopback input: ") + snd_strerror(e); }
    e = open(&out, dev.c_str(), SND_PCM_STREAM_PLAYBACK, SND_PCM_FORMAT_FLOAT_LE);
    if (e < 0) { stop(); return std::string("Output: ") + snd_strerror(e); }
    run = true; dead = false; th = std::thread(&Audio::loop, this);
    return "Running";
  }
  void stop() {
    run = false; if (th.joinable()) th.join();
    if (in) snd_pcm_close(in);
    if (out) snd_pcm_close(out);
    in = out = nullptr;
  }
};
