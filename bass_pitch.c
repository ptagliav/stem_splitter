#include "bass_pitch.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

double bass_calc_mono_rms(const float *buf, size_t start, size_t len) {
    if (!buf || len == 0) return 0.0;
    double sum = 0.0;
    for (size_t i = 0; i < len; i++) {
        double v = 0.5 * (buf[(start + i) * 2] + buf[(start + i) * 2 + 1]);
        sum += v * v;
    }
    return sqrt(sum / (double)len);
}

double bass_detect_midi_cont(const float *buf, size_t total_frames, size_t slot_start, size_t slot_len) {
    size_t win_len = (slot_len < 3600) ? 3600 : slot_len;
    if (win_len > 4096) win_len = 4096;
    if (slot_start + win_len > total_frames) {
        if (total_frames <= slot_start + 1600) return -1.0;
        win_len = total_frames - slot_start;
    }
    if (win_len < 1600) return -1.0;

    double x[4096], mean = 0.0;
    for (size_t i = 0; i < win_len; i++) {
        x[i] = 0.5 * (buf[(slot_start + i) * 2] + buf[(slot_start + i) * 2 + 1]);
        mean += x[i];
    }
    mean /= (double)win_len;

    const double alpha = 0.030;
    double lp1 = 0.0, lp2 = 0.0;
    for (size_t i = 0; i < win_len; i++) {
        double s = x[i] - mean;
        lp1 += alpha * (s - lp1);
        lp2 += alpha * (lp1 - lp2);
        x[i] = lp2;
    }

    int min_tau = 44100 / 240, max_tau = 44100 / 38;
    size_t half = win_len / 2;
    if ((size_t)max_tau >= half) max_tau = (int)half - 1;
    if (max_tau <= min_tau) return -1.0;

    double cmndf[1200], running_sum = 0.0, global_min = 1.0;
    cmndf[0] = 1.0;
    for (int tau = 1; tau <= max_tau; tau++) {
        double d = 0.0;
        for (size_t j = 0; j < half; j++) {
            double delta = x[j] - x[j + tau];
            d += delta * delta;
        }
        running_sum += d;
        cmndf[tau] = (running_sum > 1e-12) ? (d * (double)tau / running_sum) : 1.0;
        if (tau >= min_tau && cmndf[tau] < global_min) global_min = cmndf[tau];
    }
    if (global_min > 0.35) return -1.0;

    int best_tau = -1;
    double limit = global_min * 1.18 + 0.02;
    if (limit > 0.35) limit = 0.35;
    for (int tau = max_tau - 1; tau > min_tau; tau--) {
        if (cmndf[tau] <= limit && cmndf[tau] <= cmndf[tau - 1] && cmndf[tau] <= cmndf[tau + 1]) {
            best_tau = tau;
            break;
        }
    }
    if (best_tau <= 0) return -1.0;

    double exact_tau = (double)best_tau;
    if (best_tau > min_tau && best_tau < max_tau) {
        double s0 = cmndf[best_tau - 1], s1 = cmndf[best_tau], s2 = cmndf[best_tau + 1];
        double denom = 2.0 * (2.0 * s1 - s2 - s0);
        if (fabs(denom) > 1e-9) exact_tau += (s2 - s0) / denom;
    }
    return 69.0 + 12.0 * log2((44100.0 / exact_tau) / 440.0);
}

int bass_parse_key_root(const char *key_str, bool *is_minor) {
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
    *is_minor = (strstr(rest, "Min") != NULL || strstr(rest, "min") != NULL || strchr(rest, 'm') != NULL);
    return root;
}

