#include "lrc_engine.h"
#include "metro_gen.h"
#include "player.h"
#include "library.h"
#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LrcLine lines[MAX_LRC];
static int count = 0;
static bool has_ts = false;
static double offset = 0.0;

double lrc_engine_get_offset(void) { return offset; }
bool lrc_engine_has_timestamps(void) { return has_ts; }
double lrc_engine_get_line_sec(int idx) { return (idx >= 0 && idx < count) ? lines[idx].sec : -1.0; }

static double detect_first_vocal_sec(void) {
    const float *voc = player_get_stem_buffer(3);
    size_t tot = player_get_total_frames();
    if (!voc || tot == 0) return -1.0;
    for (size_t i = 0; i + 2205 < tot; i += 2205) {
        double sum = 0.0;
        for (size_t k = 0; k < 2205; k++) { float v = voc[(i + k) * 2]; sum += (double)v * v; }
        if (sqrt(sum / 2205.0) > 0.045) return (double)i / 44100.0;
    }
    return -1.0;
}

static void save_offset(const char *folder) {
    if (!folder || !*folder) return;
    char p[768], val[32];
    snprintf(p, sizeof(p), "%s/%s/sync.cfg", library_get_dir(), folder);
    snprintf(val, sizeof(val), "%.3f\n", offset);
    g_file_set_contents(p, val, -1, NULL);
}

static void build_display(const char *raw, char **out_disp) {
    count = 0; has_ts = false;
    GString *disp = g_string_new("");
    if (raw && *raw) {
        gchar **rows = g_strsplit(raw, "\n", -1);
        for (int i = 0; rows[i] && count < MAX_LRC; i++) {
            int mm = 0; double ss = 0.0; char *rb = strchr(rows[i], ']');
            if (rows[i][0] == '[' && rb && sscanf(rows[i] + 1, "%d:%lf", &mm, &ss) == 2) {
                const char *txt = g_strstrip(rb + 1);
                if (*txt) {
                    lines[count].sec = mm * 60.0 + ss;
                    snprintf(lines[count++].text, 256, "%s", txt);
                    g_string_append_printf(disp, "%s\n", txt);
                }
            }
        }
        if (count > 0) has_ts = true;
        else {
            for (int i = 0; rows[i] && count < MAX_LRC; i++) {
                const char *txt = g_strstrip(rows[i]);
                if (*txt) {
                    lines[count].sec = -1.0;
                    snprintf(lines[count++].text, 256, "%s", txt);
                    g_string_append_printf(disp, "%s\n", txt);
                }
            }
        }
        g_strfreev(rows);
    }
    if (out_disp) *out_disp = g_utf8_make_valid(disp->str, -1);
    g_string_free(disp, TRUE);
}

void lrc_engine_load(const char *folder, char **out_disp) {
    count = 0; has_ts = false; offset = 0.0;
    if (out_disp) *out_disp = g_strdup("");
    if (!folder || !*folder) return;

    char p_cfg[768], p_lrc[768], p_txt[768];
    snprintf(p_cfg, sizeof(p_cfg), "%s/%s/sync.cfg", library_get_dir(), folder);
    snprintf(p_lrc, sizeof(p_lrc), "%s/%s/lyrics.lrc", library_get_dir(), folder);
    snprintf(p_txt, sizeof(p_txt), "%s/%s/lyrics.txt", library_get_dir(), folder);

    gchar *cfg = NULL, *data = NULL;
    bool has_cfg = g_file_get_contents(p_cfg, &cfg, NULL, NULL);
    if (has_cfg) { offset = atof(cfg); g_free(cfg); }

    if (g_file_get_contents(p_lrc, &data, NULL, NULL)) {
        g_free(*out_disp); build_display(data, out_disp); g_free(data);
        if (!has_cfg && has_ts) {
            double v = detect_first_vocal_sec();
            if (v >= 0.0 && fabs(v - lines[0].sec) > 0.8) { offset = v - lines[0].sec; save_offset(folder); }
        }
    } else if (g_file_get_contents(p_txt, &data, NULL, NULL)) {
        g_free(*out_disp); build_display(data, out_disp); g_free(data);
    }
}

bool lrc_engine_parse_and_save(const char *folder, const char *raw, bool is_lrc, bool auto_align) {
    if (!folder || !*folder || !raw) return false;
    char p[768];
    snprintf(p, sizeof(p), "%s/%s/%s", library_get_dir(), folder, is_lrc ? "lyrics.lrc" : "lyrics.txt");
    g_file_set_contents(p, raw, -1, NULL);
    offset = 0.0;
    build_display(raw, NULL);
    if (auto_align && has_ts) {
        double v = detect_first_vocal_sec();
        if (v >= 0.0 && fabs(v - lines[0].sec) > 0.8) offset = v - lines[0].sec;
    }
    save_offset(folder);
    return (count > 0);
}

void lrc_engine_nudge_offset(const char *folder, double delta) { offset += delta; save_offset(folder); }

void lrc_engine_align_to_line(const char *folder, int idx, double cur_sec) {
    if (!has_ts || idx < 0 || idx >= count) return;
    offset = cur_sec - lines[idx].sec;
    save_offset(folder);
}

int lrc_engine_get_active_line(int cur_beat) {
    if (count <= 0 || player_get_duration() <= 0.0) return -1;
    if (has_ts) {
        double sec = (player_get_progress() * player_get_duration()) - offset - 0.22;
        int idx = 0;
        for (int i = 0; i < count && lines[i].sec <= sec; i++) idx = i;
        return idx;
    }
    int n_bars = metro_get_total_beats() / 4, cur_bar = cur_beat / 4;
    if (n_bars <= 0 || cur_bar < 0) return 0;
    int idx = (cur_bar * count) / n_bars;
    return (idx >= count) ? (count - 1) : idx;
}

bool lrc_engine_export_songbook(const char *folder, const char *out_path) {
    if (!folder || !*folder || !out_path || count <= 0) return false;

    SongMeta m;
    library_get_meta(folder, &m);
    GString *out = g_string_new("");
    g_string_append_printf(out, "=== %s%s%s (%s BPM | %s) ===\n\n",
                           m.title, *m.band ? " - " : "", m.band,
                           *m.bpm ? m.bpm : "---", *m.key ? m.key : "--");

    int n_beats = metro_get_total_beats();
    int n_bars = n_beats / 4;

    for (int i = 0; i < count; i++) {
        int beat = 0;
        if (has_ts) {
            double real_sec = lines[i].sec + offset;
            if (real_sec < 0.0) real_sec = 0.0;
            beat = metro_get_beat_index((size_t)(real_sec * 44100.0));
        } else if (n_bars > 0) {
            beat = ((i * n_bars) / count) * 4;
        }

        int bar = (beat / 4) + 1;
        const char *c1 = (n_beats > 0) ? metro_get_beat_chord(beat) : "--";
        const char *c2 = (n_beats > 0) ? metro_get_beat_chord(beat + 2) : "--";

        g_string_append_printf(out, "[Batt. %02d]  %-6s  %-6s\n           %s\n\n",
                               bar, c1, c2, lines[i].text);
    }

    gboolean ok = g_file_set_contents(out_path, out->str, -1, NULL);
    g_string_free(out, TRUE);
    return ok == TRUE;
}

