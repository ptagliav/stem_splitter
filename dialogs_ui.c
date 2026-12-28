#include "deck_ui.h"
#include "dialogs_ui.h"
#include "exporter.h"
#include "library.h"
#include "metro_gen.h"
#include "player.h"
#include "split_dlg.h"
#include <stdio.h>
#include <string.h>

static GtkWidget *main_parent, *lib_dlg, *busy_win, *busy_lbl, *busy_spinner;
static GtkWidget *btn_edit, *btn_del, *btn_exp, *list_box;
static GtkLabel *st_lbl;
static SongLoadedCb loaded_cb;
static char active_folder[256] = {0};

static void show_busy_popup(bool show, const char *msg) {
  if (!GTK_IS_WIDGET(busy_win))
    return;

  if (show) {
    if (msg) {
      gtk_label_set_text(GTK_LABEL(busy_lbl), msg);
      if (GTK_IS_LABEL(st_lbl))
        gtk_label_set_text(st_lbl, msg);
    }
    GtkWindow *transient =
        (GTK_IS_WIDGET(lib_dlg) && gtk_widget_get_visible(lib_dlg))
            ? GTK_WINDOW(lib_dlg)
            : GTK_WINDOW(main_parent);
    gtk_window_set_transient_for(GTK_WINDOW(busy_win), transient);
    gtk_window_set_modal(GTK_WINDOW(busy_win), TRUE);
    gtk_spinner_start(GTK_SPINNER(busy_spinner));
    gtk_widget_show_all(busy_win);
    gtk_window_present(GTK_WINDOW(busy_win));

    for (int i = 0; i < 8; i++) {
      while (gtk_events_pending())
        gtk_main_iteration();
    }
    gdk_display_flush(gdk_display_get_default());
  } else {
    gtk_spinner_stop(GTK_SPINNER(busy_spinner));
    gtk_window_set_modal(GTK_WINDOW(busy_win), FALSE);
    gtk_widget_hide(busy_win);
    while (gtk_events_pending())
      gtk_main_iteration();
    gdk_display_flush(gdk_display_get_default());
  }
}

GtkListBox *dialogs_get_list_box(void) { return GTK_LIST_BOX(list_box); }
const char *dialogs_get_active_folder(void) { return active_folder; }
void dialogs_set_active_folder(const char *f) {
  snprintf(active_folder, sizeof(active_folder), "%s", f ? f : "");
}
void dialogs_show_split(void) { split_dlg_show(); }
void dialogs_show_library(void) {
  gtk_widget_show_all(lib_dlg);
  gtk_window_present(GTK_WINDOW(lib_dlg));
}
void dialogs_cleanup(void) { split_dlg_cleanup(); }

static const char *sel_folder(void) {
  GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(list_box));
  return r ? (const char *)g_object_get_data(
                 G_OBJECT(gtk_bin_get_child(GTK_BIN(r))), "folder")
           : NULL;
}

static void reselect_folder_row(const char *target_folder) {
  if (!target_folder || !*target_folder)
    return;
  GList *rows = gtk_container_get_children(GTK_CONTAINER(list_box));
  for (GList *it = rows; it; it = it->next) {
    GtkWidget *lbl = gtk_bin_get_child(GTK_BIN(it->data));
    const char *row_folder =
        (const char *)g_object_get_data(G_OBJECT(lbl), "folder");
    if (row_folder && strcmp(row_folder, target_folder) == 0) {
      gtk_list_box_select_row(GTK_LIST_BOX(list_box),
                              GTK_LIST_BOX_ROW(it->data));
      break;
    }
  }
  g_list_free(rows);
}

static void on_select(GtkListBox *b, GtkListBoxRow *r, gpointer d) {
  gtk_widget_set_sensitive(btn_edit, r != NULL);
  gtk_widget_set_sensitive(btn_del, r != NULL);
  const char *f = sel_folder();
  if (!f)
    return;

  dialogs_set_active_folder(f);
  char dir[768];
  SongMeta m;
  snprintf(dir, sizeof(dir), "%s/%s", library_get_dir(), f);
  library_get_meta(f, &m);

  char loading_msg[320];
  snprintf(loading_msg, sizeof(loading_msg), "Caricamento \"%s\" in corso...",
           *m.title ? m.title : f);
  show_busy_popup(true, loading_msg);

  if (player_load_dir(dir)) {
    deck_reset();
    gtk_widget_set_sensitive(btn_exp, TRUE);
    if (loaded_cb)
      loaded_cb(f, m.title, m.bpm, m.key);
  } else {
    gtk_widget_set_sensitive(btn_exp, FALSE);
    gtk_label_set_text(st_lbl, "Errore caricamento stem.");
  }

  show_busy_popup(false, NULL);
}

static void on_split_finished(const char *out_dir) {
  show_busy_popup(true, "Caricamento tracce separate e metronomo...");
  if (player_load_dir(out_dir)) {
    char *f = g_path_get_basename(out_dir);
    SongMeta m;
    dialogs_set_active_folder(f);
    library_get_meta(f, &m);
    gtk_widget_set_sensitive(btn_exp, TRUE);
    library_populate_list(GTK_LIST_BOX(list_box));
    reselect_folder_row(f);
    if (loaded_cb)
      loaded_cb(f, m.title, m.bpm, m.key);
    g_free(f);
  } else {
    gtk_label_set_text(st_lbl, "Errore caricamento stem.");
  }
  show_busy_popup(false, NULL);
}

