#include "proc_silent.h"
#ifndef __ANDROID__
#include "net_server.h"
#endif
#include <math.h>
#include <onnxruntime_c_api.h>
#include <sndfile.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <sys/stat.h>
void (*g_android_prog_cb)(long done, long total) = NULL;
#endif

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#define FFMPEG_BIN "ffmpeg.exe"
#else
#define FFMPEG_BIN "ffmpeg"
#endif

#define CHANNELS 2
#define MAX_STEMS 6
#define CHUNK 343980

const OrtApi *g_ort = NULL;

#ifdef __ANDROID__
#include <android/log.h>
static void check(OrtStatus *st) {
  if (st) {
    __android_log_print(ANDROID_LOG_ERROR, "StemSplitONNX", "[ONNX ERROR] %s", g_ort->GetErrorMessage(st));
    g_ort->ReleaseStatus(st);
  }
}
#else
static void check(OrtStatus *st) {
  if (st) {
    fprintf(stderr, "[ONNX ERROR] %s\n", g_ort->GetErrorMessage(st));
    exit(1);
  }
}
#endif

static bool file_exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f) {
    fclose(f);
    return true;
  }
  return false;
}

static void extract_beats_onnx(OrtEnv *env, OrtSessionOptions *opts,
                               OrtMemoryInfo *mem,
                               const char *demucs_model_path,
                               const char *wav44_path, const char *out_dir) {
  char model_dir[768] = ".";
  const char *slash1 = strrchr(demucs_model_path, '/');
  const char *slash2 = strrchr(demucs_model_path, '\\');
  const char *last_slash = (slash1 > slash2) ? slash1 : slash2;
  if (last_slash) {
    size_t len = (size_t)(last_slash - demucs_model_path);
    if (len >= sizeof(model_dir))
      len = sizeof(model_dir) - 1;
    memcpy(model_dir, demucs_model_path, len);
    model_dir[len] = '\0';
  }

  char logmel_path[1024], beat_path[1024];
  snprintf(logmel_path, sizeof(logmel_path), "%s/logmel.onnx", model_dir);
  snprintf(beat_path, sizeof(beat_path), "%s/beat_this_small0.onnx", model_dir);

  if (!file_exists(logmel_path) || !file_exists(beat_path)) {
    fprintf(stderr, "[BEATS] Modelli non trovati in: %s\n", model_dir);
    return;
  }

  SF_INFO info44 = {0};
  SNDFILE *in44 = sf_open(wav44_path, SFM_READ, &info44);
  if (!in44 || info44.frames <= 0 || info44.channels < 1) {
    if (in44)
      sf_close(in44);
    fprintf(stderr, "[BEATS] Impossibile leggere WAV 44.1kHz: %s\n",
            wav44_path);
    return;
  }

  sf_count_t total_22k = info44.frames / 2;
  float *mono_22k =
      malloc((size_t)(total_22k > 0 ? total_22k : 1) * sizeof(float));
  float *tmp_stereo = malloc(65536 * (size_t)info44.channels * sizeof(float));
  if (!mono_22k || !tmp_stereo) {
    free(mono_22k);
    free(tmp_stereo);
    sf_close(in44);
    return;
  }

  sf_count_t pos22 = 0, rd = 0;
  int ch = info44.channels;
  while ((rd = sf_readf_float(in44, tmp_stereo, 65536)) > 0) {
    for (sf_count_t i = 0; i + 1 < rd && pos22 < total_22k; i += 2) {
      float s0 = (ch >= 2)
                     ? 0.5f * (tmp_stereo[i * ch] + tmp_stereo[i * ch + 1])
                     : tmp_stereo[i * ch];
      float s1 =
          (ch >= 2)
              ? 0.5f * (tmp_stereo[(i + 1) * ch] + tmp_stereo[(i + 1) * ch + 1])
              : tmp_stereo[(i + 1) * ch];
      mono_22k[pos22++] = 0.5f * (s0 + s1);
    }
  }
  free(tmp_stereo);
  sf_close(in44);

  if (pos22 <= 2205) {
    free(mono_22k);
    return;
  }

  OrtSession *sess_mel = NULL, *sess_beat = NULL;
#ifdef _WIN32
  wchar_t wmel[1024], wbeat[1024];
  mbstowcs(wmel, logmel_path, 1024);
  mbstowcs(wbeat, beat_path, 1024);
  if (g_ort->CreateSession(env, wmel, opts, &sess_mel) != NULL ||
      g_ort->CreateSession(env, wbeat, opts, &sess_beat) != NULL) {
#else
  if (g_ort->CreateSession(env, logmel_path, opts, &sess_mel) != NULL ||
      g_ort->CreateSession(env, beat_path, opts, &sess_beat) != NULL) {
#endif
    fprintf(stderr, "[BEATS] Errore apertura sessioni ONNX\n");
    if (sess_mel)
      g_ort->ReleaseSession(sess_mel);
    if (sess_beat)
      g_ort->ReleaseSession(sess_beat);
    free(mono_22k);
    return;
  }

  OrtAllocator *alloc = NULL;
  check(g_ort->GetAllocatorWithDefaultOptions(&alloc));

  char *mel_in_name = NULL, *mel_out_name = NULL;
  char *beat_in_name = NULL, *beat_out_name0 = NULL, *beat_out_name1 = NULL;
  check(g_ort->SessionGetInputName(sess_mel, 0, alloc, &mel_in_name));
  check(g_ort->SessionGetOutputName(sess_mel, 0, alloc, &mel_out_name));
  check(g_ort->SessionGetInputName(sess_beat, 0, alloc, &beat_in_name));
  check(g_ort->SessionGetOutputName(sess_beat, 0, alloc, &beat_out_name0));
  check(g_ort->SessionGetOutputName(sess_beat, 1, alloc, &beat_out_name1));

  const sf_count_t WIN_SAMPLES = 22050 * 30;
  const sf_count_t STEP_SAMPLES = 22050 * 26;
  const double FPS = 50.0;

  size_t max_est_frames = (size_t)((double)pos22 / 22050.0 * FPS) + 2048;
  float *all_beat_logits = malloc(max_est_frames * sizeof(float));
  float *all_down_logits = malloc(max_est_frames * sizeof(float));
  for (size_t i = 0; i < max_est_frames; i++) {
    all_beat_logits[i] = -100.0f;
    all_down_logits[i] = -100.0f;
  }

  sf_count_t offset = 0;
  size_t total_valid_frames = 0;

  while (offset < pos22) {
    sf_count_t n =
        (pos22 - offset > WIN_SAMPLES) ? WIN_SAMPLES : (pos22 - offset);
    if (n < 2205)
      break;

    float *audio_buf = mono_22k + offset;
    int64_t wav_shape[2] = {1, (int64_t)n};
    OrtValue *wav_t = NULL;
    check(g_ort->CreateTensorWithDataAsOrtValue(
        mem, audio_buf, (size_t)n * sizeof(float), wav_shape, 2,
        ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &wav_t));

    const char *m_in[1] = {mel_in_name};
    const char *m_out[1] = {mel_out_name};
    OrtValue *mel_t = NULL;
    check(g_ort->Run(sess_mel, NULL, m_in, (const OrtValue *const *)&wav_t, 1,
                     m_out, 1, &mel_t));
    g_ort->ReleaseValue(wav_t);

    OrtTensorTypeAndShapeInfo *mel_info = NULL;
    check(g_ort->GetTensorTypeAndShape(mel_t, &mel_info));
    size_t mel_rank = 0;
    check(g_ort->GetDimensionsCount(mel_info, &mel_rank));
    int64_t mel_dims[4] = {0};
    check(g_ort->GetDimensions(mel_info, mel_dims, mel_rank));
    g_ort->ReleaseTensorTypeAndShapeInfo(mel_info);

    int64_t n_frames = (mel_rank == 2) ? mel_dims[0] : mel_dims[1];
    if (n_frames > 1500)
      n_frames = 1500;

    float *mel_raw = NULL;
    check(g_ort->GetTensorMutableData(mel_t, (void **)&mel_raw));
    int64_t beat_in_dims[3] = {1, n_frames, 128};
    OrtValue *mel_3d = NULL;
    check(g_ort->CreateTensorWithDataAsOrtValue(
        mem, mel_raw, (size_t)(n_frames * 128) * sizeof(float), beat_in_dims, 3,
        ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &mel_3d));

    const char *b_in[1] = {beat_in_name};
    const char *b_out[2] = {beat_out_name0, beat_out_name1};
    OrtValue *b_outs[2] = {NULL, NULL};
    check(g_ort->Run(sess_beat, NULL, b_in, (const OrtValue *const *)&mel_3d, 1,
                     b_out, 2, b_outs));
    g_ort->ReleaseValue(mel_3d);
    g_ort->ReleaseValue(mel_t);

    float *b_data = NULL, *d_data = NULL;
    check(g_ort->GetTensorMutableData(b_outs[0], (void **)&b_data));
    check(g_ort->GetTensorMutableData(b_outs[1], (void **)&d_data));

    size_t base_frame = (size_t)llround(((double)offset / 22050.0) * FPS);
    int64_t trim_start = (offset == 0) ? 0 : 10;
    int64_t trim_end = (offset + n >= pos22) ? n_frames : (n_frames - 10);

    for (int64_t f = trim_start; f < trim_end; f++) {
      size_t g_idx = base_frame + (size_t)f;
      if (g_idx < max_est_frames) {
        all_beat_logits[g_idx] = b_data[f];
        all_down_logits[g_idx] = d_data[f];
        if (g_idx + 1 > total_valid_frames)
          total_valid_frames = g_idx + 1;
      }
    }

    g_ort->ReleaseValue(b_outs[0]);
    g_ort->ReleaseValue(b_outs[1]);

    if (offset + n >= pos22)
      break;
    offset += STEP_SAMPLES;
  }

  char beats_file[768];
  snprintf(beats_file, sizeof(beats_file), "%s/beats.txt", out_dir);
  FILE *bf = fopen(beats_file, "w");
  if (bf) {
    bool *is_downbeat = calloc(total_valid_frames, sizeof(bool));
    size_t last_db = 0;
    bool has_db = false;
    for (size_t f = 3; f + 3 < total_valid_frames; f++) {
      float v = all_down_logits[f];
      if (v <= 0.0f)
        continue;
      bool is_max = true;
      for (int k = -3; k <= 3; k++) {
        if (k != 0 && all_down_logits[(long)f + k] > v) {
          is_max = false;
          break;
        }
      }
      if (is_max) {
        if (!has_db || (f - last_db) >= 25) {
          is_downbeat[f] = true;
          last_db = f;
          has_db = true;
        } else if (v > all_down_logits[last_db]) {
          is_downbeat[last_db] = false;
          is_downbeat[f] = true;
          last_db = f;
        }
      }
    }

    size_t last_b = 0;
    bool has_b = false;
    size_t *beat_frames = malloc(total_valid_frames * sizeof(size_t));
    double *beat_secs = malloc(total_valid_frames * sizeof(double));
    size_t n_beats = 0;

    for (size_t f = 3; f + 3 < total_valid_frames; f++) {
      float v = all_beat_logits[f];
      if (v <= 0.0f)
        continue;
      bool is_max = true;
      for (int k = -3; k <= 3; k++) {
        if (k != 0 && all_beat_logits[(long)f + k] > v) {
          is_max = false;
          break;
        }
      }
      if (is_max) {
        double ym1 = (double)all_beat_logits[f - 1];
        double y0 = (double)v;
        double yp1 = (double)all_beat_logits[f + 1];
        double denom = (ym1 - 2.0 * y0 + yp1);
        double delta = (fabs(denom) > 1e-6) ? (0.5 * (ym1 - yp1) / denom) : 0.0;
        if (delta < -0.5)
          delta = -0.5;
        if (delta > 0.5)
          delta = 0.5;
        double exact_sec = ((double)f + delta) / FPS;

        if (!has_b || (f - last_b) >= 12) {
          beat_frames[n_beats] = f;
          beat_secs[n_beats] = exact_sec;
          n_beats++;
          last_b = f;
          has_b = true;
        } else if (v > all_beat_logits[last_b]) {
          beat_frames[n_beats - 1] = f;
          beat_secs[n_beats - 1] = exact_sec;
          last_b = f;
        }
      }
    }

    for (size_t i = 0; i < n_beats; i++) {
      size_t f = beat_frames[i];
      int down = 0;
      for (int d = -3; d <= 3; d++) {
        long idx = (long)f + d;
        if (idx >= 0 && (size_t)idx < total_valid_frames && is_downbeat[idx]) {
          down = 1;
          break;
        }
      }
      fprintf(bf, "%.4f %d\n", beat_secs[i], down);
    }

    free(beat_secs);
    free(beat_frames);
    free(is_downbeat);
    fclose(bf);
    printf("Generato %s (%zu beat)\n", beats_file, n_beats);
  }
  free(mono_22k);
  free(all_beat_logits);
  free(all_down_logits);
  check(g_ort->AllocatorFree(alloc, mel_in_name));
  check(g_ort->AllocatorFree(alloc, mel_out_name));
  check(g_ort->AllocatorFree(alloc, beat_in_name));
  check(g_ort->AllocatorFree(alloc, beat_out_name0));
  check(g_ort->AllocatorFree(alloc, beat_out_name1));
  g_ort->ReleaseSession(sess_mel);
  g_ort->ReleaseSession(sess_beat);
}
static int run_beats_only(const char *model_arg, const char *song_dir,
                          const char *tmp_dir) {
  const char *stems[6] = {"drums.wav",  "bass.wav",   "other.wav",
                          "vocals.wav", "guitar.wav", "piano.wav"};
  char paths[6][1024];
  char *argv[32];
  int argc = 0;
  argv[argc++] = FFMPEG_BIN;
  argv[argc++] = "-y";
  argv[argc++] = "-v";
  argv[argc++] = "error";
  int found = 0;
  for (int i = 0; i < 6; i++) {
    snprintf(paths[i], sizeof(paths[i]), "%s/%s", song_dir, stems[i]);
    if (file_exists(paths[i])) {
      argv[argc++] = "-i";
      argv[argc++] = paths[i];
      found++;
    }
  }
  if (found == 0) {
    fprintf(stderr, "Nessuno stem trovato in: %s\n", song_dir);
    return 1;
  }
  char tmp_mix[512], filter_arg[64];
  snprintf(tmp_mix, sizeof(tmp_mix), "%s/stem_remix_%d.wav", tmp_dir, getpid());
  snprintf(filter_arg, sizeof(filter_arg), "amix=inputs=%d:normalize=0", found);
  argv[argc++] = "-filter_complex";
  argv[argc++] = filter_arg;
  argv[argc++] = tmp_mix;
  argv[argc] = NULL;
  int exit_code = -1;
  if (!proc_run_silent(argv, NULL, 0, &exit_code) || exit_code != 0) {
    fprintf(stderr, "Errore remix ffmpeg\n");
    return 1;
  }
  g_ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  OrtEnv *env;
  check(g_ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "BeatThis", &env));
  OrtSessionOptions *opts;
  check(g_ort->CreateSessionOptions(&opts));
#ifdef __ANDROID__
  check(g_ort->SetIntraOpNumThreads(opts, 2));
  check(g_ort->SetInterOpNumThreads(opts, 1));
  check(g_ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_BASIC));
  check(g_ort->AddSessionConfigEntry(opts, "session.use_device_allocator_for_initializers", "1"));
  check(g_ort->AddSessionConfigEntry(opts, "session.memory.enable_memory_arena_shrinkage", "cpu:0"));
  check(g_ort->AddSessionConfigEntry(opts, "session.set_denormal_as_zero", "1"));
  const char *xnn_keys[1] = {"intra_op_num_threads"};
  const char *xnn_vals[1] = {"2"};
  OrtStatus *xst = g_ort->SessionOptionsAppendExecutionProvider(opts, "XNNPACK", xnn_keys, xnn_vals, 1);
  if (xst) g_ort->ReleaseStatus(xst);
