#include "bass_score.h"
#include "bass_score_ui.h"
#include "chord_grid_ui.h"
#include "deck_ui.h"
#include "dialogs_ui.h"
#include "guitar_score.h"
#include "guitar_score_ui.h"
#include "library.h"
#include "lyrics_ui.h"
#include "mixer_ui.h"
#include "models_ui.h"
#include "player.h"
#include "state.h"
#include "updater.h"
#include <gtk/gtk.h>

static GtkWidget *main_win, *status_lbl;

static void on_song_loaded(const char *folder, const char *title,
                           const char *bpm, const char *key) {
  char lcd[64];
  snprintf(lcd, sizeof(lcd), "%s BPM  |  %s", *bpm ? bpm : "---",
           *key ? key : "--");
  deck_set_meta(lcd);
  gtk_label_set_text(GTK_LABEL(status_lbl), title);
  mixer_sync_ui();
  chord_grid_load_song(folder);
  lyrics_load_song(folder);
  bass_score_analyze();
  guitar_score_analyze();
}

static gboolean on_startup_restore(gpointer data) {
  (void)data;
  char restored[256] = {0};
  library_populate_list(dialogs_get_list_box());
  state_restore_session(dialogs_get_list_box(), restored, sizeof(restored));
  dialogs_set_active_folder(restored);
  chord_grid_load_song(restored);
  lyrics_load_song(restored);
  bass_score_analyze();
  guitar_score_analyze();

  updater_check_app_async(true);

  if (!models_ui_has_core_models()) {
    models_ui_show();
  }
  return G_SOURCE_REMOVE;
}

static void on_set_lib_dir(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  GtkWidget *fc = gtk_file_chooser_dialog_new(
      "Scegli cartella Libreria Stem", GTK_WINDOW(main_win),
      GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, "_Annulla", GTK_RESPONSE_CANCEL,
      "_Seleziona", GTK_RESPONSE_ACCEPT, NULL);
  gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(fc), library_get_dir());

  if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
    char *new_dir = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    library_set_dir(new_dir);
    dialogs_set_active_folder("");
    chord_grid_load_song("");
    lyrics_load_song("");
    library_populate_list(dialogs_get_list_box());
    state_save(GTK_WINDOW(main_win), "");
    gtk_label_set_text(GTK_LABEL(status_lbl), new_dir);
    g_free(new_dir);
  }
  gtk_widget_destroy(fc);
}

