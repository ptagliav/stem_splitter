#include "bass_pitch.h"
#include "bass_score.h"
#include "dialogs_ui.h"
#include "library.h"
#include "metro_gen.h"
#include "player.h"
#include "stem_store.h"
#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SIXTEENTHS 16384
static BassNote notes[MAX_SIXTEENTHS];
static volatile int total_sixteenths = 0;
static volatile int analyze_gen = 0;
static volatile bool analyzing_flag = false;

bool bass_score_is_analyzing(void) { return analyzing_flag; }

int bass_score_get_total_sixteenths(void) { return total_sixteenths; }

BassNote bass_score_get_note(int idx) {
  BassNote empty = {-1, 0, false, -1, -1, "--", 0, false};
  int tot = total_sixteenths;
  return (idx >= 0 && idx < tot) ? notes[idx] : empty;
}

static void fill_note_info(int midi, BassNote *out) {
  out->midi = midi;
  out->duration = 1;
  out->is_attack = true;
  if (midi < 0) {
    out->staff_step = 0;
    out->sharp = false;
    out->tab_string = -1;
    out->tab_fret = -1;
    strcpy(out->name, "--");
    return;
  }

  if (midi > 127)
    midi = 127;
  static const char *NAMES[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                  "F#", "G",  "G#", "A",  "A#", "B"};
  static const int DIATONIC[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
  static const bool IS_SHARP[12] = {false, true,  false, true,  false, false,
                                    true,  false, true,  false, true,  false};

  int pc = midi % 12, oct = (midi / 12) - 1;
  out->sharp = IS_SHARP[pc];
  out->staff_step = (oct * 7 + DIATONIC[pc]) - (2 * 7 + 1);
  snprintf(out->name, sizeof(out->name), "%s%d", NAMES[pc], oct);

  static const int OPEN_MIDI[4] = {43, 38, 33, 28};
  out->tab_string = 0;
  out->tab_fret = (midi < 43) ? 0 : (midi - 43 > 20 ? 20 : midi - 43);

  for (int max_f = 4; max_f <= 15; max_f += 11) {
    for (int s = 3; s >= 0; s--) {
      int fret = midi - OPEN_MIDI[s];
      if (fret >= 0 && fret <= max_f) {
        out->tab_string = s;
        out->tab_fret = fret;
        return;
      }
    }
  }
}

static int pick_valid_duration(int rem, int pos_in_bar) {
  static const int LENS[8] = {16, 12, 8, 6, 4, 3, 2, 1};
  for (int i = 0; i < 8; i++) {
    int L = LENS[i];
    if (L > rem)
      continue;
    if (pos_in_bar < 8 && pos_in_bar + L > 8 && pos_in_bar != 0)
      continue;
    if ((pos_in_bar % 2 == 1) && L > 1)
      continue;
    if ((pos_in_bar % 4 == 2) && L > 2)
      continue;
    return L;
  }
  return 1;
}

typedef struct {
  int gen;
  float *bass_copy;
  size_t tot_frames;
  int num_slots;
  size_t *slot_starts;
  size_t *slot_lens;
  double *full_rms;
  double peak_global;
  int key_root;
  bool key_minor;
} BassJob;

typedef struct {
  int gen;
  int num_slots;
  BassNote *out_notes;
} BassDone;

static gboolean on_bass_done_ui(gpointer data) {
  BassDone *res = (BassDone *)data;
  if (res->gen == analyze_gen) {
    analyzing_flag = false;
    if (res->num_slots > 0 && res->out_notes) {
    memcpy(notes, res->out_notes, (size_t)res->num_slots * sizeof(BassNote));
    total_sixteenths = res->num_slots;
  }
    }
  }
  free(res->out_notes);
  g_free(res);
  return G_SOURCE_REMOVE;
}

