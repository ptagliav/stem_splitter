#include "chord_grid_ui.h"
#include "i18n.h"
#include "lyrics_sync_ui.h"
#include "metro_gen.h"
#include "player.h"
#include <stdbool.h>
#include <stdio.h>

static GtkWidget *win = NULL, *draw_area = NULL;
static guint tick_id = 0;

void chord_grid_show(void) {
  if (!win || !GTK_IS_WIDGET(win))
    return;
  gtk_widget_show_all(win);
  gtk_window_present(GTK_WINDOW(win));
}

void chord_grid_load_song(const char *folder) { lyrics_sync_load_song(folder); }

static int get_current_beat(void) {
  size_t tot = player_get_total_frames();
  return (tot > 0 && metro_get_total_beats() > 0)
             ? metro_get_beat_index((size_t)(player_get_progress() * tot))
             : -1;
}

static gboolean on_draw_12(GtkWidget *w_area, cairo_t *cr, gpointer d) {
  (void)d;
  int w = gtk_widget_get_allocated_width(w_area),
      h = gtk_widget_get_allocated_height(w_area);
  int cur_beat = get_current_beat(),
      cur_bar = (cur_beat >= 0) ? (cur_beat / 4) : 0,
      n_beats = metro_get_total_beats();

  cairo_set_source_rgb(cr, 0.08, 0.09, 0.11);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);
  const char *row_labels[3] = {TR(STR_GRID_ROW_PAST), TR(STR_GRID_ROW_CUR),
                               TR(STR_GRID_ROW_NEXT)};
  double pad = 6.0, label_w = 84.0, cell_w = (w - label_w - pad * 5.0) / 4.0,
         cell_h = (h - pad * 4.0) / 3.0;

  for (int r = 0; r < 3; r++) {
    int bar_idx = cur_bar + (r - 1);
    double y = pad + r * (cell_h + pad);
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.0);
    cairo_set_source_rgb(cr, (r == 1) ? 0.95 : 0.55, (r == 1) ? 0.78 : 0.60,
                         (r == 1) ? 0.15 : 0.68);
    cairo_move_to(cr, pad, y + cell_h * 0.45);
    cairo_show_text(cr, row_labels[r]);

    char bnum[24];
    if (bar_idx >= 0)
      snprintf(bnum, sizeof(bnum), "%s %d", TR(STR_GRID_BAR_PREFIX),
               bar_idx + 1);
    else
      snprintf(bnum, sizeof(bnum), "--");
    cairo_set_font_size(cr, 10.0);
    cairo_move_to(cr, pad, y + cell_h * 0.75);
    cairo_show_text(cr, bnum);

    for (int c = 0; c < 4; c++) {
      int b_idx = bar_idx * 4 + c;
      double x = label_w + pad + c * (cell_w + pad);
      bool valid = (cur_beat >= 0 && b_idx >= 0 && b_idx < n_beats),
           is_now = (valid && b_idx == cur_beat);

      if (is_now)
        cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
      else if (r == 1 && valid)
        cairo_set_source_rgb(cr, 0.18, 0.21, 0.27);
      else if (valid)
        cairo_set_source_rgb(cr, 0.13, 0.15, 0.19);
      else
        cairo_set_source_rgb(cr, 0.10, 0.11, 0.13);
      cairo_rectangle(cr, x, y, cell_w, cell_h);
      cairo_fill(cr);

      cairo_set_source_rgb(cr, (r == 1) ? 0.95 : 0.35, (r == 1) ? 0.78 : 0.39,
                           (r == 1) ? 0.15 : 0.46);
      cairo_set_line_width(cr, (r == 1) ? 2.0 : 1.0);
      cairo_rectangle(cr, x, y, cell_w, cell_h);
      cairo_stroke(cr);

      const char *txt = valid ? metro_get_beat_chord(b_idx) : "--";
      cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                             CAIRO_FONT_WEIGHT_BOLD);
      cairo_set_font_size(cr, 19.0);
      cairo_text_extents_t ext;
      cairo_text_extents(cr, txt, &ext);
      cairo_set_source_rgb(cr, is_now ? 0.05 : 0.94, is_now ? 0.05 : 0.96,
                           is_now ? 0.05 : 0.98);
      cairo_move_to(cr, x + (cell_w - ext.width) * 0.5,
                    y + (cell_h + ext.height) * 0.5);
      cairo_show_text(cr, txt);

      char qnum[8];
      snprintf(qnum, sizeof(qnum), "%d/4", c + 1);
      cairo_set_font_size(cr, 9.5);
      cairo_set_source_rgba(cr, is_now ? 0.1 : 0.7, is_now ? 0.1 : 0.7,
                            is_now ? 0.1 : 0.7, 0.75);
      cairo_move_to(cr, x + 6.0, y + 13.0);
      cairo_show_text(cr, qnum);
    }
  }
  return FALSE;
}

static gboolean on_click_12(GtkWidget *w_area, GdkEventButton *ev, gpointer d) {
  (void)d;
  int cur_beat = get_current_beat();
  size_t tot = player_get_total_frames();
  if (cur_beat < 0 || tot == 0)
    return TRUE;
  int w = gtk_widget_get_allocated_width(w_area),
      h = gtk_widget_get_allocated_height(w_area);
  double pad = 6.0, label_w = 84.0, cell_w = (w - label_w - pad * 5.0) / 4.0,
         cell_h = (h - pad * 4.0) / 3.0;
  int r = (int)((ev->y - pad) / (cell_h + pad)),
      c = (int)((ev->x - label_w - pad) / (cell_w + pad));
  if (r >= 0 && r < 3 && c >= 0 && c < 4) {
    int tb = ((cur_beat / 4) + (r - 1)) * 4 + c;
    if (tb >= 0 && tb < metro_get_total_beats())
      player_seek((double)metro_get_beat_pos(tb) / (double)tot);
  }
  return TRUE;
}

static gboolean on_tick_12(gpointer d) {
  (void)d;
  if (!win || !GTK_IS_WIDGET(win) || !draw_area || !GTK_IS_WIDGET(draw_area)) {
    tick_id = 0;
    return G_SOURCE_REMOVE;
  }
  if (!gtk_widget_get_visible(win))
    return G_SOURCE_CONTINUE;
  gtk_widget_queue_draw(draw_area);
  lyrics_sync_tick(get_current_beat());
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
  draw_area = NULL;
}

void chord_grid_init(GtkWindow *parent) {
  if (tick_id > 0) {
    g_source_remove(tick_id);
    tick_id = 0;
  }

  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), TR(STR_GRID_WIN_TITLE));
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 620, 520);
  gtk_container_set_border_width(GTK_CONTAINER(win), 8);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(on_win_destroy), NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  draw_area = gtk_drawing_area_new();
  gtk_widget_set_size_request(draw_area, -1, 220);
  gtk_widget_set_tooltip_text(draw_area, TR(TIP_GRID_AREA));
  gtk_widget_add_events(draw_area, GDK_BUTTON_PRESS_MASK);
  g_signal_connect(draw_area, "draw", G_CALLBACK(on_draw_12), NULL);
  g_signal_connect(draw_area, "button-press-event", G_CALLBACK(on_click_12),
                   NULL);

  gtk_box_pack_start(GTK_BOX(vb), draw_area, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), lyrics_sync_create_widget(GTK_WINDOW(win)),
                     TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
  tick_id = g_timeout_add(50, on_tick_12, NULL);
}
