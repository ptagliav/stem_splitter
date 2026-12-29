#include "dialogs_ui.h"
#include "guitar_draw.h"
#include "guitar_mxml.h"
#include "guitar_pdf.h"
#include "guitar_score.h"
#include "guitar_score_ui.h"
#include "metro_gen.h"
#include "player.h"
#include <stdio.h>

static GtkWidget *win, *notebook, *draw_lead, *draw_rhythm;

void guitar_score_show(void) {
  if (guitar_score_get_total_sixteenths() == 0 &&
      !guitar_score_is_analyzing()) {
    guitar_score_analyze();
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

static void draw_analyzing_banner(cairo_t *cr, int w, int h) {
  if (guitar_score_get_total_sixteenths() == 0 && guitar_score_is_analyzing()) {
    cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 0.80);
    cairo_rectangle(cr, 0, h - 32, w, 32);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1.0, 0.9, 0.3);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 13.0);
    cairo_move_to(cr, 14, h - 11);
    cairo_show_text(cr, "Analisi accordi e tablatura chitarra AI in corso...");
  }
}

static gboolean on_draw_lead(GtkWidget *w_area, cairo_t *cr, gpointer d) {
  (void)d;
  int w = gtk_widget_get_allocated_width(w_area);
  int h = gtk_widget_get_allocated_height(w_area);
  guitar_draw_lead_render(cr, w, h, get_current_sixteenth());
  draw_analyzing_banner(cr, w, h);
  return FALSE;
}

static gboolean on_draw_rhythm(GtkWidget *w_area, cairo_t *cr, gpointer d) {
  (void)d;
  int w = gtk_widget_get_allocated_width(w_area);
  int h = gtk_widget_get_allocated_height(w_area);
  guitar_draw_rhythm_render(cr, w, h, get_current_sixteenth());
  draw_analyzing_banner(cr, w, h);
  return FALSE;
}

static void open_exported_file(const char *path) {
  char *uri = g_filename_to_uri(path, NULL, NULL);
  if (uri) {
    g_app_info_launch_default_for_uri(uri, NULL, NULL);
    g_free(uri);
  }
}

static void run_export(bool is_pdf) {
  if (guitar_score_get_total_sixteenths() == 0) {
    if (!guitar_score_is_analyzing())
      guitar_score_analyze();
    GtkWidget *wait_dlg = gtk_message_dialog_new(
        GTK_WINDOW(win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
        "Analisi della chitarra ancora in corso.\nAttendi qualche secondo che "
        "compaiano note e accordi e riprova.");
    gtk_dialog_run(GTK_DIALOG(wait_dlg));
    gtk_widget_destroy(wait_dlg);
    return;
  }

  int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(notebook));
  bool is_rhythm = (page == 1);

  GtkWidget *fc = gtk_file_chooser_dialog_new(
      is_pdf ? (is_rhythm ? "Salva Accordi Accompagnamento PDF"
                          : "Salva Chitarra Solista PDF")
             : (is_rhythm ? "Esporta Accompagnamento MusicXML"
                          : "Esporta Chitarra Solista MusicXML"),
      GTK_WINDOW(win), GTK_FILE_CHOOSER_ACTION_SAVE, "_Annulla",
      GTK_RESPONSE_CANCEL, "_Salva", GTK_RESPONSE_ACCEPT, NULL);
  gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);

  const char *folder = dialogs_get_active_folder();
  char def_name[256];
  snprintf(def_name, sizeof(def_name), "%s_chitarra_%s.%s",
           (folder && *folder) ? folder : "spartito",
           is_rhythm ? "accompagnamento" : "solista",
           is_pdf ? "pdf" : "musicxml");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), def_name);

  if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
    char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    bool ok = is_pdf ? guitar_pdf_export(path, folder, is_rhythm)
                     : guitar_mxml_export(path, folder, is_rhythm);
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
static void on_reanalyze(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  guitar_score_analyze();
}
static void on_quit_score(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  gtk_widget_hide(win);
}

static gboolean on_tick_score(gpointer d) {
  (void)d;
  if (gtk_widget_get_visible(win)) {
    gtk_widget_queue_draw(draw_lead);
    gtk_widget_queue_draw(draw_rhythm);
  }
  return G_SOURCE_CONTINUE;
}

void guitar_score_init(GtkWindow *parent) {
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win),
                       "Chitarra AI — Solista & Accompagnamento");
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 840, 380);
  gtk_container_set_border_width(GTK_CONTAINER(win), 8);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *btn_re = gtk_button_new_with_label("Ricalcola Chitarra AI");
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

  notebook = gtk_notebook_new();
  draw_lead = gtk_drawing_area_new();
  draw_rhythm = gtk_drawing_area_new();
  g_signal_connect(draw_lead, "draw", G_CALLBACK(on_draw_lead), NULL);
  g_signal_connect(draw_rhythm, "draw", G_CALLBACK(on_draw_rhythm), NULL);

  gtk_notebook_append_page(GTK_NOTEBOOK(notebook), draw_lead,
                           gtk_label_new("Chitarra Solista (Spartito + Tab)"));
  gtk_notebook_append_page(
      GTK_NOTEBOOK(notebook), draw_rhythm,
      gtk_label_new("Chitarra Accompagnamento (Accordi + Tab)"));

  gtk_box_pack_start(GTK_BOX(vb), top, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), notebook, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
  g_timeout_add(40, on_tick_score, NULL);
}
