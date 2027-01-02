// The one audio engine, run by Gem DJ: loopback capture -> reverb -> EQ -> your output.
#pragma once
#include "../link.hpp"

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
  std::string link = dir + "/asoundrc", file = std::string(run) + "/gem-dj-linux.conf";
  if (link.size() >= sizeof routeLink || file.size() >= sizeof routeFile) return false;
  struct stat st; char to[512];
  if (!lstat(link.c_str(), &st)) { // replace only a link we made, never the user's own file
    ssize_t n = readlink(link.c_str(), to, sizeof to - 1);
    if (n < 0 || (std::string(to, n).find("/gem-dj-linux.conf") == std::string::npos &&
        std::string(to, n).find("/gem-reverb-linux.conf") == std::string::npos)) return false; // also a leftover of 1.1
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
  Live &m;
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
    Reverb rv; float buf[512], v[NP], ev[EQ_N]; int32_t raw[512];
    std::unique_ptr<Eq> eq(new Eq); eq_reset(eq.get());
    prime();
    snd_pcm_start(in);
    while (run) {
      if (snd_pcm_wait(in, 100) == 0) continue;
      snd_pcm_sframes_t n = snd_pcm_readi(in, raw, 256);
      if (n < 0) { fprintf(stderr, "gem-dj: input xrun\n"); if (snd_pcm_recover(in, n, 1) < 0) break; snd_pcm_start(in); continue; }
      // The two devices run on different clocks: if input piles up, skip one block.
      if (snd_pcm_avail_update(in) > 2048) continue;
      for (snd_pcm_sframes_t i = 0; i < 2 * n; i++) buf[i] = raw[i] / 2147483648.f;
      for (int i = 0; i < NP; i++) v[i] = m.rv[i];
      if (!m.wetOn) v[WET] = -60;
      // Reverb switched off = the engine's bypass, which fades without clicks
      const bool rvOn = m.reverbOn;
      rv.process(buf, n, v, !rvOn || m.bypass, rvOn && m.freeze, &m.scope);
      if (m.analyze) {
        float e[EQ_BANDS] = {};
        eq_analyze(eq.get(), buf, n, e);
        for (int i = 0; i < EQ_BANDS; i++) m.energy[i] = m.energy[i] + e[i];
        m.frames += n;
      }
      for (int i = 0; i < EQ_N; i++) ev[i] = m.eq[i];
      eq_process(eq.get(), buf, n, ev, m.eqOn && !m.eqBypass);
      for (snd_pcm_sframes_t done = 0; done < n && run;) {
        snd_pcm_sframes_t w = snd_pcm_writei(out, buf + 2 * done, n - done);
        if (w >= 0) { done += w; continue; }
        fprintf(stderr, "gem-dj: output xrun\n");
        if (snd_pcm_recover(out, w, 1) < 0) { dead = true; unroute(); return; }
        prime();
      }
    }
    if (run) { dead = true; unroute(); } // never leave sound pointed at a dead app
  }
public:
  std::atomic<bool> dead{false};
  explicit Audio(Live &live) : m(live) {}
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
