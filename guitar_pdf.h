#ifndef GUITAR_PDF_H
#define GUITAR_PDF_H

#include <stdbool.h>

bool guitar_pdf_export(const char *pdf_path, const char *song_folder,
                       bool is_rhythm);

#endif
