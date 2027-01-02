#include <jni.h>
#include <string>
#include <vector>
#include <android/log.h>

#include <cstdio>
#include <cstring>
extern "C" {
#include "player.h"
#include "metro_gen.h"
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
    if (ok) { metro_rebuild_for_dir(path); }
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

extern "C" {
#include "bass_score.h"
#include "drum_score.h"
#include "guitar_score.h"
#include "piano_score.h"
#include "vocal_score.h"
#include "lrc_engine.h"
#include "metro_gen.h"
}

// Stem: 0=Drums, 1=Bass, 3=Vocals, 4=Guitar, 5=Piano
extern "C" JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_analyzeScore(JNIEnv *, jobject, jint stem) {
    switch (stem) {
        case 0: drum_score_analyze(); break;
        case 1: bass_score_analyze(); break;
        case 3: vocal_score_analyze(); break;
        case 4: guitar_score_analyze(); break;
        case 5: piano_score_analyze(); break;
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_isScoreAnalyzing(JNIEnv *, jobject, jint stem) {
    switch (stem) {
        case 0: return drum_score_is_analyzing() ? JNI_TRUE : JNI_FALSE;
        case 1: return bass_score_is_analyzing() ? JNI_TRUE : JNI_FALSE;
        case 3: return vocal_score_is_analyzing() ? JNI_TRUE : JNI_FALSE;
        case 4: return guitar_score_is_analyzing() ? JNI_TRUE : JNI_FALSE;
        case 5: return piano_score_is_analyzing() ? JNI_TRUE : JNI_FALSE;
        default: return JNI_FALSE;
    }
}

extern "C" JNIEXPORT jint JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getCurrentSixteenth(JNIEnv *, jobject) {
    int n_beats = metro_get_total_beats();
    size_t tot = player_get_total_frames();
    if (n_beats <= 0 || tot == 0) return 0;
    double prog = player_get_progress();
    size_t cur_frame = (size_t)(prog * (double)tot);
    for (int b = 0; b < n_beats; b++) {
        size_t s = metro_get_beat_pos(b);
        size_t e = (b + 1 < n_beats) ? metro_get_beat_pos(b + 1) : tot;
        if (cur_frame >= s && cur_frame < e) {
            size_t len = e - s;
            int sub = (len > 0) ? (int)(((cur_frame - s) * 4) / len) : 0;
            if (sub > 3) sub = 3;
            return b * 4 + sub;
        }
    }
    return 0;
}

// Restituisce array piatto di Int (stride = 8 valori per ogni sedicesimo):
// [0]=is_attack(1/0), [1]=duration(1..16), [2]=step1/kick, [3]=sharp1/snare,
// [4]=tabStr/hihat, [5]=tabFret/lhStep, [6]=tieNext, [7]=midi
extern "C" JNIEXPORT jintArray JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getScoreData(JNIEnv *env, jobject, jint stem, jboolean rhythmMode) {
    int total = 0;
    if (stem == 0) total = drum_score_get_total_sixteenths();
    else if (stem == 1) total = bass_score_get_total_sixteenths();
    else if (stem == 3) total = vocal_score_get_total_sixteenths();
    else if (stem == 4) total = guitar_score_get_total_sixteenths();
    else if (stem == 5) total = piano_score_get_total_sixteenths();

    if (total <= 0) return env->NewIntArray(0);
    std::vector<jint> buf(total * 8, 0);

    for (int i = 0; i < total; i++) {
        int base = i * 8;
        if (stem == 0) {
            DrumSlot sl = drum_score_get_slot(i);
            buf[base + 0] = sl.is_attack ? 1 : 0;
            buf[base + 1] = sl.duration;
            buf[base + 2] = sl.kick ? 1 : 0;
            buf[base + 3] = sl.snare ? 1 : 0;
            buf[base + 4] = sl.hihat ? 1 : 0;
        } else if (stem == 1) {
            BassNote bn = bass_score_get_note(i);
            buf[base + 0] = bn.is_attack ? 1 : 0;
            buf[base + 1] = bn.duration;
            buf[base + 2] = bn.staff_step;
            buf[base + 3] = bn.sharp ? 1 : 0;
            buf[base + 4] = bn.tab_string;
            buf[base + 5] = bn.tab_fret;
            buf[base + 7] = bn.midi;
        } else if (stem == 3) {
            VocalSlot vs = vocal_score_get_slot(i);
            buf[base + 0] = vs.is_attack ? 1 : 0;
            buf[base + 1] = vs.duration;
            buf[base + 2] = vs.staff_step;
            buf[base + 3] = vs.sharp ? 1 : 0;
            buf[base + 6] = vs.tie_next ? 1 : 0;
            buf[base + 7] = vs.midi;
        } else if (stem == 4) {
            GuitarSlot gs = rhythmMode ? guitar_score_get_rhythm_slot(i) : guitar_score_get_lead_slot(i);
            buf[base + 0] = gs.is_attack ? 1 : 0;
            buf[base + 1] = gs.duration;
            buf[base + 2] = (gs.count > 0) ? gs.staff_step[0] : 0;
            buf[base + 3] = (gs.count > 0 && gs.sharp[0]) ? 1 : 0;
            buf[base + 4] = (gs.count > 0) ? gs.tab_string[0] : 0;
            buf[base + 5] = (gs.count > 0) ? gs.tab_fret[0] : 0;
            buf[base + 6] = gs.tie_next ? 1 : 0;
            buf[base + 7] = (gs.count > 0) ? gs.midi[0] : -1;
        } else if (stem == 5) {
            PianoSlot ps = rhythmMode ? piano_score_get_rhythm_slot(i) : piano_score_get_lead_slot(i);
            buf[base + 0] = (ps.rh_is_attack || ps.lh_is_attack) ? 1 : 0;
            buf[base + 1] = ps.rh_count > 0 ? ps.rh_duration : ps.lh_duration;
            buf[base + 2] = ps.rh_count > 0 ? ps.rh_step[0] : 0;
            buf[base + 3] = (ps.rh_count > 0 && ps.rh_sharp[0]) ? 1 : 0;
            buf[base + 4] = ps.lh_count > 0 ? 1 : 0;
            buf[base + 5] = ps.lh_count > 0 ? ps.lh_step[0] : 0;
            buf[base + 6] = ps.rh_tie_next ? 1 : 0;
            buf[base + 7] = ps.rh_count > 0 ? ps.rh_midi[0] : (ps.lh_count > 0 ? ps.lh_midi[0] : -1);
        }
    }
    jintArray out = env->NewIntArray((jsize)buf.size());
    env->SetIntArrayRegion(out, 0, (jsize)buf.size(), buf.data());
    return out;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getScoreChord(JNIEnv *env, jobject, jint stem, jint halfBarIdx) {
    const char *c = "";
    if (stem == 4) c = guitar_score_get_bar_chord(halfBarIdx);
    else if (stem == 5) c = piano_score_get_bar_chord(halfBarIdx);
    return env->NewStringUTF(c ? c : "");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_loadLyricsText(JNIEnv *env, jobject) {
    if (g_active_folder.empty()) return env->NewStringUTF("");
    std::string folderName = g_active_folder;
    size_t sl = g_active_folder.find_last_of('/');
    if (sl != std::string::npos && sl > 0) {
        g_lib_dir = g_active_folder.substr(0, sl);
        folderName = g_active_folder.substr(sl + 1);
    }
    char *txt = nullptr;
    lrc_engine_load(folderName.c_str(), &txt);
    jstring res = env->NewStringUTF(txt ? txt : "");
    if (txt) free(txt);
    return res;
}

extern "C" JNIEXPORT jdouble JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getLyricLineSec(JNIEnv *, jobject, jint idx) {
    return lrc_engine_get_line_sec(idx);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getLyricLineText(JNIEnv *env, jobject, jint idx) {
    const char *t = lrc_engine_get_line_text(idx);
    return env->NewStringUTF(t ? t : "");
}

extern "C" JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_nudgeLyricsOffset(JNIEnv *, jobject, jdouble deltaSec) {
    if (!g_active_folder.empty()) {
        std::string folderName = g_active_folder;
        size_t sl = g_active_folder.find_last_of('/');
        if (sl != std::string::npos && sl > 0) {
            g_lib_dir = g_active_folder.substr(0, sl);
            folderName = g_active_folder.substr(sl + 1);
        }
        lrc_engine_nudge_offset(folderName.c_str(), deltaSec);
    }
}

#include <unistd.h>
extern "C" JNIEXPORT void JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_setModelsDir(JNIEnv *env, jobject, jstring jDir) {
    const char *d = env->GetStringUTFChars(jDir, nullptr);
    if (d) {
        chdir(d);
        env->ReleaseStringUTFChars(jDir, d);
    }
}

extern "C" {
#include "stem_store.h"
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_hasStem(JNIEnv *, jobject, jint stem) {
    if (stem == 6) {
        return (metro_get_total_beats() > 0 || stem_store_get_buffer(6) != nullptr) ? JNI_TRUE : JNI_FALSE;
    }
    return (stem_store_get_buffer(stem) != nullptr) ? JNI_TRUE : JNI_FALSE;
}

extern "C" {
#include "analyzer.h"
#include "bass_mxml.h"
#include "drum_mxml.h"
#include "guitar_mxml.h"
#include "piano_mxml.h"
#include "vocal_mxml.h"
}
#include <sndfile.h>

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getSongInfo(JNIEnv *env, jobject) {
    if (g_active_folder.empty()) return env->NewStringUTF("");
    char buf[256] = {0};
    analyzer_get_info(g_active_folder.c_str(), buf, sizeof(buf));
    return env->NewStringUTF(buf);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_exportScorePdf(
        JNIEnv *env, jobject, jint stem, jstring jOutPath, jboolean rhythmMode) {
    const char *out = env->GetStringUTFChars(jOutPath, nullptr);
    const char *folder = g_active_folder.empty() ? "." : g_active_folder.c_str();
    const char *title = strrchr(folder, '/');
    title = title ? title + 1 : folder;

    bool ok = false; (void)stem; (void)out; (void)title; (void)folder; (void)rhythmMode;
    
    
    
    

    env->ReleaseStringUTFChars(jOutPath, out);
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_exportScoreMxml(
        JNIEnv *env, jobject, jint stem, jstring jOutPath, jboolean rhythmMode) {
    const char *out = env->GetStringUTFChars(jOutPath, nullptr);
    const char *folder = g_active_folder.empty() ? "." : g_active_folder.c_str();
    const char *title = strrchr(folder, '/');
    title = title ? title + 1 : folder;

    bool ok = false;
    if (stem == 0) ok = drum_mxml_export(out, title);
    else if (stem == 1) ok = bass_mxml_export(out, folder);
    else if (stem == 3) ok = vocal_mxml_export(out, title);
    else if (stem == 4) ok = guitar_mxml_export(out, folder, rhythmMode == JNI_TRUE);
    else if (stem == 5) ok = piano_mxml_export(out, title, rhythmMode == JNI_TRUE);

    env->ReleaseStringUTFChars(jOutPath, out);
    return ok ? JNI_TRUE : JNI_FALSE;
}

// Renderizza il mix delle tracce selezionate (bitmask 0..6) in WAV PCM16
extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_renderMixWav(
        JNIEnv *env, jobject, jstring jOutWavPath, jint stemMask) {
    const char *outPath = env->GetStringUTFChars(jOutWavPath, nullptr);
    size_t tot_frames = player_get_total_frames();
    if (tot_frames == 0) {
        env->ReleaseStringUTFChars(jOutWavPath, outPath);
        return JNI_FALSE;
    }

    SF_INFO info = {0};
    info.samplerate = 44100;
    info.channels = 2;
    info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
    SNDFILE *sf = sf_open(outPath, SFM_WRITE, &info);
    if (!sf) {
        env->ReleaseStringUTFChars(jOutWavPath, outPath);
        return JNI_FALSE;
    }

    const float *bufs[7] = {nullptr};
    float gains[7] = {0.0f};
    for (int s = 0; s < 7; s++) {
        if (stemMask & (1 << s)) {
            bufs[s] = stem_store_get_buffer(s);
            gains[s] = stem_store_get_gain(s);
        }
    }
    float master = player_get_master_gain();

    const size_t BLK = 4096;
    std::vector<float> mix(BLK * 2, 0.0f);
    for (size_t pos = 0; pos < tot_frames; pos += BLK) {
        size_t n = (pos + BLK <= tot_frames) ? BLK : (tot_frames - pos);
        std::fill(mix.begin(), mix.begin() + n * 2, 0.0f);
        for (int s = 0; s < 7; s++) {
            if (!bufs[s]) continue;
            float g = gains[s] * master;
            const float *src = bufs[s] + pos * 2;
            for (size_t i = 0; i < n * 2; i++) {
                mix[i] += src[i] * g;
            }
        }
        for (size_t i = 0; i < n * 2; i++) {
            if (mix[i] > 0.99f) mix[i] = 0.99f;
            else if (mix[i] < -0.99f) mix[i] = -0.99f;
        }
        sf_writef_float(sf, mix.data(), (sf_count_t)n);
    }

    sf_close(sf);
    env->ReleaseStringUTFChars(jOutWavPath, outPath);
    return JNI_TRUE;
}

// formatCode: 0 = WAV, 1 = FLAC, 2 = MP3
extern "C" JNIEXPORT jboolean JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_renderMixFormatted(
        JNIEnv *env, jobject, jstring jOutPath, jint stemMask, jint formatCode) {
    const char *outPath = env->GetStringUTFChars(jOutPath, nullptr);
    size_t tot_frames = player_get_total_frames();
    if (tot_frames == 0) {
        env->ReleaseStringUTFChars(jOutPath, outPath);
        return JNI_FALSE;
    }

    SF_INFO info = {0};
    info.samplerate = 44100;
    info.channels = 2;
    if (formatCode == 1) info.format = SF_FORMAT_FLAC | SF_FORMAT_PCM_16;
    else if (formatCode == 2) info.format = SF_FORMAT_MPEG | SF_FORMAT_MPEG_LAYER_III;
    else info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

    SNDFILE *sf = sf_open(outPath, SFM_WRITE, &info);
    if (!sf) {
        env->ReleaseStringUTFChars(jOutPath, outPath);
        return JNI_FALSE;
    }

    const float *bufs[7] = {nullptr};
    float gains[7] = {0.0f};
    for (int s = 0; s < 7; s++) {
        if (stemMask & (1 << s)) {
            bufs[s] = stem_store_get_buffer(s);
            gains[s] = stem_store_get_gain(s);
        }
    }
    float master = player_get_master_gain();

    const size_t BLK = 4096;
    std::vector<float> mix(BLK * 2, 0.0f);
    for (size_t pos = 0; pos < tot_frames; pos += BLK) {
        size_t n = (pos + BLK <= tot_frames) ? BLK : (tot_frames - pos);
        std::fill(mix.begin(), mix.begin() + n * 2, 0.0f);
        for (int s = 0; s < 7; s++) {
            if (!bufs[s]) continue;
            float g = gains[s] * master;
            const float *src = bufs[s] + pos * 2;
            for (size_t i = 0; i < n * 2; i++) mix[i] += src[i] * g;
        }
        for (size_t i = 0; i < n * 2; i++) {
            if (mix[i] > 0.99f) mix[i] = 0.99f;
            else if (mix[i] < -0.99f) mix[i] = -0.99f;
        }
        sf_writef_float(sf, mix.data(), (sf_count_t)n);
    }

    sf_close(sf);
    env->ReleaseStringUTFChars(jOutPath, outPath);
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getActiveFolder(JNIEnv *env, jobject) {
    return env->NewStringUTF(g_active_folder.c_str());
}

extern "C" JNIEXPORT jint JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getTotalBeats(JNIEnv *, jobject) {
    return (jint)metro_get_total_beats();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getCurrentBeatIndex(JNIEnv *, jobject) {
    size_t tot = player_get_total_frames();
    int nb = metro_get_total_beats();
    if (tot == 0 || nb <= 0) return -1;
    return (jint)metro_get_beat_index((size_t)(player_get_progress() * tot));
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_ptagliav_stemsplit_NativePlayer_getBeatChord(JNIEnv *env, jobject, jint beatIdx) {
    const char *c = metro_get_beat_chord((int)beatIdx);
    return env->NewStringUTF(c ? c : "--");
}
