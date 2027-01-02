/* Remembered settings. Two interchangeable implementations: settings.c and settings.cpp */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define ST_NP 18
typedef struct {
  float v[ST_NP];
  char device[128], preset[96];
  int scope_open, traces[3], width, height; /* oscilloscope window */
} Settings;
/* both return 1 on success; a failed load leaves *s untouched */
int settings_save(const char *path, const Settings *s);
int settings_load(const char *path, Settings *s);
#ifdef __cplusplus
}
#endif
