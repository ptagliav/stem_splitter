#ifndef BASS_SCORE_H
#define BASS_SCORE_H

#include <stdbool.h>

typedef struct {
  int midi;
  int duration;
  bool is_attack;
  int tab_string;
  int tab_fret;
  char name[8];
  int staff_step;
  bool sharp;
} BassNote;

void bass_score_analyze(void);
bool bass_score_is_analyzing(void);
int bass_score_get_total_sixteenths(void);
BassNote bass_score_get_note(int idx);

#endif
