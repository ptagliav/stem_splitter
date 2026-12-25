#include "stem_store.h"
#include "metro_gen.h"
#include "library.h"
#include "player.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sndfile.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static float *bufs[STEMS] = {NULL};
static _Atomic float gains[STEMS] = {1.0f, 1.0f, 1.0f, 1.0f, 0.5f};
static atomic_bool muted[STEMS] = {false, false, false, false, false};
static atomic_bool soloed[STEMS] = {false, false, false, false, false};
static _Atomic float peaks[STEMS] = {0.0f};
static float wave_peaks[STEMS][WAVE_BINS] = {{0}};

void stem_store_lock(void)   { pthread_mutex_lock(&lock); }
void stem_store_unlock(void) { pthread_mutex_unlock(&lock); }

void stem_store_update_wave(int s, size_t cnt) {
    if (s < 0 || s >= STEMS || !bufs[s] || cnt == 0) return;
    size_t step = (cnt > WAVE_BINS) ? (cnt / WAVE_BINS) : 1;
    for (int b = 0; b < WAVE_BINS; b++) {
        float max_p = 0.0f;
        for (size_t i = 0; i < step && (b * step + i) < cnt; i += 8) {
            float v = fabsf(bufs[s][(b * step + i) * CHANNELS]);
            if (v > max_p) max_p = v;
        }
        wave_peaks[s][b] = max_p > 1.0f ? 1.0f : max_p;
    }
}

void stem_store_clear(void) {
    pthread_mutex_lock(&lock);
    for (int s = 0; s < STEMS; s++) {
        free(bufs[s]);
        bufs[s] = NULL;
        atomic_store(&peaks[s], 0.0f);
        memset(wave_peaks[s], 0, sizeof(wave_peaks[s]));
    }
    pthread_mutex_unlock(&lock);
}

bool stem_store_load(const char *dir, size_t *out_frames) {
    const char *files[4] = {"drums.wav", "bass.wav", "other.wav", "vocals.wav"};
    stem_store_clear();
    pthread_mutex_lock(&lock);

    char path[768];
    size_t min_f = 0;
    for (int s = 0; s < 4; s++) {
        snprintf(path, sizeof(path), "%s/%s", dir, files[s]);
        SF_INFO info = {0};
        SNDFILE *f = sf_open(path, SFM_READ, &info);
        if (!f || info.frames <= 0 || info.channels != CHANNELS) {
            if (f) sf_close(f);
            pthread_mutex_unlock(&lock);
            stem_store_clear();
            return false;
        }
        bufs[s] = malloc((size_t)info.frames * CHANNELS * sizeof(float));
        sf_count_t cnt = sf_readf_float(f, bufs[s], info.frames);
        sf_close(f);
        if (s == 0 || (size_t)cnt < min_f) min_f = (size_t)cnt;
        stem_store_update_wave(s, (size_t)cnt);
    }

    // Genera la 5a traccia (Metronomo) sincronizzata ai BPM del brano
    bufs[4] = calloc(min_f * CHANNELS, sizeof(float));
    if (bufs[4]) {
        const char *folder = strrchr(dir, '/');
        folder = folder ? folder + 1 : dir;
        SongMeta m;
        library_get_meta(folder, &m);
        float bpm = (float)atof(m.bpm);
        metro_generate_buffer(bufs[4], min_f, 44100, bpm, bufs[0]);
        stem_store_update_wave(4, min_f);
    }

    *out_frames = min_f;
    pthread_mutex_unlock(&lock);
    return true;
}

void stem_store_mix_block(size_t pos, size_t n, float *mix, float *harm) {
    memset(mix, 0, n * CHANNELS * sizeof(float));
    bool any_solo = false;
    for (int s = 0; s < STEMS; s++) {
        if (atomic_load(&soloed[s])) any_solo = true;
    }

    for (int s = 0; s < STEMS; s++) {
        bool active = any_solo ? atomic_load(&soloed[s]) : !atomic_load(&muted[s]);
        float g = active ? atomic_load(&gains[s]) : 0.0f;
        float max_v = 0.0f;
        if (g > 0.001f && bufs[s]) {
            for (size_t i = 0; i < n * CHANNELS; i++) {
                float v = bufs[s][pos * CHANNELS + i] * g;
                mix[i] += v;
                if (fabsf(v) > max_v) max_v = fabsf(v);
            }
        }
        atomic_store(&peaks[s], max_v > 1.0f ? 1.0f : max_v);
    }

    if (harm && bufs[1] && bufs[2]) {
        for (size_t i = 0; i < n * CHANNELS; i++) {
            harm[i] = bufs[1][pos * CHANNELS + i] + bufs[2][pos * CHANNELS + i];
        }
    }
}

void stem_store_set_gain(int s, float g) { atomic_store(&gains[s], g); }
void stem_store_set_mute(int s, bool m)  { atomic_store(&muted[s], m); }
void stem_store_set_solo(int s, bool so) { atomic_store(&soloed[s], so); }
float stem_store_get_gain(int s)         { return atomic_load(&gains[s]); }
bool stem_store_get_mute(int s)          { return atomic_load(&muted[s]); }
bool stem_store_get_solo(int s)          { return atomic_load(&soloed[s]); }
float stem_store_get_peak(int s)         { return atomic_load(&peaks[s]); }
void stem_store_reset_peaks(void)        { for (int s = 0; s < STEMS; s++) atomic_store(&peaks[s], 0.0f); }
const float *stem_store_get_buffer(int s){ return (s >= 0 && s < STEMS) ? bufs[s] : NULL; }
float *stem_store_get_mutable_buffer(int s) { return (s >= 0 && s < STEMS) ? bufs[s] : NULL; }
float stem_store_get_wave_peak(int s, int b) { return (s >= 0 && s < STEMS && b >= 0 && b < WAVE_BINS) ? wave_peaks[s][b] : 0.0f; }

