#include "bass_draw.h"
#include "bass_mxml.h"
#include "bass_pdf.h"
#include "bass_score.h"
#include "dialogs_ui.h"
#include "drum_draw.h"
#include "drum_mxml.h"
#include "drum_pdf.h"
#include "drum_score.h"
#include "guitar_draw.h"
#include "guitar_mxml.h"
#include "guitar_pdf.h"
#include "guitar_score.h"
#include "metro_gen.h"
#include "piano_draw.h"
#include "piano_mxml.h"
#include "piano_pdf.h"
#include "piano_score.h"
#include "player.h"
#include "score_ui.h"
#include "vocal_draw.h"
#include "vocal_mxml.h"
#include "vocal_pdf.h"
#include "vocal_score.h"
#include <stdio.h>

static GtkWidget *win = NULL;
static GtkWidget *combo_track = NULL;
static GtkWidget *combo_mode = NULL;
static GtkWidget *lbl_mode = NULL;
static GtkWidget *draw_area = NULL;
static guint tick_id = 0;

static ScoreTrackType current_track = SCORE_TRACK_BASS;
static bool current_is_rhythm = false;
static bool track_analyzed_for_song[5] = {false, false, false, false, false};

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

static void sync_controls_visibility(void) {
  if (!combo_mode || !lbl_mode)
    return;
  bool has_modes = (current_track == SCORE_TRACK_GUITAR ||
                    current_track == SCORE_TRACK_PIANO);
  gtk_widget_set_visible(lbl_mode, has_modes);
  gtk_widget_set_visible(combo_mode, has_modes);
}

static void trigger_track_analysis(ScoreTrackType trk) {
  track_analyzed_for_song[trk] = true;
  switch (trk) {
  case SCORE_TRACK_DRUMS:
    if (!drum_score_is_analyzing())
      drum_score_analyze();
    break;
  case SCORE_TRACK_BASS:
    if (!bass_score_is_analyzing())
      bass_score_analyze();
    break;
  case SCORE_TRACK_VOCALS:
    if (!vocal_score_is_analyzing())
      vocal_score_analyze();
    break;
  case SCORE_TRACK_GUITAR:
    if (!guitar_score_is_analyzing())
      guitar_score_analyze();
    break;
  case SCORE_TRACK_PIANO:
    if (!piano_score_is_analyzing())
      piano_score_analyze();
    break;
  }
}

static void ensure_track_analyzed(ScoreTrackType trk) {
  if (!track_analyzed_for_song[trk]) {
    trigger_track_analysis(trk);
  }
}

void score_ui_reset(void) {
  for (int i = 0; i < 5; i++) {
    track_analyzed_for_song[i] = false;
  }
  if (win && GTK_IS_WIDGET(win) && gtk_widget_get_visible(win)) {
    trigger_track_analysis(current_track);
  }
}

void score_ui_show(void) {
  if (!win || !GTK_IS_WIDGET(win))
    return;
  ensure_track_analyzed(current_track);
  gtk_widget_show_all(win);
  sync_controls_visibility();
  gtk_window_present(GTK_WINDOW(win));
}

void score_ui_show_track(ScoreTrackType track) {
  current_track = track;
  if (combo_track && GTK_IS_COMBO_BOX(combo_track)) {
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo_track), (int)track);
  }
  score_ui_show();
}

static void draw_banner(cairo_t *cr, int w, int h, const char *msg) {
  cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 0.82);
  cairo_rectangle(cr, 0, h - 32, w, 32);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, 1.0, 0.9, 0.3);
  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 13.0);
  cairo_move_to(cr, 14, h - 11);
  cairo_show_text(cr, msg);
}

