#ifndef PROC_SILENT_H
#define PROC_SILENT_H

#include <stdbool.h>

bool proc_run_silent(char *const *argv, char *out_buf, int out_sz,
                     int *out_exit);

#endif
