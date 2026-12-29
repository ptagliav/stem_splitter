#ifndef GUITAR_SCORE_H
#define GUITAR_SCORE_H

#include "guitar_pitch.h"
#include <stdbool.h>

typedef struct {
  int count;
  int duration; // Durata musicale in sedicesimi (1..16)
  bool is_attack;
  bool tie_next; // true se questa figura è legata alla successiva (legatura di
                 // valore)
  bool is_tied_cont; // true se è la continuazione di una nota legata (niente
                     // nuova plettrata)
  int midi[GUITAR_MAX_VOICES];
  int staff_step[GUITAR_MAX_VOICES];
  bool sharp[GUITAR_MAX_VOICES];
  int tab_string[GUITAR_MAX_VOICES];
  int tab_fret[GUITAR_MAX_VOICES];
  char chord_name[24];
} GuitarSlot;

void guitar_score_analyze(void);
bool guitar_score_is_analyzing(void);
int guitar_score_get_total_sixteenths(void);

GuitarSlot guitar_score_get_lead_slot(int idx);
GuitarSlot guitar_score_get_rhythm_slot(int idx);

const char *guitar_score_get_bar_chord(int half_bar_idx);
void guitar_score_get_chord_voicing(const char *chord_name, int half_bar_idx,
                                    int out_frets[6]);

#endif
