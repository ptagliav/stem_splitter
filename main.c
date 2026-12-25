#include <onnxruntime_c_api.h>
#include <sndfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#endif

#define CHANNELS 2
#define STEMS 4
#define CHUNK 343980

const OrtApi *g_ort = NULL;

static void check(OrtStatus *st) {
  if (st) {
    fprintf(stderr, "[ONNX ERROR] %s\n", g_ort->GetErrorMessage(st));
    exit(1);
  }
}

int main(int argc, char **argv) {
  if (argc < 4) {
    fprintf(stderr, "Uso: %s <modello.onnx> <input> <out_dir>\n", argv[0]);
    return 1;
  }

#ifdef _WIN32
  _mkdir(argv[3]);
  const char *tmp_dir = getenv("TEMP");
  if (!tmp_dir)
    tmp_dir = ".";
#else
  char mk_cmd[1024];
  snprintf(mk_cmd, sizeof(mk_cmd), "mkdir -p \"%s\"", argv[3]);
  if (system(mk_cmd) != 0)
    return 1;
  const char *tmp_dir = "/tmp";
#endif

  char tmp_wav[512];
  snprintf(tmp_wav, sizeof(tmp_wav), "%s/stem_in_%d.wav", tmp_dir, getpid());
  char cmd[1536];
  snprintf(cmd, sizeof(cmd),
           "ffmpeg -y -v error -i \"%s\" -ar 44100 -ac 2 -c:a pcm_f32le \"%s\"",
           argv[2], tmp_wav);
  if (system(cmd) != 0) {
    fprintf(stderr, "[ERRORE] Decodifica ffmpeg fallita: %s\n", argv[2]);
    return 1;
  }

  SF_INFO info = {0};
  SNDFILE *in = sf_open(tmp_wav, SFM_READ, &info);
  if (!in || info.channels != CHANNELS) {
    unlink(tmp_wav);
    return 1;
  }

  g_ort = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  OrtEnv *env;
  check(g_ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "Demucs", &env));
  OrtSessionOptions *opts;
  check(g_ort->CreateSessionOptions(&opts));
  check(g_ort->SetIntraOpNumThreads(opts, 3));
  check(g_ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_BASIC));
  // Risparmio critico di RAM su Raspberry Pi: evita che l'arena trattenga
  // centinaia di MB
  check(g_ort->DisableCpuMemArena(opts));
  check(g_ort->DisableMemPattern(opts));

  OrtSession *sess;
#ifdef _WIN32
  wchar_t wmodel[1024];
  mbstowcs(wmodel, argv[1], 1024);
  check(g_ort->CreateSession(env, wmodel, opts, &sess));
#else
  check(g_ort->CreateSession(env, argv[1], opts, &sess));
#endif

  const char *names[STEMS] = {"drums.wav", "bass.wav", "other.wav",
                              "vocals.wav"};
  SNDFILE *outs[STEMS];
  SF_INFO out_info = {.samplerate = 44100,
                      .channels = CHANNELS,
                      .format = SF_FORMAT_WAV | SF_FORMAT_PCM_16};
  char path[768];
  for (int s = 0; s < STEMS; s++) {
    snprintf(path, sizeof(path), "%s/%s", argv[3], names[s]);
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

  const char *in_names[] = {"mix"}, *out_names[] = {"stems"};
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

    for (int s = 0; s < STEMS; s++) {
      float *L = out_data + s * 2 * CHUNK, *R = L + CHUNK;
      for (sf_count_t i = 0; i < read_frames; i++) {
        inter_out[i * 2] = L[i];
        inter_out[i * 2 + 1] = R[i];
      }
      sf_writef_float(outs[s], inter_out, read_frames);
    }
    g_ort->ReleaseValue(out_t);

    done_chunks++;
    printf("PROG %ld %ld\n", done_chunks, total_chunks);
    fflush(stdout);
  }

  for (int s = 0; s < STEMS; s++)
    sf_close(outs[s]);
  sf_close(in);
  unlink(tmp_wav);
  free(inter_in);
  free(planar_in);
  free(inter_out);
  g_ort->ReleaseValue(in_t);
  g_ort->ReleaseMemoryInfo(mem);
  g_ort->ReleaseSession(sess);
  g_ort->ReleaseSessionOptions(opts);
  g_ort->ReleaseEnv(env);
  return 0;
}
