#ifndef VOCAL_SCORE_H
#define VOCAL_SCORE_H

#include <stdbool.h>

typedef struct {
  int midi;     // -1 = pausa, 48..84 = nota vocale
  int duration; // 1..16 sedicesimi
  bool is_attack;
  bool tie_next;
  bool is_tied_cont;
  int staff_step; // Step diatonico da B4 (3° rigo violino = 0)
  bool sharp;
  char chord_name[24];
} VocalSlot;

void vocal_score_analyze(void);
bool vocal_score_is_analyzing(void);
int vocal_score_get_total_sixteenths(void);
VocalSlot vocal_score_get_slot(int idx);

#endif
