#ifndef BASS_PITCH_H
#define BASS_PITCH_H

#include <stddef.h>
#include <stdbool.h>

double bass_calc_mono_rms(const float *buf, size_t start, size_t len);
double bass_detect_midi_cont(const float *buf, size_t total_frames, size_t slot_start, size_t slot_len);
int bass_parse_key_root(const char *key_str, bool *is_minor);

#endif

