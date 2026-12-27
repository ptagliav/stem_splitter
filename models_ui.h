#ifndef MODELS_UI_H
#define MODELS_UI_H

#include <gtk/gtk.h>
#include <stdbool.h>

void models_ui_init(GtkWindow *parent);
void models_ui_show(void);
bool models_ui_has_core_models(void);

#endif
