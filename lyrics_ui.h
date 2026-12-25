#ifndef LYRICS_UI_H
#define LYRICS_UI_H

#include <gtk/gtk.h>

void lyrics_init(GtkWindow *parent);
void lyrics_load_song(const char *folder);
void lyrics_show(void);

#endif

