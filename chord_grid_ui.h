#ifndef CHORD_GRID_UI_H
#define CHORD_GRID_UI_H

#include <gtk/gtk.h>

void chord_grid_init(GtkWindow *parent);
void chord_grid_load_song(const char *folder);
void chord_grid_show(void);

#endif

