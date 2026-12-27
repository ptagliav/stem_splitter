#include "bass_pitch.h"
#include "bass_score.h"
#include "dialogs_ui.h"
#include "library.h"
#include "metro_gen.h"
#include "player.h"
#include "stem_store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SIXTEENTHS 16384
static BassNote notes[MAX_SIXTEENTHS];
static int total_sixteenths = 0;

int bass_score_get_total_sixteenths(void) { return total_sixteenths; }

BassNote bass_score_get_note(int idx) {
  BassNote empty = {-1, 0, false, -1, -1, "--", 0, false};
  return (idx >= 0 && idx < total_sixteenths) ? notes[idx] : empty;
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

void bass_score_analyze(void) {
  total_sixteenths = 0;
  const float *bass = stem_store_get_buffer(1);
  size_t tot_frames = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (!bass || tot_frames == 0 || n_beats <= 0)
    return;

  static size_t slot_starts[MAX_SIXTEENTHS];
  static size_t slot_lens[MAX_SIXTEENTHS];
  static int bp_midi[MAX_SIXTEENTHS];
  static bool bp_onset[MAX_SIXTEENTHS];
  static double full_rms[MAX_SIXTEENTHS];
  double peak_global = 0.0;

  for (int b = 0; b < n_beats && total_sixteenths + 4 <= MAX_SIXTEENTHS; b++) {
    size_t s = metro_get_beat_pos(b);
    size_t e = (b + 1 < n_beats) ? metro_get_beat_pos(b + 1) : tot_frames;
    if (e <= s)
      continue;
    size_t q = (e - s) / 4;

    for (int sub = 0; sub < 4; sub++) {
      size_t sub_start = s + (size_t)sub * q;
      size_t sub_len = (sub == 3) ? (e - sub_start) : q;
      int idx = total_sixteenths++;
      slot_starts[idx] = sub_start;
      slot_lens[idx] = sub_len;
      full_rms[idx] = bass_calc_mono_rms(bass, sub_start, sub_len);
      if (full_rms[idx] > peak_global)
        peak_global = full_rms[idx];
    }
  }

  double silence_thresh =
      (peak_global * 0.11 < 0.012) ? 0.012 : (peak_global * 0.11);

  bool used_onnx =
      bass_pitch_analyze_song_onnx(bass, tot_frames, slot_starts, slot_lens,
                                   total_sixteenths, bp_midi, bp_onset);

  if (used_onnx) {
    // 1. Mantieni il sustain sulle note lunghe: evita salti d'ottava (+-12) e
    // buchi di 1 sedicesimo senza attacco
    for (int i = 1; i < total_sixteenths; i++) {
      if (bp_midi[i - 1] >= 0 && !bp_onset[i]) {
        // Se Basic Pitch salta all'ottava armonica durante il decay di una nota
        // tenuta, mantieni la fondamentale
        if (abs(bp_midi[i] - bp_midi[i - 1]) == 12) {
          bp_midi[i] = bp_midi[i - 1];
        }
        // Se c'è un buco di 1 sedicesimo mentre la corda sta ancora vibrando
        // sopra soglia, estendi il sustain
        else if (bp_midi[i] < 0 && full_rms[i] >= silence_thresh * 0.85) {
          bp_midi[i] = bp_midi[i - 1];
        }
      }
    }

    for (int i = 0; i < total_sixteenths; i++) {
      fill_note_info(bp_midi[i], &notes[i]);
    }

    // 2. Raggruppa i sedicesimi tenuti in durate musicali fino a 4/4 (16), 3/4
    // (12), 2/4 (8)
    int total_bars = (total_sixteenths + 15) / 16;
    for (int bar = 0; bar < total_bars; bar++) {
      int b_start = bar * 16;
      int b_end =
          (b_start + 16 < total_sixteenths) ? (b_start + 16) : total_sixteenths;
      for (int i = b_start; i < b_end;) {
        int span = 1, cur = notes[i].midi;
        while (i + span < b_end && notes[i + span].midi == cur) {
          if (cur >= 0 && bp_onset[i + span]) {
            size_t s_prev = slot_starts[i + span - 1];
            size_t l_prev = slot_lens[i + span - 1];
            size_t s_cur = slot_starts[i + span];
            size_t l_cur = slot_lens[i + span];
            size_t seg = (l_cur > 1500) ? 1500 : (l_cur / 2);
            double tail_p =
                (l_prev > seg)
                    ? bass_calc_mono_rms(bass, s_prev + l_prev - seg, seg)
                    : bass_calc_mono_rms(bass, s_prev, l_prev);
            double atk_c = bass_calc_mono_rms(bass, s_cur, seg);
            // Spezza la nota lunga solo se c'è un reale nuovo attacco fisico
            // della corda
            if (atk_c > tail_p * 1.18)
              break;
          }
          span++;
        }
        int dur = pick_valid_duration(span, i - b_start);
        notes[i].duration = dur;
        notes[i].is_attack = true;
        for (int d = 1; d < dur; d++) {
          notes[i + d].duration = 0;
          notes[i + d].is_attack = false;
        }
        i += dur;
      }
    }
    return;
  }

  // Fallback classico (YIN) se onnx_out/basic_pitch.onnx non è presente
  int key_root = -1;
  bool key_minor = true;
  const char *folder = dialogs_get_active_folder();
  if (folder && *folder) {
    SongMeta m = {0};
    library_get_meta(folder, &m);
    key_root = bass_parse_key_root(m.key, &key_minor);
  }

  static double raw_midi[MAX_SIXTEENTHS], atk_rms[MAX_SIXTEENTHS],
      tail_rms[MAX_SIXTEENTHS];
  double yin_silence =
      (peak_global * 0.22 < 0.025) ? 0.025 : (peak_global * 0.22);

  for (int idx = 0; idx < total_sixteenths; idx++) {
    size_t sub_start = slot_starts[idx];
    size_t sub_len = slot_lens[idx];
    size_t seg = (sub_len > 1500) ? 1500 : (sub_len / 2);
    atk_rms[idx] = bass_calc_mono_rms(bass, sub_start, seg);
    tail_rms[idx] =
        (sub_len > seg)
            ? bass_calc_mono_rms(bass, sub_start + sub_len - seg, seg)
            : full_rms[idx];
    raw_midi[idx] = bass_detect_midi_cont(bass, tot_frames, sub_start, sub_len);
  }

  int pc_hist[12] = {0}, dominant_pc = 0;
  for (int i = 0; i < total_sixteenths; i++) {
    if (raw_midi[i] >= 0.0 && full_rms[i] >= yin_silence) {
      int m = (int)round(raw_midi[i]);
      pc_hist[((m % 12) + 12) % 12]++;
    }
  }
  for (int p = 1; p < 12; p++)
    if (pc_hist[p] > pc_hist[dominant_pc])
      dominant_pc = p;

  int best_shift = 0;
  if (key_root >= 0) {
    int diff = (key_root - dominant_pc + 12) % 12;
    if (diff == 1 || diff == 2)
      best_shift = diff;
    else if (diff == 11)
      best_shift = -1;
    else if (diff == 10)
      best_shift = -2;
  }

  for (int i = 0; i < total_sixteenths; i++) {
    if (raw_midi[i] < 0.0 || full_rms[i] < yin_silence) {
      fill_note_info(-1, &notes[i]);
    } else {
      int midi = (int)round(raw_midi[i]) + best_shift;
      if (key_root >= 0 && key_minor) {
        int pc = ((midi % 12) + 12) % 12;
        if (pc == (key_root + 11) % 12 || pc == (key_root + 6) % 12)
          midi += 1;
      }
      while (midi < 28)
        midi += 12;
      while (midi > 60)
        midi -= 12;
      fill_note_info(midi, &notes[i]);
    }
  }

  for (int i = 1; i < total_sixteenths; i++) {
    if (notes[i].midi >= 0 && notes[i - 1].midi >= 0) {
      bool reattack = (atk_rms[i] > tail_rms[i - 1] * 1.25 &&
                       atk_rms[i] > yin_silence * 1.2);
      if (abs(notes[i].midi - notes[i - 1].midi) == 1 && !reattack)
        notes[i] = notes[i - 1];
    }
  }

  int total_bars = (total_sixteenths + 15) / 16;
  for (int bar = 0; bar < total_bars; bar++) {
    int b_start = bar * 16, b_end = (b_start + 16 < total_sixteenths)
                                        ? (b_start + 16)
                                        : total_sixteenths;
    for (int i = b_start; i < b_end;) {
      int span = 1, cur = notes[i].midi;
      while (i + span < b_end && notes[i + span].midi == cur) {
        if (cur >= 0 && atk_rms[i + span] > tail_rms[i + span - 1] * 1.15 &&
            atk_rms[i + span] > yin_silence * 1.1)
          break;
        span++;
      }
      int dur = pick_valid_duration(span, i - b_start);
      notes[i].duration = dur;
      notes[i].is_attack = true;
      for (int d = 1; d < dur; d++) {
        notes[i + d].duration = 0;
        notes[i + d].is_attack = false;
      }
      i += dur;
    }
  }
}
