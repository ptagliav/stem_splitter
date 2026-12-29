#include "bass_pitch.h"
#include <math.h>
#include <onnxruntime_c_api.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef _WIN32
#include <wchar.h>
#endif

static inline bool bp_ok(const OrtApi *ort, OrtStatus *st) {
  if (st != NULL) {
    ort->ReleaseStatus(st);
    return false;
  }
  return true;
}

double bass_calc_mono_rms(const float *buf, size_t start, size_t len) {
  if (!buf || len == 0)
    return 0.0;
  double sum = 0.0;
  for (size_t i = 0; i < len; i++) {
    double v = 0.5 * (buf[(start + i) * 2] + buf[(start + i) * 2 + 1]);
    sum += v * v;
  }
  return sqrt(sum / (double)len);
}

double bass_detect_midi_cont(const float *buf, size_t total_frames,
                             size_t slot_start, size_t slot_len) {
  size_t win_len = (slot_len < 3600) ? 3600 : slot_len;
  if (win_len > 4096)
    win_len = 4096;
  if (slot_start + win_len > total_frames) {
    if (total_frames <= slot_start + 1600)
      return -1.0;
    win_len = total_frames - slot_start;
  }
  if (win_len < 1600)
    return -1.0;

  double x[4096], mean = 0.0;
  for (size_t i = 0; i < win_len; i++) {
    x[i] = 0.5 * (buf[(slot_start + i) * 2] + buf[(slot_start + i) * 2 + 1]);
    mean += x[i];
  }
  mean /= (double)win_len;

  const double alpha = 0.030;
  double lp1 = 0.0, lp2 = 0.0;
  for (size_t i = 0; i < win_len; i++) {
    double s = x[i] - mean;
    lp1 += alpha * (s - lp1);
    lp2 += alpha * (lp1 - lp2);
    x[i] = lp2;
  }

  int min_tau = 44100 / 240, max_tau = 44100 / 38;
  size_t half = win_len / 2;
  if ((size_t)max_tau >= half)
    max_tau = (int)half - 1;
  if (max_tau <= min_tau)
    return -1.0;

  double cmndf[1200], running_sum = 0.0, global_min = 1.0;
  cmndf[0] = 1.0;
  for (int tau = 1; tau <= max_tau; tau++) {
    double d = 0.0;
    for (size_t j = 0; j < half; j++) {
      double delta = x[j] - x[j + tau];
      d += delta * delta;
    }
    running_sum += d;
    cmndf[tau] = (running_sum > 1e-12) ? (d * (double)tau / running_sum) : 1.0;
    if (tau >= min_tau && cmndf[tau] < global_min)
      global_min = cmndf[tau];
  }
  if (global_min > 0.35)
    return -1.0;

  int best_tau = -1;
  double limit = global_min * 1.18 + 0.02;
  if (limit > 0.35)
    limit = 0.35;
  for (int tau = max_tau - 1; tau > min_tau; tau--) {
    if (cmndf[tau] <= limit && cmndf[tau] <= cmndf[tau - 1] &&
        cmndf[tau] <= cmndf[tau + 1]) {
      best_tau = tau;
      break;
    }
  }
  if (best_tau <= 0)
    return -1.0;

  double exact_tau = (double)best_tau;
  if (best_tau > min_tau && best_tau < max_tau) {
    double s0 = cmndf[best_tau - 1], s1 = cmndf[best_tau],
           s2 = cmndf[best_tau + 1];
    double denom = 2.0 * (2.0 * s1 - s2 - s0);
    if (fabs(denom) > 1e-9)
      exact_tau += (s2 - s0) / denom;
  }
  return 69.0 + 12.0 * log2((44100.0 / exact_tau) / 440.0);
}

