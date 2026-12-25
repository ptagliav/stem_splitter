#ifndef PITCH_UI_H
#define PITCH_UI_H

#include <gtk/gtk.h>

GtkWidget *pitch_create_widget(void);
void pitch_sync_ui(float vel, float pitch);

#endif

