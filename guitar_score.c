#include "guitar_score.h"
#include "metro_gen.h"
#include "player.h"
#include "stem_store.h"
#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GTR_SIXTEENTHS 16384
#define MAX_HALF_BARS (MAX_GTR_SIXTEENTHS / 8)

static GuitarSlot lead_slots[MAX_GTR_SIXTEENTHS];
static GuitarSlot rhythm_slots[MAX_GTR_SIXTEENTHS];
static char half_bar_chords[MAX_HALF_BARS][24];
static volatile int total_gtr_sixteenths = 0;
static volatile int gtr_analyze_gen = 0;
static volatile bool gtr_analyzing_flag = false;

bool guitar_score_is_analyzing(void) { return gtr_analyzing_flag; }
int guitar_score_get_total_sixteenths(void) { return total_gtr_sixteenths; }

GuitarSlot guitar_score_get_lead_slot(int idx) {
  GuitarSlot empty = {0};
  empty.duration = 1;
  empty.is_attack = true;
  strcpy(empty.chord_name, "--");
  int tot = total_gtr_sixteenths;
  return (idx >= 0 && idx < tot) ? lead_slots[idx] : empty;
}

GuitarSlot guitar_score_get_rhythm_slot(int idx) {
  GuitarSlot empty = {0};
  empty.duration = 1;
  empty.is_attack = true;
  strcpy(empty.chord_name, "--");
  int tot = total_gtr_sixteenths;
  return (idx >= 0 && idx < tot) ? rhythm_slots[idx] : empty;
}

const char *guitar_score_get_bar_chord(int half_bar_idx) {
  if (half_bar_idx >= 0 && half_bar_idx < MAX_HALF_BARS &&
      half_bar_chords[half_bar_idx][0]) {
    return half_bar_chords[half_bar_idx];
  }
  return "--";
}

