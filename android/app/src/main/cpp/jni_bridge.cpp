#include <jni.h>
#include <string>
#include <vector>
#include <android/log.h>

extern "C" {
#include "player.h"
}

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "StemSplitNative", __VA_ARGS__)

extern "C" {

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_init(JNIEnv *, jobject) {
    player_init();
    LOGI("player_init() eseguito con successo");
}

JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_loadDir(JNIEnv *env, jobject, jstring jDirPath) {
    const char *path = env->GetStringUTFChars(jDirPath, nullptr);
    bool ok = player_load_dir(path);
    env->ReleaseStringUTFChars(jDirPath, path);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_unload(JNIEnv *, jobject) {
    player_unload();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_play(JNIEnv *, jobject) {
    player_play();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_pause(JNIEnv *, jobject) {
    player_pause();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_stop(JNIEnv *, jobject) {
    player_stop();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_rewind(JNIEnv *, jobject) {
    player_rewind();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_skip(JNIEnv *, jobject, jdouble seconds) {
    player_skip(seconds);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setGain(JNIEnv *, jobject, jint stem, jfloat gain) {
    player_set_gain(stem, gain);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setMute(JNIEnv *, jobject, jint stem, jboolean mute) {
    player_set_mute(stem, mute == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setSolo(JNIEnv *, jobject, jint stem, jboolean solo) {
    player_set_solo(stem, solo == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setMasterGain(JNIEnv *, jobject, jfloat gain) {
    player_set_master_gain(gain);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setLoop(JNIEnv *, jobject, jboolean enable) {
    player_set_loop(enable == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setLoopBounds(JNIEnv *, jobject, jdouble startFrac, jdouble endFrac) {
    player_set_loop_bounds(startFrac, endFrac);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setTempo(JNIEnv *, jobject, jfloat tempoPct) {
    player_set_tempo(tempoPct);
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setPitch(JNIEnv *, jobject, jfloat pitchSemi) {
    player_set_pitch(pitchSemi);
}

JNIEXPORT jfloat JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getPeak(JNIEnv *, jobject, jint stem) {
    return player_get_peak(stem);
}

JNIEXPORT jdouble JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getProgress(JNIEnv *, jobject) {
    return player_get_progress();
}

JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_seek(JNIEnv *, jobject, jdouble fraction) {
    player_seek(fraction);
}

JNIEXPORT jdouble JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getDuration(JNIEnv *, jobject) {
    return player_get_duration();
}

JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getChord(JNIEnv *env, jobject) {
    const char *chord = player_get_chord();
    return env->NewStringUTF(chord ? chord : "");
}

JNIEXPORT jfloatArray JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getWaveBins(JNIEnv *env, jobject, jint stem) {
    std::vector<float> bins(WAVE_BINS);
    for (int i = 0; i < WAVE_BINS; ++i) {
        bins[i] = player_get_wave_peak(stem, i);
    }
    jfloatArray out = env->NewFloatArray(WAVE_BINS);
    env->SetFloatArrayRegion(out, 0, WAVE_BINS, bins.data());
    return out;
}

}