int bass_parse_key_root(const char *key_str, bool *is_minor) {
  if (!key_str || !*key_str)
    return -1;
  char s[32];
  snprintf(s, sizeof(s), "%s", key_str);

  int root = -1, len = 0;
  if (strncasecmp(s, "Sol#", 4) == 0 || strncasecmp(s, "Lab", 3) == 0) {
    root = 8;
    len = (s[3] == '#') ? 4 : 3;
  } else if (strncasecmp(s, "Do#", 3) == 0 || strncasecmp(s, "Reb", 3) == 0) {
    root = 1;
    len = 3;
  } else if (strncasecmp(s, "Re#", 3) == 0 || strncasecmp(s, "Mib", 3) == 0) {
    root = 3;
    len = 3;
  } else if (strncasecmp(s, "Fa#", 3) == 0 || strncasecmp(s, "Solb", 4) == 0) {
    root = 6;
    len = (s[2] == '#') ? 3 : 4;
  } else if (strncasecmp(s, "La#", 3) == 0 || strncasecmp(s, "Sib", 3) == 0) {
    root = 10;
    len = 3;
  } else if (strncasecmp(s, "Sol", 3) == 0) {
    root = 7;
    len = 3;
  } else if (strncasecmp(s, "Do", 2) == 0) {
    root = 0;
    len = 2;
  } else if (strncasecmp(s, "Re", 2) == 0) {
    root = 2;
    len = 2;
  } else if (strncasecmp(s, "Mi", 2) == 0) {
    root = 4;
    len = 2;
  } else if (strncasecmp(s, "Fa", 2) == 0) {
    root = 5;
    len = 2;
  } else if (strncasecmp(s, "La", 2) == 0) {
    root = 9;
    len = 2;
  } else if (strncasecmp(s, "Si", 2) == 0) {
    root = 11;
    len = 2;
  } else {
    static const char *NOTES[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                    "F#", "G",  "G#", "A",  "A#", "B"};
    char rb[4] = {0};
    rb[0] = s[0];
    if (s[1] == '#' || s[1] == 'b') {
      rb[1] = s[1];
      len = 2;
    } else {
      len = 1;
    }
    for (int i = 0; i < 12; i++)
      if (strcasecmp(rb, NOTES[i]) == 0) {
        root = i;
        break;
      }
  }
  if (root < 0)
    return -1;
  const char *rest = s + len;
  *is_minor = (strstr(rest, "Min") != NULL || strstr(rest, "min") != NULL ||
               strchr(rest, 'm') != NULL);
  return root;
}

static bool bp_file_exists(const char *path) {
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
    if (bp_file_exists(candidates[i])) {
      snprintf(out_path, max_len, "%s", candidates[i]);
      return true;
    }
  }
  const char *home = getenv("HOME");
  if (home) {
    snprintf(out_path, max_len,
             "%s/.local/share/stem_splitter/onnx_out/basic_pitch.onnx", home);
    if (bp_file_exists(out_path))
      return true;
    snprintf(out_path, max_len, "%s/c-projects/modelli-onnx/basic_pitch.onnx",
             home);
    if (bp_file_exists(out_path))
      return true;
  }
  return false;
}

