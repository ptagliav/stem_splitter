#define MINIAUDIO_IMPLEMENTATION
#include "analyzer.h"
#include "dsp_stretch.h"
#include "metro_gen.h"
#include "miniaudio.h"
#include "player.h"
#include "stem_store.h"
#include <stdatomic.h>
#include <string.h>

#define SAMPLE_RATE 44100
#define FIFO_CAP 16384

static ma_device g_dev;
static bool g_dev_init = false;

static atomic_size_t total_frames = 0, pos = 0;
static atomic_bool playing = false, loop_en = false, dsp_dirty = true,
                   dsp_clr = false;
static _Atomic double loop_s = 0.0, loop_e = 1.0;
static _Atomic float cur_tempo = 100.0f, cur_pitch = 0.0f;
static _Atomic float master_gain = 1.0f;
static _Atomic(const char *) cur_chord = "--";

static float g_fifo[FIFO_CAP * CHANNELS];
static size_t g_fifo_r = 0, g_fifo_w = 0, g_fifo_len = 0;
static float g_harm[8192 * CHANNELS] = {0};
static size_t g_h_fill = 0;
static int g_last_half_bar = -1;

static void fill_dsp_fifo(size_t needed_frames) {
  float mix[1024 * CHANNELS], out[2048 * CHANNELS];
  while (g_fifo_len < needed_frames) {
    stem_store_lock();
    size_t tot = atomic_load(&total_frames), p = atomic_load(&pos);
    bool lp = atomic_load(&loop_en);
    size_t fs = (size_t)(atomic_load(&loop_s) * tot),
           fe = (size_t)(atomic_load(&loop_e) * tot);
    if (fe <= fs || fe > tot)
      fe = tot;

    if (!atomic_load(&playing) || tot == 0 || p >= tot || (lp && p >= fe)) {
      if (tot > 0 && (p >= tot || (lp && p >= fe))) {
        if (!lp) {
          atomic_store(&playing, false);
          atomic_store(&pos, 0);
        } else {
          atomic_store(&pos, fs);
        }
        dsp_clear();
      }
      stem_store_reset_peaks();
      atomic_store(&cur_chord, "--");
      g_h_fill = 0;
      g_last_half_bar = -1;
      stem_store_unlock();
      if (!lp || !atomic_load(&playing))
        break;
      continue;
    }

    if (atomic_exchange(&dsp_dirty, false)) {
      dsp_set_tempo_pitch(atomic_load(&cur_tempo), atomic_load(&cur_pitch));
    }

    size_t lim = lp ? fe : tot;
    size_t n = (lim - p < 1024) ? (lim - p) : 1024;
    float *h_ptr =
        (g_h_fill + n <= 8192) ? (g_harm + g_h_fill * CHANNELS) : NULL;
    stem_store_mix_block(p, n, mix, h_ptr);
    if (h_ptr)
      g_h_fill += n;

    int half_bar = metro_get_beat_index(p) / 2;
    if (half_bar != g_last_half_bar && g_h_fill >= 2048) {
      atomic_store(&cur_chord, analyzer_detect_chord(g_harm, g_h_fill));
      g_h_fill = 0;
      g_last_half_bar = half_bar;
    } else if (g_last_half_bar == -1) {
      g_last_half_bar = half_bar;
    }

    atomic_fetch_add(&pos, n);
    stem_store_unlock();

    dsp_put_samples(mix, n);
    size_t r;
    while ((r = dsp_receive_samples(out, 2048)) > 0) {
      for (size_t i = 0; i < r && g_fifo_len < FIFO_CAP; i++) {
        for (int c = 0; c < CHANNELS; c++) {
          g_fifo[g_fifo_w * CHANNELS + c] = out[i * CHANNELS + c];
        }
        g_fifo_w = (g_fifo_w + 1) % FIFO_CAP;
        g_fifo_len++;
      }
    }
  }
}

static void data_callback(ma_device *pDevice, void *pOutput, const void *pInput,
                          ma_uint32 frameCount) {
  (void)pDevice;
  (void)pInput;
  float *out = (float *)pOutput;

  if (atomic_exchange(&dsp_clr, false)) {
    dsp_clear();
    g_fifo_r = g_fifo_w = g_fifo_len = 0;
    g_h_fill = 0;
    g_last_half_bar = -1;
  }

  if (!atomic_load(&playing)) {
    stem_store_lock();
    stem_store_reset_peaks();
    stem_store_unlock();
    atomic_store(&cur_chord, "--");
    memset(out, 0, frameCount * CHANNELS * sizeof(float));
    return;
  }

  fill_dsp_fifo(frameCount);

  float mg = atomic_load(&master_gain);
  ma_uint32 copied = 0;
  while (copied < frameCount && g_fifo_len > 0) {
    for (int c = 0; c < CHANNELS; c++) {
      float sample = g_fifo[g_fifo_r * CHANNELS + c] * mg;
      if (sample > 1.0f)
        sample = 1.0f;
      else if (sample < -1.0f)
        sample = -1.0f;
      out[copied * CHANNELS + c] = sample;
    }
    g_fifo_r = (g_fifo_r + 1) % FIFO_CAP;
    g_fifo_len--;
    copied++;
  }
  if (copied < frameCount) {
    memset(out + copied * CHANNELS, 0,
           (frameCount - copied) * CHANNELS * sizeof(float));
  }
}

