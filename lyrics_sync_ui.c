#include "i18n.h"
#include "library.h"
#include "lrc_engine.h"
#include "lyrics_net.h"
#include "lyrics_sync_ui.h"
#include "player.h"
#include <stdio.h>
#include <string.h>

static GtkWidget *parent_win, *text_view, *ent_artist, *ent_title, *st_lbl;
static GtkTextBuffer *tbuf;
static GtkTextTag *tag_active;
static int last_idx = -1, clicked_line = -1;
static char cur_folder[256] = {0};

static void update_status(const char *msg) {
  char buf[160];
  if (lrc_engine_has_timestamps())
    snprintf(buf, sizeof(buf), "%s [Offset: %+.1fs]", msg,
             lrc_engine_get_offset());
  else
    snprintf(buf, sizeof(buf), "%s", msg);
  gtk_label_set_text(GTK_LABEL(st_lbl), buf);
}

void lyrics_sync_load_song(const char *folder) {
  if (folder != cur_folder) {
    snprintf(cur_folder, sizeof(cur_folder), "%s", folder ? folder : "");
  }
  last_idx = -1;
  clicked_line = -1;
  gtk_text_buffer_set_text(tbuf, "", -1);
  if (!*cur_folder)
    return;

  SongMeta m;
  library_get_meta(cur_folder, &m);
  gchar *sa = g_utf8_make_valid(*m.band ? m.band : m.author, -1),
        *st = g_utf8_make_valid(m.title, -1);
  gtk_entry_set_text(GTK_ENTRY(ent_artist), sa);
  gtk_entry_set_text(GTK_ENTRY(ent_title), st);
  g_free(sa);
  g_free(st);

  gchar *disp = NULL;
  lrc_engine_load(cur_folder, &disp);
  gtk_text_buffer_set_text(tbuf, disp ? disp : "", -1);
  g_free(disp);
  update_status(lrc_engine_has_timestamps() ? TR(STR_SYNC_ST_LRC)
                                            : TR(STR_SYNC_ST_TXT));
}

static void on_fetch(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (!*cur_folder)
    return;
  gchar *art = g_utf8_make_valid(gtk_entry_get_text(GTK_ENTRY(ent_artist)), -1);
  gchar *tit = g_utf8_make_valid(gtk_entry_get_text(GTK_ENTRY(ent_title)), -1);
  gtk_label_set_text(GTK_LABEL(st_lbl), TR(STR_LYR_ST_SEARCHING));
  while (gtk_events_pending())
    gtk_main_iteration();

  gchar *synced = lyrics_net_fetch_synced(art, tit),
        *plain = synced ? NULL : lyrics_net_fetch(art, tit);
  g_free(art);
  g_free(tit);

  if (synced || plain) {
    lrc_engine_parse_and_save(cur_folder, synced ? synced : plain,
                              synced != NULL, true);
    g_free(synced);
    g_free(plain);
    lyrics_sync_load_song(cur_folder);
    update_status(TR(STR_LYR_ST_DOWNLOADED));
  } else
    gtk_label_set_text(GTK_LABEL(st_lbl), TR(STR_LYR_ST_NOTFOUND));
}

static void on_nudge(GtkButton *b, gpointer ms_ptr) {
  (void)b;
  lrc_engine_nudge_offset(cur_folder, (double)(intptr_t)ms_ptr / 1000.0);
  last_idx = -1;
  update_status(TR(STR_SYNC_ST_NUDGED));
}

static void on_align_here(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (clicked_line < 0 || player_get_duration() <= 0.0)
    return;
  lrc_engine_align_to_line(cur_folder, clicked_line,
                           player_get_progress() * player_get_duration());
  last_idx = -1;
  update_status(TR(STR_SYNC_ST_ALIGNED));
}

static void on_export_sb(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (!*cur_folder)
    return;
  SongMeta m;
  library_get_meta(cur_folder, &m);

  GtkWidget *fc = gtk_file_chooser_dialog_new(
      TR(STR_SYNC_BTN_SONGBOOK), GTK_WINDOW(parent_win),
      GTK_FILE_CHOOSER_ACTION_SAVE, "_Cancel", GTK_RESPONSE_CANCEL, "_Save",
      GTK_RESPONSE_ACCEPT, NULL);
  gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);

  char def_name[256];
  snprintf(def_name, sizeof(def_name), "%s_songbook.txt",
           *m.title ? m.title : "song");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), def_name);

  if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
    char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    if (lrc_engine_export_songbook(cur_folder, path))
      gtk_label_set_text(GTK_LABEL(st_lbl), TR(STR_SYNC_ST_SB_OK));
    else
      gtk_label_set_text(GTK_LABEL(st_lbl), TR(STR_SYNC_ST_SB_ERR));
    g_free(path);
  }
  gtk_widget_destroy(fc);
}

static gboolean on_text_click(GtkWidget *w, GdkEventButton *ev, gpointer d) {
  (void)w;
  (void)d;
  gint bx, by;
  GtkTextIter it;
  gtk_text_view_window_to_buffer_coords(GTK_TEXT_VIEW(text_view),
                                        GTK_TEXT_WINDOW_WIDGET, (gint)ev->x,
                                        (gint)ev->y, &bx, &by);
  gtk_text_view_get_iter_at_location(GTK_TEXT_VIEW(text_view), &it, bx, by);
  clicked_line = gtk_text_iter_get_line(&it);
  if (ev->type == GDK_2BUTTON_PRESS && lrc_engine_has_timestamps() &&
      player_get_duration() > 0.0) {
    double sec = lrc_engine_get_line_sec(clicked_line);
    if (sec >= 0.0)
      player_seek((sec + lrc_engine_get_offset()) / player_get_duration());
  }
  return FALSE;
}

