#include <jni.h>
#include <string>
#include <vector>
#include <android/log.h>

#include <cstdio>
#include <cstring>
extern "C" {
#include "player.h"
#include "library.h"
}

static std::string g_active_folder;

static std::string g_lib_dir = "/storage/emulated/0/Music";

extern "C" const char *library_get_dir(void) {
    return g_lib_dir.c_str();
}

extern "C" const char *dialogs_get_active_folder(void) {
    return g_active_folder.empty() ? nullptr : g_active_folder.c_str();
}

extern "C" void library_get_meta(const char *folder, SongMeta *meta) {
    if (!meta) return;
    memset(meta, 0, sizeof(SongMeta));
    if (!folder) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/meta.txt", folder);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, "title=", 6) == 0) strncpy(meta->title, line + 6, sizeof(meta->title) - 1);
        else if (strncmp(line, "author=", 7) == 0) strncpy(meta->author, line + 7, sizeof(meta->author) - 1);
        else if (strncmp(line, "band=", 5) == 0) strncpy(meta->band, line + 5, sizeof(meta->band) - 1);
        else if (strncmp(line, "genre=", 6) == 0) strncpy(meta->genre, line + 6, sizeof(meta->genre) - 1);
        else if (strncmp(line, "bpm=", 4) == 0) strncpy(meta->bpm, line + 4, sizeof(meta->bpm) - 1);
        else if (strncmp(line, "key=", 4) == 0) strncpy(meta->key, line + 4, sizeof(meta->key) - 1);
    }
    fclose(f);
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
    if (path) g_active_folder = path;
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

extern "C" int stem_split_cli_main(int argc, char **argv);
extern "C" void (*g_android_prog_cb)(long done, long total);

static JavaVM *g_jvm = nullptr;
static jobject g_cb_obj = nullptr;
static jmethodID g_cb_mid = nullptr;

static void jni_progress_forwarder(long done, long total) {
    if (!g_jvm || !g_cb_obj || !g_cb_mid) return;
    JNIEnv *env = nullptr;
    if (g_jvm->GetEnv((void**)&env, JNI_VERSION_1_6) == JNI_OK && env) {
        env->CallVoidMethod(g_cb_obj, g_cb_mid, (jlong)done, (jlong)total);
    }
}

extern "C" JNIEXPORT jint JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_separateWav(
        JNIEnv *env, jobject,
        jstring jModelPath, jstring jWavPath, jstring jOutDir, jobject jCallback) {
    env->GetJavaVM(&g_jvm);
    if (jCallback) {
        g_cb_obj = env->NewGlobalRef(jCallback);
        jclass cls = env->GetObjectClass(jCallback);
        g_cb_mid = env->GetMethodID(cls, "onProgress", "(JJ)V");
        g_android_prog_cb = jni_progress_forwarder;
    }

    const char *m = env->GetStringUTFChars(jModelPath, nullptr);
    const char *w = env->GetStringUTFChars(jWavPath, nullptr);
    const char *o = env->GetStringUTFChars(jOutDir, nullptr);

    char *argv[4] = {(char*)"stem_splitter", (char*)m, (char*)w, (char*)o};
    int res = stem_split_cli_main(4, argv);

    env->ReleaseStringUTFChars(jModelPath, m);
    env->ReleaseStringUTFChars(jWavPath, w);
    env->ReleaseStringUTFChars(jOutDir, o);

    g_android_prog_cb = nullptr;
    if (g_cb_obj) {
        env->DeleteGlobalRef(g_cb_obj);
        g_cb_obj = nullptr;
    }
    return res;
}
