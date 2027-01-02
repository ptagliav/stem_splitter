#include <glib.h>
#include "analyzer.h"
#ifndef __ANDROID__
#include "dialogs_ui.h"
#else
const char *dialogs_get_active_folder(void);
#endif
#include "library.h"
#include "metro_gen.h"
#include "player.h"
#include "stem_store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_BEATS 16384
static size_t beat_positions[MAX_BEATS];
static bool beat_is_downbeat[MAX_BEATS];
static const char *beat_chords[MAX_BEATS];
static int total_beats = 0;

int metro_get_total_beats(void) { return total_beats; }
size_t metro_get_beat_pos(int b) {
  return (b >= 0 && b < total_beats) ? beat_positions[b] : 0;
}
const char *metro_get_beat_chord(int b) {
  return (b >= 0 && b < total_beats && beat_chords[b]) ? beat_chords[b] : "--";
}

int metro_get_beat_index(size_t pos) {
  if (total_beats <= 0)
    return (int)(pos / 22050);
  int lo = 0, hi = total_beats - 1, ans = 0;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (beat_positions[mid] <= pos) {
      ans = mid;
      lo = mid + 1;
    } else
      hi = mid - 1;
  }
  return ans;
}

static size_t snap_to_rhythm_onset(const float *drums, const float *bass,
                                   const float *other, const float *vocals,
                                   size_t frames, size_t center,
                                   size_t win_radius, bool *found_strong,
                                   bool *is_drum) {
  if (found_strong)
    *found_strong = false;
  if (is_drum)
    *is_drum = false;
  if (frames == 0)
    return center;

  size_t start = (center > win_radius) ? (center - win_radius) : 0;
  size_t end = (center + win_radius < frames) ? (center + win_radius) : frames;

  float drum_peak = 0.0f;
  if (drums) {
    for (size_t i = start; i < end; i += 16) {
      float v = fabsf(drums[i * 2]) + fabsf(drums[i * 2 + 1]);
      if (v > drum_peak)
        drum_peak = v;
    }
  }

  const size_t hop = 128;
  float best_jump = 0.0f;
  size_t best_pos = center;
  float prev_env = 0.0f;
  bool use_drums = (drum_peak > 0.22f);
  float min_env = use_drums ? 0.22f : 0.16f;

  for (size_t i = start; i + hop < end; i += hop) {
    float env = 0.0f;
    for (size_t k = 0; k < hop; k++) {
      size_t idx = (i + k) * 2;
      float v = 0.0f;
      if (use_drums) {
        v = fabsf(drums[idx]) + fabsf(drums[idx + 1]);
      } else {
        if (bass)
          v += fabsf(bass[idx]);
        if (other)
          v += fabsf(other[idx]);
        if (vocals)
          v += 0.6f * fabsf(vocals[idx]);
      }
      if (v > env)
        env = v;
    }
    float jump = env - prev_env;
    if (env > min_env && jump > best_jump) {
      best_jump = jump;
      best_pos = i;
      if (found_strong)
        *found_strong = true;
      if (is_drum)
        *is_drum = use_drums;
    }
    prev_env = env;
  }
  return best_pos;
}

static void compute_all_beat_chords(size_t frames) {
  const float *bass = stem_store_get_buffer(1);
  const float *other = stem_store_get_buffer(2);
  const float *guitar = stem_store_get_buffer(4);
  const float *piano = stem_store_get_buffer(5);
  if ((!bass && !other && !guitar && !piano) || total_beats <= 0)
    return;

  char key_buf[64] = {0};
  const char *folder = dialogs_get_active_folder();
  if (folder && *folder) {
    SongMeta m = {0};
    library_get_meta(folder, &m);
    snprintf(key_buf, sizeof(key_buf), "%s", m.key);
  }

  static float harm_mix[65536 * 2];

  // Analizza ogni battuta intera (4 beat: b .. b+4) così gli arpeggi contengono
  // tutte le note della triade
  for (int b = 0; b < total_beats; b += 4) {
    int next_b = (b + 4 < total_beats) ? (b + 4) : total_beats;
    size_t s = beat_positions[b];
    size_t e = (next_b < total_beats) ? beat_positions[next_b] : frames;
    size_t len = (e > s) ? (e - s) : 0;
    if (len > 65536)
      len = 65536;

    const char *ch = "--";
    if (len >= 2048) {
      memset(harm_mix, 0, len * 2 * sizeof(float));
      const float *h_stems[3] = {other, guitar, piano};
      double rms = 0.0;
      for (int hs = 0; hs < 3; hs++) {
        if (h_stems[hs]) {
          for (size_t i = 0; i < len * 2; i++) {
            harm_mix[i] += h_stems[hs][s * 2 + i];
          }
        }
      }
      for (size_t i = 0; i < len; i += 4) {
        double vb =
            bass ? 0.5 * (bass[(s + i) * 2] + bass[(s + i) * 2 + 1]) : 0.0;
        double vh = 0.5 * (harm_mix[i * 2] + harm_mix[i * 2 + 1]);
        rms += vb * vb + vh * vh;
      }
      rms = sqrt(rms / (double)(len / 4 + 1));
      if (rms >= 0.012) {
        ch = analyzer_detect_chord_in_key(bass ? (bass + s * 2) : NULL,
                                          harm_mix, len, key_buf);
      }
    }

    for (int k = b; k < next_b; k++) {
      beat_chords[k] = ch;
    }
  }
}

