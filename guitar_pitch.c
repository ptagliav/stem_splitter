#include "guitar_pitch.h"
#include <math.h>
#include <onnxruntime_c_api.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <wchar.h>
#endif

static inline bool gp_ok(const OrtApi *ort, OrtStatus *st) {
  if (st != NULL) {
    ort->ReleaseStatus(st);
    return false;
  }
  return true;
}

static bool gp_file_exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f) {
    fclose(f);
    return true;
  }
  return false;
}

static bool find_basic_pitch_model(char *out_path, size_t max_len) {
  const char *candidates[4] = {
      "onnx_out/basic_pitch.onnx", "./basic_pitch.onnx",
      "/usr/local/share/stem_splitter/onnx_out/basic_pitch.onnx", NULL};
  for (int i = 0; candidates[i]; i++) {
    if (gp_file_exists(candidates[i])) {
      snprintf(out_path, max_len, "%s", candidates[i]);
      return true;
    }
  }
  const char *home = getenv("HOME");
  if (home) {
    snprintf(out_path, max_len,
             "%s/.local/share/stem_splitter/onnx_out/basic_pitch.onnx", home);
    if (gp_file_exists(out_path))
      return true;
    snprintf(out_path, max_len, "%s/c-projects/modelli-onnx/basic_pitch.onnx",
             home);
    if (gp_file_exists(out_path))
      return true;
  }
  return false;
}

static double calc_mono_rms(const float *buf, size_t start, size_t len) {
  if (!buf || len == 0)
    return 0.0;
  double sum = 0.0;
  for (size_t i = 0; i < len; i++) {
    double v = 0.5 * (buf[(start + i) * 2] + buf[(start + i) * 2 + 1]);
    sum += v * v;
  }
  return sqrt(sum / (double)len);
}

// Diteggiatura ergonomica su 6 corde: 0=E4(64), 1=B3(59), 2=G3(55), 3=D3(50),
// 4=A2(45), 5=E2(40)
static void assign_guitar_fingering(GuitarPolySlot *slot,
                                    double *hand_fret_pos) {
  static const int OPEN_MIDI[6] = {64, 59, 55, 50, 45, 40};
  if (slot->count <= 0)
    return;

  bool used_string[6] = {false};
  int valid_cnt = 0;
  int out_midi[GUITAR_MAX_VOICES];
  bool out_onset[GUITAR_MAX_VOICES];
  int out_str[GUITAR_MAX_VOICES];
  int out_fret[GUITAR_MAX_VOICES];

  // Assegna dal basso verso l'acuto (i=0 è la nota più grave -> corde 5..0)
  for (int i = 0; i < slot->count; i++) {
    int m = slot->midi[i];
    int best_s = -1;
    int best_f = -1;
    double best_cost = 1e9;

    for (int s = 5; s >= 0; s--) {
      if (used_string[s])
        continue;
      int f = m - OPEN_MIDI[s];
      if (f < 0 || f > 22)
        continue;

      // Corde a vuoto (f == 0) hanno bonus se la mano è in prima posizione (<=
      // 4)
      double cost = fabs((double)f - *hand_fret_pos);
      if (f == 0 && *hand_fret_pos <= 4.5)
        cost -= 1.5;
      // Se ci sono già note assegnate in questo accordo, penalizza aperture > 4
      // tasti
      for (int prev = 0; prev < valid_cnt; prev++) {
        if (out_fret[prev] > 0 && f > 0) {
          int span = abs(f - out_fret[prev]);
          if (span > 4)
            cost += 20.0 * (span - 4);
        }
      }
      if (cost < best_cost) {
        best_cost = cost;
        best_s = s;
        best_f = f;
      }
    }

    if (best_s >= 0) {
      used_string[best_s] = true;
      out_midi[valid_cnt] = m;
      out_onset[valid_cnt] = slot->onset[i];
      out_str[valid_cnt] = best_s;
      out_fret[valid_cnt] = best_f;
      valid_cnt++;
    }
  }

  slot->count = valid_cnt;
  double avg_f = 0.0;
  int fretted = 0;
  for (int i = 0; i < valid_cnt; i++) {
    slot->midi[i] = out_midi[i];
    slot->onset[i] = out_onset[i];
    slot->tab_string[i] = out_str[i];
    slot->tab_fret[i] = out_fret[i];
    if (out_fret[i] > 0) {
      avg_f += out_fret[i];
      fretted++;
    }
  }
  if (fretted > 0) {
    double target = avg_f / (double)fretted;
    *hand_fret_pos = 0.70 * (*hand_fret_pos) + 0.30 * target;
  }
}

