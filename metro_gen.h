#ifndef METRO_GEN_H
#define METRO_GEN_H

#include <stddef.h>

void metro_generate_buffer(float *out, size_t frames, int sr, float bpm,
                           const float *drums);
void metro_load_or_generate(const char *dir, float *out, size_t frames, int sr,
                            float bpm, const float *drums);
void metro_rebuild_for_dir(const char *dir);

int metro_get_total_beats(void);
size_t metro_get_beat_pos(int beat_idx);
const char *metro_get_beat_chord(int beat_idx);
int metro_get_beat_index(size_t sample_pos);

#endif
