#ifndef GUITAR_PITCH_H
#define GUITAR_PITCH_H

#include <stdbool.h>
#include <stddef.h>

#define GUITAR_MAX_VOICES 6

typedef struct {
  int count;                         // Numero di note simultanee (0..6)
  int midi[GUITAR_MAX_VOICES];       // Note MIDI ordinate dal grave all'acuto
  bool onset[GUITAR_MAX_VOICES];     // true se la nota ha un nuovo attacco in
                                     // questo slot
  int tab_string[GUITAR_MAX_VOICES]; // Corda 0..5 (0 = e1 cantino, 5 = E6
                                     // bassa)
  int tab_fret[GUITAR_MAX_VOICES];   // Tasto 0..22
} GuitarPolySlot;

// Analizza la traccia chitarra con Basic Pitch ONNX estraendo voci polifoniche
// e diteggiatura 6 corde
bool guitar_pitch_analyze_song_onnx(const float *gtr_44k,
                                    size_t total_frames_44k,
                                    const size_t *slot_starts,
                                    const size_t *slot_lens, int num_slots,
                                    GuitarPolySlot *out_slots);

#endif
