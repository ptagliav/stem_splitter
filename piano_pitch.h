#ifndef PIANO_PITCH_H
#define PIANO_PITCH_H

#include <stdbool.h>
#include <stddef.h>

#define PIANO_MAX_VOICES 8

typedef struct {
  int count;
  int midi[PIANO_MAX_VOICES];   // Ordinati dal grave all'acuto (21..108)
  bool onset[PIANO_MAX_VOICES]; // true se attacco reale nello slot
} PianoPolySlot;

bool piano_pitch_analyze_song_onnx(const float *piano_44k,
                                   size_t total_frames_44k,
                                   const size_t *slot_starts,
                                   const size_t *slot_lens, int num_slots,
                                   PianoPolySlot *out_slots);

#endif