static void on_export(GtkButton *b, gpointer d) {
  SongMeta m = {0};
  if (*active_folder)
    library_get_meta(active_folder, &m);
  exporter_open_dialog(GTK_WINDOW(lib_dlg), *m.title ? m.title : "mix");
}

static void on_edit(GtkButton *b, gpointer d) {
  const char *f = sel_folder();
  if (!f)
    return;

  char folder_copy[256];
  snprintf(folder_copy, sizeof(folder_copy), "%s", f);

  SongMeta m;
  if (library_edit_dialog(GTK_WINDOW(lib_dlg), folder_copy, &m)) {
    library_populate_list(GTK_LIST_BOX(list_box));
    if (strcmp(folder_copy, active_folder) == 0) {
      show_busy_popup(true, "Aggiornamento metronomo e partitura...");
      char dir[768];
      snprintf(dir, sizeof(dir), "%s/%s", library_get_dir(), folder_copy);
      metro_rebuild_for_dir(dir);
      if (loaded_cb)
        loaded_cb(folder_copy, m.title, m.bpm, m.key);
      show_busy_popup(false, NULL);
    }
    reselect_folder_row(folder_copy);
  }
}

static void on_quit_lib(GtkButton *b, gpointer d) { gtk_widget_hide(lib_dlg); }

static void on_delete(GtkButton *b, gpointer d) {
  const char *f = sel_folder();
  if (!f)
    return;
  SongMeta m;
  library_get_meta(f, &m);
  GtkWidget *dlg = gtk_message_dialog_new(
      GTK_WINDOW(lib_dlg), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
      GTK_BUTTONS_YES_NO, "Eliminare '%s'?", m.title);
  if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_YES) {
    active_folder[0] = '\0';
    player_unload();
    deck_reset();
    deck_set_meta("--- BPM  |  --");
    library_delete_song(f);
    library_populate_list(GTK_LIST_BOX(list_box));
    gtk_widget_set_sensitive(btn_edit, FALSE);
    gtk_widget_set_sensitive(btn_del, FALSE);
    gtk_widget_set_sensitive(btn_exp, FALSE);
    gtk_label_set_text(st_lbl, "Brano eliminato.");
  }
  gtk_widget_destroy(dlg);
}

void dialogs_init(GtkWindow *parent, GtkLabel *status_lbl,
                  SongLoadedCb on_loaded) {
  main_parent = GTK_WIDGET(parent);
  st_lbl = status_lbl;
  loaded_cb = on_loaded;
  split_dlg_init(parent, status_lbl, on_split_finished);

  busy_win = gtk_dialog_new();
  gtk_window_set_title(GTK_WINDOW(busy_win), "Elaborazione in corso");
  gtk_window_set_transient_for(GTK_WINDOW(busy_win), parent);
  gtk_window_set_modal(GTK_WINDOW(busy_win), FALSE);
  gtk_window_set_deletable(GTK_WINDOW(busy_win), FALSE);
  gtk_window_set_resizable(GTK_WINDOW(busy_win), FALSE);
  gtk_window_set_default_size(GTK_WINDOW(busy_win), 360, 90);
  g_signal_connect(busy_win, "delete-event", G_CALLBACK(gtk_true), NULL);

  GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(busy_win));
  GtkWidget *busy_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
  gtk_container_set_border_width(GTK_CONTAINER(busy_box), 18);
  busy_spinner = gtk_spinner_new();
  gtk_widget_set_size_request(busy_spinner, 28, 28);
  busy_lbl = gtk_label_new("Caricamento tracce in corso...");
  gtk_box_pack_start(GTK_BOX(busy_box), busy_spinner, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(busy_box), busy_lbl, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(content), busy_box);

  lib_dlg = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(lib_dlg), "Libreria Brani Splittati");
  gtk_window_set_transient_for(GTK_WINDOW(lib_dlg), parent);
  gtk_window_set_default_size(GTK_WINDOW(lib_dlg), 560, 320);
  gtk_container_set_border_width(GTK_CONTAINER(lib_dlg), 12);
  g_signal_connect(lib_dlg, "delete-event",
                   G_CALLBACK(gtk_widget_hide_on_delete), NULL);

  GtkWidget *pb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8),
            *rp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6),
            *sc = gtk_scrolled_window_new(NULL, NULL);
  btn_exp = gtk_button_new_with_label("Esporta Mix");
  btn_edit = gtk_button_new_with_label("Modifica dati");
  btn_del = gtk_button_new_with_label("Elimina");
  GtkWidget *btn_quit = gtk_button_new_with_label("Quit");
  gtk_widget_set_sensitive(btn_exp, FALSE);
  gtk_widget_set_sensitive(btn_edit, FALSE);
  gtk_widget_set_sensitive(btn_del, FALSE);
  g_signal_connect(btn_exp, "clicked", G_CALLBACK(on_export), NULL);
  g_signal_connect(btn_edit, "clicked", G_CALLBACK(on_edit), NULL);
  g_signal_connect(btn_del, "clicked", G_CALLBACK(on_delete), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_lib), NULL);

  gtk_box_pack_end(GTK_BOX(rp), btn_quit, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(rp), btn_del, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(rp), btn_edit, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(rp), btn_exp, FALSE, FALSE, 0);

  list_box = gtk_list_box_new();
  g_signal_connect(list_box, "row-selected", G_CALLBACK(on_select), NULL);
  gtk_container_add(GTK_CONTAINER(sc), list_box);
  gtk_box_pack_start(GTK_BOX(pb), rp, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(pb), sc, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(lib_dlg), pb);
}
