#include "metro_gen.h"
#include "piano_score.h"
#include "player.h"
#include "stem_store.h"
#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PIANO_SIXTEENTHS 16384
#define MAX_PIANO_HALF_BARS (MAX_PIANO_SIXTEENTHS / 8)

static PianoSlot lead_slots[MAX_PIANO_SIXTEENTHS];
static PianoSlot rhythm_slots[MAX_PIANO_SIXTEENTHS];
static char half_bar_chords[MAX_PIANO_HALF_BARS][24];
static volatile int total_piano_sixteenths = 0;
static volatile int piano_analyze_gen = 0;
static volatile bool piano_analyzing_flag = false;

bool piano_score_is_analyzing(void) { return piano_analyzing_flag; }
int piano_score_get_total_sixteenths(void) { return total_piano_sixteenths; }

PianoSlot piano_score_get_lead_slot(int idx) {
  PianoSlot empty = {0};
  empty.rh_duration = 1;
  empty.rh_is_attack = true;
  empty.lh_duration = 1;
  empty.lh_is_attack = true;
  strcpy(empty.chord_name, "--");
  int tot = total_piano_sixteenths;
  return (idx >= 0 && idx < tot) ? lead_slots[idx] : empty;
}

PianoSlot piano_score_get_rhythm_slot(int idx) {
  PianoSlot empty = {0};
  empty.rh_duration = 1;
  empty.rh_is_attack = true;
  empty.lh_duration = 1;
  empty.lh_is_attack = true;
  strcpy(empty.chord_name, "--");
  int tot = total_piano_sixteenths;
  return (idx >= 0 && idx < tot) ? rhythm_slots[idx] : empty;
}

const char *piano_score_get_bar_chord(int half_bar_idx) {
  if (half_bar_idx >= 0 && half_bar_idx < MAX_PIANO_HALF_BARS &&
      half_bar_chords[half_bar_idx][0]) {
    return half_bar_chords[half_bar_idx];
  }
  return "--";
}

// Chiave di Violino reale: B4 (MIDI 71) = 3° rigo (step = 0), C4 (MIDI 60) = -6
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
  *out_step = (oct * 7 + DIATONIC[pc]) - (4 * 7 + 6);
}

// Chiave di Basso reale: D3 (MIDI 50) = 3° rigo (step = 0), C4 (MIDI 60) = +6
static void midi_to_bass(int midi, int *out_step, bool *out_sharp) {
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
  *out_step = (oct * 7 + DIATONIC[pc]) - (3 * 7 + 1);
}

