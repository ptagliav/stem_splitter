#ifndef LRC_ENGINE_H
#define LRC_ENGINE_H

#include <stdbool.h>

#define MAX_LRC 512

typedef struct {
  double sec;
  char text[256];
} LrcLine;

void lrc_engine_load(const char *folder, char **out_display_text);
bool lrc_engine_parse_and_save(const char *folder, const char *raw_data,
                               bool is_lrc, bool auto_align);
int lrc_engine_get_active_line(int cur_beat);
double lrc_engine_get_line_sec(int idx);
const char *lrc_engine_get_line_text(int idx);
void lrc_engine_nudge_offset(const char *folder, double delta_sec);
void lrc_engine_align_to_line(const char *folder, int line_idx, double cur_sec);
double lrc_engine_get_offset(void);
bool lrc_engine_has_timestamps(void);
bool lrc_engine_export_songbook(const char *folder, const char *out_path);

#endif
