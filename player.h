#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stddef.h>

#define WAVE_BINS 1200

void player_init(void);
bool player_load_dir(const char *dir_path);
void player_unload(void);
void player_play(void);
void player_pause(void);
void player_stop(void);
void player_rewind(void);
void player_skip(double seconds);
void player_set_gain(int stem, float gain);
void player_set_mute(int stem, bool mute);
void player_set_solo(int stem, bool solo);
float player_get_gain(int stem);
bool player_get_mute(int stem);
bool player_get_solo(int stem);
void player_set_master_gain(float gain);
float player_get_master_gain(void);
void player_set_loop(bool enable);
bool player_get_loop(void);
void player_set_loop_bounds(double start_frac, double end_frac);
double player_get_loop_start(void);
double player_get_loop_end(void);
void player_set_tempo(float tempo_pct);
void player_set_pitch(float pitch_semi);
float player_get_tempo(void);
float player_get_pitch(void);
float player_get_peak(int stem);
float player_get_wave_peak(int stem, int bin);
const char *player_get_chord(void);
double player_get_progress(void);
void player_seek(double fraction);
double player_get_duration(void);
size_t player_get_total_frames(void);
const float *player_get_stem_buffer(int stem);

#endif
