#include "bass_draw.h"
#include "bass_mxml.h"
#include "bass_pdf.h"
#include "bass_score.h"
#include "bass_score_ui.h"
#include "dialogs_ui.h"
#include "library.h"
#include "metro_gen.h"
#include "player.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <shellapi.h>
#include <windows.h>
#endif

static GtkWidget *win, *draw_area;

void bass_score_show(void) {
  if (bass_score_get_total_sixteenths() == 0 && !bass_score_is_analyzing()) {
    bass_score_analyze();
  }
  gtk_widget_show_all(win);
  gtk_window_present(GTK_WINDOW(win));
}

static int get_current_sixteenth(void) {
  size_t tot = player_get_total_frames();
  int n_beats = metro_get_total_beats();
  if (tot == 0 || n_beats <= 0)
    return -1;
  size_t pos = (size_t)(player_get_progress() * tot);
  int b = metro_get_beat_index(pos);
  size_t s = metro_get_beat_pos(b);
  size_t e = (b + 1 < n_beats) ? metro_get_beat_pos(b + 1) : tot;
  int sub = 0;
  if (e > s && pos > s) {
    sub = (int)(((pos - s) * 4) / (e - s));
    if (sub > 3)
      sub = 3;
  }
  return b * 4 + sub;
}

static gboolean on_draw_score(GtkWidget *w_area, cairo_t *cr, gpointer d) {
  (void)d;
  int w = gtk_widget_get_allocated_width(w_area);
  int h = gtk_widget_get_allocated_height(w_area);
  bass_draw_render(cr, w, h, get_current_sixteenth());
  if (bass_score_get_total_sixteenths() == 0 && bass_score_is_analyzing()) {
    cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 0.75);
    cairo_rectangle(cr, 0, h - 32, w, 32);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1.0, 0.9, 0.3);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 13.0);
    cairo_move_to(cr, 14, h - 11);
    cairo_show_text(
        cr,
        "Analisi spartito del basso AI in corso... attendere qualche secondo.");
  }
  return FALSE;
}

static void on_reanalyze(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  const char *folder = dialogs_get_active_folder();
  if (folder && *folder) {
    char dir[768];
    snprintf(dir, sizeof(dir), "%s/%s", library_get_dir(), folder);
    metro_rebuild_for_dir(dir);
  }
  bass_score_analyze();
  gtk_widget_queue_draw(draw_area);
}

static void open_exported_file(const char *path) {
#ifdef _WIN32
  ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
#else
  char cmd[1024];
  snprintf(cmd, sizeof(cmd), "xdg-open \"%s\" >/dev/null 2>&1 &", path);
  int r = system(cmd);
  (void)r;
#endif
}

static void run_export(bool is_pdf) {
  if (bass_score_get_total_sixteenths() == 0) {
    if (!bass_score_is_analyzing())
      bass_score_analyze();
    GtkWidget *wait_dlg = gtk_message_dialog_new(
        GTK_WINDOW(win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
        "Analisi dello spartito del basso ancora in corso.\nAttendi qualche "
        "secondo che compaiano le note sullo spartito e riprova.");
    gtk_dialog_run(GTK_DIALOG(wait_dlg));
    gtk_widget_destroy(wait_dlg);
    return;
  }

  GtkWidget *fc = gtk_file_chooser_dialog_new(
      is_pdf ? "Salva Spartito PDF" : "Esporta MusicXML", GTK_WINDOW(win),
      GTK_FILE_CHOOSER_ACTION_SAVE, "_Annulla", GTK_RESPONSE_CANCEL, "_Salva",
      GTK_RESPONSE_ACCEPT, NULL);
  gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);

  const char *folder = dialogs_get_active_folder();
  char def_name[256];
  snprintf(def_name, sizeof(def_name), "%s_basso.%s",
           (folder && *folder) ? folder : "spartito",
           is_pdf ? "pdf" : "musicxml");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), def_name);

  if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
    char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    bool ok =
        is_pdf ? bass_pdf_export(path, folder) : bass_mxml_export(path, folder);
    if (ok && is_pdf) {
      open_exported_file(path);
    } else if (ok) {
      GtkWidget *msg = gtk_message_dialog_new(GTK_WINDOW(win), GTK_DIALOG_MODAL,
                                              GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                              "MusicXML salvato:\n%s", path);
      gtk_dialog_run(GTK_DIALOG(msg));
      gtk_widget_destroy(msg);
    } else {
      GtkWidget *err = gtk_message_dialog_new(
          GTK_WINDOW(win), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
          "Errore durante il salvataggio del file.");
      gtk_dialog_run(GTK_DIALOG(err));
      gtk_widget_destroy(err);
    }
    g_free(path);
  }
  gtk_widget_destroy(fc);
}

static void on_export_pdf(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  run_export(true);
}
static void on_export_mxml(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  run_export(false);
}
static void on_quit_score(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  gtk_widget_hide(win);
}
static gboolean on_tick_score(gpointer d) {
  (void)d;
  if (gtk_widget_get_visible(win))
    gtk_widget_queue_draw(draw_area);
  return G_SOURCE_CONTINUE;
}

void bass_score_init(GtkWindow *parent) {
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "Spartito & Tablatura Basso 4 Corde");
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 780, 345);
  gtk_container_set_border_width(GTK_CONTAINER(win), 8);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6),
            *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *btn_re = gtk_button_new_with_label("Ricalcola");
  GtkWidget *btn_mxml = gtk_button_new_with_label("Esporta MusicXML...");
  GtkWidget *btn_pdf = gtk_button_new_with_label("Esporta PDF...");
  GtkWidget *btn_quit = gtk_button_new_with_label("Quit");
  g_signal_connect(btn_re, "clicked", G_CALLBACK(on_reanalyze), NULL);
  g_signal_connect(btn_mxml, "clicked", G_CALLBACK(on_export_mxml), NULL);
  g_signal_connect(btn_pdf, "clicked", G_CALLBACK(on_export_pdf), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_score), NULL);

  gtk_box_pack_start(GTK_BOX(top), btn_re, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), btn_quit, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), btn_pdf, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), btn_mxml, FALSE, FALSE, 0);

  draw_area = gtk_drawing_area_new();
  g_signal_connect(draw_area, "draw", G_CALLBACK(on_draw_score), NULL);

  gtk_box_pack_start(GTK_BOX(vb), top, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), draw_area, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
  g_timeout_add(40, on_tick_score, NULL);
}
