cmake_minimum_required(VERSION 3.22.1)
project("stemsplit")

include(FetchContent)

set(ROOT_DIR "${CMAKE_SOURCE_DIR}/../../../../")
include_directories(${ROOT_DIR})

# 1. ONNX Runtime da Gradle (prefab) - ricerca su tutti i prefix path
set(ORT_INCLUDE_DIR "")
set(ORT_LIB_PATH "")
foreach(PREFIX_DIR ${CMAKE_FIND_ROOT_PATH} ${CMAKE_PREFIX_PATH})
    file(GLOB_RECURSE FOUND_H "${PREFIX_DIR}/**/onnxruntime_c_api.h")
    if(FOUND_H AND NOT ORT_INCLUDE_DIR)
        list(GET FOUND_H 0 FIRST_H)
        get_filename_component(ORT_INCLUDE_DIR "${FIRST_H}" DIRECTORY)
    endif()
    file(GLOB_RECURSE FOUND_SO "${PREFIX_DIR}/**/libonnxruntime.so")
    if(FOUND_SO AND NOT ORT_LIB_PATH)
        list(GET FOUND_SO 0 ORT_LIB_PATH)
    endif()
endforeach()

if(ORT_INCLUDE_DIR AND ORT_LIB_PATH)
    include_directories("${ORT_INCLUDE_DIR}")
    add_library(onnxruntime_prebuilt SHARED IMPORTED)
    set_target_properties(onnxruntime_prebuilt PROPERTIES IMPORTED_LOCATION "${ORT_LIB_PATH}")
    message(STATUS "ONNX Runtime OK: ${ORT_INCLUDE_DIR} | ${ORT_LIB_PATH}")
else()
    message(FATAL_ERROR "ONNX Runtime non trovato in: ${CMAKE_FIND_ROOT_PATH}")
endif()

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
