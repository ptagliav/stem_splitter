cmake_minimum_required(VERSION 3.22.1)
project("stemsplit")

include(FetchContent)

set(ROOT_DIR "${CMAKE_SOURCE_DIR}/../../../../")
include_directories(${ROOT_DIR})

# 1. ONNX Runtime Android (AAR ufficiale da Maven Central con header C + libonnxruntime.so)
FetchContent_Declare(
    onnxruntime_aar
    URL https://repo1.maven.org/maven2/com/microsoft/onnxruntime/onnxruntime-android/1.20.0/onnxruntime-android-1.20.0.aar
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(onnxruntime_aar)

include_directories("${onnxruntime_aar_SOURCE_DIR}/headers")
add_library(onnxruntime_prebuilt SHARED IMPORTED)
set_target_properties(onnxruntime_prebuilt PROPERTIES
    IMPORTED_LOCATION "${onnxruntime_aar_SOURCE_DIR}/jni/${ANDROID_ABI}/libonnxruntime.so"
)

# 2. Download e compilazione automatica di SoundTouch
FetchContent_Declare(
    soundtouch
    GIT_REPOSITORY https://codeberg.org
    GIT_TAG 2.3.3
    GIT_SHALLOW TRUE
)
set(SOUNDTOUCH_DLL OFF CACHE BOOL "" FORCE)
set(SOUNDSTRETCH OFF CACHE BOOL "" FORCE)
set(OPENMP OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(soundtouch)
include_directories(${soundtouch_SOURCE_DIR}/include ${soundtouch_SOURCE_DIR})

# 3. Download e compilazione automatica di libsndfile (solo WAV/FLAC/OGG essenziali)
FetchContent_Declare(
    libsndfile
    GIT_REPOSITORY https://github.com
    GIT_TAG 1.2.2
    GIT_SHALLOW TRUE
)
set(BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_EXTERNAL_LIBS OFF CACHE BOOL "" FORCE)
set(ENABLE_MPEG OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(libsndfile)
include_directories(${libsndfile_SOURCE_DIR}/include)

# 4. Sorgenti Core di stem-split
set(CORE_SOURCES
    ${ROOT_DIR}/player.c
    ${ROOT_DIR}/stem_store.c
    ${ROOT_DIR}/metro_gen.c
    ${ROOT_DIR}/proc_silent.c
    ${ROOT_DIR}/dsp_stretch.cpp
    ${ROOT_DIR}/analyzer_bpm.c
    ${ROOT_DIR}/analyzer_key.c
    ${ROOT_DIR}/i18n.c
    ${ROOT_DIR}/lrc_engine.c
    ${ROOT_DIR}/bass_pitch.c
    ${ROOT_DIR}/guitar_pitch.c
    ${ROOT_DIR}/piano_pitch.c
    ${ROOT_DIR}/bass_score.c
    ${ROOT_DIR}/bass_mxml.c
    ${ROOT_DIR}/bass_pdf.c
    ${ROOT_DIR}/drum_score.c
    ${ROOT_DIR}/drum_mxml.c
    ${ROOT_DIR}/drum_pdf.c
    ${ROOT_DIR}/guitar_score.c
    ${ROOT_DIR}/guitar_mxml.c
    ${ROOT_DIR}/guitar_pdf.c
    ${ROOT_DIR}/piano_score.c
    ${ROOT_DIR}/piano_mxml.c
    ${ROOT_DIR}/piano_pdf.c
    ${ROOT_DIR}/vocal_score.c
    ${ROOT_DIR}/vocal_mxml.c
    ${ROOT_DIR}/vocal_pdf.c
)

add_library(stemsplit SHARED
    jni_bridge.cpp
    ${CORE_SOURCES}
)

target_link_libraries(stemsplit
    onnxruntime_prebuilt
    SoundTouch
    sndfile
    log
    android
    OpenSLES
    m
)
