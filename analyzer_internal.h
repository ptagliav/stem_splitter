#ifndef ANALYZER_INTERNAL_H
#define ANALYZER_INTERNAL_H

#define ANALYZER_SR 44100.0

int analyzer_detect_bpm(const char *drums_path, const char *bass_path);
const char *analyzer_detect_key(const char *bass_path, const char *other_path);

#endif

