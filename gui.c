#include <locale.h>
#include "chord_grid_ui.h"
#include "deck_ui.h"
#include "dialogs_ui.h"
#include "i18n.h"
#include "library.h"
#include "lyrics_ui.h"
#include "mixer_ui.h"
#include "models_ui.h"
#include "net_server.h"
#include "player.h"
#include "score_ui.h"
#include "state.h"
#include "updater.h"
#include <gtk/gtk.h>

static GtkWidget *main_win, *status_lbl;

static void on_tablet_srv_toggled(GtkToggleButton *btn, gpointer d) {
  (void)d;
  if (gtk_toggle_button_get_active(btn)) {
    if (net_server_start(8765)) {
      char ip[64], lbl[96];
      net_server_get_local_ip(ip, sizeof(ip));
      snprintf(lbl, sizeof(lbl), "📱 %s:8765", ip);
      gtk_button_set_label(GTK_BUTTON(btn), lbl);
    } else {
      gtk_toggle_button_set_active(btn, FALSE);
    }
  } else {
    net_server_stop();
    gtk_button_set_label(GTK_BUTTON(btn), "📱 Server Tablet");
  }
}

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
  score_ui_reset();
}

static gboolean on_startup_restore(gpointer data) {
  (void)data;
  char restored[256] = {0};
  library_populate_list(dialogs_get_list_box());
  state_restore_session(dialogs_get_list_box(), restored, sizeof(restored));
  dialogs_set_active_folder(restored);
  chord_grid_load_song(restored);
  lyrics_load_song(restored);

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
      TR(STR_MENU_DIR), GTK_WINDOW(main_win),
      GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, "_Cancel", GTK_RESPONSE_CANCEL,
      "_OK", GTK_RESPONSE_ACCEPT, NULL);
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

