#include "piano_pitch.h"
#include <math.h>
#include <onnxruntime_c_api.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <wchar.h>
#endif

static inline bool pp_ok(const OrtApi *ort, OrtStatus *st) {
  if (st != NULL) {
    ort->ReleaseStatus(st);
    return false;
  }
  return true;
}

static bool pp_file_exists(const char *path) {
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
    if (pp_file_exists(candidates[i])) {
      snprintf(out_path, max_len, "%s", candidates[i]);
      return true;
    }
  }
  const char *home = getenv("HOME");
  if (home) {
    snprintf(out_path, max_len,
             "%s/.local/share/stem_splitter/onnx_out/basic_pitch.onnx", home);
    if (pp_file_exists(out_path))
      return true;
    snprintf(out_path, max_len, "%s/c-projects/modelli-onnx/basic_pitch.onnx",
             home);
    if (pp_file_exists(out_path))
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

bool piano_pitch_analyze_song_onnx(const float *piano_44k,
                                   size_t total_frames_44k,
                                   const size_t *slot_starts,
                                   const size_t *slot_lens, int num_slots,
                                   PianoPolySlot *out_slots) {
  if (!piano_44k || total_frames_44k < 4410 || num_slots <= 0 || !out_slots)
    return false;

  char model_path[1024];
  if (!find_basic_pitch_model(model_path, sizeof(model_path)))
    return false;

  const OrtApi *ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  if (!ort)
    return false;

  OrtEnv *env = NULL;
  if (!pp_ok(ort, ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "BasicPitchPiano",
                                 &env)))
    return false;

  OrtSessionOptions *opts = NULL;
  if (!pp_ok(ort, ort->CreateSessionOptions(&opts))) {
    ort->ReleaseEnv(env);
    return false;
  }
  if (!pp_ok(ort, ort->SetIntraOpNumThreads(opts, 2)) ||
      !pp_ok(ort,
             ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_ALL)) ||
      !pp_ok(ort, ort->DisableCpuMemArena(opts)) ||
      !pp_ok(ort, ort->DisableMemPattern(opts))) {
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  OrtSession *sess = NULL;
#ifdef _WIN32
  wchar_t wmodel[1024];
  mbstowcs(wmodel, model_path, 1024);
  if (!pp_ok(ort, ort->CreateSession(env, wmodel, opts, &sess))) {
#else
  if (!pp_ok(ort, ort->CreateSession(env, model_path, opts, &sess))) {
#endif
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  // 1. Decima da 44.100 Hz stereo a 22.050 Hz mono normalizzato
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
    float m0 = 0.5f * (piano_44k[idx0 * 2] + piano_44k[idx0 * 2 + 1]);
    float m1 = 0.5f * (piano_44k[idx1 * 2] + piano_44k[idx1 * 2 + 1]);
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

  // Estensione completa pianoforte 88 tasti: A0 (21) .. C8 (108)
  const int MIN_PIANO_MIDI = 21;
  const int NUM_PIANO_NOTES = 88;

  size_t max_bp_frames = (len_22k / BP_HOP_SAMPLES) + BP_WIN_FRAMES + 32;
  float *note_probs = calloc(max_bp_frames * NUM_PIANO_NOTES, sizeof(float));
  float *onset_probs = calloc(max_bp_frames * NUM_PIANO_NOTES, sizeof(float));
  float *win_buf = calloc(BP_WIN_SAMPLES, sizeof(float));

  OrtMemoryInfo *mem = NULL;
  OrtValue *in_tensor = NULL;
  int64_t in_shape[3] = {1, (int64_t)BP_WIN_SAMPLES, 1};

  if (!pp_ok(ort, ort->CreateCpuMemoryInfo(OrtDeviceAllocator,
                                           OrtMemTypeDefault, &mem)) ||
      !pp_ok(ort, ort->CreateTensorWithDataAsOrtValue(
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
    if (!pp_ok(ort, ort->Run(sess, NULL, in_names,
                             (const OrtValue *const *)&in_tensor, 1, out_names,
                             2, outs))) {
      run_ok = false;
      break;
    }
    float *notes_data = NULL, *onsets_data = NULL;
    if (!pp_ok(ort, ort->GetTensorMutableData(outs[0], (void **)&notes_data)) ||
        !pp_ok(ort,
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
      const float *src_n = notes_data + f * 88;
      const float *src_o = onsets_data + f * 88;
      float *dst_n = note_probs + gf * NUM_PIANO_NOTES;
      float *dst_o = onset_probs + gf * NUM_PIANO_NOTES;
      memcpy(dst_n, src_n, NUM_PIANO_NOTES * sizeof(float));
      memcpy(dst_o, src_o, NUM_PIANO_NOTES * sizeof(float));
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
    slot_rms[i] = calc_mono_rms(piano_44k, slot_starts[i], slot_lens[i]);
    if (slot_rms[i] > peak_rms)
      peak_rms = slot_rms[i];
  }
  double silence_thresh = (peak_rms * 0.08 < 0.009) ? 0.009 : (peak_rms * 0.08);
  const double BP_FPS = 22050.0 / (double)BP_HOP_SAMPLES;
  const float NOTE_THRESH = 0.35f;
  const float ONSET_THRESH = 0.45f;

  for (int i = 0; i < num_slots; i++) {
    memset(&out_slots[i], 0, sizeof(PianoPolySlot));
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

    float scores[88] = {0};
    bool active[88] = {false};
    bool has_onset[88] = {false};

    for (int k = 0; k < NUM_PIANO_NOTES; k++) {
      float sum_p = 0.0f, max_o = 0.0f;
      for (size_t f = f0; f < f1; f++) {
        float p = note_probs[f * NUM_PIANO_NOTES + k];
        float o = onset_probs[f * NUM_PIANO_NOTES + k];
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
          float o = onset_probs[f * NUM_PIANO_NOTES + k];
          if (o > pk_o)
            pk_o = o;
        }
        has_onset[k] = (pk_o >= ONSET_THRESH);
      }
    }

    // Soppressione armonici fantasma (+12 semitoni deboli senza attacco
    // proprio)
    for (int k = 12; k < NUM_PIANO_NOTES; k++) {
      if (active[k] && active[k - 12] && !has_onset[k] &&
          scores[k] < scores[k - 12] * 0.70f) {
        active[k] = false;
      }
    }
    int cand_k[88], n_cand = 0;
    for (int k = 0; k < NUM_PIANO_NOTES; k++) {
      if (active[k])
        cand_k[n_cand++] = k;
    }
    // Mantieni fino a PIANO_MAX_VOICES (8) note ordinate dal grave all'acuto
    while (n_cand > PIANO_MAX_VOICES) {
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
      out_slots[i].midi[c] = MIN_PIANO_MIDI + cand_k[c];
      out_slots[i].onset[c] = has_onset[cand_k[c]];
    }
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
