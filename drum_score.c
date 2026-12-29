#include "drum_score.h"
#include "metro_gen.h"
#include "player.h"
#include "stem_store.h"
#include <glib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DRUM_SIXTEENTHS 16384

static DrumSlot drum_slots[MAX_DRUM_SIXTEENTHS];
static volatile int total_drum_sixteenths = 0;
static volatile int drum_analyze_gen = 0;
static volatile bool drum_analyzing_flag = false;

bool drum_score_is_analyzing(void) { return drum_analyzing_flag; }
int drum_score_get_total_sixteenths(void) { return total_drum_sixteenths; }

DrumSlot drum_score_get_slot(int idx) {
  DrumSlot empty = {false, false, false, 1, true};
  int tot = total_drum_sixteenths;
  return (idx >= 0 && idx < tot) ? drum_slots[idx] : empty;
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
  float *drums_copy;
  size_t tot_frames;
  int num_slots;
  size_t *slot_starts;
  size_t *slot_lens;
} DrumJob;

typedef struct {
  int gen;
  int num_slots;
  DrumSlot *out_slots;
} DrumDone;

static gboolean on_drum_done_ui(gpointer data) {
  DrumDone *res = (DrumDone *)data;
  if (res->gen == drum_analyze_gen) {
    drum_analyzing_flag = false;
    if (res->num_slots > 0 && res->out_slots) {
      memcpy(drum_slots, res->out_slots,
             (size_t)res->num_slots * sizeof(DrumSlot));
      total_drum_sixteenths = res->num_slots;
    }
  }
  free(res->out_slots);
  g_free(res);
  return G_SOURCE_REMOVE;
}

static gpointer drum_worker_fn(gpointer data) {
  DrumJob *job = (DrumJob *)data;
  int n = job->num_slots;
  DrumSlot *loc = calloc((size_t)n, sizeof(DrumSlot));
  double *e_low = calloc((size_t)n, sizeof(double));
  double *e_mid = calloc((size_t)n, sizeof(double));
  double *e_high = calloc((size_t)n, sizeof(double));

  if (!loc || !e_low || !e_mid || !e_high) {
    free(loc);
    free(e_low);
    free(e_mid);
    free(e_high);
    free(job->drums_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return NULL;
  }

  // Analizza energia transiente nei primi 45ms (~2000 campioni) di ogni 16°
  double pk_low = 1e-9, pk_mid = 1e-9, pk_high = 1e-9;
  const double a_low = 0.018;  // ~125 Hz low-pass (Kick)
  const double a_mid = 0.140;  // ~1.0 kHz low-pass (Snare body)
  const double a_high = 0.550; // ~5.5 kHz high-pass (Hi-Hat / Cymbals)

  for (int i = 0; i < n; i++) {
    size_t st = job->slot_starts[i];
    size_t len = job->slot_lens[i];
    if (len > 2200)
      len = 2200;
    if (st + len > job->tot_frames)
      len = (job->tot_frames > st) ? (job->tot_frames - st) : 0;
    if (len == 0)
      continue;

    double lp1 = 0.0, lp2 = 0.0, mp = 0.0, hp_prev_x = 0.0, hp = 0.0;
    double sl = 0.0, sm = 0.0, sh = 0.0;
    for (size_t k = 0; k < len; k++) {
      double x = 0.5 * (job->drums_copy[(st + k) * 2] +
                        job->drums_copy[(st + k) * 2 + 1]);
      lp1 += a_low * (x - lp1);
      lp2 += a_low * (lp1 - lp2);
      mp += a_mid * (x - mp);
      double mid_band = mp - lp2;
      hp = a_high * (hp + x - hp_prev_x);
      hp_prev_x = x;

      sl += lp2 * lp2;
      sm += mid_band * mid_band;
      sh += hp * hp;
    }
    e_low[i] = sqrt(sl / (double)len);
    e_mid[i] = sqrt(sm / (double)len);
    e_high[i] = sqrt(sh / (double)len);

    if (e_low[i] > pk_low)
      pk_low = e_low[i];
    if (e_mid[i] > pk_mid)
      pk_mid = e_mid[i];
    if (e_high[i] > pk_high)
      pk_high = e_high[i];
  }

  for (int i = 0; i < n; i++) {
    loc[i].duration = 1;
    loc[i].is_attack = true;

    double prev_l = (i > 0) ? e_low[i - 1] : 0.0;
    double prev_m = (i > 0) ? e_mid[i - 1] : 0.0;
    double prev_h = (i > 0) ? e_high[i - 1] : 0.0;

    loc[i].kick = (e_low[i] > pk_low * 0.28 && e_low[i] > prev_l * 1.15);
    loc[i].snare = (e_mid[i] > pk_mid * 0.30 && e_mid[i] > prev_m * 1.18);
    loc[i].hihat = (e_high[i] > pk_high * 0.18 && e_high[i] > prev_h * 1.10);
  }

  // Raggruppa durate/pause per battuta
  int total_bars = (n + 15) / 16;
  for (int bar = 0; bar < total_bars; bar++) {
    int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
    for (int i = b_start; i < b_end;) {
      int span = 1;
      while (i + span < b_end) {
        if (loc[i + span].kick || loc[i + span].snare || loc[i + span].hihat)
          break;
        span++;
      }
      int dur = pick_valid_duration(span, i - b_start);
      loc[i].duration = dur;
      loc[i].is_attack = true;
      for (int d = 1; d < dur; d++) {
        loc[i + d].duration = 0;
        loc[i + d].is_attack = false;
      }
      i += dur;
    }
  }

  free(e_low);
  free(e_mid);
  free(e_high);
  free(job->drums_copy);
  free(job->slot_starts);
  free(job->slot_lens);

  DrumDone *done = g_new0(DrumDone, 1);
  done->gen = job->gen;
  done->num_slots = n;
  done->out_slots = loc;
  g_free(job);

  g_idle_add_full(G_PRIORITY_HIGH_IDLE, on_drum_done_ui, done, NULL);
  g_main_context_wakeup(NULL);
  return NULL;
}

void drum_score_analyze(void) {
  int gen = ++drum_analyze_gen;
  total_drum_sixteenths = 0;

  // Stem 0 = Drums
  const float *drums = stem_store_get_buffer(0);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!drums || tot_frames == 0 || n_beats <= 0) {
    drum_analyzing_flag = false;
    return;
  }

  DrumJob *job = g_new0(DrumJob, 1);
  job->gen = gen;
  job->tot_frames = tot_frames;
  job->drums_copy = malloc(tot_frames * 2 * sizeof(float));
  job->slot_starts = malloc(MAX_DRUM_SIXTEENTHS * sizeof(size_t));
  job->slot_lens = malloc(MAX_DRUM_SIXTEENTHS * sizeof(size_t));
  if (!job->drums_copy || !job->slot_starts || !job->slot_lens) {
    free(job->drums_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return;
  }

  memcpy(job->drums_copy, drums, tot_frames * 2 * sizeof(float));
  int slots = 0;
  for (int b = 0; b < n_beats && slots + 4 <= MAX_DRUM_SIXTEENTHS; b++) {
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
  drum_analyzing_flag = true;
  g_thread_new("drum-analyzer", drum_worker_fn, job);
}