static void on_select_lang(GtkMenuItem *m, gpointer lang_ptr) {
  (void)m;
  AppLang chosen = (AppLang)(intptr_t)lang_ptr;
  if (chosen == i18n_get_lang())
    return;
  i18n_set_lang(chosen);
  GtkWidget *dlg = gtk_message_dialog_new(
      GTK_WINDOW(main_win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
      "%s", TR(STR_LANG_CHANGED_MSG));
  gtk_dialog_run(GTK_DIALOG(dlg));
  gtk_widget_destroy(dlg);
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
static void on_open_score(GtkMenuItem *m, gpointer d) {
  (void)m;
  (void)d;
  score_ui_show();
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
static void on_open_about(GtkMenuItem *item, gpointer data) {
  (void)item;
  (void)data;
  const char *authors[] = {"Paolo Tagliavini (ptagliav)", NULL};
  GdkPixbuf *logo = gdk_pixbuf_new_from_file_at_scale("stem_splitter.png", 96, 96, TRUE, NULL);
  if (!logo) {
    logo = gdk_pixbuf_new_from_file_at_scale("/usr/share/icons/hicolor/256x256/apps/stem_splitter.png", 96, 96, TRUE, NULL);
  }
  gtk_show_about_dialog(
      GTK_WINDOW(main_win),
      "program-name", "Stem Split",
      "version", APP_VERSION,
      "comments", "6-Stem AI Audio Splitter, Multitrack Practice DAW & Score/Tab Transcription\n\n"
                  "AI Engines: ONNX Runtime, HTDemucs, Basic Pitch, Beat This!\n"
                  "Audio & DSP: miniaudio, SoundTouch, libsndfile",
      "website", "https://github.com",
      "website-label", "GitHub Repository",
      "authors", authors,
      "license-type", GTK_LICENSE_MIT_X11,
      "logo", logo,
      NULL);
  if (logo) g_object_unref(logo);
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
  setlocale(LC_NUMERIC, "C");
  i18n_init();

  GtkSettings *settings = gtk_settings_get_default();
  if (settings) {
    g_object_set(settings, "gtk-enable-tooltips", TRUE, "gtk-tooltip-timeout",
                 350, NULL);
  }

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
  status_lbl = gtk_label_new(TR(STR_STATUS_SELECT));
  gtk_widget_set_halign(status_lbl, GTK_ALIGN_START);

  GtkWidget *mbtn = gtk_menu_button_new();
  gtk_button_set_label(GTK_BUTTON(mbtn), TR(STR_MENU_BTN));
  gtk_widget_set_tooltip_text(mbtn, TR(STR_STATUS_SELECT));
  gtk_style_context_add_class(gtk_widget_get_style_context(mbtn), "step-btn");

  GtkWidget *menu = gtk_menu_new();
  GtkWidget *mi1 = gtk_menu_item_new_with_label(TR(STR_MENU_SPLIT));
  GtkWidget *mi2 = gtk_menu_item_new_with_label(TR(STR_MENU_LIB));
  GtkWidget *mi_dir = gtk_menu_item_new_with_label(TR(STR_MENU_DIR));
  GtkWidget *sep1 = gtk_separator_menu_item_new();
  GtkWidget *mi_chords = gtk_menu_item_new_with_label(TR(STR_MENU_CHORDS));
  GtkWidget *mi_score = gtk_menu_item_new_with_label(TR(STR_MENU_SCORE));
  GtkWidget *mi_lyrics = gtk_menu_item_new_with_label(TR(STR_MENU_LYRICS));
  GtkWidget *sep2 = gtk_separator_menu_item_new();
  GtkWidget *mi_models = gtk_menu_item_new_with_label(TR(STR_MENU_MODELS));
  GtkWidget *mi_upd = gtk_menu_item_new_with_label(TR(STR_MENU_UPD));
  GtkWidget *sep_ai = gtk_separator_menu_item_new();
  GtkWidget *mi_zp = gtk_menu_item_new_with_label(TR(STR_MENU_ZOOM_IN));
  GtkWidget *mi_zm = gtk_menu_item_new_with_label(TR(STR_MENU_ZOOM_OUT));
  GtkWidget *mi_z1 = gtk_menu_item_new_with_label(TR(STR_MENU_ZOOM_RST));
  GtkWidget *sep3 = gtk_separator_menu_item_new();

  // Sottomenu Lingua / Language (IT / EN / FR / ES)
  GtkWidget *mi_lang = gtk_menu_item_new_with_label(TR(STR_MENU_LANG));
  GtkWidget *lang_sub = gtk_menu_new();
  const char *lang_names[LANG_COUNT] = {"Italiano", "English", "Français",
                                        "Español"};
  for (int l = 0; l < LANG_COUNT; l++) {
    GtkWidget *li = gtk_menu_item_new_with_label(lang_names[l]);
    g_signal_connect(li, "activate", G_CALLBACK(on_select_lang),
                     (gpointer)(intptr_t)l);
    gtk_menu_shell_append(GTK_MENU_SHELL(lang_sub), li);
  }
  gtk_menu_item_set_submenu(GTK_MENU_ITEM(mi_lang), lang_sub);

  GtkWidget *sep4 = gtk_separator_menu_item_new();
  GtkWidget *mi_about = gtk_menu_item_new_with_label("Versione e Credits");
  GtkWidget *mi_quit = gtk_menu_item_new_with_label(TR(STR_MENU_QUIT));

  g_signal_connect(mi1, "activate", G_CALLBACK(on_open_split), NULL);
  g_signal_connect(mi2, "activate", G_CALLBACK(on_open_lib), NULL);
  g_signal_connect(mi_dir, "activate", G_CALLBACK(on_set_lib_dir), NULL);
  g_signal_connect(mi_chords, "activate", G_CALLBACK(on_open_chords), NULL);
  g_signal_connect(mi_score, "activate", G_CALLBACK(on_open_score), NULL);
  g_signal_connect(mi_lyrics, "activate", G_CALLBACK(on_open_lyrics), NULL);
  g_signal_connect(mi_models, "activate", G_CALLBACK(on_open_models), NULL);
  g_signal_connect(mi_upd, "activate", G_CALLBACK(on_check_updates), NULL);
  g_signal_connect(mi_zp, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)1);
  g_signal_connect(mi_zm, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)-1);
  g_signal_connect(mi_z1, "activate", G_CALLBACK(on_zoom_menu),
                   (gpointer)(intptr_t)0);
  g_signal_connect(mi_about, "activate", G_CALLBACK(on_open_about), NULL);
  g_signal_connect(mi_quit, "activate", G_CALLBACK(on_menu_quit), NULL);

  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi2);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_dir);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_chords);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_score);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_lyrics);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep2);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_models);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_upd);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep_ai);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_zp);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_zm);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_z1);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep3);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_lang);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep4);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_about);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi_quit);
  gtk_widget_show_all(menu);
  gtk_menu_button_set_popup(GTK_MENU_BUTTON(mbtn), menu);

  gtk_box_pack_start(GTK_BOX(top), status_lbl, TRUE, TRUE, 0);
  GtkWidget *srv_btn = gtk_toggle_button_new_with_label("📱 Server Tablet");
  gtk_widget_set_tooltip_text(srv_btn, "Abilita server Wi-Fi per separazione AI da tablet Android");
  g_signal_connect(srv_btn, "toggled", G_CALLBACK(on_tablet_srv_toggled), NULL);
  gtk_box_pack_end(GTK_BOX(top), mbtn, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), srv_btn, FALSE, FALSE, 4);
  gtk_box_pack_start(GTK_BOX(vbox), top, FALSE, FALSE, 0);

  dialogs_init(GTK_WINDOW(main_win), GTK_LABEL(status_lbl), on_song_loaded);
  chord_grid_init(GTK_WINDOW(main_win));
  score_ui_init(GTK_WINDOW(main_win));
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