static void on_open_split(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  dialogs_show_split();
}
static void on_open_lib(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  dialogs_show_library();
}
static void on_open_chords(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  chord_grid_show();
}
static void on_open_lyrics(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  lyrics_show();
}
static void on_open_bass(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  bass_score_show();
}
static void on_open_guitar(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  guitar_score_show();
}
static void on_open_models(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  models_ui_show();
}
static void on_check_updates(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  updater_check_app_async(false);
}
static void on_zoom_menu(GtkMenuItem *m, gpointer op) {
  (void)m;
  mixer_set_zoom((int)(intptr_t)op);
}
static void on_menu_quit(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  gtk_window_close(GTK_WINDOW(main_win));
}
static gboolean on_del_ev(GtkWidget *w, GdkEvent *e, gpointer d) {
  (void)w;
  (void)e;
  (void)d;
  state_save(GTK_WINDOW(main_win), dialogs_get_active_folder());
  return FALSE;
}
static void on_quit(GtkWidget *w, gpointer d) {
  (void)w;
  (void)d;
  dialogs_cleanup();
  gtk_main_quit();
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  gtk_window_set_default_icon_name("stem_splitter");
  deck_apply_css();
  player_init();

  main_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(main_win), "Stem Deck");
  gtk_window_set_default_size(GTK_WINDOW(main_win), 660, 560);
  state_load_window(GTK_WINDOW(main_win));
  g_mkdir_with_parents(library_get_dir(), 0755);

  gtk_container_set_border_width(GTK_CONTAINER(main_win), 10);
  g_signal_connect(main_win, "delete-event", G_CALLBACK(on_del_ev), NULL);
  g_signal_connect(main_win, "destroy", G_CALLBACK(on_quit), NULL);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_add(GTK_CONTAINER(main_win), vbox);

  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  status_lbl = gtk_label_new("Seleziona un brano dal menu ☰");
  gtk_widget_set_halign(status_lbl, GTK_ALIGN_START);

  GtkWidget *mbtn = gtk_menu_button_new();
  gtk_button_set_label(GTK_BUTTON(mbtn), "☰ Menu ▾");
  gtk_style_context_add_class(gtk_widget_get_style_context(mbtn), "step-btn");

  GtkWidget *menu = gtk_menu_new();
  GtkWidget *mi1 =
      gtk_menu_item_new_with_label("Separazione Nuovo Brano (AI)...");
  GtkWidget *mi2 = gtk_menu_item_new_with_label("Libreria Brani Splittati...");
  GtkWidget *mi_dir = gtk_menu_item_new_with_label("Percorso Libreria...");
  GtkWidget *sep1 = gtk_separator_menu_item_new();
  GtkWidget *mi_chords =
      gtk_menu_item_new_with_label("Griglia Accordi & Lyrics...");
  GtkWidget *mi_bass =
      gtk_menu_item_new_with_label("Spartito Basso (Chiave di Fa)...");
  GtkWidget *mi_guitar =
      gtk_menu_item_new_with_label("Accordi & Tab Chitarra (AI)...");
  GtkWidget *mi_lyrics = gtk_menu_item_new_with_label("Editor Testo Brano...");
  GtkWidget *sep2 = gtk_separator_menu_item_new();
  GtkWidget *mi_models =
      gtk_menu_item_new_with_label("Gestione & Download Modelli AI...");
  GtkWidget *mi_upd =
      gtk_menu_item_new_with_label("Controlla Aggiornamenti App...");
  GtkWidget *sep_ai = gtk_separator_menu_item_new();
  GtkWidget *mi_zp = gtk_menu_item_new_with_label("Zoom Tracce + (2x..8x)");
  GtkWidget *mi_zm = gtk_menu_item_new_with_label("Zoom Tracce -");
  GtkWidget *mi_z1 = gtk_menu_item_new_with_label("Zoom Tracce Reset (1x)");
  GtkWidget *sep3 = gtk_separator_menu_item_new();
  GtkWidget *mi_quit = gtk_menu_item_new_with_label("Quit");

  g_signal_connect(mi1, "activate", G_CALLBACK(on_open_split), NULL);
  g_signal_connect(mi2, "activate", G_CALLBACK(on_open_lib), NULL);
  g_signal_connect(mi_dir, "activate", G_CALLBACK(on_set_lib_dir), NULL);
  g_signal_connect(mi_chords, "activate", G_CALLBACK(on_open_chords), NULL);
  g_signal_connect(mi_bass, "activate", G_CALLBACK(on_open_bass), NULL);
  g_signal_connect(mi_guitar, "activate", G_CALLBACK(on_open_guitar), NULL);
  g_signal_connect(mi_lyrics, "activate", G_CALLBACK(on_open_lyrics), NULL);
  g_signal_connect(mi_models, "activate", G_CALLBACK(on_open_models), NULL);
  g_signal_connect(mi_upd, "activate", G_CALLBACK(on_check_updates), NULL);
  g_signal_connect(mi_zp, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)1);
  g_signal_connect(mi_zm, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)-1);
  g_signal_connect(mi_z1, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)0);
  g_signal_connect(mi_quit, "activate", G_CALLBACK(on_menu_quit), NULL);

  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi2);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_dir);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_chords);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_bass);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_guitar);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_lyrics);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep2);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_models);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_upd);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep_ai);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_zp);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_zm);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_z1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep3);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_quit);
  gtk_widget_show_all(menu);
  gtk_menu_button_set_popup(GTK_MENU_BUTTON(mbtn), menu);

  gtk_box_pack_start(GTK_BOX(top), status_lbl, TRUE, TRUE, 0);
  gtk_box_pack_end(GTK_BOX(top), mbtn, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vbox), top, FALSE, FALSE, 0);

  dialogs_init(GTK_WINDOW(main_win), GTK_LABEL(status_lbl), on_song_loaded);
  chord_grid_init(GTK_WINDOW(main_win));
  bass_score_init(GTK_WINDOW(main_win));
  guitar_score_init(GTK_WINDOW(main_win));
  lyrics_init(GTK_WINDOW(main_win));
  models_ui_init(GTK_WINDOW(main_win));
  updater_init(GTK_WINDOW(main_win), GTK_LABEL(status_lbl));

  gtk_box_pack_start(GTK_BOX(vbox), deck_create_widget(), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vbox), mixer_create_widget(), TRUE, TRUE, 0);

  gtk_widget_show_all(main_win);
  g_idle_add(on_startup_restore, NULL);

  gtk_main();
  return 0;
}
