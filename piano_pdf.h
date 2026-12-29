#ifndef PIANO_PDF_H
#define PIANO_PDF_H

#include <stdbool.h>

bool piano_pdf_export(const char *pdf_path, const char *song_title,
                      bool is_rhythm);

#endif