static void render_clicks_from_positions(float *out, size_t frames, int sr) {
  memset(out, 0, frames * 2 * sizeof(float));
  size_t click_len = (size_t)(0.028 * sr);

  for (int b = 0; b < total_beats; b++) {
    size_t actual_pos = beat_positions[b];
    if (actual_pos >= frames)
      break;

    double freq = beat_is_downbeat[b] ? 1320.0 : 880.0;
    double amp = beat_is_downbeat[b] ? 0.85 : 0.55;
    for (size_t i = 0; i < click_len && (actual_pos + i) < frames; i++) {
      double env = exp(-7.5 * (double)i / (double)click_len);
      float v = (float)(sin(2.0 * M_PI * freq * ((double)i / sr)) * amp * env);
      out[(actual_pos + i) * 2] = v;
      out[(actual_pos + i) * 2 + 1] = v;
    }
  }
}

static int cmp_dbl_metro(const void *a, const void *b) {
  double da = *(const double *)a;
  double db = *(const double *)b;
  return (da > db) - (da < db);
}

static bool metro_load_from_beats_file(const char *dir, float *out,
                                       size_t frames, int sr) {
  if (!dir || !*dir)
    return false;
  char path[1024];
  snprintf(path, sizeof(path), "%s/beats.txt", dir);
  FILE *f = fopen(path, "r");
  if (!f)
    return false;

  static double raw_secs[MAX_BEATS];
  static int raw_downs[MAX_BEATS];
  int n_raw = 0;
  double sec = 0.0;
  int is_down = 0;

  char line[128];
  while (fgets(line, sizeof(line), f) && n_raw < MAX_BEATS) {
    char *endp = NULL;
    sec = g_ascii_strtod(line, &endp);
    if (endp && endp != line) {
      is_down = (int)strtol(endp, NULL, 10);
      raw_secs[n_raw] = sec;
      raw_downs[n_raw] = is_down;
      n_raw++;
    }
  }
  fclose(f);

  if (n_raw < 2)
    return false;

  static double diffs[MAX_BEATS];
  int nd = 0;
  for (int i = 0; i + 1 < n_raw; i++) {
    double d = raw_secs[i + 1] - raw_secs[i];
    if (d > 0.25 && d < 1.8)
      diffs[nd++] = d;
  }
  double med_spb = 0.75;
  if (nd >= 2) {
    qsort(diffs, (size_t)nd, sizeof(double), cmp_dbl_metro);
    med_spb = diffs[nd / 2];
  }

  total_beats = 0;
  double last_kept_sec = -10.0;

  for (int i = 0; i < n_raw && total_beats < MAX_BEATS; i++) {
    if (total_beats > 0) {
      double gap = raw_secs[i] - last_kept_sec;
      if (gap < med_spb * 0.65 && !raw_downs[i]) {
        continue;
      }
      if (gap > med_spb * 1.75 && gap < med_spb * 2.25 &&
          total_beats + 1 < MAX_BEATS) {
        double mid_sec = 0.5 * (last_kept_sec + raw_secs[i]);
        size_t mid_pos = (size_t)llround(mid_sec * (double)sr);
        if (mid_pos < frames) {
          beat_positions[total_beats] = mid_pos;
          beat_is_downbeat[total_beats] = false;
          beat_chords[total_beats] = "--";
          total_beats++;
        }
      }
    }

    size_t pos =
        (raw_secs[i] <= 0.0) ? 0 : (size_t)llround(raw_secs[i] * (double)sr);
    if (pos >= frames)
      break;

    beat_positions[total_beats] = pos;
    beat_is_downbeat[total_beats] = (raw_downs[i] != 0);
    beat_chords[total_beats] = "--";
    total_beats++;
    last_kept_sec = raw_secs[i];
  }

  if (total_beats < 2)
    return false;

  render_clicks_from_positions(out, frames, sr);
  compute_all_beat_chords(frames);
  return true;
}

