// Gem DJ's behaviour, shared by its GTK, Qt and TUI front ends.
#pragma once
#include "engine.hpp"

struct Dj {
  Link link;
  Audio engine{*link.m};
  std::vector<std::string> devs = outputs();
  unsigned seen = link.m->devSeq;
  Dj() {
    DjConfig c = djLoad();
    if (!link.running()) { link.m->reverbOn = c.reverbOn; link.m->eqOn = c.eqOn; link.m->power = c.power; }
    tick();
  }
  ~Dj() { // remember everything, including what the tools changed
    DjConfig c{device(), link.m->power, link.m->reverbOn, link.m->eqOn};
    std::ostringstream o; o << "device=" << c.device << "\npower=" << c.power << "\nreverb=" << c.reverbOn << "\neq=" << c.eqOn << '\n';
    eqWriteFile(djPath(), o.str());
    Settings s = loadState(); for (int i = 0; i < NP; i++) s.v[i] = link.m->rv[i]; saveState(s);
    std::string name; eqLoad(&name); eqSave(link.eq(), name);
    if (link.hosting()) { engine.stop(); link.unhost(); say("Gem DJ is OFF"); }
  }
  std::string device() const { return std::string(link.m->device); }
  void say(const std::string &s) { std::snprintf(link.m->status, sizeof link.m->status, "%s", s.c_str()); }
  std::string status() const { return std::string(link.m->status); }
  void select(const std::string &d) { std::snprintf(link.m->device, sizeof link.m->device, "%s", d.c_str()); link.m->devSeq++; }
  void rescan() { devs = outputs(); }
  // Call a few times a second: makes the engine match the switches.
  void tick() {
    Live &m = *link.m;
    if (link.hosting()) {
      if (engine.dead) { m.power = false; halt("Audio stopped: switch ON to reconnect"); }
      else if (!m.power) halt("Gem DJ is OFF");
      else if (seen != m.devSeq) { halt(""); begin(); }
    } else if (m.power && !link.running()) begin();
  }
private:
  void halt(const char *why) { engine.stop(); link.unhost(); say(why); }
  void begin() {
    Live &m = *link.m;
    if (!link.host()) return; // another Gem DJ window runs the audio
    seen = m.devSeq;
    rescan();
    std::string d = device();
    if (std::find(devs.begin(), devs.end(), d) == devs.end()) d = devs.empty() ? "" : devs[0];
    std::string r = d.empty() ? "No output device found" : engine.start(d);
    if (r != "Running") { m.power = false; halt(r.c_str()); return; }
    std::snprintf(m.device, sizeof m.device, "%s", d.c_str());
    say("ON: playback on ALSA default goes through Gem DJ");
  }
};
