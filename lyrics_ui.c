#include "i18n.h"
#include "library.h"
#include "lyrics_net.h"
#include "lyrics_ui.h"
#include <stdio.h>
#include <string.h>

static GtkWidget *win, *text_view, *status_lbl, *ent_artist, *ent_title,
    *btn_web;
static GtkTextBuffer *buf;
static char cur_folder[256] = {0};

void lyrics_show(void) {
  gtk_widget_show_all(win);
  gtk_window_present(GTK_WINDOW(win));
}

static void save_to_disk(void) {
  if (!*cur_folder)
    return;
  GtkTextIter start, end;
  gtk_text_buffer_get_bounds(buf, &start, &end);
  gchar *txt = gtk_text_buffer_get_text(buf, &start, &end, FALSE);

  char path[768];
  snprintf(path, sizeof(path), "%s/%s/lyrics.txt", library_get_dir(),
           cur_folder);
  g_file_set_contents(path, txt, -1, NULL);
  g_free(txt);
}

void lyrics_load_song(const char *folder) {
  snprintf(cur_folder, sizeof(cur_folder), "%s", folder ? folder : "");
  gtk_text_buffer_set_text(buf, "", -1);
  gtk_widget_set_sensitive(btn_web, *cur_folder != '\0');

  if (!*cur_folder) {
    gtk_entry_set_text(GTK_ENTRY(ent_artist), "");
    gtk_entry_set_text(GTK_ENTRY(ent_title), "");
    gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_NONE));
    return;
  }

  SongMeta m;
  library_get_meta(cur_folder, &m);
  gchar *safe_artist = g_utf8_make_valid(*m.band ? m.band : m.author, -1);
  gchar *safe_title = g_utf8_make_valid(m.title, -1);
  gtk_entry_set_text(GTK_ENTRY(ent_artist), safe_artist);
  gtk_entry_set_text(GTK_ENTRY(ent_title), safe_title);
  g_free(safe_artist);
  g_free(safe_title);
  gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_READY));

  char path[768];
  snprintf(path, sizeof(path), "%s/%s/lyrics.txt", library_get_dir(),
           cur_folder);
  gchar *contents = NULL;
  if (g_file_get_contents(path, &contents, NULL, NULL)) {
    gchar *valid_txt = g_utf8_make_valid(contents, -1);
    gtk_text_buffer_set_text(buf, valid_txt, -1);
    g_free(valid_txt);
    g_free(contents);
  }
}

static void on_fetch_web(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  gchar *artist =
      g_utf8_make_valid(gtk_entry_get_text(GTK_ENTRY(ent_artist)), -1);
  gchar *title =
      g_utf8_make_valid(gtk_entry_get_text(GTK_ENTRY(ent_title)), -1);
  if (!title || !*title) {
    g_free(artist);
    g_free(title);
    return;
  }

  gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_SEARCHING));
  while (gtk_events_pending())
    gtk_main_iteration();

  gchar *lyrics = lyrics_net_fetch(artist, title);
  g_free(artist);
  g_free(title);

  if (lyrics) {
    gchar *valid_lyrics = g_utf8_make_valid(lyrics, -1);
    gtk_text_buffer_set_text(buf, valid_lyrics, -1);
    g_free(valid_lyrics);
    g_free(lyrics);
    save_to_disk();
    gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_DOWNLOADED));
  } else {
    gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_NOTFOUND));
  }
}

static void on_save_lyrics(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  save_to_disk();
  gtk_label_set_text(GTK_LABEL(status_lbl), TR(STR_LYR_ST_SAVED));
}
static void on_quit_lyrics(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  save_to_disk();
  gtk_widget_hide(win);
}

void lyrics_init(GtkWindow *parent) {
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), TR(STR_LYR_WIN_TITLE));
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 520, 480);
  gtk_container_set_border_width(GTK_CONTAINER(win), 10);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);

  GtkWidget *r_search = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  ent_artist = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(ent_artist), TR(STR_LYR_PH_ARTIST));
  gtk_widget_set_tooltip_text(ent_artist, TR(TIP_LYR_ARTIST));

  ent_title = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(ent_title), TR(STR_LYR_PH_TITLE));
  gtk_widget_set_tooltip_text(ent_title, TR(TIP_LYR_TITLE));

  btn_web = gtk_button_new_with_label(TR(STR_LYR_BTN_WEB));
  gtk_widget_set_tooltip_text(btn_web, TR(TIP_LYR_WEB));
  g_signal_connect(btn_web, "clicked", G_CALLBACK(on_fetch_web), NULL);

  gtk_box_pack_start(GTK_BOX(r_search), ent_artist, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r_search), ent_title, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r_search), btn_web, FALSE, FALSE, 0);

  GtkWidget *r_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  status_lbl = gtk_label_new(TR(STR_LYR_ST_NONE));
  gtk_widget_set_halign(status_lbl, GTK_ALIGN_START);
  GtkWidget *btn_save = gtk_button_new_with_label(TR(STR_LYR_BTN_SAVE));
  GtkWidget *btn_quit = gtk_button_new_with_label(TR(STR_LYR_BTN_QUIT));
  gtk_widget_set_tooltip_text(btn_save, TR(TIP_LYR_SAVE));
  gtk_widget_set_tooltip_text(btn_quit, TR(TIP_LYR_QUIT));
  g_signal_connect(btn_save, "clicked", G_CALLBACK(on_save_lyrics), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_lyrics), NULL);

  gtk_box_pack_start(GTK_BOX(r_top), status_lbl, TRUE, TRUE, 0);
  gtk_box_pack_end(GTK_BOX(r_top), btn_quit, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(r_top), btn_save, FALSE, FALSE, 0);

  GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
  text_view = gtk_text_view_new();
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view), GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text_view), 8);
  gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text_view), 8);
  gtk_text_view_set_top_margin(GTK_TEXT_VIEW(text_view), 8);
  buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
  gtk_container_add(GTK_CONTAINER(sc), text_view);

  gtk_box_pack_start(GTK_BOX(vb), r_search, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), r_top, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), sc, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
}
