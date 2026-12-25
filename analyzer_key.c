#include "analyzer.h"
#include "analyzer_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <sndfile.h>

static void add_chroma(const char *path, double chroma[12]) {
    SF_INFO info = {0};
    SNDFILE *f = sf_open(path, SFM_READ, &info);
    if (!f) return;

    size_t max_frames = (info.frames > 44100 * 75) ? 44100 * 75 : info.frames;
    float *buf = malloc(max_frames * info.channels * sizeof(float));
    if (!buf) { sf_close(f); return; }
    sf_count_t n = sf_readf_float(f, buf, max_frames);
    sf_close(f);

    const int N = 8192;
    for (sf_count_t pos = 0; pos + N < n; pos += N * 2) {
        for (int note = 0; note < 36; note++) {
            double freq = 65.40639 * pow(2.0, note / 12.0);
            double coeff = 2.0 * cos(2.0 * M_PI * freq / ANALYZER_SR);
            double q0 = 0, q1 = 0, q2 = 0;
            for (int i = 0; i < N; i++) {
                double x = buf[(pos + i) * info.channels];
                q0 = coeff * q1 - q2 + x;
                q2 = q1; q1 = q0;
            }
            chroma[note % 12] += (q1 * q1 + q2 * q2 - q1 * q2 * coeff);
        }
    }
    free(buf);
}

const char *analyzer_detect_key(const char *bass_path, const char *other_path) {
    static const char *names[24] = {
        "C Maj","C# Maj","D Maj","D# Maj","E Maj","F Maj","F# Maj","G Maj","G# Maj","A Maj","A# Maj","B Maj",
        "C Min","C# Min","D Min","D# Min","E Min","F Min","F# Min","G Min","G# Min","A Min","A# Min","B Min"
    };
    static const double prof_maj[12] = {6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88};
    static const double prof_min[12] = {6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17};

    double chroma[12] = {0};
    add_chroma(bass_path, chroma);
    add_chroma(other_path, chroma);

    int best_k = 0;
    double best_score = -1e9;
    for (int k = 0; k < 24; k++) {
        const double *prof = (k < 12) ? prof_maj : prof_min;
        int rot = k % 12;
        double score = 0.0;
        for (int i = 0; i < 12; i++) score += chroma[(i + rot) % 12] * prof[i];
        if (score > best_score) { best_score = score; best_k = k; }
    }
    return names[best_k];
}

