cmake_minimum_required(VERSION 3.22.1)
project("stemsplit")

set(ROOT_DIR "${CMAKE_SOURCE_DIR}/../../../../../")
set(TP_DIR "${CMAKE_SOURCE_DIR}/../../../third_party")

include_directories(
    ${ROOT_DIR}
    "${TP_DIR}/ort/headers"
    "${TP_DIR}/soundtouch/include"
    "${TP_DIR}/libsndfile/include"
)

# 1. ONNX Runtime Android precompilato
add_library(onnxruntime_prebuilt SHARED IMPORTED)
set_target_properties(onnxruntime_prebuilt PROPERTIES
    IMPORTED_LOCATION "${TP_DIR}/ort/jni/${ANDROID_ABI}/libonnxruntime.so"
)

# 2. SoundTouch locale
set(SOUNDTOUCH_DLL OFF CACHE BOOL "" FORCE)
set(SOUNDSTRETCH OFF CACHE BOOL "" FORCE)
set(OPENMP OFF CACHE BOOL "" FORCE)
add_subdirectory("${TP_DIR}/soundtouch" "${CMAKE_CURRENT_BINARY_DIR}/soundtouch_build")

# 3. libsndfile locale
set(BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_EXTERNAL_LIBS OFF CACHE BOOL "" FORCE)
set(ENABLE_MPEG OFF CACHE BOOL "" FORCE)
add_subdirectory("${TP_DIR}/libsndfile" "${CMAKE_CURRENT_BINARY_DIR}/libsndfile_build")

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