#else
  check(g_ort->SetIntraOpNumThreads(opts, 4));
  check(g_ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_BASIC));
#endif
  check(g_ort->DisableCpuMemArena(opts));
  check(g_ort->DisableMemPattern(opts));
  OrtMemoryInfo *mem;
  check(
      g_ort->CreateCpuMemoryInfo(OrtDeviceAllocator, OrtMemTypeDefault, &mem));
  extract_beats_onnx(env, opts, mem, model_arg, tmp_mix, song_dir);
  unlink(tmp_mix);
  g_ort->ReleaseMemoryInfo(mem);
  g_ort->ReleaseSessionOptions(opts);
  g_ort->ReleaseEnv(env);
  return 0;
}
#ifdef __ANDROID__
int stem_split_cli_main(int argc, char **argv) {
#else
int main(int argc, char **argv) {
#endif
#ifdef _WIN32
  const char *tmp_dir = getenv("TEMP");
  if (!tmp_dir)
    tmp_dir = ".";
#else
  const char *tmp_dir = "/tmp";
#endif
#ifndef __ANDROID__
  if (argc >= 2 && strcmp(argv[1], "--server") == 0) {
    return net_server_run_blocking(argc >= 3 ? atoi(argv[2]) : 8765);
  }
#endif
  if (argc >= 4 && strcmp(argv[1], "--beats-only") == 0) {
    return run_beats_only(argv[2], argv[3], tmp_dir);
  }
  if (argc < 4) {
    fprintf(stderr, "Uso: %s <modello.onnx> <input_audio> <out_dir>\n",
            argv[0]);
    fprintf(stderr, "     %s --beats-only <modello.onnx> <cartella_stems>\n",
            argv[0]);
    return 1;
  }
  const char *model_arg = argv[1];
  const char *input_arg = argv[2];
  const char *outdir_arg = argv[3];
#ifdef __ANDROID__
  mkdir(outdir_arg, 0755);
  char tmp_wav[512];
  snprintf(tmp_wav, sizeof(tmp_wav), "%s", input_arg);
#else
#ifdef _WIN32
  mkdir(outdir_arg);
#else
  char *mk_argv[] = {"mkdir", "-p", (char *)outdir_arg, NULL};
  int mk_exit = -1;
  if (!proc_run_silent(mk_argv, NULL, 0, &mk_exit) || mk_exit != 0)
    return 1;
#endif
  char tmp_wav[512];
  snprintf(tmp_wav, sizeof(tmp_wav), "%s/stem_in%d.wav", tmp_dir, getpid());
  char *ff_argv[] = {
      FFMPEG_BIN, "-y",  "-v", "error", "-i",        (char *)input_arg, "-ar",
      "44100",    "-ac", "2",  "-c:a",  "pcm_f32le", tmp_wav,           NULL};
  int ff_exit = -1;
  if (!proc_run_silent(ff_argv, NULL, 0, &ff_exit) || ff_exit != 0) {
    fprintf(stderr, "[ERRORE] Decodifica ffmpeg fallita: %s\n", input_arg);
    return 1;
  }
  #endif
  SF_INFO info = {0};
  SNDFILE *in = sf_open(tmp_wav, SFM_READ, &info);
  if (!in || info.channels != CHANNELS) {
  #ifndef __ANDROID__
  unlink(tmp_wav);
#endif
    return 1;
  }
  g_ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  OrtEnv *env;
  check(g_ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "Demucs", &env));
  OrtSessionOptions *opts;
  check(g_ort->CreateSessionOptions(&opts));
  check(g_ort->SetIntraOpNumThreads(opts, 4));
  check(g_ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_BASIC));
  check(g_ort->DisableCpuMemArena(opts));
  check(g_ort->DisableMemPattern(opts));
  OrtSession *sess;