static gboolean on_draw_score(GtkWidget *w_area, cairo_t *cr, gpointer d) {
  (void)d;
  int w = gtk_widget_get_allocated_width(w_area);
  int h = gtk_widget_get_allocated_height(w_area);
  int cur_16th = get_current_sixteenth();

  switch (current_track) {
  case SCORE_TRACK_DRUMS:
    drum_draw_render(cr, w, h, cur_16th);
    if (drum_score_is_analyzing())
      draw_banner(cr, w, h, "Analisi groove Batteria in corso...");
    break;
  case SCORE_TRACK_BASS:
    bass_draw_render(cr, w, h, cur_16th);
    if (bass_score_is_analyzing())
      draw_banner(cr, w, h,
                  "Analisi spartito e tablatura Basso AI in corso...");
    break;
  case SCORE_TRACK_VOCALS:
    vocal_draw_render(cr, w, h, cur_16th);
    if (vocal_score_is_analyzing())
      draw_banner(cr, w, h, "Analisi melodia Voce AI in corso...");
    break;
  case SCORE_TRACK_GUITAR:
    if (current_is_rhythm)
      guitar_draw_rhythm_render(cr, w, h, cur_16th);
    else
      guitar_draw_lead_render(cr, w, h, cur_16th);
    if (guitar_score_is_analyzing())
      draw_banner(cr, w, h,
                  "Analisi accordi e tablatura Chitarra AI in corso...");
    break;
  case SCORE_TRACK_PIANO:
    if (current_is_rhythm)
      piano_draw_rhythm_render(cr, w, h, cur_16th);
    else
      piano_draw_lead_render(cr, w, h, cur_16th);
    if (piano_score_is_analyzing())
      draw_banner(cr, w, h, "Analisi Grand Staff Pianoforte AI in corso...");
    break;
  }
  return FALSE;
}

static void on_track_changed(GtkComboBox *cb, gpointer d) {
  (void)d;
  int idx = gtk_combo_box_get_active(cb);
  if (idx >= 0 && idx <= 4) {
    current_track = (ScoreTrackType)idx;
    sync_controls_visibility();
    ensure_track_analyzed(current_track);
    if (draw_area && GTK_IS_WIDGET(draw_area))
      gtk_widget_queue_draw(draw_area);
  }
}

static void on_mode_changed(GtkComboBox *cb, gpointer d) {
  (void)d;
  current_is_rhythm = (gtk_combo_box_get_active(cb) == 1);
  if (draw_area && GTK_IS_WIDGET(draw_area))
    gtk_widget_queue_draw(draw_area);
}

static void open_exported_file(const char *path) {
  char *uri = g_filename_to_uri(path, NULL, NULL);
  if (uri) {
    g_app_info_launch_default_for_uri(uri, NULL, NULL);
    g_free(uri);
  }
}

static void run_export(bool is_pdf) {
  int tot = 0;
  switch (current_track) {
  case SCORE_TRACK_DRUMS:
    tot = drum_score_get_total_sixteenths();
    break;
  case SCORE_TRACK_BASS:
    tot = bass_score_get_total_sixteenths();
    break;
  case SCORE_TRACK_VOCALS:
    tot = vocal_score_get_total_sixteenths();
    break;
  case SCORE_TRACK_GUITAR:
    tot = guitar_score_get_total_sixteenths();
    break;
  case SCORE_TRACK_PIANO:
    tot = piano_score_get_total_sixteenths();
    break;
  }

  if (tot == 0) {
    ensure_track_analyzed(current_track);
    GtkWidget *wait_dlg = gtk_message_dialog_new(
        GTK_WINDOW(win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
        "Analisi dello strumento ancora in corso.\nAttendi qualche secondo che "
        "compaiano le note e riprova.");
    gtk_dialog_run(GTK_DIALOG(wait_dlg));
    gtk_widget_destroy(wait_dlg);
    return;
  }

  const char *trk_slug = "spartito";
  switch (current_track) {
  case SCORE_TRACK_DRUMS:
    trk_slug = "batteria";
    break;
  case SCORE_TRACK_BASS:
    trk_slug = "basso";
    break;
  case SCORE_TRACK_VOCALS:
    trk_slug = "voce";
    break;
  case SCORE_TRACK_GUITAR:
    trk_slug = "chitarra";
    break;
  case SCORE_TRACK_PIANO:
    trk_slug = "pianoforte";
    break;
  }

  const char *mode_slug =
      (current_track == SCORE_TRACK_GUITAR ||
       current_track == SCORE_TRACK_PIANO)
          ? (current_is_rhythm ? "_accompagnamento" : "_solista")
          : "";

  GtkWidget *fc = gtk_file_chooser_dialog_new(
      is_pdf ? "Esporta Spartito PDF" : "Esporta Spartito MusicXML",
      GTK_WINDOW(win), GTK_FILE_CHOOSER_ACTION_SAVE, "_Annulla",
      GTK_RESPONSE_CANCEL, "_Salva", GTK_RESPONSE_ACCEPT, NULL);
  gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);

  const char *folder = dialogs_get_active_folder();
  char def_name[256];
  snprintf(def_name, sizeof(def_name), "%s_%s%s.%s",
           (folder && *folder) ? folder : "spartito", trk_slug, mode_slug,
           is_pdf ? "pdf" : "musicxml");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), def_name);

  if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
    char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    bool ok = false;
    switch (current_track) {
    case SCORE_TRACK_DRUMS:
      ok = is_pdf ? drum_pdf_export(path, folder)
                  : drum_mxml_export(path, folder);
      break;
    case SCORE_TRACK_BASS:
      ok = is_pdf ? bass_pdf_export(path, folder)
                  : bass_mxml_export(path, folder);
      break;
    case SCORE_TRACK_VOCALS:
      ok = is_pdf ? vocal_pdf_export(path, folder)
                  : vocal_mxml_export(path, folder);
      break;
    case SCORE_TRACK_GUITAR:
      ok = is_pdf ? guitar_pdf_export(path, folder, current_is_rhythm)
                  : guitar_mxml_export(path, folder, current_is_rhythm);
      break;
    case SCORE_TRACK_PIANO:
      ok = is_pdf ? piano_pdf_export(path, folder, current_is_rhythm)
                  : piano_mxml_export(path, folder, current_is_rhythm);
      break;
    }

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
  trigger_track_analysis(current_track);
}