static gpointer bass_worker_fn(gpointer data) {
  BassJob *job = (BassJob *)data;
  int n = job->num_slots;
  BassNote *local_notes = calloc((size_t)n, sizeof(BassNote));
  int *bp_midi = malloc((size_t)n * sizeof(int));
  bool *bp_onset = malloc((size_t)n * sizeof(bool));

  if (!local_notes || !bp_midi || !bp_onset) {
    free(local_notes);
    free(bp_midi);
    free(bp_onset);
    free(job->bass_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    free(job->full_rms);
    g_free(job);
    return NULL;
  }

  double silence_thresh =
      (job->peak_global * 0.11 < 0.012) ? 0.012 : (job->peak_global * 0.11);

  bool used_onnx = (job->gen == analyze_gen) &&
                   bass_pitch_analyze_song_onnx(
                       job->bass_copy, job->tot_frames, job->slot_starts,
                       job->slot_lens, n, bp_midi, bp_onset);

  if (used_onnx) {
    for (int i = 1; i < n; i++) {
      if (bp_midi[i - 1] >= 0 && !bp_onset[i]) {
        if (abs(bp_midi[i] - bp_midi[i - 1]) == 12) {
          bp_midi[i] = bp_midi[i - 1];
        } else if (bp_midi[i] < 0 &&
                   job->full_rms[i] >= silence_thresh * 0.85) {
          bp_midi[i] = bp_midi[i - 1];
        }
      }
    }

    for (int i = 0; i < n; i++) {
      fill_note_info(bp_midi[i], &local_notes[i]);
    }

    int total_bars = (n + 15) / 16;
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16;
      int b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1, cur = local_notes[i].midi;
        while (i + span < b_end && local_notes[i + span].midi == cur) {
          if (cur >= 0 && bp_onset[i + span]) {
            size_t s_prev = job->slot_starts[i + span - 1];
            size_t l_prev = job->slot_lens[i + span - 1];
            size_t s_cur = job->slot_starts[i + span];
            size_t l_cur = job->slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? bass_calc_mono_rms(job->bass_copy, s_prev + l_prev - seg,
                                         seg)
                    : bass_calc_mono_rms(job->bass_copy, s_prev, l_prev);
            double atk_c = bass_calc_mono_rms(job->bass_copy, s_cur, seg);
            if (atk_c > tail_p * 1.18)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        local_notes[i].duration = dur;
        local_notes[i].is_attack = true;
        for (int d = 1; d < dur; d++) {
          local_notes[i + d].duration = 0;
          local_notes[i + d].is_attack = false;
        }
        i += dur;
      }
    }
  } else {
    double *raw_midi = malloc((size_t)n * sizeof(double));
    double *atk_rms = malloc((size_t)n * sizeof(double));
    double *tail_rms = malloc((size_t)n * sizeof(double));
    double yin_silence =
        (job->peak_global * 0.22 < 0.025) ? 0.025 : (job->peak_global * 0.22);

    for (int idx = 0; idx < n; idx++) {
      size_t sub_start = job->slot_starts[idx];
      size_t sub_len = job->slot_lens[idx];
      size_t seg = (sub_len > 1500) ? 1500 : (sub_len / 2);
      atk_rms[idx] = bass_calc_mono_rms(job->bass_copy, sub_start, seg);
      tail_rms[idx] = (sub_len > seg)
                          ? bass_calc_mono_rms(job->bass_copy,
                                               sub_start + sub_len - seg, seg)
                          : job->full_rms[idx];
      raw_midi[idx] = bass_detect_midi_cont(job->bass_copy, job->tot_frames,
                                            sub_start, sub_len);
    }

    int pc_hist[12] = {0}, dominant_pc = 0;
    for (int i = 0; i < n; i++) {
      if (raw_midi[i] >= 0.0 && job->full_rms[i] >= yin_silence) {
        int m = (int)round(raw_midi[i]);
        pc_hist[((m % 12) + 12) % 12]++;
      }
    }
    for (int p = 1; p < 12; p++)
      if (pc_hist[p] > pc_hist[dominant_pc])
        dominant_pc = p;

    int best_shift = 0;
    if (job->key_root >= 0) {
      int diff = (job->key_root - dominant_pc + 12) % 12;
      if (diff == 1 || diff == 2)
        best_shift = diff;
      else if (diff == 11)
        best_shift = -1;
      else if (diff == 10)
        best_shift = -2;
    }

    for (int i = 0; i < n; i++) {
      if (raw_midi[i] < 0.0 || job->full_rms[i] < yin_silence) {
        fill_note_info(-1, &local_notes[i]);
      } else {
        int midi = (int)round(raw_midi[i]) + best_shift;
        if (job->key_root >= 0 && job->key_minor) {
          int pc = ((midi % 12) + 12) % 12;
          if (pc == (job->key_root + 11) % 12 || pc == (job->key_root + 6) % 12)
            midi += 1;
        }
        while (midi < 28)
          midi += 12;
        while (midi > 60)
          midi -= 12;
        fill_note_info(midi, &local_notes[i]);
      }
    }

    for (int i = 1; i < n; i++) {
      if (local_notes[i].midi >= 0 && local_notes[i - 1].midi >= 0) {
        bool reattack = (atk_rms[i] > tail_rms[i - 1] * 1.25 &&
                         atk_rms[i] > yin_silence * 1.2);
        if (abs(local_notes[i].midi - local_notes[i - 1].midi) == 1 &&
            !reattack)
          local_notes[i] = local_notes[i - 1];
      }
    }

    int total_bars = (n + 15) / 16;
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1, cur = local_notes[i].midi;
        while (i + span < b_end && local_notes[i + span].midi == cur) {
          if (cur >= 0 && atk_rms[i + span] > tail_rms[i + span - 1] * 1.15 &&
              atk_rms[i + span] > yin_silence * 1.1)
            break;
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        local_notes[i].duration = dur;
        local_notes[i].is_attack = true;
        for (int d = 1; d < dur; d++) {
          local_notes[i + d].duration = 0;
          local_notes[i + d].is_attack = false;
        }
        i += dur;
      }
    }
    free(raw_midi);
    free(atk_rms);
    free(tail_rms);
  }

  free(bp_midi);
  free(bp_onset);
  free(job->bass_copy);
  free(job->slot_starts);
  free(job->slot_lens);
  free(job->full_rms);

  BassDone *done = g_new0(BassDone, 1);
  done->gen = job->gen;
  done->num_slots = n;
  done->out_notes = local_notes;
  g_free(job);

  g_idle_add_full(G_PRIORITY_HIGH_IDLE, on_bass_done_ui, done, NULL); g_main_context_wakeup(NULL);
  return NULL;
}

