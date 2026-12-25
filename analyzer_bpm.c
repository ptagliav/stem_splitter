#include "analyzer.h"
#include "analyzer_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sndfile.h>

#define HOP 256

static void accumulate_onset(const char *path, float *onset, size_t skip_blocks, size_t max_blocks) {
    SF_INFO info = {0};
    SNDFILE *f = sf_open(path, SFM_READ, &info);
    if (!f) return;

    size_t start_frame = skip_blocks * HOP;
    if ((size_t)info.frames <= start_frame + 44100 * 10) start_frame = 0;
    sf_seek(f, (sf_count_t)start_frame, SEEK_SET);

    size_t read_frames = max_blocks * HOP;
    if ((size_t)info.frames - start_frame < read_frames)
        read_frames = (size_t)info.frames - start_frame;

    float *buf = malloc(read_frames * info.channels * sizeof(float));
    if (!buf) { sf_close(f); return; }
    sf_count_t n = sf_readf_float(f, buf, read_frames);
    sf_close(f);

    size_t n_blocks = (size_t)n / HOP;
    float prev_e = 0.0f;
    for (size_t b = 0; b < n_blocks; b++) {
        float e = 0.0f;
        for (int i = 0; i < HOP; i++) {
            float s = buf[(b * HOP + i) * info.channels];
            e += s * s;
        }
        e = sqrtf(e / HOP);
        if (e > prev_e) onset[b] += (e - prev_e);
        prev_e = e;
    }
    free(buf);
}

int analyzer_detect_bpm(const char *drums_path, const char *bass_path) {
    SF_INFO info = {0};
    SNDFILE *f = sf_open(drums_path, SFM_READ, &info);
    if (!f) return 0;
    size_t total_frames = (size_t)info.frames;
    sf_close(f);

    size_t skip_frames = (total_frames > 44100 * 40) ? (44100 * 12) : 0;
    size_t rem_frames  = total_frames - skip_frames;
    size_t max_frames  = (rem_frames > 44100 * 120) ? (44100 * 120) : rem_frames;
    size_t n_blocks    = max_frames / HOP;
    if (n_blocks < 400) return 0;

    float *onset = calloc(n_blocks, sizeof(float));
    float *clean = calloc(n_blocks, sizeof(float));
    if (!onset || !clean) { free(onset); free(clean); return 0; }

    accumulate_onset(drums_path, onset, skip_frames / HOP, n_blocks);
    accumulate_onset(bass_path,  onset, skip_frames / HOP, n_blocks);

    const int WIN = 24;
    for (size_t b = 0; b < n_blocks; b++) {
        size_t s = (b > WIN) ? (b - WIN) : 0;
        size_t e = (b + WIN < n_blocks) ? (b + WIN) : n_blocks;
        float avg = 0.0f;
        for (size_t k = s; k < e; k++) avg += onset[k];
        avg /= (float)(e - s);
        clean[b] = (onset[b] > avg * 1.20f) ? (onset[b] - avg) : 0.0f;
    }
    free(onset);

    int best_bpm = 120;
    double best_score = -1.0;
    const double weights[3] = {1.0, 0.45, 0.25};

    for (int bpm = 70; bpm <= 155; bpm++) {
        double exact_lag = (60.0 / (double)bpm) * (ANALYZER_SR / HOP);
        double score = 0.0;
        for (int m = 0; m < 3; m++) {
            double lag_d = exact_lag * (m + 1);
            size_t l0 = (size_t)floor(lag_d);
            double frac = lag_d - (double)l0;
            if (l0 + 1 >= n_blocks) break;
            double c = 0.0;
            size_t cnt = n_blocks - l0 - 1;
            for (size_t i = 0; i < cnt; i++)
                c += (double)clean[i] * (clean[i + l0] * (1.0 - frac) + clean[i + l0 + 1] * frac);
            if (cnt > 0) score += (c / (double)cnt) * weights[m];
        }
        double dist = ((double)bpm - 118.0) / 36.0;
        score *= exp(-0.5 * dist * dist);
        if (score > best_score) { best_score = score; best_bpm = bpm; }
    }
    free(clean);
    return best_bpm;
}

void analyzer_get_info(const char *song_dir, char *out_str, size_t max_len) {
    char meta[512], p_drums[512], p_bass[512], p_other[512];
    snprintf(meta, sizeof(meta), "%s/meta.txt", song_dir);
    FILE *fm = fopen(meta, "r");
    if (fm && fgets(out_str, max_len, fm)) {
        out_str[strcspn(out_str, "\r\n")] = '\0';
        fclose(fm);
        return;
    }
    if (fm) fclose(fm);

    snprintf(p_drums, sizeof(p_drums), "%s/drums.wav", song_dir);
    snprintf(p_bass,  sizeof(p_bass),  "%s/bass.wav", song_dir);
    snprintf(p_other, sizeof(p_other), "%s/other.wav", song_dir);

    int bpm = analyzer_detect_bpm(p_drums, p_bass);
    const char *key = analyzer_detect_key(p_bass, p_other);
    snprintf(out_str, max_len, "%d BPM  |  %s", bpm, key);

    fm = fopen(meta, "w");
    if (fm) { fprintf(fm, "%s\n", out_str); fclose(fm); }
}

