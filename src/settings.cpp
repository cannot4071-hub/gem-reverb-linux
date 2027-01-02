#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include "settings.h"

extern "C" int settings_save(const char *path, const Settings *s) {
  const std::string tmp = std::string(path) + ".tmp";
  std::ofstream f(tmp);
  f.precision(std::numeric_limits<float>::max_digits10);
  f << "v=";
  for (float x : s->v) f << x << ' ';
  f << "\ndevice=" << s->device << "\npreset=" << s->preset << "\nscope=" << s->scope_open;
  for (int t : s->traces) f << ' ' << t;
  f << ' ' << s->width << ' ' << s->height << '\n';
  f.close();
  return f && !std::rename(tmp.c_str(), path);
}
extern "C" int settings_load(const char *path, Settings *s) {
  std::ifstream f(path);
  Settings r = *s;
  int got = 0;
  for (std::string line; std::getline(f, line);) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
    std::istringstream in(val);
    if (key == "v") for (got = 0; got < ST_NP && in >> r.v[got];) got++;
    else if (key == "device") std::snprintf(r.device, sizeof r.device, "%s", val.c_str());
    else if (key == "preset") std::snprintf(r.preset, sizeof r.preset, "%s", val.c_str());
    else if (key == "scope") in >> r.scope_open >> r.traces[0] >> r.traces[1] >> r.traces[2] >> r.width >> r.height;
  }
  if (got != ST_NP) return 0;
  *s = r;
  return 1;
}
