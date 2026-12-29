#ifndef PIANO_SCORE_H
#define PIANO_SCORE_H

#include "piano_pitch.h"
#include <stdbool.h>

#define PIANO_HAND_VOICES 5

typedef struct {
  // Mano Destra (Chiave di Violino, MIDI >= 60)
  int rh_count;
  int rh_duration; // 1..16 sedicesimi
  bool rh_is_attack;
  bool rh_tie_next;
  bool rh_is_tied_cont;
  int rh_midi[PIANO_HAND_VOICES];
  int rh_step[PIANO_HAND_VOICES]; // Step diatonico da B4 (3° rigo violino = 0)
  bool rh_sharp[PIANO_HAND_VOICES];

  // Mano Sinistra (Chiave di Basso, MIDI < 60)
  int lh_count;
  int lh_duration; // 1..16 sedicesimi
  bool lh_is_attack;
  bool lh_tie_next;
  bool lh_is_tied_cont;
  int lh_midi[PIANO_HAND_VOICES];
  int lh_step[PIANO_HAND_VOICES]; // Step diatonico da D3 (3° rigo basso = 0)
  bool lh_sharp[PIANO_HAND_VOICES];

  char chord_name[24];
} PianoSlot;

void piano_score_analyze(void);
bool piano_score_is_analyzing(void);
int piano_score_get_total_sixteenths(void);

PianoSlot piano_score_get_lead_slot(int idx);
PianoSlot piano_score_get_rhythm_slot(int idx);
const char *piano_score_get_bar_chord(int half_bar_idx);

#endif
