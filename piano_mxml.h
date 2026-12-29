#ifndef PIANO_MXML_H
#define PIANO_MXML_H

#include <stdbool.h>

bool piano_mxml_export(const char *mxml_path, const char *song_title,
                       bool is_rhythm);

#endif
