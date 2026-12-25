#ifndef ANALYZER_H
#define ANALYZER_H

#include <stddef.h>

void analyzer_get_info(const char *song_dir, char *out_str, size_t max_len);
const char *analyzer_detect_chord(const float *interleaved_stereo, size_t frames);
const char *analyzer_detect_chord_in_key(const float *bass_buf, const float *other_buf, size_t frames, const char *key_str);

#endif

