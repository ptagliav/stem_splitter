#ifndef DECK_UI_H
#define DECK_UI_H

#include <gtk/gtk.h>
#include <stdbool.h>

void deck_apply_css(void);
GtkWidget *deck_create_widget(void);
void deck_reset(void);
void deck_set_meta(const char *info);
void deck_sync_ui(float vel, float pitch, bool loop_on);

#endif

