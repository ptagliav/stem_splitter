#ifndef SPLIT_DLG_H
#define SPLIT_DLG_H

#include <gtk/gtk.h>

typedef void (*SplitDoneCb)(const char *out_dir);

void split_dlg_init(GtkWindow *parent, GtkLabel *status_lbl, SplitDoneCb on_done_cb);
void split_dlg_show(void);
void split_dlg_cleanup(void);

#endif

