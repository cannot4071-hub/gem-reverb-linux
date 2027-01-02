#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"

/* numbers are always written with a '.', whatever the desktop language */
static locale_t c_numbers(void) {
  static locale_t c;
  if (!c) c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
  return c;
}
int settings_save(const char *path, const Settings *s) {
  char tmp[1024];
  if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return 0;
  FILE *f = fopen(tmp, "w");
  if (!f) return 0;
  locale_t old = uselocale(c_numbers());
  fputs("v=", f);
  for (int i = 0; i < ST_NP; i++) fprintf(f, "%.9g ", s->v[i]);
  fprintf(f, "\ndevice=%s\npreset=%s\nscope=%d %d %d %d %d %d\n", s->device, s->preset,
          s->scope_open, s->traces[0], s->traces[1], s->traces[2], s->width, s->height);
  uselocale(old);
  int bad = ferror(f);
  if (fclose(f) || bad) return 0;
  return !rename(tmp, path);
}
int settings_load(const char *path, Settings *s) {
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  Settings r = *s;
  char line[1024];
  int got = 0;
  locale_t old = uselocale(c_numbers());
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    if (!strncmp(line, "v=", 2)) {
      char *p = line + 2, *end;
      for (got = 0; got < ST_NP; got++, p = end) {
        r.v[got] = strtof(p, &end);
        if (end == p) break;
      }
    } else if (!strncmp(line, "device=", 7)) snprintf(r.device, sizeof r.device, "%s", line + 7);
    else if (!strncmp(line, "preset=", 7)) snprintf(r.preset, sizeof r.preset, "%s", line + 7);
    else if (!strncmp(line, "scope=", 6))
      sscanf(line + 6, "%d %d %d %d %d %d", &r.scope_open, &r.traces[0], &r.traces[1], &r.traces[2], &r.width, &r.height);
  }
  uselocale(old);
  fclose(f);
  if (got != ST_NP) return 0;
  *s = r;
  return 1;
}