bool guitar_pitch_analyze_song_onnx(const float *gtr_44k,
                                    size_t total_frames_44k,
                                    const size_t *slot_starts,
                                    const size_t *slot_lens, int num_slots,
                                    GuitarPolySlot *out_slots) {
  if (!gtr_44k || total_frames_44k < 4410 || num_slots <= 0 || !out_slots)
    return false;

  char model_path[1024];
  if (!find_basic_pitch_model(model_path, sizeof(model_path)))
    return false;

  const OrtApi *ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  if (!ort)
    return false;

  OrtEnv *env = NULL;
  if (!gp_ok(ort, ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "BasicPitchGuitar",
                                 &env)))
    return false;

  OrtSessionOptions *opts = NULL;
  if (!gp_ok(ort, ort->CreateSessionOptions(&opts))) {
    ort->ReleaseEnv(env);
    return false;
  }
  if (!gp_ok(ort, ort->SetIntraOpNumThreads(opts, 2)) ||
      !gp_ok(ort,
             ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_ALL)) ||
      !gp_ok(ort, ort->DisableCpuMemArena(opts)) ||
      !gp_ok(ort, ort->DisableMemPattern(opts))) {
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  OrtSession *sess = NULL;
#ifdef _WIN32
  wchar_t wmodel[1024];
  mbstowcs(wmodel, model_path, 1024);
  if (!gp_ok(ort, ort->CreateSession(env, wmodel, opts, &sess))) {
#else
  if (!gp_ok(ort, ort->CreateSession(env, model_path, opts, &sess))) {
#endif
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  // 1. Decima in RAM da 44.100 Hz stereo a 22.050 Hz mono normalizzato
  size_t len_22k = total_frames_44k / 2;
  float *wav_22k = malloc(len_22k * sizeof(float));
  if (!wav_22k) {
    ort->ReleaseSession(sess);
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  float max_amp = 1e-6f;
  for (size_t i = 0; i < len_22k; i++) {
    size_t idx0 = i * 2;
    size_t idx1 = (idx0 + 1 < total_frames_44k) ? (idx0 + 1) : idx0;
    float m0 = 0.5f * (gtr_44k[idx0 * 2] + gtr_44k[idx0 * 2 + 1]);
    float m1 = 0.5f * (gtr_44k[idx1 * 2] + gtr_44k[idx1 * 2 + 1]);
    float v = 0.5f * (m0 + m1);
    wav_22k[i] = v;
    if (fabsf(v) > max_amp)
      max_amp = fabsf(v);
  }
  float norm_gain = (max_amp > 0.01f) ? (0.85f / max_amp) : 1.0f;
  for (size_t i = 0; i < len_22k; i++) {
    wav_22k[i] *= norm_gain;
  }

  const size_t BP_WIN_SAMPLES = 43844;
  const int BP_WIN_FRAMES = 172;
  const int BP_HOP_SAMPLES = 256;
  const int BP_STEP_FRAMES = 150;
  const size_t BP_STEP_SAMPLES = (size_t)BP_STEP_FRAMES * BP_HOP_SAMPLES;

  const int MIN_GTR_MIDI = 40; // E2 (6a corda a vuoto)
  const int MAX_GTR_MIDI = 88; // E6 (24° tasto 1a corda)
  const int NUM_GTR_NOTES = MAX_GTR_MIDI - MIN_GTR_MIDI + 1;

  size_t max_bp_frames = (len_22k / BP_HOP_SAMPLES) + BP_WIN_FRAMES + 32;
  float *note_probs = calloc(max_bp_frames * NUM_GTR_NOTES, sizeof(float));
  float *onset_probs = calloc(max_bp_frames * NUM_GTR_NOTES, sizeof(float));
  float *win_buf = calloc(BP_WIN_SAMPLES, sizeof(float));

  OrtMemoryInfo *mem = NULL;
  OrtValue *in_tensor = NULL;
  int64_t in_shape[3] = {1, (int64_t)BP_WIN_SAMPLES, 1};

  if (!gp_ok(ort, ort->CreateCpuMemoryInfo(OrtDeviceAllocator,
                                           OrtMemTypeDefault, &mem)) ||
      !gp_ok(ort, ort->CreateTensorWithDataAsOrtValue(
                      mem, win_buf, BP_WIN_SAMPLES * sizeof(float), in_shape, 3,
                      ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in_tensor))) {
    if (in_tensor)
      ort->ReleaseValue(in_tensor);
    if (mem)
      ort->ReleaseMemoryInfo(mem);
    free(win_buf);
    free(onset_probs);
    free(note_probs);
    free(wav_22k);
    ort->ReleaseSession(sess);
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  const char *in_names[1] = {"serving_default_input_2:0"};
  const char *out_names[2] = {"StatefulPartitionedCall:2",
                              "StatefulPartitionedCall:1"};

  size_t offset = 0;
  size_t total_bp_frames = 0;
  bool run_ok = true;

  while (offset < len_22k) {
    memset(win_buf, 0, BP_WIN_SAMPLES * sizeof(float));
    size_t copy_n = (len_22k - offset < BP_WIN_SAMPLES) ? (len_22k - offset)
                                                        : BP_WIN_SAMPLES;
    memcpy(win_buf, wav_22k + offset, copy_n * sizeof(float));

    OrtValue *outs[2] = {NULL, NULL};
    if (!gp_ok(ort, ort->Run(sess, NULL, in_names,
                             (const OrtValue *const *)&in_tensor, 1, out_names,
                             2, outs))) {
      run_ok = false;
      break;
    }
    float *notes_data = NULL, *onsets_data = NULL;
    if (!gp_ok(ort, ort->GetTensorMutableData(outs[0], (void **)&notes_data)) ||
        !gp_ok(ort,
               ort->GetTensorMutableData(outs[1], (void **)&onsets_data))) {
      ort->ReleaseValue(outs[0]);
      ort->ReleaseValue(outs[1]);
      run_ok = false;
      break;
    }

    size_t base_frame = offset / BP_HOP_SAMPLES;
    int f_start = (offset == 0) ? 0 : 11;
    int f_end =
        (offset + copy_n >= len_22k) ? BP_WIN_FRAMES : (BP_WIN_FRAMES - 11);
    for (int f = f_start; f < f_end; f++) {
      size_t gf = base_frame + (size_t)f;
      if (gf >= max_bp_frames)
        break;
      if (gf + 1 > total_bp_frames)
        total_bp_frames = gf + 1;
      const float *src_n = notes_data + f * 88 + (MIN_GTR_MIDI - 21);
      const float *src_o = onsets_data + f * 88 + (MIN_GTR_MIDI - 21);
      float *dst_n = note_probs + gf * NUM_GTR_NOTES;
      float *dst_o = onset_probs + gf * NUM_GTR_NOTES;
      for (int k = 0; k < NUM_GTR_NOTES; k++) {
        dst_n[k] = src_n[k];
        dst_o[k] = src_o[k];
      }
    }
    ort->ReleaseValue(outs[0]);
    ort->ReleaseValue(outs[1]);
    if (offset + copy_n >= len_22k)
      break;
    offset += BP_STEP_SAMPLES;
  }

  if (!run_ok || total_bp_frames == 0) {
    ort->ReleaseValue(in_tensor);
    ort->ReleaseMemoryInfo(mem);
    ort->ReleaseSession(sess);
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    free(win_buf);
    free(onset_probs);
    free(note_probs);
    free(wav_22k);
    return false;
  }
  double *slot_rms = malloc((size_t)num_slots * sizeof(double));
  double peak_rms = 0.0;
  for (int i = 0; i < num_slots; i++) {
    slot_rms[i] = calc_mono_rms(gtr_44k, slot_starts[i], slot_lens[i]);
    if (slot_rms[i] > peak_rms)
      peak_rms = slot_rms[i];
  }
  double silence_thresh = (peak_rms * 0.09 < 0.010) ? 0.010 : (peak_rms * 0.09);
  const double BP_FPS = 22050.0 / (double)BP_HOP_SAMPLES;
  const float NOTE_THRESH = 0.36f;
  const float ONSET_THRESH = 0.46f;
  double hand_fret_pos = 3.0; // Posizione iniziale comoda sui primi tasti
  for (int i = 0; i < num_slots; i++) {
    memset(&out_slots[i], 0, sizeof(GuitarPolySlot));
    if (slot_rms[i] < silence_thresh)
      continue;
    double t_start = (double)slot_starts[i] / 44100.0;
    double t_end = (double)(slot_starts[i] + slot_lens[i]) / 44100.0;
    size_t f0 = (size_t)floor(t_start * BP_FPS);
    size_t f1 = (size_t)ceil(t_end * BP_FPS);
    if (f1 <= f0)
      f1 = f0 + 1;
    if (f0 >= total_bp_frames)
      continue;
    if (f1 > total_bp_frames)
      f1 = total_bp_frames;
    float scores[64] = {0};
    bool active[64] = {false};
    bool has_onset[64] = {false};
    for (int k = 0; k < NUM_GTR_NOTES; k++) {
      float sum_p = 0.0f, max_o = 0.0f;
      for (size_t f = f0; f < f1; f++) {
        float p = note_probs[f * NUM_GTR_NOTES + k];
        float o = onset_probs[f * NUM_GTR_NOTES + k];
        sum_p += p;
        if (o > max_o)
          max_o = o;
      }
      float avg_p = sum_p / (float)(f1 - f0);
      if (avg_p >= NOTE_THRESH || max_o >= ONSET_THRESH) {
        active[k] = true;
        scores[k] = avg_p + 0.30f * max_o;
        size_t chk0 = (f0 > 0) ? (f0 - 1) : 0;
        size_t chk1 = f0 + ((f1 - f0 + 1) / 2) + 1;
        if (chk1 > total_bp_frames)
          chk1 = total_bp_frames;
        float pk_o = 0.0f;
        for (size_t f = chk0; f < chk1; f++) {
          float o = onset_probs[f * NUM_GTR_NOTES + k];
          if (o > pk_o)
            pk_o = o;
        }
        has_onset[k] = (pk_o >= ONSET_THRESH);
      }
    }
    // Soppressione armonici fantasma (+12 semitoni deboli rispetto alla
    // fondamentale)
    for (int k = 12; k < NUM_GTR_NOTES; k++) {
      if (active[k] && active[k - 12] && !has_onset[k] &&
          scores[k] < scores[k - 12] * 0.72f) {
        active[k] = false;
      }
    }
    // Seleziona fino a 6 voci ordinate dal grave all'acuto
    int cand_k[64], n_cand = 0;
    for (int k = 0; k < NUM_GTR_NOTES; k++) {
      if (active[k])
        cand_k[n_cand++] = k;
    }
    while (n_cand > GUITAR_MAX_VOICES) {
      int worst = 0;
      for (int c = 1; c < n_cand; c++) {
        if (scores[cand_k[c]] < scores[cand_k[worst]])
          worst = c;
      }
      for (int c = worst; c + 1 < n_cand; c++)
        cand_k[c] = cand_k[c + 1];
      n_cand--;
    }
    out_slots[i].count = n_cand;
    for (int c = 0; c < n_cand; c++) {
      out_slots[i].midi[c] = MIN_GTR_MIDI + cand_k[c];
      out_slots[i].onset[c] = has_onset[cand_k[c]];
    }
    assign_guitar_fingering(&out_slots[i], &hand_fret_pos);
  }
  free(slot_rms);
  ort->ReleaseValue(in_tensor);
  ort->ReleaseMemoryInfo(mem);
  ort->ReleaseSession(sess);
  ort->ReleaseSessionOptions(opts);
  ort->ReleaseEnv(env);
  free(win_buf);
  free(onset_probs);
  free(note_probs);
  free(wav_22k);
  return true;
}
