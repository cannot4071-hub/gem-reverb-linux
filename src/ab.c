#include <string.h>
#include "ab.h"
void ab_init(AB *a, const float *live) {
  memcpy(a->slot[0], live, sizeof a->slot[0]);
  memcpy(a->slot[1], live, sizeof a->slot[1]);
  a->cur = 0;
}
void ab_flip(AB *a, float *live) {
  memcpy(a->slot[a->cur], live, sizeof a->slot[0]);
  a->cur ^= 1;
  memcpy(live, a->slot[a->cur], sizeof a->slot[0]);
}
void ab_copy(AB *a, const float *live) { memcpy(a->slot[a->cur ^ 1], live, sizeof a->slot[0]); }