static double calc_piano_rms(const float *buf, size_t start, size_t len) {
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

static void detect_chord_from_histogram(const double pc_weight[12],
                                        int lowest_pc, char *out_name,
                                        size_t max_len) {
  static const char *ROOT_NAMES[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                       "F#", "G",  "G#", "A",  "A#", "B"};
  double total_w = 0.0;
  for (int i = 0; i < 12; i++)
    total_w += pc_weight[i];
  if (total_w < 0.5) {
    snprintf(out_name, max_len, "--");
    return;
  }

  typedef struct {
    const char *suffix;
    int intervals[4];
    int n_int;
    double bonus;
  } ChordTemplate;

  static const ChordTemplate TEMPLATES[] = {
      {"", {0, 4, 7, -1}, 3, 0.12},     {"m", {0, 3, 7, -1}, 3, 0.12},
      {"7", {0, 4, 7, 10}, 4, 0.08},    {"m7", {0, 3, 7, 10}, 4, 0.08},
      {"maj7", {0, 4, 7, 11}, 4, 0.06}, {"sus4", {0, 5, 7, -1}, 3, 0.04},
      {"sus2", {0, 2, 7, -1}, 3, 0.04}, {"dim", {0, 3, 6, -1}, 3, 0.02},
      {"5", {0, 7, -1, -1}, 2, 0.05},
  };
  const int n_tpl = (int)(sizeof(TEMPLATES) / sizeof(TEMPLATES[0]));

  int best_root = 0, best_tpl = 0;
  double best_score = -1e9;

  for (int r = 0; r < 12; r++) {
    for (int t = 0; t < n_tpl; t++) {
      double hit_w = 0.0;
      for (int k = 0; k < TEMPLATES[t].n_int; k++) {
        int pc = (r + TEMPLATES[t].intervals[k]) % 12;
        hit_w += pc_weight[pc];
      }
      double miss_w = total_w - hit_w;
      double root_bonus = (pc_weight[r] > 0.1) ? 0.15 : -0.20;
      if (lowest_pc == r)
        root_bonus += 0.18;

      double score =
          (hit_w - 0.85 * miss_w) / total_w + TEMPLATES[t].bonus + root_bonus;
      if (score > best_score) {
        best_score = score;
        best_root = r;
        best_tpl = t;
      }
    }
  }

  if (lowest_pc >= 0 && lowest_pc != best_root) {
    int rel = (lowest_pc - best_root + 12) % 12;
    if (rel == 3 || rel == 4 || rel == 7 || rel == 10 || rel == 11) {
      snprintf(out_name, max_len, "%s%s/%s", ROOT_NAMES[best_root],
               TEMPLATES[best_tpl].suffix, ROOT_NAMES[lowest_pc]);
      return;
    }
  }
  snprintf(out_name, max_len, "%s%s", ROOT_NAMES[best_root],
           TEMPLATES[best_tpl].suffix);
}

typedef struct {
  int gen;
  float *piano_copy;
  size_t tot_frames;
  int num_slots;
  size_t *slot_starts;
  size_t *slot_lens;
} PianoJob;

typedef struct {
  int gen;
  int num_slots;
  PianoSlot *out_lead;
  PianoSlot *out_rhythm;
  char (*out_chords)[24];
  int num_half_bars;
} PianoDone;

static gboolean on_piano_done_ui(gpointer data) {
  PianoDone *res = (PianoDone *)data;
  if (res->gen == piano_analyze_gen) {
    piano_analyzing_flag = false;
    if (res->num_slots > 0 && res->out_lead && res->out_rhythm) {
      memcpy(lead_slots, res->out_lead,
             (size_t)res->num_slots * sizeof(PianoSlot));
      memcpy(rhythm_slots, res->out_rhythm,
             (size_t)res->num_slots * sizeof(PianoSlot));
      total_piano_sixteenths = res->num_slots;
      int hb = (res->num_half_bars < MAX_PIANO_HALF_BARS) ? res->num_half_bars
                                                          : MAX_PIANO_HALF_BARS;
      if (res->out_chords && hb > 0) {
        memcpy(half_bar_chords, res->out_chords, (size_t)hb * 24);
      }
    }
  }
  free(res->out_lead);
  free(res->out_rhythm);
  free(res->out_chords);
  g_free(res);
  return G_SOURCE_REMOVE;
}

static gpointer piano_worker_fn(gpointer data) {
  PianoJob *job = (PianoJob *)data;
  int n = job->num_slots;
  PianoPolySlot *poly = calloc((size_t)n, sizeof(PianoPolySlot));
  PianoSlot *loc_lead = calloc((size_t)n, sizeof(PianoSlot));
  PianoSlot *loc_rhy = calloc((size_t)n, sizeof(PianoSlot));
  int num_hb = (n + 7) / 8;
  char(*loc_chords)[24] = calloc((size_t)(num_hb > 0 ? num_hb : 1), 24);

  if (!poly || !loc_lead || !loc_rhy || !loc_chords) {
    free(poly);
    free(loc_lead);
    free(loc_rhy);
    free(loc_chords);
    free(job->piano_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return NULL;
  }

  bool ok =
      (job->gen == piano_analyze_gen) &&
      piano_pitch_analyze_song_onnx(job->piano_copy, job->tot_frames,
                                    job->slot_starts, job->slot_lens, n, poly);

  if (ok) {
    // 1. Riconoscimento accordi ogni metà battuta
    for (int hb = 0; hb < num_hb; hb++) {
      int s0 = hb * 8;
      int s1 = (s0 + 8 < n) ? (s0 + 8) : n;
      double pc_w[12] = {0.0};
      int lowest_midi = 999, lowest_pc = -1;
      for (int i = s0; i < s1; i++) {
        for (int v = 0; v < poly[i].count; v++) {
          int m = poly[i].midi[v];
          int pc = ((m % 12) + 12) % 12;
          double w = poly[i].onset[v] ? 1.5 : 1.0;
          if (v == 0)
            w += 0.4;
          pc_w[pc] += w;
          if (m < lowest_midi) {
            lowest_midi = m;
            lowest_pc = pc;
          }
        }
      }
      detect_chord_from_histogram(pc_w, lowest_pc, loc_chords[hb], 24);
    }

    // 2. MODALITÀ SOLISTA (Melodia principale mano destra + nota grave di
    // appoggio)
    int prev_lead_midi = -1;
    for (int i = 0; i < n; i++) {
      loc_lead[i].rh_duration = 1;
      loc_lead[i].rh_is_attack = true;
      loc_lead[i].lh_duration = 1;
      loc_lead[i].lh_is_attack = true;
      snprintf(loc_lead[i].chord_name, sizeof(loc_lead[i].chord_name), "%s",
               loc_chords[i / 8]);

      if (poly[i].count > 0) {
        int pick_v = poly[i].count - 1;
        for (int v = poly[i].count - 1; v >= 0; v--) {
          if (poly[i].onset[v]) {
            pick_v = v;
            break;
          }
        }
        int m = poly[i].midi[pick_v];
        if (prev_lead_midi > 0 && abs(m - prev_lead_midi) == 12 &&
            !poly[i].onset[pick_v]) {
          m = prev_lead_midi;
        }
        prev_lead_midi = m;

        if (m >= 60) {
          loc_lead[i].rh_count = 1;
          loc_lead[i].rh_midi[0] = m;
          midi_to_treble(m, &loc_lead[i].rh_step[0], &loc_lead[i].rh_sharp[0]);
        } else {
          loc_lead[i].lh_count = 1;
          loc_lead[i].lh_midi[0] = m;
          midi_to_bass(m, &loc_lead[i].lh_step[0], &loc_lead[i].lh_sharp[0]);
        }
      } else {
        prev_lead_midi = -1;
      }
    }

    int total_bars = (n + 15) / 16;

    // Raggruppa durate e pause della Mano Destra (RH) in modalità Solista
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (loc_lead[i + span].rh_count != loc_lead[i].rh_count)
            break;
          if (loc_lead[i].rh_count > 0) {
            if (loc_lead[i + span].rh_midi[0] != loc_lead[i].rh_midi[0])
              break;
            size_t s_prev = job->slot_starts[i + span - 1];
            size_t l_prev = job->slot_lens[i + span - 1];
            size_t s_cur = job->slot_starts[i + span];
            size_t l_cur = job->slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? calc_piano_rms(job->piano_copy, s_prev + l_prev - seg,
                                     seg)
                    : calc_piano_rms(job->piano_copy, s_prev, l_prev);
            double atk_c = calc_piano_rms(job->piano_copy, s_cur, seg);
            bool ai_onset = false;
            for (int v = 0; v < poly[i + span].count; v++) {
              if (poly[i + span].midi[v] == loc_lead[i].rh_midi[0] &&
                  poly[i + span].onset[v])
                ai_onset = true;
            }
            if (ai_onset && atk_c > tail_p * 1.55)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_lead[i].rh_duration = dur;
        loc_lead[i].rh_is_attack = true;
        loc_lead[i].rh_tie_next =
            (loc_lead[i].rh_count > 0 && dur < span && (i + dur) < b_end);
        for (int d = 1; d < dur; d++) {
          loc_lead[i + d].rh_duration = 0;
          loc_lead[i + d].rh_is_attack = false;
        }
        if (loc_lead[i].rh_tie_next) {
          loc_lead[i + dur].rh_is_tied_cont = true;
        }
        i += dur;
      }
    }
    // Raggruppa durate e pause della Mano Sinistra (LH) in modalità Solista
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (loc_lead[i + span].lh_count != loc_lead[i].lh_count)
            break;
          if (loc_lead[i].lh_count > 0) {
            if (loc_lead[i + span].lh_midi[0] != loc_lead[i].lh_midi[0])
              break;
            size_t s_prev = job->slot_starts[i + span - 1];
            size_t l_prev = job->slot_lens[i + span - 1];
            size_t s_cur = job->slot_starts[i + span];
            size_t l_cur = job->slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? calc_piano_rms(job->piano_copy, s_prev + l_prev - seg,
                                     seg)
                    : calc_piano_rms(job->piano_copy, s_prev, l_prev);
            double atk_c = calc_piano_rms(job->piano_copy, s_cur, seg);
            bool ai_onset = false;
            for (int v = 0; v < poly[i + span].count; v++) {
              if (poly[i + span].midi[v] == loc_lead[i].lh_midi[0] &&
                  poly[i + span].onset[v])
                ai_onset = true;
            }
            if (ai_onset && atk_c > tail_p * 1.55)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_lead[i].lh_duration = dur;
        loc_lead[i].lh_is_attack = true;
        loc_lead[i].lh_tie_next =
            (loc_lead[i].lh_count > 0 && dur < span && (i + dur) < b_end);
        for (int d = 1; d < dur; d++) {
          loc_lead[i + d].lh_duration = 0;
          loc_lead[i + d].lh_is_attack = false;
        }
        if (loc_lead[i].lh_tie_next) {
          loc_lead[i + dur].lh_is_tied_cont = true;
        }
        i += dur;
      }
    }
    // 3. MODALITÀ ACCOMPAGNAMENTO (Grand Staff Polifonico: RH >= 60, LH < 60)
    for (int i = 0; i < n; i++) {
      loc_rhy[i].rh_duration = 1;
      loc_rhy[i].rh_is_attack = true;
      loc_rhy[i].lh_duration = 1;
      loc_rhy[i].lh_is_attack = true;
      snprintf(loc_rhy[i].chord_name, sizeof(loc_rhy[i].chord_name), "%s",
               loc_chords[i / 8]);
      int rh_c = 0, lh_c = 0;
      for (int v = 0; v < poly[i].count; v++) {
        int m = poly[i].midi[v];
        if (m >= 60) {
          if (rh_c < PIANO_HAND_VOICES) {
            loc_rhy[i].rh_midi[rh_c] = m;
            midi_to_treble(m, &loc_rhy[i].rh_step[rh_c],
                           &loc_rhy[i].rh_sharp[rh_c]);
            rh_c++;
          }
        } else {
          if (lh_c < PIANO_HAND_VOICES) {
            loc_rhy[i].lh_midi[lh_c] = m;
            midi_to_bass(m, &loc_rhy[i].lh_step[lh_c],
                         &loc_rhy[i].lh_sharp[lh_c]);
            lh_c++;
          }
        }
      }
      loc_rhy[i].rh_count = rh_c;
      loc_rhy[i].lh_count = lh_c;
    }
    // Raggruppa durate Accompagnamento separatamente per RH e LH
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      // Mano Destra (RH)
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (strcmp(loc_rhy[i + span].chord_name, loc_rhy[i].chord_name) != 0)
            break;
          if ((loc_rhy[i].rh_count == 0) != (loc_rhy[i + span].rh_count == 0))
            break;
          if (((i + span - b_start) % 4 == 0) &&
              loc_rhy[i + span].rh_count > 0) {
            bool new_hit = false;
            for (int v = 0; v < poly[i + span].count; v++)
              if (poly[i + span].midi[v] >= 60 && poly[i + span].onset[v])
                new_hit = true;
            if (new_hit)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_rhy[i].rh_duration = dur;
        loc_rhy[i].rh_is_attack = true;
        for (int d = 1; d < dur; d++) {
          loc_rhy[i + d].rh_duration = 0;
          loc_rhy[i + d].rh_is_attack = false;
        }
        i += dur;
      }
      // Mano Sinistra (LH)
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (strcmp(loc_rhy[i + span].chord_name, loc_rhy[i].chord_name) != 0)
            break;
          if ((loc_rhy[i].lh_count == 0) != (loc_rhy[i + span].lh_count == 0))
            break;
          if (((i + span - b_start) % 4 == 0) &&
              loc_rhy[i + span].lh_count > 0) {
            bool new_hit = false;
            for (int v = 0; v < poly[i + span].count; v++)
              if (poly[i + span].midi[v] < 60 && poly[i + span].onset[v])
                new_hit = true;
            if (new_hit)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_rhy[i].lh_duration = dur;
        loc_rhy[i].lh_is_attack = true;
        for (int d = 1; d < dur; d++) {
          loc_rhy[i + d].lh_duration = 0;
          loc_rhy[i + d].lh_is_attack = false;
        }
        i += dur;
      }
    }
  }
  free(poly);
  free(job->piano_copy);
  free(job->slot_starts);
  free(job->slot_lens);
  PianoDone *done = g_new0(PianoDone, 1);
  done->gen = job->gen;
  done->num_slots = ok ? n : 0;
  done->out_lead = loc_lead;
  done->out_rhythm = loc_rhy;
  done->out_chords = loc_chords;
  done->num_half_bars = num_hb;
  g_free(job);
  g_idle_add_full(G_PRIORITY_HIGH_IDLE, on_piano_done_ui, done, NULL);
  g_main_context_wakeup(NULL);
  return NULL;
}
void piano_score_analyze(void) {
  int gen = ++piano_analyze_gen;
  total_piano_sixteenths = 0;
  memset(half_bar_chords, 0, sizeof(half_bar_chords));
  // Stem 5 = Piano (fallback su Stem 2 = Other se 4-stem)
  const float *piano = stem_store_get_buffer(5);
  if (!piano)
    piano = stem_store_get_buffer(2);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!piano || tot_frames == 0 || n_beats <= 0) {
    piano_analyzing_flag = false;
    return;
  }
  PianoJob *job = g_new0(PianoJob, 1);
  job->gen = gen;
  job->tot_frames = tot_frames;
  job->piano_copy = malloc(tot_frames * 2 * sizeof(float));
  job->slot_starts = malloc(MAX_PIANO_SIXTEENTHS * sizeof(size_t));
  job->slot_lens = malloc(MAX_PIANO_SIXTEENTHS * sizeof(size_t));
  if (!job->piano_copy || !job->slot_starts || !job->slot_lens) {
    free(job->piano_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return;
  }
  memcpy(job->piano_copy, piano, tot_frames * 2 * sizeof(float));
  int slots = 0;
  for (int b = 0; b < n_beats && slots + 4 <= MAX_PIANO_SIXTEENTHS; b++) {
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
  piano_analyzing_flag = true;
  g_thread_new("piano-analyzer", piano_worker_fn, job);
}
