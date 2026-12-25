#include "player.h"
#include "stem_store.h"
#include "metro_gen.h"
#include "analyzer.h"
#include "dsp_stretch.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>
#include <pulse/simple.h>

#define SAMPLE_RATE 44100

static atomic_size_t total_frames = 0, pos = 0;
static atomic_bool playing = false, loop_en = false, dsp_dirty = true, dsp_clr = false;
static _Atomic double loop_s = 0.0, loop_e = 1.0;
static _Atomic float cur_tempo = 100.0f, cur_pitch = 0.0f;
static _Atomic(const char *) cur_chord = "--";

static void *audio_loop(void *arg) {
    pa_sample_spec ss = {PA_SAMPLE_FLOAT32LE, SAMPLE_RATE, CHANNELS};
    pa_simple *pa = pa_simple_new(NULL, "StemDeck", PA_STREAM_PLAYBACK, NULL, "Out", &ss, NULL, NULL, NULL);
    if (!pa) return NULL;

    dsp_init(SAMPLE_RATE, CHANNELS);
    float mix[1024 * CHANNELS], out[2048 * CHANNELS], harm[8192 * CHANNELS] = {0};
    size_t h_fill = 0;
    int last_half_bar = -1;

    while (1) {
        if (atomic_exchange(&dsp_clr, false)) { dsp_clear(); h_fill = 0; last_half_bar = -1; }
        stem_store_lock();
        size_t tot = atomic_load(&total_frames), p = atomic_load(&pos);
        bool lp = atomic_load(&loop_en);
        size_t fs = (size_t)(atomic_load(&loop_s) * tot), fe = (size_t)(atomic_load(&loop_e) * tot);
        if (fe <= fs || fe > tot) fe = tot;

        if (!atomic_load(&playing) || tot == 0 || p >= tot || (lp && p >= fe)) {
            if (tot > 0 && (p >= tot || (lp && p >= fe))) {
                if (!lp) atomic_store(&playing, false);
                atomic_store(&pos, fs); dsp_clear();
            }
            stem_store_reset_peaks(); atomic_store(&cur_chord, "--"); h_fill = 0; last_half_bar = -1;
            stem_store_unlock(); usleep(20000); continue;
        }

        if (atomic_exchange(&dsp_dirty, false)) dsp_set_tempo_pitch(atomic_load(&cur_tempo), atomic_load(&cur_pitch));
        size_t lim = lp ? fe : tot;
        size_t n = (lim - p < 1024) ? (lim - p) : 1024;
        float *h_ptr = (h_fill + n <= 8192) ? (harm + h_fill * CHANNELS) : NULL;
        stem_store_mix_block(p, n, mix, h_ptr);
        if (h_ptr) h_fill += n;

        // Analizza e aggiorna l'accordo ogni due quarti (mezza battuta)
        int half_bar = metro_get_beat_index(p) / 2;
        if (half_bar != last_half_bar && h_fill >= 2048) {
            atomic_store(&cur_chord, analyzer_detect_chord(harm, h_fill));
            h_fill = 0;
            last_half_bar = half_bar;
        } else if (last_half_bar == -1) {
            last_half_bar = half_bar;
        }

        atomic_fetch_add(&pos, n);
        stem_store_unlock();

        dsp_put_samples(mix, n);
        size_t r;
        while ((r = dsp_receive_samples(out, 2048)) > 0) pa_simple_write(pa, out, r * CHANNELS * sizeof(float), NULL);
    }
    return NULL;
}

void player_init(void) { pthread_t th; pthread_create(&th, NULL, audio_loop, NULL); pthread_detach(th); }

void player_unload(void) {
    atomic_store(&playing, false); atomic_store(&total_frames, 0); atomic_store(&pos, 0);
    atomic_store(&loop_s, 0.0); atomic_store(&loop_e, 1.0); atomic_store(&cur_chord, "--");
    atomic_store(&dsp_clr, true); stem_store_clear();
}

bool player_load_dir(const char *dir) {
    player_unload();
    size_t f = 0;
    if (!stem_store_load(dir, &f)) return false;
    atomic_store(&total_frames, f);
    return true;
}

void player_play(void) {
    if (atomic_load(&total_frames) == 0) return;
    if (atomic_load(&loop_en) && (player_get_progress() < atomic_load(&loop_s) || player_get_progress() >= atomic_load(&loop_e)))
        player_seek(atomic_load(&loop_s));
    atomic_store(&playing, true);
}

void player_pause(void)  { atomic_store(&playing, false); }
void player_stop(void)   { atomic_store(&playing, false); player_rewind(); }
void player_rewind(void) { atomic_store(&pos, (size_t)(atomic_load(&loop_s) * atomic_load(&total_frames))); atomic_store(&dsp_clr, true); }
void player_set_loop(bool e) { atomic_store(&loop_en, e); if (e && (player_get_progress() < atomic_load(&loop_s) || player_get_progress() >= atomic_load(&loop_e))) player_seek(atomic_load(&loop_s)); }
void player_set_loop_bounds(double s, double e) { if (s >= 0.0 && e <= 1.0 && e - s >= 0.01) { atomic_store(&loop_s, s); atomic_store(&loop_e, e); } }
void player_set_tempo(float t) { atomic_store(&cur_tempo, t); atomic_store(&dsp_dirty, true); }
void player_set_pitch(float p) { atomic_store(&cur_pitch, p); atomic_store(&dsp_dirty, true); }
void player_skip(double sec) { long nx = (long)atomic_load(&pos) + (long)(sec * SAMPLE_RATE); size_t t = atomic_load(&total_frames); if (t) { atomic_store(&pos, nx < 0 ? 0 : ((size_t)nx >= t ? t - 1 : (size_t)nx)); atomic_store(&dsp_clr, true); } }
void player_seek(double f)   { size_t t = atomic_load(&total_frames); atomic_store(&pos, (size_t)((f < 0 ? 0 : (f > 1 ? 1 : f)) * t)); atomic_store(&dsp_clr, true); }

void player_set_gain(int s, float g) { stem_store_set_gain(s, g); }
void player_set_mute(int s, bool m)  { stem_store_set_mute(s, m); }
void player_set_solo(int s, bool so) { stem_store_set_solo(s, so); }
float player_get_gain(int s)         { return stem_store_get_gain(s); }
bool player_get_mute(int s)          { return stem_store_get_mute(s); }
bool player_get_solo(int s)          { return stem_store_get_solo(s); }
bool player_get_loop(void)           { return atomic_load(&loop_en); }
double player_get_loop_start(void)   { return atomic_load(&loop_s); }
double player_get_loop_end(void)     { return atomic_load(&loop_e); }
float player_get_tempo(void)         { return atomic_load(&cur_tempo); }
float player_get_pitch(void)         { return atomic_load(&cur_pitch); }
float player_get_peak(int s)         { return stem_store_get_peak(s); }
float player_get_wave_peak(int s, int b) { return stem_store_get_wave_peak(s, b); }
const char *player_get_chord(void)   { return atomic_load(&cur_chord); }
double player_get_duration(void)     { return (double)atomic_load(&total_frames) / SAMPLE_RATE; }
double player_get_progress(void)     { size_t t = atomic_load(&total_frames); return t ? (double)atomic_load(&pos) / t : 0.0; }
size_t player_get_total_frames(void) { return atomic_load(&total_frames); }
const float *player_get_stem_buffer(int s) { return stem_store_get_buffer(s); }

