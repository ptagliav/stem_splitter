#ifndef DRUM_SCORE_H
#define DRUM_SCORE_H

#include <stdbool.h>

typedef struct {
  bool kick;    // Cassa (1° spazio = F4, step -3)
  bool snare;   // Rullante (3° spazio = C5, step +1)
  bool hihat;   // Hi-Hat / Crash (sopra 5° rigo = G5, step +5, testa a croce)
  int duration; // 1..16 sedicesimi
  bool is_attack;
} DrumSlot;

void drum_score_analyze(void);
bool drum_score_is_analyzing(void);
int drum_score_get_total_sixteenths(void);
DrumSlot drum_score_get_slot(int idx);

#endif
