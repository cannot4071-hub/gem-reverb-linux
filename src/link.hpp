// The base every Gem app is built on: one block of shared memory that Gem DJ and its tools
// all map. It is plain data, so GTK, Qt and TUI builds work together in any combination.
#pragma once
#include <new>
#include <sys/file.h>
#include "state.hpp"
#include "eq/eq.hpp"
#ifndef GEM_VERSION
#define GEM_VERSION "dev"
#endif

struct Live {
  std::atomic<unsigned> magic;
  // Reverb
  std::atomic<float> rv[NP]; std::atomic<bool> bypass, freeze, wetOn;
  // EQ
  std::atomic<float> eq[EQ_N]; std::atomic<bool> eqBypass, analyze;
  std::atomic<float> energy[EQ_BANDS]; std::atomic<unsigned> frames; // analyser
  // Gem DJ: only Gem DJ writes these
  std::atomic<bool> power, reverbOn, eqOn; std::atomic<unsigned> devSeq;
  char device[128], status[192];
  Scope scope;
};
static constexpr unsigned LIVE_MAGIC = 0x47444a31; // "GDJ1"

struct DjConfig { std::string device; bool power = true, reverbOn = true, eqOn = true; };
inline std::string djPath() {
  std::string d = presetDir(); d.resize(d.rfind('/'));
  d += "/gem-dj-linux"; mkdir(d.c_str(), 0700); return d + "/settings.txt";
}
inline DjConfig djLoad() {
  DjConfig c; c.device = loadState().device; // first run: the output Gem Reverb used
  std::ifstream f(djPath());
  for (std::string line; std::getline(f, line);) {
    auto eq = line.find('='); if (eq == std::string::npos) continue;
    std::string k = line.substr(0, eq), v = line.substr(eq + 1);
    if (k == "device") c.device = v; else if (k == "power") c.power = v == "1";
    else if (k == "reverb") c.reverbOn = v == "1"; else if (k == "eq") c.eqOn = v == "1";
  }
  return c;
}

class Link {
  int fd = -1; bool mine = false;
  static struct flock lockOf(short type) { struct flock l{}; l.l_type = type; l.l_whence = SEEK_SET; l.l_len = 1; return l; }
public:
  Live *m = nullptr;
  Link() {
    // the version is in the name, so different releases never share a layout
    std::string name = "/gem-dj-linux-" + std::to_string(getuid()) + "-" GEM_VERSION;
    fd = shm_open(name.c_str(), O_CREAT | O_RDWR, 0600);
    struct stat st;
    void *p = MAP_FAILED;
    if (fd >= 0 && !flock(fd, LOCK_EX) && !fstat(fd, &st) && st.st_uid == getuid() && !ftruncate(fd, sizeof(Live)))
      p = mmap(nullptr, sizeof(Live), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { std::fprintf(stderr, "gem: cannot open the shared memory\n"); std::exit(1); }
    m = static_cast<Live *>(p);
    if (m->magic != LIVE_MAGIC) { // first Gem app since boot: fill it from the saved settings
      m = new (p) Live();
      Settings s = loadState(); EqState e = eqLoad(); DjConfig c = djLoad();
      for (int i = 0; i < NP; i++) m->rv[i] = s.v[i];
      for (int i = 0; i < EQ_N; i++) m->eq[i] = e.v[i];
      m->wetOn = true; m->reverbOn = c.reverbOn; m->eqOn = c.eqOn;
      std::snprintf(m->device, sizeof m->device, "%s", c.device.c_str());
      std::snprintf(m->status, sizeof m->status, "Gem DJ is OFF");
      m->magic = LIVE_MAGIC;
    }
    flock(fd, LOCK_UN);
  }
  Link(const Link &) = delete;
  ~Link() { unhost(); munmap(m, sizeof *m); close(fd); }
  // Only one process runs the audio; the kernel drops the lock if it exits or crashes.
  bool host() { struct flock l = lockOf(F_WRLCK); if (!mine) mine = !fcntl(fd, F_OFD_SETLK, &l); return mine; }
  void unhost() { struct flock l = lockOf(F_UNLCK); if (mine) fcntl(fd, F_OFD_SETLK, &l); mine = false; }
  bool hosting() const { return mine; }
  bool running() const { struct flock l = lockOf(F_RDLCK); return mine || (!fcntl(fd, F_OFD_GETLK, &l) && l.l_type != F_UNLCK); }
  EqState eq() const { EqState s; for (int i = 0; i < EQ_N; i++) s.v[i] = m->eq[i]; return s; }
  void setEq(const EqState &s) { for (int i = 0; i < EQ_N; i++) m->eq[i] = s.v[i]; }
};

// What a tool tells the person about Gem DJ
inline std::string toolStatus(const Link &l, bool isEq) {
  if (!l.running()) return "Gem DJ is OFF. Changes are kept and apply when it is ON.";
  if (!(isEq ? l.m->eqOn : l.m->reverbOn)) return std::string(isEq ? "EQ" : "Reverb") + " is switched off in Gem DJ. You can still edit it.";
  return "Live: Gem DJ is running this " + std::string(isEq ? "EQ" : "reverb") + ".";
}