// Diteggiature standard da chitarrista (ordine: 0=e1 cantino .. 5=E6 bassa)
void guitar_score_get_chord_voicing(const char *chord_name, int half_bar_idx,
                                    int out_frets[6]) {
  for (int s = 0; s < 6; s++)
    out_frets[s] = -1;
  if (!chord_name || strcmp(chord_name, "--") == 0)
    return;

  char base[24];
  snprintf(base, sizeof(base), "%s", chord_name);
  char *slash = strchr(base, '/');
  if (slash)
    *slash = '\0';

  typedef struct {
    const char *name;
    int f[6];
  } StdChord; // {e1, B2, G3, D4, A5, E6}
  static const StdChord STD_DB[] = {
      {"C", {0, 1, 0, 2, 3, -1}},      {"C7", {0, 1, 3, 2, 3, -1}},
      {"Cmaj7", {0, 0, 0, 2, 3, -1}},  {"Cm", {3, 4, 5, 5, 3, -1}},
      {"Cm7", {3, 4, 3, 5, 3, -1}},    {"C#", {4, 6, 6, 6, 4, -1}},
      {"C#m", {4, 5, 6, 6, 4, -1}},    {"C#m7", {4, 5, 4, 6, 4, -1}},
      {"D", {2, 3, 2, 0, -1, -1}},     {"D7", {2, 1, 2, 0, -1, -1}},
      {"Dmaj7", {2, 2, 2, 0, -1, -1}}, {"Dm", {1, 3, 2, 0, -1, -1}},
      {"Dm7", {1, 1, 2, 0, -1, -1}},   {"Dsus2", {0, 3, 2, 0, -1, -1}},
      {"Dsus4", {3, 3, 2, 0, -1, -1}}, {"D#", {6, 8, 8, 8, 6, -1}},
      {"D#m", {6, 7, 8, 8, 6, -1}},    {"E", {0, 0, 1, 2, 2, 0}},
      {"E7", {0, 3, 1, 2, 2, 0}},      {"Em", {0, 0, 0, 2, 2, 0}},
      {"Em7", {0, 3, 0, 2, 2, 0}},     {"Esus4", {0, 0, 2, 2, 2, 0}},
      {"F", {1, 1, 2, 3, 3, 1}},       {"Fmaj7", {0, 1, 2, 3, -1, -1}},
      {"Fm", {1, 1, 1, 3, 3, 1}},      {"Fm7", {1, 1, 1, 1, 3, 1}},
      {"F#", {2, 2, 3, 4, 4, 2}},      {"F#m", {2, 2, 2, 4, 4, 2}},
      {"F#m7", {2, 2, 2, 2, 4, 2}},    {"G", {3, 0, 0, 0, 2, 3}},
      {"G7", {1, 0, 0, 0, 2, 3}},      {"Gmaj7", {2, 0, 0, 0, 2, 3}},
      {"Gm", {3, 3, 3, 5, 5, 3}},      {"Gm7", {3, 3, 3, 3, 5, 3}},
      {"Gsus2", {3, 3, 0, 0, 0, 3}},   {"Gsus4", {3, 1, 0, 0, 3, 3}},
      {"G#", {4, 4, 5, 6, 6, 4}},      {"G#m", {4, 4, 4, 6, 6, 4}},
      {"A", {0, 2, 2, 2, 0, -1}},      {"A7", {0, 2, 0, 2, 0, -1}},
      {"Amaj7", {0, 2, 1, 2, 0, -1}},  {"Am", {0, 1, 2, 2, 0, -1}},
      {"Am7", {0, 1, 0, 2, 0, -1}},    {"Asus2", {0, 0, 2, 2, 0, -1}},
      {"Asus4", {0, 3, 2, 2, 0, -1}},  {"A#", {1, 3, 3, 3, 1, -1}},
      {"A#m", {1, 2, 3, 3, 1, -1}},    {"B", {2, 4, 4, 4, 2, -1}},
      {"B7", {2, 0, 2, 1, 2, -1}},     {"Bm", {2, 3, 4, 4, 2, -1}},
      {"Bm7", {2, 3, 2, 4, 2, -1}},
  };

  for (size_t i = 0; i < sizeof(STD_DB) / sizeof(STD_DB[0]); i++) {
    if (strcmp(base, STD_DB[i].name) == 0) {
      for (int s = 0; s < 6; s++)
        out_frets[s] = STD_DB[i].f[s];
      return;
    }
  }

  size_t blen = strlen(base);
  if (blen >= 2 && base[blen - 1] == '5') {
    base[blen - 1] = '\0';
    static const char *NOTES[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                    "F#", "G",  "G#", "A",  "A#", "B"};
    for (int pc = 0; pc < 12; pc++) {
      if (strcmp(base, NOTES[pc]) == 0) {
        int f6 = (pc - 4 + 12) % 12;
        if (f6 <= 7) {
          out_frets[5] = f6;
          out_frets[4] = f6 + 2;
          out_frets[3] = f6 + 2;
        } else {
          int f5 = (pc - 9 + 12) % 12;
          out_frets[4] = f5;
          out_frets[3] = f5 + 2;
          out_frets[2] = f5 + 2;
        }
        return;
      }
    }
  }

  int tot = total_gtr_sixteenths;
  int s0 = half_bar_idx * 8;
  int s1 = (s0 + 8 < tot) ? (s0 + 8) : tot;
  for (int i = s0; i < s1; i++) {
    for (int v = 0; v < rhythm_slots[i].count; v++) {
      int st = rhythm_slots[i].tab_string[v];
      if (st >= 0 && st < 6 && out_frets[st] < 0)
        out_frets[st] = rhythm_slots[i].tab_fret[v];
    }
  }
}

// Ottava esatta per chitarra (chiave di violino 8vb: Mi4 scritto 1° rigo = MIDI
// 52)
static void midi_to_treble_8vb(int midi, int *out_step, bool *out_sharp) {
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
  int written_oct = (midi / 12);
  *out_sharp = IS_SHARP[pc];
  *out_step = (written_oct * 7 + DIATONIC[pc]) - 34;
}

static void pick_lead_fret(int midi, double *hand_pos, int *out_str,
                           int *out_fret) {
  static const int OPEN_MIDI[6] = {64, 59, 55, 50, 45, 40};
  int best_s = 0, best_f = 0;
  double best_cost = 1e9;
  for (int s = 0; s < 6; s++) {
    int f = midi - OPEN_MIDI[s];
    if (f < 0 || f > 22)
      continue;
    double cost = fabs((double)f - *hand_pos);
    if (s <= 2)
      cost -= 0.4;
    if (cost < best_cost) {
      best_cost = cost;
      best_s = s;
      best_f = f;
    }
  }
  *out_str = best_s;
  *out_fret = best_f;
  if (best_f > 0)
    *hand_pos = 0.75 * (*hand_pos) + 0.25 * (double)best_f;
}