void metro_generate_buffer(float *out, size_t frames, int sr, float bpm,
                           const float *drums) {
  memset(out, 0, frames * 2 * sizeof(float));
  total_beats = 0;
  if (bpm < 30.0f || bpm > 300.0f)
    bpm = 120.0f;

  const float *bass = stem_store_get_buffer(1);
  const float *other = stem_store_get_buffer(2);
  const float *vocals = stem_store_get_buffer(3);

  double spb = (60.0 / (double)bpm) * sr;
  double start_pos = 0.0;
  int start_beat = 0;
  bool anchored = false;

  if (drums) {
    for (size_t i = 0; i < frames; i++) {
      if (fabsf(drums[i * 2]) > 0.24f) {
        size_t first_drum =
            snap_to_rhythm_onset(drums, NULL, NULL, NULL, frames, i,
                                 (size_t)(0.05 * sr), NULL, NULL);
        int beats_before = (int)floor((double)first_drum / spb);
        start_pos = (double)first_drum - (beats_before * spb);
        if (start_pos < 0.0)
          start_pos = 0.0;
        start_beat = (4 - (beats_before % 4)) % 4;
        anchored = true;
        break;
      }
    }
  }

  if (!anchored) {
    for (size_t i = 0; i < frames; i++) {
      float v = (bass ? fabsf(bass[i * 2]) : 0.0f) +
                (other ? fabsf(other[i * 2]) : 0.0f);
      if (v > 0.16f) {
        size_t first_hit =
            snap_to_rhythm_onset(NULL, bass, other, vocals, frames, i,
                                 (size_t)(0.05 * sr), NULL, NULL);
        int beats_before = (int)floor((double)first_hit / spb);
        start_pos = (double)first_hit - (beats_before * spb);
        if (start_pos < 0.0)
          start_pos = 0.0;
        start_beat = (4 - (beats_before % 4)) % 4;
        break;
      }
    }
  }

  size_t search_rad = (size_t)(spb * 0.07);
  double cur_pos = start_pos;
  int beat = start_beat;

  while ((size_t)cur_pos < frames) {
    bool hit = false, is_drum = false;
    size_t snapped = snap_to_rhythm_onset(drums, bass, other, vocals, frames,
                                          (size_t)round(cur_pos), search_rad,
                                          &hit, &is_drum);
    double gain = is_drum ? 0.25 : 0.10;
    size_t actual_pos =
        hit ? (size_t)round((1.0 - gain) * cur_pos + gain * (double)snapped)
            : (size_t)round(cur_pos);
    if (actual_pos >= frames)
      break;
    if (total_beats < MAX_BEATS) {
      beat_positions[total_beats] = actual_pos;
      beat_is_downbeat[total_beats] = (beat % 4 == 0);
      beat_chords[total_beats] = "--";
      total_beats++;
    }
    if (hit) {
      double err = (double)snapped - cur_pos;
      cur_pos += err * (is_drum ? 0.22 : 0.08);
      if (is_drum)
        spb += err * 0.008;
    }
    cur_pos += spb;
    beat++;
  }
  render_clicks_from_positions(out, frames, sr);
  compute_all_beat_chords(frames);
}
void metro_load_or_generate(const char *dir, float *out, size_t frames, int sr,
                            float bpm, const float *drums) {
  if (!metro_load_from_beats_file(dir, out, frames, sr)) {
    metro_generate_buffer(out, frames, sr, bpm, drums);
  }
}
void metro_rebuild_for_dir(const char *dir) {
  size_t tot = player_get_total_frames();
  float *mbuf = stem_store_get_mutable_buffer(STEM_CLICK);
  if (tot == 0 || !mbuf)
    return;
  const char *folder = strrchr(dir, '/');
  folder = folder ? folder + 1 : dir;
  SongMeta m;
  library_get_meta(folder, &m);
  float bpm = (float)atof(m.bpm);
  stem_store_lock();
  metro_load_or_generate(dir, mbuf, tot, 44100, bpm, stem_store_get_buffer(0));
  stem_store_update_wave(STEM_CLICK, tot);
  stem_store_unlock();
}
