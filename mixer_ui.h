#ifndef MIXER_UI_H
#define MIXER_UI_H

#include <gtk/gtk.h>

GtkWidget *mixer_create_widget(void);
void mixer_sync_ui(void);
void mixer_set_zoom(int op);

#endif

