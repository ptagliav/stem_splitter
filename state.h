#ifndef STATE_H
#define STATE_H

#include <gtk/gtk.h>

void state_save(GtkWindow *win, const char *current_folder);
void state_load_window(GtkWindow *win);
void state_restore_session(GtkListBox *playlist_box, char *out_folder, size_t max_len);

#endif

