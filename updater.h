#ifndef UPDATER_H
#define UPDATER_H

#include <gtk/gtk.h>
#include <stdbool.h>

#ifndef APP_VERSION
#define APP_VERSION "1.4.20"
#endif

void updater_init(GtkWindow *parent, GtkLabel *status_lbl);
void updater_check_app_async(bool silent_if_latest);

#endif
