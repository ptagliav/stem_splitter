#ifndef STEM_STORE_H
#define STEM_STORE_H

#include <stdbool.h>
#include <stddef.h>

#define STEMS 7
#define STEM_CLICK 6
#define CHANNELS 2

void stem_store_lock(void);
void stem_store_unlock(void);
void stem_store_clear(void);
bool stem_store_load(const char *dir, size_t *out_frames);

void stem_store_set_gain(int stem, float gain);
void stem_store_set_mute(int stem, bool mute);
void stem_store_set_solo(int stem, bool solo);
float stem_store_get_gain(int stem);
bool stem_store_get_mute(int stem);
bool stem_store_get_solo(int stem);

float stem_store_get_peak(int stem);
void stem_store_reset_peaks(void);
float stem_store_get_wave_peak(int stem, int bin);
const float *stem_store_get_buffer(int stem);
float *stem_store_get_mutable_buffer(int stem);
void stem_store_update_wave(int stem, size_t frames);
void stem_store_mix_block(size_t pos, size_t frames, float *out_mix,
                          float *out_harm);

#endif
