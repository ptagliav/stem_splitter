#ifndef LYRICS_SYNC_UI_H
#define LYRICS_SYNC_UI_H

#include <gtk/gtk.h>

GtkWidget *lyrics_sync_create_widget(GtkWindow *win_to_hide);
void lyrics_sync_load_song(const char *folder);
void lyrics_sync_tick(int cur_beat);

#endif

