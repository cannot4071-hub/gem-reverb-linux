/* A/B compare: two slots of settings. Implementations: ab.c and ab.cpp */
#pragma once
#include "settings.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { float slot[2][ST_NP]; int cur; } AB;
void ab_init(AB *, const float *live);      /* both slots = live, slot A active */
void ab_flip(AB *, float *live);            /* keep live in this slot, load the other */
void ab_copy(AB *, const float *live);      /* make the other slot equal to live */
#ifdef __cplusplus
}
#endif
