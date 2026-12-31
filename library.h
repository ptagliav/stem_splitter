#ifndef LIBRARY_H
#define LIBRARY_H

#ifndef __ANDROID__
#include <gtk/gtk.h>
#endif
#include <stdbool.h>

typedef struct {
    char title[128];
    char author[128];
    char band[128];
    char genre[64];
    char bpm[16];
    char key[32];
} SongMeta;

const char *library_get_dir(void);
void library_set_dir(const char *path);
void library_populate_list(GtkListBox *box);
void library_get_meta(const char *folder, SongMeta *meta);
void library_set_meta(const char *folder, const SongMeta *meta);
void library_delete_song(const char *folder);
bool library_edit_dialog(GtkWindow *parent, const char *folder, SongMeta *out_meta);

#endif

