#ifndef GUITAR_MXML_H
#define GUITAR_MXML_H

#include <stdbool.h>

bool guitar_mxml_export(const char *mxml_path, const char *song_folder,
                        bool is_rhythm);

#endif
