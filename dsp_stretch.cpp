#include "dsp_stretch.h"
#ifdef __ANDROID__
#include <SoundTouch.h>
#else
#include <soundtouch/SoundTouch.h>
#endif

static soundtouch::SoundTouch st;

extern "C" {

void dsp_init(int samplerate, int channels) {
    st.setSampleRate(samplerate);
    st.setChannels(channels);
    st.setSetting(SETTING_USE_QUICKSEEK, 1); // Ottimizzato per CPU ARM
    st.setSetting(SETTING_USE_AA_FILTER, 1);
}

void dsp_set_tempo_pitch(float tempo_pct, float pitch_semitones) {
    st.setTempoChange(tempo_pct - 100.0f); // es. 100% -> 0%, 80% -> -20%
    st.setPitchSemiTones(pitch_semitones); // es. -6 .. +6 semitoni
}

void dsp_clear(void) {
    st.clear();
}

void dsp_put_samples(const float *interleaved, size_t frames) {
    st.putSamples(interleaved, frames);
}

size_t dsp_receive_samples(float *interleaved_out, size_t max_frames) {
    return st.receiveSamples(interleaved_out, max_frames);
}

}

