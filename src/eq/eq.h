/* Gem EQ: 31-band graphic EQ with per-band pan, a master shape and 8 morphable banks.
   Plain C so the hot loop can later be swapped for Assembly. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define EQ_BANDS 31
#define EQ_BANKS 9 /* 0 = master, 1..8 = morph banks */
#define EQ_RANGE 18.f
enum { EQ_MORPH, EQ_SHIFT, EQ_MIX, EQ_SMOOTH, EQ_VOL, EQ_BW, EQ_KNOBS };
enum { EQ_OFF, EQ_LOCKED, EQ_ON };
#define EQ_VOLAT(bank, band) (EQ_KNOBS + (bank) * EQ_BANDS + (band))
#define EQ_PANAT(bank, band) (EQ_VOLAT(EQ_BANKS, 0) + (bank) * EQ_BANDS + (band))
#define EQ_STAT(band) (EQ_PANAT(EQ_BANKS, 0) + (band))
#define EQ_N (EQ_STAT(EQ_BANDS))

/* what the state means for the two channels, in dB */
typedef struct { float db[2][EQ_BANDS], vol, bw, tau; } EqTarget;
typedef struct {
  float cur[2][EQ_BANDS], vol, bw, lim;
  float c[2][EQ_BANDS][5], z[2][EQ_BANDS][2];
  float az[EQ_BANDS][2]; /* analyser filters */
  int active;
} Eq;

extern const float EQ_HZ[EQ_BANDS];
void eq_target(const float *state, EqTarget *t);
void eq_reset(Eq *e);
/* io: interleaved stereo, in place. enabled = 0 glides to flat, then does nothing. */
void eq_process(Eq *e, float *io, int n, const float *state, int enabled);
/* adds each band's energy of the (mono) input to energy[] */
void eq_analyze(Eq *e, const float *io, int n, float *energy);
#ifdef __cplusplus
}
#endif