void lyrics_sync_tick(int cur_beat) {
  int idx = lrc_engine_get_active_line(cur_beat);
  if (idx >= 0 && idx != last_idx) {
    last_idx = idx;
    GtkTextIter sa, ea, sl, el;
    gtk_text_buffer_get_bounds(tbuf, &sa, &ea);
    gtk_text_buffer_remove_tag(tbuf, tag_active, &sa, &ea);
    gtk_text_buffer_get_iter_at_line(tbuf, &sl, idx);
    el = sl;
    gtk_text_iter_forward_to_line_end(&el);
    gtk_text_buffer_apply_tag(tbuf, tag_active, &sl, &el);
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(text_view), &sl, 0.15, TRUE, 0.0,
                                 0.35);
  }
}

static void on_quit_w(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  gtk_widget_hide(parent_win);
}

GtkWidget *lyrics_sync_create_widget(GtkWindow *win_to_hide) {
  parent_win = GTK_WIDGET(win_to_hide);
  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(
      p,
      "#lyrics-view, #lyrics-view text { background-color: #141518; color: "
      "#e6e8ec; font-size: 20px; }",
      -1, NULL);
  gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                            GTK_STYLE_PROVIDER(p), 650);
  g_object_unref(p);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6),
            *rb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6),
            *sc = gtk_scrolled_window_new(NULL, NULL);
  ent_artist = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(ent_artist), TR(STR_LYR_PH_ARTIST));
  gtk_widget_set_tooltip_text(ent_artist, TR(TIP_LYR_ARTIST));

  ent_title = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(ent_title), TR(STR_LYR_PH_TITLE));
  gtk_widget_set_tooltip_text(ent_title, TR(TIP_LYR_TITLE));

  GtkWidget *bw = gtk_button_new_with_label(TR(STR_LYR_BTN_WEB)),
            *b_exp = gtk_button_new_with_label(TR(STR_SYNC_BTN_SONGBOOK)),
            *bq = gtk_button_new_with_label(TR(STR_LYR_BTN_QUIT));
  gtk_widget_set_tooltip_text(bw, TR(TIP_LYR_WEB));
  gtk_widget_set_tooltip_text(b_exp, TR(TIP_SYNC_SONGBOOK));
  gtk_widget_set_tooltip_text(bq, TR(TIP_LYR_QUIT));

  g_signal_connect(bw, "clicked", G_CALLBACK(on_fetch), NULL);
  g_signal_connect(b_exp, "clicked", G_CALLBACK(on_export_sb), NULL);
  g_signal_connect(bq, "clicked", G_CALLBACK(on_quit_w), NULL);
  gtk_box_pack_start(GTK_BOX(rb), ent_artist, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(rb), ent_title, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(rb), bw, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(rb), b_exp, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(rb), bq, FALSE, FALSE, 0);

  GtkWidget *r_st = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  st_lbl = gtk_label_new(TR(STR_SYNC_ST_DEFAULT));
  gtk_widget_set_halign(st_lbl, GTK_ALIGN_START);
  GtkWidget *b_here = gtk_button_new_with_label(TR(STR_SYNC_BTN_HERE)),
            *bm = gtk_button_new_with_label("-0.5s"),
            *bp = gtk_button_new_with_label("+0.5s");
  gtk_widget_set_tooltip_text(b_here, TR(TIP_SYNC_HERE));
  gtk_widget_set_tooltip_text(bm, TR(TIP_SYNC_MINUS));
  gtk_widget_set_tooltip_text(bp, TR(TIP_SYNC_PLUS));

  g_signal_connect(b_here, "clicked", G_CALLBACK(on_align_here), NULL);
  g_signal_connect(bm, "clicked", G_CALLBACK(on_nudge),
                   (gpointer)(intptr_t)-500);
  g_signal_connect(bp, "clicked", G_CALLBACK(on_nudge),
                   (gpointer)(intptr_t)500);
  gtk_box_pack_start(GTK_BOX(r_st), st_lbl, TRUE, TRUE, 0);
  gtk_box_pack_end(GTK_BOX(r_st), bp, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(r_st), bm, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(r_st), b_here, FALSE, FALSE, 0);

  text_view = gtk_text_view_new();
  gtk_widget_set_name(text_view, "lyrics-view");
  gtk_widget_set_tooltip_text(text_view, TR(TIP_SYNC_TEXT));
  gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);
  gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text_view), FALSE);
  gtk_text_view_set_justification(GTK_TEXT_VIEW(text_view), GTK_JUSTIFY_CENTER);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view), GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_top_margin(GTK_TEXT_VIEW(text_view), 12);
  gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(text_view), 12);
  g_signal_connect(text_view, "button-press-event", G_CALLBACK(on_text_click),
                   NULL);
  tbuf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
  tag_active = gtk_text_buffer_create_tag(
      tbuf, "active", "foreground", "#ffd43b", "weight", PANGO_WEIGHT_BOLD,
      "scale", 1.25, NULL);
  gtk_container_add(GTK_CONTAINER(sc), text_view);

  gtk_box_pack_start(GTK_BOX(vb), rb, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), r_st, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), sc, TRUE, TRUE, 0);
  return vb;
}