static int parse_key_info(const char *key_str, int *is_minor) {
    if (!key_str || !*key_str) return -1;
    char s[32];
    snprintf(s, sizeof(s), "%s", key_str);

    int root = -1, len = 0;
    if (strncasecmp(s, "Sol#", 4) == 0 || strncasecmp(s, "Lab", 3) == 0) { root = 8; len = (s[3] == '#') ? 4 : 3; }
    else if (strncasecmp(s, "Do#", 3) == 0 || strncasecmp(s, "Reb", 3) == 0) { root = 1; len = 3; }
    else if (strncasecmp(s, "Re#", 3) == 0 || strncasecmp(s, "Mib", 3) == 0) { root = 3; len = 3; }
    else if (strncasecmp(s, "Fa#", 3) == 0 || strncasecmp(s, "Solb", 4) == 0) { root = 6; len = (s[2] == '#') ? 3 : 4; }
    else if (strncasecmp(s, "La#", 3) == 0 || strncasecmp(s, "Sib", 3) == 0) { root = 10; len = 3; }
    else if (strncasecmp(s, "Sol", 3) == 0) { root = 7; len = 3; }
    else if (strncasecmp(s, "Do", 2) == 0)  { root = 0; len = 2; }
    else if (strncasecmp(s, "Re", 2) == 0)  { root = 2; len = 2; }
    else if (strncasecmp(s, "Mi", 2) == 0)  { root = 4; len = 2; }
    else if (strncasecmp(s, "Fa", 2) == 0)  { root = 5; len = 2; }
    else if (strncasecmp(s, "La", 2) == 0)  { root = 9; len = 2; }
    else if (strncasecmp(s, "Si", 2) == 0)  { root = 11; len = 2; }
    else {
        static const char *NOTES[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        char rb[4] = {0};
        rb[0] = s[0];
        if (s[1] == '#' || s[1] == 'b') { rb[1] = s[1]; len = 2; } else { len = 1; }
        for (int i = 0; i < 12; i++) if (strcasecmp(rb, NOTES[i]) == 0) { root = i; break; }
    }
    if (root < 0) return -1;
    const char *rest = s + len;
    *is_minor = (strstr(rest, "Min") != NULL || strstr(rest, "min") != NULL || strchr(rest, 'm') != NULL) ? 1 : 0;
    return root;
}

static void accumulate_band_chroma(const float *buf, size_t frames, int min_n, int max_n, double out[12]) {
    if (!buf) return;
    for (int note = min_n; note < max_n; note++) {
        int midi = 28 + note;
        double freq = 440.0 * pow(2.0, (midi - 69) / 12.0);
        double coeff = 2.0 * cos(2.0 * M_PI * freq / ANALYZER_SR);
        double q0 = 0, q1 = 0, q2 = 0;
        for (size_t i = 0; i < frames; i++) {
            double x = 0.5 * (buf[i * 2] + buf[i * 2 + 1]);
            q0 = coeff * q1 - q2 + x;
            q2 = q1; q1 = q0;
        }
        out[midi % 12] += (q1 * q1 + q2 * q2 - q1 * q2 * coeff);
    }
}

const char *analyzer_detect_chord_in_key(const float *bass_buf, const float *other_buf, size_t frames, const char *key_str) {
    static const char *chords[24] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B",
        "Cm", "C#m", "Dm", "D#m", "Em", "Fm", "F#m", "Gm", "G#m", "Am", "A#m", "Bm"
    };
    if ((!bass_buf && !other_buf) || frames < 512) return "--";

    double energy = 0.0;
    for (size_t i = 0; i < frames; i++) {
        double s = (bass_buf ? 0.5 * (bass_buf[i * 2] + bass_buf[i * 2 + 1]) : 0.0)
                 + (other_buf ? 0.5 * (other_buf[i * 2] + other_buf[i * 2 + 1]) : 0.0);
        energy += s * s;
    }
    if (energy / frames < 1e-5) return "--";

    double cb[12] = {0}, co[12] = {0}, chroma[12];
    accumulate_band_chroma(bass_buf,  frames, 0,  28, cb);
    accumulate_band_chroma(other_buf, frames, 12, 48, co);

    double sb = 1e-9, so = 1e-9;
    for (int i = 0; i < 12; i++) { sb += cb[i]; so += co[i]; }
    for (int i = 0; i < 12; i++) chroma[i] = 1.6 * (cb[i] / sb) + 1.0 * (co[i] / so);

    int is_minor = 1, key_root = parse_key_info(key_str, &is_minor);
    if (key_root >= 0) {
        int dom = 0;
        for (int i = 1; i < 12; i++) if (cb[i] > cb[dom]) dom = i;
        if (dom == (key_root + 11) % 12) {
            double tmp = chroma[11];
            for (int i = 11; i > 0; i--) chroma[i] = chroma[i - 1];
            chroma[0] = tmp;
        }
    }

    int best_c = 0;
    double best_score = -1e9;
    for (int root = 0; root < 12; root++) {
        double maj = 1.35 * chroma[root] + 0.85 * chroma[(root + 4) % 12] + 0.95 * chroma[(root + 7) % 12]
                   - 0.45 * chroma[(root + 3) % 12] - 0.35 * chroma[(root + 1) % 12];
        double min = 1.35 * chroma[root] + 0.85 * chroma[(root + 3) % 12] + 0.95 * chroma[(root + 7) % 12]
                   - 0.45 * chroma[(root + 4) % 12] - 0.35 * chroma[(root + 1) % 12];

        if (key_root >= 0) {
            int rel = (root - key_root + 12) % 12;
            if (is_minor) {
                if (rel == 0 || rel == 5 || rel == 7) min *= 1.35;
                else if (rel == 3 || rel == 8 || rel == 10) maj *= 1.32;
                else { maj *= 0.65; min *= 0.65; }
            } else {
                if (rel == 0 || rel == 5 || rel == 7) maj *= 1.35;
                else if (rel == 2 || rel == 4 || rel == 9) min *= 1.32;
                else { maj *= 0.65; min *= 0.65; }
            }
        }
        if (maj > best_score) { best_score = maj; best_c = root; }
        if (min > best_score) { best_score = min; best_c = root + 12; }
    }
    return chords[best_c];
}

const char *analyzer_detect_chord(const float *buf, size_t frames) {
    return analyzer_detect_chord_in_key(NULL, buf, frames, NULL);
}

