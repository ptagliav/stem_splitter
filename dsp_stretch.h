#ifndef DSP_STRETCH_H
#define DSP_STRETCH_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void dsp_init(int samplerate, int channels);
void dsp_set_tempo_pitch(float tempo_pct, float pitch_semitones);
void dsp_clear(void);
void dsp_put_samples(const float *interleaved, size_t frames);
size_t dsp_receive_samples(float *interleaved_out, size_t max_frames);

#ifdef __cplusplus
}
#endif

#endif

