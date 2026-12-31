#ifndef __ANDROID__
#ifndef DIALOGS_UI_H
#define DIALOGS_UI_H

#ifndef __ANDROID__
#include <gtk/gtk.h>
#endif

typedef void (*SongLoadedCb)(const char *folder, const char *title, const char *bpm, const char *key);

void dialogs_init(GtkWindow *parent, GtkLabel *status_lbl, SongLoadedCb on_loaded);
void dialogs_show_split(void);
void dialogs_show_library(void);
void dialogs_cleanup(void);
GtkListBox *dialogs_get_list_box(void);
const char *dialogs_get_active_folder(void);
void dialogs_set_active_folder(const char *folder);

#endif


#else
const char *dialogs_get_active_folder(void);
#endif
