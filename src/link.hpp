// The base every Gem app is built on: one block of shared memory that Gem DJ and its tools
// all map. It is plain data, so GTK, Qt and TUI builds work together in any combination.
#pragma once
#include <new>
#include <sys/file.h>
#include "state.hpp"
#include "eq/eq.hpp"
#include "chorus/params.h"
#ifndef GEM_VERSION
#define GEM_VERSION "dev"
#endif

// The patch: 16 plugin slots plus Input and Output. Nodes: 0 = Input, 1..16 = slots, 17 = Output.
static constexpr int PLUGS = 16, SPARE = PLUGS; // SPARE: what a tool edits when the patch has none of its kind
static constexpr int NODE_IN = 0, NODE_OUT = PLUGS + 1, NODES = PLUGS + 2;
enum { P_NONE, P_REVERB, P_EQ, P_CHORUS };

struct Plugin {
  std::atomic<int> type, num; std::atomic<unsigned> gen; // gen changes when a slot is reused
  std::atomic<bool> on;
  std::atomic<float> x, y; // place in the Route window, 0..1
  // Reverb
  std::atomic<float> rv[NP]; std::atomic<bool> bypass, freeze, wetOn;
  Scope scope;
  // EQ
  std::atomic<float> eq[EQ_N]; std::atomic<bool> eqBypass, analyze;
  std::atomic<float> energy[EQ_BANDS]; std::atomic<unsigned> frames; // analyser
  // Gem 60 Chorus
  std::atomic<float> ch[CH_N];
};

struct Live {
  std::atomic<unsigned> magic;
  Plugin plug[PLUGS + 1];
  std::atomic<unsigned> route[NODES]; // bit s of route[d]: a wire from node s to node d
  // Gem DJ
  std::atomic<bool> power, reverbOn, eqOn, chorusOn; std::atomic<unsigned> devSeq;
  char device[128], status[192];
};
static constexpr unsigned LIVE_MAGIC = 0x47444a33; // "GDJ3"

struct DjConfig { std::string device; bool power = true, reverbOn = true, eqOn = true, chorusOn = true; };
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
    else if (k == "chorus") c.chorusOn = v == "1";
  }
  return c;
}

#include "route.hpp"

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
      DjConfig c = djLoad();
      loadPatch(*m);
      m->reverbOn = c.reverbOn; m->eqOn = c.eqOn; m->chorusOn = c.chorusOn;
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
  EqState eq(int slot) const { EqState s; for (int i = 0; i < EQ_N; i++) s.v[i] = m->plug[slot].eq[i]; return s; }
  void setEq(int slot, const EqState &s) { for (int i = 0; i < EQ_N; i++) m->plug[slot].eq[i] = s.v[i]; }
};

// Gem DJ's own switch for one kind of plugin
inline bool rackOn(const Live &m, int type) { return type == P_EQ ? m.eqOn : type == P_CHORUS ? m.chorusOn : m.reverbOn; }
// What a tool tells the person about the plugin it is editing
inline std::string toolStatus(const Link &l, int slot, int type) {
  Live &m = *l.m;
  const std::string kind = type == P_EQ ? "EQ" : type == P_CHORUS ? "Chorus" : "Reverb";
  if (slot == SPARE) return "No " + kind + " in the patch. Add one with Route in Gem DJ.";
  const std::string name = nodeName(m, slot + 1);
  if (!l.running()) return "Gem DJ is OFF. Changes are kept and apply when it is ON.";
  if (!rackOn(m, type) || !m.plug[slot].on) return name + " is switched off. You can still edit it.";
  if (!reaches(m, NODE_IN, slot + 1) || !reaches(m, slot + 1, NODE_OUT)) return name + " is not routed from Input to Output.";
  return "Live: Gem DJ is running " + name + ".";
}