#ifdef _WIN32
  wchar_t wmodel[1024];
  mbstowcs(wmodel, model_arg, 1024);
  check(g_ort->CreateSession(env, wmodel, opts, &sess));
#else
  check(g_ort->CreateSession(env, model_arg, opts, &sess));
#endif
  int num_stems = 4;
  OrtTypeInfo *out_type_info = NULL;
  if (g_ort->SessionGetOutputTypeInfo(sess, 0, &out_type_info) == NULL &&
      out_type_info) {
    const OrtTensorTypeAndShapeInfo *tensor_info = NULL;
    if (g_ort->CastTypeInfoToTensorInfo(out_type_info, &tensor_info) == NULL &&
        tensor_info) {
      int64_t out_dims[4] = {0, 0, 0, 0};
      if (g_ort->GetDimensions(tensor_info, out_dims, 4) == NULL) {
        if (out_dims[1] == 6) {
          num_stems = 6;
        }
      }
    }
    g_ort->ReleaseTypeInfo(out_type_info);
  }
  const char *names[MAX_STEMS] = {"drums.wav",  "bass.wav",   "other.wav",
                                  "vocals.wav", "guitar.wav", "piano.wav"};
  SNDFILE *outs[MAX_STEMS] = {NULL};
  SF_INFO out_info = {.samplerate = 44100,
                      .channels = CHANNELS,
                      .format = SF_FORMAT_WAV | SF_FORMAT_PCM_16};
  char path[768];
  for (int s = 0; s < num_stems; s++) {
    snprintf(path, sizeof(path), "%s/%s", outdir_arg, names[s]);
    outs[s] = sf_open(path, SFM_WRITE, &out_info);
    if (!outs[s])
      return 1;
  }
  float *inter_in = malloc(CHUNK * CHANNELS * sizeof(float));
  float *planar_in = calloc(CHANNELS * CHUNK, sizeof(float));
  float *inter_out = malloc(CHUNK * CHANNELS * sizeof(float));
  OrtMemoryInfo *mem;
  check(
      g_ort->CreateCpuMemoryInfo(OrtDeviceAllocator, OrtMemTypeDefault, &mem));
  int64_t shape[3] = {1, CHANNELS, CHUNK};
  OrtValue *in_t = NULL;
  check(g_ort->CreateTensorWithDataAsOrtValue(
      mem, planar_in, CHANNELS * CHUNK * sizeof(float), shape, 3,
      ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in_t));
  const char *in_names[1] = {"mix"};
  const char *out_names[1] = {"stems"};
  sf_count_t read_frames;
  long total_chunks = (info.frames + CHUNK - 1) / CHUNK;
  long done_chunks = 0;
  printf("PROG 0 %ld\n", total_chunks);
  fflush(stdout);
  while ((read_frames = sf_readf_float(in, inter_in, CHUNK)) > 0) {
    memset(planar_in, 0, CHANNELS * CHUNK * sizeof(float));
    for (sf_count_t i = 0; i < read_frames; i++) {
      planar_in[i] = inter_in[i * 2];
      planar_in[CHUNK + i] = inter_in[i * 2 + 1];
    }
    OrtValue *out_t = NULL;
    check(g_ort->Run(sess, NULL, in_names, (const OrtValue *const *)&in_t, 1,
                     out_names, 1, &out_t));
    float *out_data;
    check(g_ort->GetTensorMutableData(out_t, (void **)&out_data));
    for (int s = 0; s < num_stems; s++) {
      float *L = out_data + s * 2 * CHUNK, *R = L + CHUNK;
      for (sf_count_t i = 0; i < read_frames; i++) {
        inter_out[i * 2] = L[i];
        inter_out[i * 2 + 1] = R[i];
      }
      sf_writef_float(outs[s], inter_out, read_frames);
    }
    g_ort->ReleaseValue(out_t);
    done_chunks++;
#ifdef __ANDROID__
    if (g_android_prog_cb) g_android_prog_cb(done_chunks, total_chunks);
#endif
    printf("PROG %ld %ld\n", done_chunks, total_chunks);
    fflush(stdout);
  }
  for (int s = 0; s < num_stems; s++)
    sf_close(outs[s]);
  sf_close(in);
  free(inter_in);
  free(planar_in);
  free(inter_out);
  g_ort->ReleaseValue(in_t);
  g_ort->ReleaseSession(sess);
  extract_beats_onnx(env, opts, mem, model_arg, tmp_wav, outdir_arg);
#ifndef __ANDROID__
  unlink(tmp_wav);
#endif
  g_ort->ReleaseMemoryInfo(mem);
  g_ort->ReleaseSessionOptions(opts);
  g_ort->ReleaseEnv(env);
  return 0;
}
