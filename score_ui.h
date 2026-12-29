#ifndef SCORE_UI_H
#define SCORE_UI_H

#include <gtk/gtk.h>

typedef enum {
  SCORE_TRACK_DRUMS = 0,
  SCORE_TRACK_BASS = 1,
  SCORE_TRACK_VOCALS = 2,
  SCORE_TRACK_GUITAR = 3,
  SCORE_TRACK_PIANO = 4
} ScoreTrackType;

void score_ui_init(GtkWindow *parent);
void score_ui_show(void);
void score_ui_show_track(ScoreTrackType track);
void score_ui_reset(void);

#endif
