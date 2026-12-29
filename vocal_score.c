#include "metro_gen.h"
#include "piano_pitch.h"
#include "piano_score.h"
#include "player.h"
#include "stem_store.h"
#include "vocal_score.h"
#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_VOCAL_SIXTEENTHS 16384

static VocalSlot vocal_slots[MAX_VOCAL_SIXTEENTHS];
static volatile int total_vocal_sixteenths = 0;
static volatile int vocal_analyze_gen = 0;
static volatile bool vocal_analyzing_flag = false;

bool vocal_score_is_analyzing(void) { return vocal_analyzing_flag; }
int vocal_score_get_total_sixteenths(void) { return total_vocal_sixteenths; }

VocalSlot vocal_score_get_slot(int idx) {
  VocalSlot empty = {-1, 1, true, false, false, 0, false, "--"};
  int tot = total_vocal_sixteenths;
  return (idx >= 0 && idx < tot) ? vocal_slots[idx] : empty;
}

static void midi_to_treble(int midi, int *out_step, bool *out_sharp) {
  static const int DIATONIC[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
  static const bool IS_SHARP[12] = {false, true,  false, true,  false, false,
                                    true,  false, true,  false, true,  false};
  if (midi < 0) {
    *out_step = 0;
    *out_sharp = false;
    return;
  }
  if (midi > 127)
    midi = 127;
  int pc = midi % 12;
  int oct = (midi / 12) - 1;
  *out_sharp = IS_SHARP[pc];
  *out_step = (oct * 7 + DIATONIC[pc]) - (3 * 7 + 6);
}

static double calc_vocal_rms(const float *buf, size_t start, size_t len) {
  if (!buf || len == 0)
    return 0.0;
  double sum = 0.0;
  for (size_t i = 0; i < len; i++) {
    double v = 0.5 * (buf[(start + i) * 2] + buf[(start + i) * 2 + 1]);
    sum += v * v;
  }
  return sqrt(sum / (double)len);
}

static int pick_valid_duration(int rem, int pos_in_bar) {
  static const int LENS[8] = {16, 12, 8, 6, 4, 3, 2, 1};
  for (int i = 0; i < 8; i++) {
    int L = LENS[i];
    if (L > rem)
      continue;
    if (pos_in_bar < 8 && pos_in_bar + L > 8 && pos_in_bar != 0)
      continue;
    if (L >= 8 && (pos_in_bar % 4 != 0))
      continue;
    if (L == 6 && (pos_in_bar % 2 != 0))
      continue;
    return L;
  }
  return 1;
}

typedef struct {
  int gen;
  float *voc_copy;
  size_t tot_frames;
  int num_slots;
  size_t *slot_starts;
  size_t *slot_lens;
} VocalJob;

typedef struct {
  int gen;
  int num_slots;
  VocalSlot *out_slots;
} VocalDone;

static gboolean on_vocal_done_ui(gpointer data) {
  VocalDone *res = (VocalDone *)data;
  if (res->gen == vocal_analyze_gen) {
    vocal_analyzing_flag = false;
    if (res->num_slots > 0 && res->out_slots) {
      memcpy(vocal_slots, res->out_slots,
             (size_t)res->num_slots * sizeof(VocalSlot));
      total_vocal_sixteenths = res->num_slots;
    }
  }
  free(res->out_slots);
  g_free(res);
  return G_SOURCE_REMOVE;
}

static gpointer vocal_worker_fn(gpointer data) {
  VocalJob *job = (VocalJob *)data;
  int n = job->num_slots;
  PianoPolySlot *poly = calloc((size_t)n, sizeof(PianoPolySlot));
  VocalSlot *loc = calloc((size_t)n, sizeof(VocalSlot));

  if (!poly || !loc) {
    free(poly);
    free(loc);
    free(job->voc_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return NULL;
  }

  bool ok =
      (job->gen == vocal_analyze_gen) &&
      piano_pitch_analyze_song_onnx(job->voc_copy, job->tot_frames,
                                    job->slot_starts, job->slot_lens, n, poly);

  if (ok) {
    int prev_midi = -1;
    for (int i = 0; i < n; i++) {
      loc[i].midi = -1;
      loc[i].duration = 1;
      loc[i].is_attack = true;
      snprintf(loc[i].chord_name, sizeof(loc[i].chord_name), "%s",
               piano_score_get_bar_chord(i / 8));

      // Filtra nel range vocale naturale (C3=48 .. C6=84), prendendo la voce
      // principale
      int best_m = -1;
      bool best_onset = false;
      for (int v = poly[i].count - 1; v >= 0; v--) {
        int m = poly[i].midi[v];
        if (m >= 48 && m <= 84) {
          if (best_m < 0 || (!best_onset && poly[i].onset[v])) {
            best_m = m;
            best_onset = poly[i].onset[v];
          }
        }
      }

      if (best_m >= 0) {
        if (prev_midi > 0 && abs(best_m - prev_midi) == 12 && !best_onset) {
          best_m = prev_midi;
        }
        prev_midi = best_m;
        loc[i].midi = best_m;
        midi_to_treble(best_m, &loc[i].staff_step, &loc[i].sharp);
      } else {
        prev_midi = -1;
      }
    }

    int total_bars = (n + 15) / 16;
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (loc[i + span].midi != loc[i].midi)
            break;
          if (loc[i].midi >= 0) {
            size_t s_prev = job->slot_starts[i + span - 1];
            size_t l_prev = job->slot_lens[i + span - 1];
            size_t s_cur = job->slot_starts[i + span];
            size_t l_cur = job->slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? calc_vocal_rms(job->voc_copy, s_prev + l_prev - seg, seg)
                    : calc_vocal_rms(job->voc_copy, s_prev, l_prev);
            double atk_c = calc_vocal_rms(job->voc_copy, s_cur, seg);
            bool ai_onset = false;
            for (int v = 0; v < poly[i + span].count; v++) {
              if (poly[i + span].midi[v] == loc[i].midi &&
                  poly[i + span].onset[v])
                ai_onset = true;
            }
            if (ai_onset && atk_c > tail_p * 1.50)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc[i].duration = dur;
        loc[i].is_attack = true;
        loc[i].tie_next = (loc[i].midi >= 0 && dur < span && (i + dur) < b_end);
        for (int d = 1; d < dur; d++) {
          loc[i + d].duration = 0;
          loc[i + d].is_attack = false;
        }
        if (loc[i].tie_next) {
          loc[i + dur].is_tied_cont = true;
        }
        i += dur;
      }
    }
  }

  free(poly);
  free(job->voc_copy);
  free(job->slot_starts);
  free(job->slot_lens);

  VocalDone *done = g_new0(VocalDone, 1);
  done->gen = job->gen;
  done->num_slots = ok ? n : 0;
  done->out_slots = loc;
  g_free(job);

  g_idle_add_full(G_PRIORITY_HIGH_IDLE, on_vocal_done_ui, done, NULL);
  g_main_context_wakeup(NULL);
  return NULL;
}

void vocal_score_analyze(void) {
  int gen = ++vocal_analyze_gen;
  total_vocal_sixteenths = 0;

  // Stem 3 = Vocals
  const float *voc = stem_store_get_buffer(3);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!voc || tot_frames == 0 || n_beats <= 0) {
    vocal_analyzing_flag = false;
    return;
  }

  VocalJob *job = g_new0(VocalJob, 1);
  job->gen = gen;
  job->tot_frames = tot_frames;
  job->voc_copy = malloc(tot_frames * 2 * sizeof(float));
  job->slot_starts = malloc(MAX_VOCAL_SIXTEENTHS * sizeof(size_t));
  job->slot_lens = malloc(MAX_VOCAL_SIXTEENTHS * sizeof(size_t));
  if (!job->voc_copy || !job->slot_starts || !job->slot_lens) {
    free(job->voc_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return;
  }

  memcpy(job->voc_copy, voc, tot_frames * 2 * sizeof(float));
  int slots = 0;
  for (int b = 0; b < n_beats && slots + 4 <= MAX_VOCAL_SIXTEENTHS; b++) {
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
      slots++;
    }
  }
  job->num_slots = slots;
  vocal_analyzing_flag = true;
  g_thread_new("vocal-analyzer", vocal_worker_fn, job);
}