bool bass_pitch_analyze_song_onnx(const float *bass_44k,
                                  size_t total_frames_44k,
                                  const size_t *slot_starts,
                                  const size_t *slot_lens, int num_slots,
                                  int *out_midi, bool *out_onset) {
  if (!bass_44k || total_frames_44k < 4410 || num_slots <= 0)
    return false;

  char model_path[1024];
  if (!find_basic_pitch_model(model_path, sizeof(model_path))) {
    return false;
  }

  const OrtApi *ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  if (!ort)
    return false;

  OrtEnv *env = NULL;
  if (!bp_ok(ort,
             ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "BasicPitch", &env)))
    return false;

  OrtSessionOptions *opts = NULL;
  if (!bp_ok(ort, ort->CreateSessionOptions(&opts))) {
    ort->ReleaseEnv(env);
    return false;
  }
  if (!bp_ok(ort, ort->SetIntraOpNumThreads(opts, 2)) ||
      !bp_ok(ort,
             ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_ALL)) ||
      !bp_ok(ort, ort->DisableCpuMemArena(opts)) ||
      !bp_ok(ort, ort->DisableMemPattern(opts))) {
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  OrtSession *sess = NULL;
#ifdef _WIN32
  wchar_t wmodel[1024];
  mbstowcs(wmodel, model_path, 1024);
  if (!bp_ok(ort, ort->CreateSession(env, wmodel, opts, &sess))) {
#else
  if (!bp_ok(ort, ort->CreateSession(env, model_path, opts, &sess))) {
#endif
    ort->ReleaseSessionOptions(opts);
    ort->ReleaseEnv(env);
    return false;
  }

  // 1. Decima in RAM da 44.100 Hz stereo a 22.050 Hz mono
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
    float m0 = 0.5f * (bass_44k[idx0 * 2] + bass_44k[idx0 * 2 + 1]);
    float m1 = 0.5f * (bass_44k[idx1 * 2] + bass_44k[idx1 * 2 + 1]);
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

  const int MIN_BASS_MIDI = 28;
  const int MAX_BASS_MIDI = 67;
  const int NUM_BASS_NOTES = MAX_BASS_MIDI - MIN_BASS_MIDI + 1;

  size_t max_bp_frames = (len_22k / BP_HOP_SAMPLES) + BP_WIN_FRAMES + 32;
  float *note_probs = calloc(max_bp_frames * NUM_BASS_NOTES, sizeof(float));
  float *onset_probs = calloc(max_bp_frames * NUM_BASS_NOTES, sizeof(float));
  float *win_buf = calloc(BP_WIN_SAMPLES, sizeof(float));

  OrtMemoryInfo *mem = NULL;
  OrtValue *in_tensor = NULL;
  int64_t in_shape[3] = {1, (int64_t)BP_WIN_SAMPLES, 1};

  if (!bp_ok(ort, ort->CreateCpuMemoryInfo(OrtDeviceAllocator,
                                           OrtMemTypeDefault, &mem)) ||
      !bp_ok(ort, ort->CreateTensorWithDataAsOrtValue(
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
    if (!bp_ok(ort, ort->Run(sess, NULL, in_names,
                             (const OrtValue *const *)&in_tensor, 1, out_names,
                             2, outs))) {
      run_ok = false;
      break;
    }
    float *notes_data = NULL, *onsets_data = NULL;
    if (!bp_ok(ort, ort->GetTensorMutableData(outs[0], (void **)&notes_data)) ||
        !bp_ok(ort,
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
      const float *src_n = notes_data + f * 88 + (MIN_BASS_MIDI - 21);
      const float *src_o = onsets_data + f * 88 + (MIN_BASS_MIDI - 21);
      float *dst_n = note_probs + gf * NUM_BASS_NOTES;
      float *dst_o = onset_probs + gf * NUM_BASS_NOTES;
      for (int k = 0; k < NUM_BASS_NOTES; k++) {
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
  // 2. Soglia RMS calibrata: taglia il bleed iniziale ma cattura ghost notes e
  // fade-out
  double *slot_rms = malloc((size_t)num_slots * sizeof(double));
  double peak_rms = 0.0;
  for (int i = 0; i < num_slots; i++) {
    slot_rms[i] = bass_calc_mono_rms(bass_44k, slot_starts[i], slot_lens[i]);
    if (slot_rms[i] > peak_rms)
      peak_rms = slot_rms[i];
  }
  double silence_thresh = (peak_rms * 0.11 < 0.012) ? 0.012 : (peak_rms * 0.11);
  // 3. Mappa le probabilità di Basic Pitch sui sedicesimi della partitura
  const double BP_FPS = 22050.0 / (double)BP_HOP_SAMPLES;
  const float BASE_NOTE_THRESH = 0.33f;
  const float ONSET_THRESH = 0.48f;
  for (int i = 0; i < num_slots; i++) {
    if (slot_rms[i] < silence_thresh) {
      out_midi[i] = -1;
      out_onset[i] = true;
      continue;
    }
    double t_start = (double)slot_starts[i] / 44100.0;
    double t_end = (double)(slot_starts[i] + slot_lens[i]) / 44100.0;
    size_t f0 = (size_t)floor(t_start * BP_FPS);
    size_t f1 = (size_t)ceil(t_end * BP_FPS);
    if (f1 <= f0)
      f1 = f0 + 1;
    if (f0 >= total_bp_frames) {
      out_midi[i] = -1;
      out_onset[i] = true;
      continue;
    }
    if (f1 > total_bp_frames)
      f1 = total_bp_frames;
    // Isteresi: se c'era già una nota attiva nello slot precedente, abbassa
    // leggermente la soglia di sustain
    float note_thresh = (i > 0 && out_midi[i - 1] >= 0)
                            ? (BASE_NOTE_THRESH * 0.80f)
                            : BASE_NOTE_THRESH;
    int best_k = -1;
    float best_score = 0.0f;
    for (int k = 0; k < NUM_BASS_NOTES; k++) {
      float sum_p = 0.0f, max_o = 0.0f;
      for (size_t f = f0; f < f1; f++) {
        float p = note_probs[f * NUM_BASS_NOTES + k];
        float o = onset_probs[f * NUM_BASS_NOTES + k];
        sum_p += p;
        if (o > max_o)
          max_o = o;
      }
      float avg_p = sum_p / (float)(f1 - f0);
      float reg_bias = (k <= 22) ? 1.08f : 0.88f;
      float score = (avg_p + 0.32f * max_o) * reg_bias;
      if ((avg_p >= note_thresh || max_o >= ONSET_THRESH) &&
          score > best_score) {
        best_score = score;
        best_k = k;
      }
    }
    if (best_k < 0) {
      out_midi[i] = -1;
      out_onset[i] = true;
    } else {
      out_midi[i] = MIN_BASS_MIDI + best_k;
      size_t check_start = (f0 > 0) ? (f0 - 1) : 0;
      size_t check_end = f0 + ((f1 - f0 + 1) / 2) + 1;
      if (check_end > total_bp_frames)
        check_end = total_bp_frames;
      float peak_onset = 0.0f;
      for (size_t f = check_start; f < check_end; f++) {
        float o = onset_probs[f * NUM_BASS_NOTES + best_k];
        if (o > peak_onset)
          peak_onset = o;
      }
      out_onset[i] = (peak_onset >= ONSET_THRESH);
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