static double calc_gtr_rms(const float *buf, size_t start, size_t len) {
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
  float *gtr_copy;
  size_t tot_frames;
  int num_slots;
  size_t *slot_starts;
  size_t *slot_lens;
} GuitarJob;

typedef struct {
  int gen;
  int num_slots;
  GuitarSlot *out_lead;
  GuitarSlot *out_rhythm;
  char (*out_chords)[24];
  int num_half_bars;
} GuitarDone;
static gboolean on_gtr_done_ui(gpointer data) {
  GuitarDone *res = (GuitarDone *)data;
  if (res->gen == gtr_analyze_gen) {
    gtr_analyzing_flag = false;
    if (res->num_slots > 0 && res->out_lead && res->out_rhythm) {
      memcpy(lead_slots, res->out_lead,
             (size_t)res->num_slots * sizeof(GuitarSlot));
      memcpy(rhythm_slots, res->out_rhythm,
             (size_t)res->num_slots * sizeof(GuitarSlot));
      total_gtr_sixteenths = res->num_slots;
      int hb = (res->num_half_bars < MAX_HALF_BARS) ? res->num_half_bars
                                                    : MAX_HALF_BARS;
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
static gpointer gtr_worker_fn(gpointer data) {
  GuitarJob *job = (GuitarJob *)data;
  int n = job->num_slots;
  GuitarPolySlot *poly = calloc((size_t)n, sizeof(GuitarPolySlot));
  GuitarSlot *loc_lead = calloc((size_t)n, sizeof(GuitarSlot));
  GuitarSlot *loc_rhy = calloc((size_t)n, sizeof(GuitarSlot));
  int num_hb = (n + 7) / 8;
  char(*loc_chords)[24] = calloc((size_t)(num_hb > 0 ? num_hb : 1), 24);
  if (!poly || !loc_lead || !loc_rhy || !loc_chords) {
    free(poly);
    free(loc_lead);
    free(loc_rhy);
    free(loc_chords);
    free(job->gtr_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return NULL;
  }
  bool ok =
      (job->gen == gtr_analyze_gen) &&
      guitar_pitch_analyze_song_onnx(job->gtr_copy, job->tot_frames,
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
    // 2. Costruisci TRACCIA 6: CHITARRA SOLISTA (solo melodia principale)
    double lead_hand = 5.0;
    int prev_lead_midi = -1;
    for (int i = 0; i < n; i++) {
      loc_lead[i].duration = 1;
      loc_lead[i].is_attack = true;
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
        loc_lead[i].count = 1;
        loc_lead[i].midi[0] = m;
        midi_to_treble_8vb(m, &loc_lead[i].staff_step[0],
                           &loc_lead[i].sharp[0]);
        pick_lead_fret(m, &lead_hand, &loc_lead[i].tab_string[0],
                       &loc_lead[i].tab_fret[0]);
      } else {
        prev_lead_midi = -1;
      }
    }
    // Raggruppa durate della Solista legando le note tenute (spezza solo su
    // reale colpo di plettro > 65%)
    int total_bars = (n + 15) / 16;
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (loc_lead[i + span].count != loc_lead[i].count)
            break;
          if (loc_lead[i].count > 0) {
            if (loc_lead[i + span].midi[0] != loc_lead[i].midi[0])
              break;
            size_t s_prev = job->slot_starts[i + span - 1];
            size_t l_prev = job->slot_lens[i + span - 1];
            size_t s_cur = job->slot_starts[i + span];
            size_t l_cur = job->slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? calc_gtr_rms(job->gtr_copy, s_prev + l_prev - seg, seg)
                    : calc_gtr_rms(job->gtr_copy, s_prev, l_prev);
            double atk_c = calc_gtr_rms(job->gtr_copy, s_cur, seg);
            bool ai_onset = false;
            for (int v = 0; v < poly[i + span].count; v++) {
              if (poly[i + span].midi[v] == loc_lead[i].midi[0] &&
                  poly[i + span].onset[v])
                ai_onset = true;
            }
            if (ai_onset && atk_c > tail_p * 1.65)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_lead[i].duration = dur;
        loc_lead[i].is_attack = true;
        loc_lead[i].tie_next =
            (loc_lead[i].count > 0 && dur < span && (i + dur) < b_end);
        for (int d = 1; d < dur; d++) {
          loc_lead[i + d].duration = 0;
          loc_lead[i + d].is_attack = false;
        }
        if (loc_lead[i].tie_next) {
          loc_lead[i + dur].is_tied_cont = true;
        }
        i += dur;
      }
    }
    // 3. Costruisci TRACCIA 7: CHITARRA ACCOMPAGNAMENTO
    for (int i = 0; i < n; i++) {
      loc_rhy[i].count = poly[i].count;
      loc_rhy[i].duration = 1;
      loc_rhy[i].is_attack = true;
      snprintf(loc_rhy[i].chord_name, sizeof(loc_rhy[i].chord_name), "%s",
               loc_chords[i / 8]);
      for (int v = 0; v < poly[i].count; v++) {
        loc_rhy[i].midi[v] = poly[i].midi[v];
        loc_rhy[i].tab_string[v] = poly[i].tab_string[v];
        loc_rhy[i].tab_fret[v] = poly[i].tab_fret[v];
        midi_to_treble_8vb(poly[i].midi[v], &loc_rhy[i].staff_step[v],
                           &loc_rhy[i].sharp[v]);
      }
    }
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16, b_end = (b_start + 16 < n) ? (b_start + 16) : n;
      for (int i = b_start; i < b_end;) {
        int span = 1;
        while (i + span < b_end) {
          if (strcmp(loc_rhy[i + span].chord_name, loc_rhy[i].chord_name) != 0)
            break;
          if ((loc_rhy[i].count == 0) != (loc_rhy[i + span].count == 0))
            break;
          if (((i + span - b_start) % 4 == 0) && loc_rhy[i + span].count >= 2) {
            bool strum = false;
            for (int v = 0; v < poly[i + span].count; v++)
              if (poly[i + span].onset[v])
                strum = true;
            if (strum)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        loc_rhy[i].duration = dur;
        loc_rhy[i].is_attack = true;
        for (int d = 1; d < dur; d++) {
          loc_rhy[i + d].duration = 0;
          loc_rhy[i + d].is_attack = false;
        }
        i += dur;
      }
    }
  }
  free(poly);
  free(job->gtr_copy);
  free(job->slot_starts);
  free(job->slot_lens);
  GuitarDone *done = g_new0(GuitarDone, 1);
  done->gen = job->gen;
  done->num_slots = ok ? n : 0;
  done->out_lead = loc_lead;
  done->out_rhythm = loc_rhy;
  done->out_chords = loc_chords;
  done->num_half_bars = num_hb;
  g_free(job);
  g_idle_add_full(G_PRIORITY_HIGH_IDLE, on_gtr_done_ui, done, NULL);
  g_main_context_wakeup(NULL);
  return NULL;
}
void guitar_score_analyze(void) {
  int gen = ++gtr_analyze_gen;
  total_gtr_sixteenths = 0;
  memset(half_bar_chords, 0, sizeof(half_bar_chords));
  const float *gtr = stem_store_get_buffer(4);
  if (!gtr)
    gtr = stem_store_get_buffer(2);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!gtr || tot_frames == 0 || n_beats <= 0) {
    gtr_analyzing_flag = false;
    return;
  }
  GuitarJob *job = g_new0(GuitarJob, 1);
  job->gen = gen;
  job->tot_frames = tot_frames;
  job->gtr_copy = malloc(tot_frames * 2 * sizeof(float));
  job->slot_starts = malloc(MAX_GTR_SIXTEENTHS * sizeof(size_t));
  job->slot_lens = malloc(MAX_GTR_SIXTEENTHS * sizeof(size_t));
  if (!job->gtr_copy || !job->slot_starts || !job->slot_lens) {
    free(job->gtr_copy);
    free(job->slot_starts);
    free(job->slot_lens);
    g_free(job);
    return;
  }
  memcpy(job->gtr_copy, gtr, tot_frames * 2 * sizeof(float));
  int slots = 0;
  for (int b = 0; b < n_beats && slots + 4 <= MAX_GTR_SIXTEENTHS; b++) {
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
  gtr_analyzing_flag = true;
  g_thread_new("guitar-analyzer", gtr_worker_fn, job);
}
