#ifndef METRO_GEN_H
#define METRO_GEN_H

#include <stddef.h>

void metro_generate_buffer(float *out_buf, size_t frames, int sample_rate, float bpm, const float *drums_buf);
void metro_rebuild_for_dir(const char *dir);
int metro_get_beat_index(size_t pos);
int metro_get_total_beats(void);
size_t metro_get_beat_pos(int beat);
const char *metro_get_beat_chord(int beat);

#endif