void player_init(void) {
  dsp_init(SAMPLE_RATE, CHANNELS);
  ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
  cfg.playback.format = ma_format_f32;
  cfg.playback.channels = CHANNELS;
  cfg.sampleRate = SAMPLE_RATE;
  cfg.dataCallback = data_callback;

  if (ma_device_init(NULL, &cfg, &g_dev) == MA_SUCCESS) {
    g_dev_init = true;
    ma_device_start(&g_dev);
  }
}

void player_unload(void) {
  atomic_store(&playing, false);
  atomic_store(&total_frames, 0);
  atomic_store(&pos, 0);
  atomic_store(&loop_s, 0.0);
  atomic_store(&loop_e, 1.0);
  atomic_store(&cur_chord, "--");
  atomic_store(&dsp_clr, true);
  stem_store_clear();
}

bool player_load_dir(const char *dir) {
  player_unload();
  size_t f = 0;
  if (!stem_store_load(dir, &f))
    return false;
  atomic_store(&total_frames, f);
  return true;
}

void player_play(void) {
  if (atomic_load(&total_frames) == 0)
    return;
  if (atomic_load(&loop_en) && (player_get_progress() < atomic_load(&loop_s) ||
                                player_get_progress() >= atomic_load(&loop_e)))
    player_seek(atomic_load(&loop_s));
  atomic_store(&playing, true);
}

void player_pause(void) { atomic_store(&playing, false); }
void player_stop(void) {
  atomic_store(&playing, false);
  player_rewind();
}
void player_rewind(void) {
  atomic_store(&pos,
               (size_t)(atomic_load(&loop_s) * atomic_load(&total_frames)));
  atomic_store(&dsp_clr, true);
}
void player_set_loop(bool e) {
  atomic_store(&loop_en, e);
  if (e && (player_get_progress() < atomic_load(&loop_s) ||
            player_get_progress() >= atomic_load(&loop_e)))
    player_seek(atomic_load(&loop_s));
}
void player_set_loop_bounds(double s, double e) {
  if (s < 0.0)
    s = 0.0;
  if (e > 1.0)
    e = 1.0;
  if (s > e) {
    double tmp = s;
    s = e;
    e = tmp;
  }
  if (e - s >= 0.005) {
    atomic_store(&loop_s, s);
    atomic_store(&loop_e, e);
    if (atomic_load(&loop_en)) {
      double cur = player_get_progress();
      if (cur < s || cur > e)
        player_seek(s);
    }
  }
}
void player_set_tempo(float t) {
  atomic_store(&cur_tempo, t);
  atomic_store(&dsp_dirty, true);
}
void player_set_pitch(float p) {
  atomic_store(&cur_pitch, p);
  atomic_store(&dsp_dirty, true);
}
void player_set_master_gain(float g) {
  if (g < 0.0f)
    g = 0.0f;
  if (g > 1.5f)
    g = 1.5f;
  atomic_store(&master_gain, g);
}
float player_get_master_gain(void) { return atomic_load(&master_gain); }

void player_skip(double sec) {
  long nx = (long)atomic_load(&pos) + (long)(sec * SAMPLE_RATE);
  size_t t = atomic_load(&total_frames);
  if (t) {
    atomic_store(&pos, nx < 0 ? 0 : ((size_t)nx >= t ? t - 1 : (size_t)nx));
    atomic_store(&dsp_clr, true);
  }
}
void player_seek(double f) {
  size_t t = atomic_load(&total_frames);
  atomic_store(&pos, (size_t)((f < 0 ? 0 : (f > 1 ? 1 : f)) * t));
  atomic_store(&dsp_clr, true);
}

void player_set_gain(int s, float g) { stem_store_set_gain(s, g); }
void player_set_mute(int s, bool m) { stem_store_set_mute(s, m); }
void player_set_solo(int s, bool so) { stem_store_set_solo(s, so); }
float player_get_gain(int s) { return stem_store_get_gain(s); }
bool player_get_mute(int s) { return stem_store_get_mute(s); }
bool player_get_solo(int s) { return stem_store_get_solo(s); }
bool player_get_loop(void) { return atomic_load(&loop_en); }
double player_get_loop_start(void) { return atomic_load(&loop_s); }
double player_get_loop_end(void) { return atomic_load(&loop_e); }
float player_get_tempo(void) { return atomic_load(&cur_tempo); }
float player_get_pitch(void) { return atomic_load(&cur_pitch); }
float player_get_peak(int s) { return stem_store_get_peak(s); }
float player_get_wave_peak(int s, int b) {
  return stem_store_get_wave_peak(s, b);
}
const char *player_get_chord(void) { return atomic_load(&cur_chord); }
double player_get_duration(void) {
  return (double)atomic_load(&total_frames) / SAMPLE_RATE;
}
double player_get_progress(void) {
  size_t t = atomic_load(&total_frames);
  return t ? (double)atomic_load(&pos) / t : 0.0;
}
size_t player_get_total_frames(void) { return atomic_load(&total_frames); }
const float *player_get_stem_buffer(int s) { return stem_store_get_buffer(s); }