void bass_score_analyze(void) {
  int gen = ++analyze_gen;
  total_sixteenths = 0;

  const float *bass = stem_store_get_buffer(1);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!bass || tot_frames == 0 || n_beats <= 0) {
    analyzing_flag = false;
    return;
  }

  BassJob *job = g_new0(BassJob, 1);
  job->gen = gen;
  job->tot_frames = tot_frames;
  job->bass_copy = malloc(tot_frames * 2 * sizeof(float));
  job->slot_starts = malloc(MAX_SIXTEENTHS * sizeof(size_t));
  job->slot_lens = malloc(MAX_SIXTEENTHS * sizeof(size_t));
  job->full_rms = malloc(MAX_SIXTEENTHS * sizeof(double));
  if (!job->bass_copy || !job->slot_starts || !job->slot_lens ||
      !job->full_rms) {
    free(job->bass_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    free(job->full_rms);
    g_free(job);
    return;
  }
  memcpy(job->bass_copy, bass, tot_frames * 2 * sizeof(float));
  int slots = 0;
  double peak_global = 0.0;
  for (int b = 0; b < n_beats && slots + 4 <= MAX_SIXTEENTHS; b++) {
    size_t s = metro_get_beat_pos(b);
    size_t e = (b + 1 < n_beats) ? metro_get_beat_pos(b + 1) : tot_frames;
    if (e <= s)
      continue;
    size_t q = (e - s) / 4;
    for (int sub = 0; sub < 4; sub++) {
      size_t sub_start = s + (size_t)sub * q;
      size_t sub_len = (sub == 3) ? (e - sub_start) : q;
      job->slot_starts[slots] = sub_start;
      job->slot_lens[slots] = sub_len;
      job->full_rms[slots] = bass_calc_mono_rms(bass, sub_start, sub_len);
      if (job->full_rms[slots] > peak_global)
        peak_global = job->full_rms[slots];
      slots++;
    }
  }
  job->num_slots = slots;
  job->peak_global = peak_global;
  job->key_root = -1;
  job->key_minor = true;
  const char *folder = dialogs_get_active_folder();
  if (folder && *folder) {
    SongMeta m = {0};
    library_get_meta(folder, &m);
    job->key_root = bass_parse_key_root(m.key, &job->key_minor);
  }
  analyzing_flag = true;
  g_thread_new("bass-analyzer", bass_worker_fn, job);
}
