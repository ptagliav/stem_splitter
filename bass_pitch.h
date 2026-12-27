#ifndef BASS_PITCH_H
#define BASS_PITCH_H

#include <stdbool.h>
#include <stddef.h>

double bass_calc_mono_rms(const float *buf, size_t start, size_t len);
double bass_detect_midi_cont(const float *buf, size_t total_frames,
                             size_t slot_start, size_t slot_len);
int bass_parse_key_root(const char *key_str, bool *is_minor);

// Analizza l'intero stem bass tramite onnx_out/basic_pitch.onnx e riempie
// midi[] e onset[] per ciascun sedicesimo. Restituisce true se basic_pitch.onnx
// è stato eseguito con successo, false altrimenti (fallback YIN).
bool bass_pitch_analyze_song_onnx(const float *bass_44k,
                                  size_t total_frames_44k,
                                  const size_t *slot_starts,
                                  const size_t *slot_lens, int num_slots,
                                  int *out_midi, bool *out_onset);

#endif