static void on_quit_score(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (win && GTK_IS_WIDGET(win))
    gtk_widget_hide(win);
}
static gboolean on_tick_score(gpointer d) {
  (void)d;
  if (!win || !GTK_IS_WIDGET(win)) {
    tick_id = 0;
    return G_SOURCE_REMOVE;
  }
  if (gtk_widget_get_visible(win) && draw_area && GTK_IS_WIDGET(draw_area)) {
    gtk_widget_queue_draw(draw_area);
  }
  return G_SOURCE_CONTINUE;
}
static void on_win_destroy(GtkWidget *w, gpointer d) {
  (void)w;
  (void)d;
  if (tick_id > 0) {
    g_source_remove(tick_id);
    tick_id = 0;
  }
  win = NULL;
  combo_track = NULL;
  combo_mode = NULL;
  lbl_mode = NULL;
  draw_area = NULL;
}
void score_ui_init(GtkWindow *parent) {
  if (tick_id > 0) {
    g_source_remove(tick_id);
    tick_id = 0;
  }
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "Spartito & Tablatura (AI)");
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 880, 440);
  gtk_container_set_border_width(GTK_CONTAINER(win), 8);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(on_win_destroy), NULL);
  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  // Selettore Traccia (ordine: Drums, Bass, Vocals, Guitar, Piano)
  GtkWidget *lbl_trk = gtk_label_new("Traccia:");
  combo_track = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_track),
                                 "Batteria (Notazione GM)");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_track),
                                 "Basso (Chiave di Fa + Tab)");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_track),
                                 "Voce (Chiave di Violino + Testo)");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_track),
                                 "Chitarra (Violino 8vb + Tab)");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_track),
                                 "Pianoforte (Grand Staff)");
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo_track), (int)current_track);
  g_signal_connect(combo_track, "changed", G_CALLBACK(on_track_changed), NULL);
  // Selettore Modalità (Solista / Accompagnamento)
  lbl_mode = gtk_label_new("Modalità:");
  combo_mode = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_mode), "Solista");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_mode),
                                 "Accompagnamento");
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo_mode), 0);
  g_signal_connect(combo_mode, "changed", G_CALLBACK(on_mode_changed), NULL);
  GtkWidget *btn_re = gtk_button_new_with_label("Ricalcola AI");
  GtkWidget *btn_mxml = gtk_button_new_with_label("Esporta MusicXML...");
  GtkWidget *btn_pdf = gtk_button_new_with_label("Esporta PDF...");
  GtkWidget *btn_quit = gtk_button_new_with_label("Quit");
  g_signal_connect(btn_re, "clicked", G_CALLBACK(on_reanalyze), NULL);
  g_signal_connect(btn_mxml, "clicked", G_CALLBACK(on_export_mxml), NULL);
  g_signal_connect(btn_pdf, "clicked", G_CALLBACK(on_export_pdf), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_score), NULL);
  gtk_box_pack_start(GTK_BOX(top), lbl_trk, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(top), combo_track, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(top), lbl_mode, FALSE, FALSE, 4);
  gtk_box_pack_start(GTK_BOX(top), combo_mode, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(top), btn_re, FALSE, FALSE, 6);
  gtk_box_pack_end(GTK_BOX(top), btn_quit, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), btn_pdf, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), btn_mxml, FALSE, FALSE, 0);
  draw_area = gtk_drawing_area_new();
  g_signal_connect(draw_area, "draw", G_CALLBACK(on_draw_score), NULL);
  gtk_box_pack_start(GTK_BOX(vb), top, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), draw_area, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
  tick_id = g_timeout_add(40, on_tick_score, NULL);
}
