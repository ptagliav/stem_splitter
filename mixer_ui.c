#include "mixer_ui.h"
#include "player.h"
#include "stem_store.h"
#include <math.h>

static GtkWidget *track_rows[STEMS];
static GtkWidget *vu_bars[STEMS];
static GtkWidget *sliders[STEMS];
static GtkWidget *mute_btns[STEMS];
static GtkWidget *solo_btns[STEMS];
static GtkWidget *wave_areas[STEMS];
static guint mixer_tick_id = 0;
static double zoom_level = 1.0;
static int drag_mode = 0; // 0=none, 1=seek, 2=start_bar, 3=stop_bar

static const double STEM_RGB[STEMS][3] = {
    {1.00, 0.57, 0.17}, // 0: Drums
    {0.20, 0.60, 0.94}, // 1: Bass
    {0.68, 0.24, 0.79}, // 2: Other
    {0.13, 0.79, 0.59}, // 3: Vocals
    {0.96, 0.35, 0.45}, // 4: Guitar
    {0.25, 0.82, 0.92}, // 5: Piano
    {0.95, 0.80, 0.15}  // 6: Click Metronomo
};

static void apply_mixer_css(void) {
  const char *css =
      ".track-row { background-color: #181a1f; border: 1px solid #323640; "
      "border-radius: 5px; padding: 3px; }"
      ".sm-btn { background: #2c303a; color: #b0b6c2; font-weight: bold; "
      "border-radius: 3px; border: 1px solid #454b59; padding: 1px 6px; "
      "min-width: 26px; }"
      ".mute-btn:checked { background: #c92a2a; color: #ffffff; border-color: "
      "#ff6b6b; }"
      ".solo-btn:checked { background: #e67700; color: #ffffff; border-color: "
      "#fcc419; }"
      "progressbar progress { background-color: #39ff88; min-height: 4px; }"
      "progressbar trough   { background-color: #0e1013; min-height: 4px; }";
  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                            GTK_STYLE_PROVIDER(p), 600);
  g_object_unref(p);
}

static void update_optional_rows_visibility(void) {
  for (int s = 4; s <= 5; s++) {
    if (track_rows[s] && GTK_IS_WIDGET(track_rows[s])) {
      bool has_stem = (player_get_stem_buffer(s) != NULL);
      if (has_stem) {
        gtk_widget_set_no_show_all(track_rows[s], FALSE);
        gtk_widget_show_all(track_rows[s]);
      } else {
        gtk_widget_set_no_show_all(track_rows[s], TRUE);
        gtk_widget_hide(track_rows[s]);
      }
    }
  }
}

void mixer_sync_ui(void) {
  update_optional_rows_visibility();
  for (int i = 0; i < STEMS; i++) {
    if (sliders[i] && GTK_IS_RANGE(sliders[i]))
      gtk_range_set_value(GTK_RANGE(sliders[i]), player_get_gain(i) * 100.0);
    if (mute_btns[i] && GTK_IS_TOGGLE_BUTTON(mute_btns[i]))
      gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(mute_btns[i]),
                                   player_get_mute(i));
    if (solo_btns[i] && GTK_IS_TOGGLE_BUTTON(solo_btns[i]))
      gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(solo_btns[i]),
                                   player_get_solo(i));
  }
}

void mixer_set_zoom(int op) {
  if (op == 0)
    zoom_level = 1.0;
  else if (op > 0 && zoom_level < 8.0)
    zoom_level *= 2.0;
  else if (op < 0 && zoom_level > 1.0)
    zoom_level *= 0.5;
}

static void get_view_window(double *v_start, double *v_end) {
  double span = 1.0 / zoom_level;
  double center = player_get_progress();
  double s = center - span * 0.5;
  if (s < 0.0)
    s = 0.0;
  if (s + span > 1.0)
    s = 1.0 - span;
  *v_start = s;
  *v_end = s + span;
}

static double x_to_frac(double x, int w) {
  double vs, ve;
  get_view_window(&vs, &ve);
  double f = vs + (x / (double)w) * (ve - vs);
  if (f < 0.0)
    f = 0.0;
  if (f > 1.0)
    f = 1.0;
  return f;
}

static double frac_to_x(double frac, int w) {
  double vs, ve;
  get_view_window(&vs, &ve);
  return ((frac - vs) / (ve - vs)) * (double)w;
}

static gboolean on_draw_wave(GtkWidget *widget, cairo_t *cr, gpointer idx_ptr) {
  int s = (int)(intptr_t)idx_ptr;
  int w = gtk_widget_get_allocated_width(widget);
  int h = gtk_widget_get_allocated_height(widget);
  double mid = h * 0.5;

  cairo_set_source_rgb(cr, 0.08, 0.09, 0.11);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  if (player_get_duration() <= 0.0)
    return FALSE;

  double vs, ve;
  get_view_window(&vs, &ve);
  double ls = player_get_loop_start();
  double le = player_get_loop_end();
  double x_start = frac_to_x(ls, w);
  double x_stop = frac_to_x(le, w);

  cairo_set_source_rgba(cr, 0.25, 0.75, 0.45, 0.10);
  cairo_rectangle(cr, x_start, 0, x_stop - x_start, h);
  cairo_fill(cr);

  cairo_set_source_rgb(cr, STEM_RGB[s][0], STEM_RGB[s][1], STEM_RGB[s][2]);
  for (int x = 0; x < w; x++) {
    double f = vs + ((double)x / w) * (ve - vs);
    int bin = (int)(f * WAVE_BINS);
    double amp = player_get_wave_peak(s, bin) * (mid - 2.0);
    if (amp < 1.0)
      amp = 1.0;
    cairo_move_to(cr, x + 0.5, mid - amp);
    cairo_line_to(cr, x + 0.5, mid + amp);
  }
  cairo_stroke(cr);

  if (x_start >= -2 && x_start <= w + 2) {
    cairo_set_source_rgb(cr, 0.18, 0.85, 0.40);
    cairo_set_line_width(cr, 2.0);
    cairo_move_to(cr, x_start, 0);
    cairo_line_to(cr, x_start, h);
    cairo_stroke(cr);
  }

  if (x_stop >= -2 && x_stop <= w + 2) {
    cairo_set_source_rgb(cr, 0.95, 0.25, 0.25);
    cairo_set_line_width(cr, 2.0);
    cairo_move_to(cr, x_stop, 0);
    cairo_line_to(cr, x_stop, h);
    cairo_stroke(cr);
  }

  double px = frac_to_x(player_get_progress(), w);
  if (px >= 0 && px <= w) {
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, px, 0);
    cairo_line_to(cr, px, h);
    cairo_stroke(cr);
  }
  return FALSE;
}

static gboolean on_wave_press(GtkWidget *w_area, GdkEventButton *ev,
                              gpointer d) {
  if (player_get_duration() <= 0.0)
    return TRUE;
  int w = gtk_widget_get_allocated_width(w_area);
  double f = x_to_frac(ev->x, w);
  double x_start = frac_to_x(player_get_loop_start(), w);
  double x_stop = frac_to_x(player_get_loop_end(), w);

  if (ev->button == 3 || fabs(ev->x - x_stop) < 8.0) {
    drag_mode = 3;
    player_set_loop_bounds(player_get_loop_start(), f);
  } else if (fabs(ev->x - x_start) < 8.0) {
    drag_mode = 2;
    player_set_loop_bounds(f, player_get_loop_end());
  } else {
    drag_mode = 1;
    player_seek(f);
  }
  return TRUE;
}

static gboolean on_wave_motion(GtkWidget *w_area, GdkEventMotion *ev,
                               gpointer d) {
  if (drag_mode == 0 || player_get_duration() <= 0.0)
    return FALSE;
  int w = gtk_widget_get_allocated_width(w_area);
  double f = x_to_frac(ev->x, w);
  if (drag_mode == 1)
    player_seek(f);
  else if (drag_mode == 2)
    player_set_loop_bounds(f, player_get_loop_end());
  else if (drag_mode == 3)
    player_set_loop_bounds(player_get_loop_start(), f);
  return TRUE;
}

static gboolean on_wave_release(GtkWidget *w, GdkEventButton *ev, gpointer d) {
  drag_mode = 0;
  return TRUE;
}
static void on_vol(GtkRange *r, gpointer idx) {
  player_set_gain((int)(intptr_t)idx, (float)(gtk_range_get_value(r) / 100.0));
}
static void on_mute(GtkToggleButton *b, gpointer idx) {
  player_set_mute((int)(intptr_t)idx, gtk_toggle_button_get_active(b));
}
static void on_solo(GtkToggleButton *b, gpointer idx) {
  player_set_solo((int)(intptr_t)idx, gtk_toggle_button_get_active(b));
}

static gboolean on_mixer_tick(gpointer d) {
  if (!track_rows[0] || !GTK_IS_WIDGET(track_rows[0])) {
    mixer_tick_id = 0;
    return G_SOURCE_REMOVE;
  }
  update_optional_rows_visibility();
  for (int i = 0; i < STEMS; i++) {
    if (!track_rows[i] || !GTK_IS_WIDGET(track_rows[i]))
      continue;
    if (!gtk_widget_get_visible(track_rows[i]))
      continue;
    if (vu_bars[i] && GTK_IS_PROGRESS_BAR(vu_bars[i]))
      gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(vu_bars[i]),
                                    player_get_peak(i));
    if (wave_areas[i] && GTK_IS_WIDGET(wave_areas[i]))
      gtk_widget_queue_draw(wave_areas[i]);
  }
  return G_SOURCE_CONTINUE;
}

static void on_mixer_destroy(GtkWidget *w, gpointer d) {
  if (mixer_tick_id > 0) {
    g_source_remove(mixer_tick_id);
    mixer_tick_id = 0;
  }
  for (int i = 0; i < STEMS; i++) {
    track_rows[i] = NULL;
    vu_bars[i] = NULL;
    sliders[i] = NULL;
    mute_btns[i] = NULL;
    solo_btns[i] = NULL;
    wave_areas[i] = NULL;
  }
}

GtkWidget *mixer_create_widget(void) {
  if (mixer_tick_id > 0) {
    g_source_remove(mixer_tick_id);
    mixer_tick_id = 0;
  }

  apply_mixer_css();
  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
  g_signal_connect(vbox, "destroy", G_CALLBACK(on_mixer_destroy), NULL);

  const char *titles[STEMS] = {"DRUMS",  "BASS",  "OTHER", "VOCALS",
                               "GUITAR", "PIANO", "CLICK"};
  for (int i = 0; i < STEMS; i++) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    track_rows[i] = row;
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "track-row");

    GtkWidget *ctrl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_size_request(ctrl, 175, -1);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    GtkWidget *lbl = gtk_label_new(titles[i]);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);

    solo_btns[i] = gtk_toggle_button_new_with_label("S");
    gtk_widget_set_tooltip_text(solo_btns[i], "Solo traccia");
    gtk_style_context_add_class(gtk_widget_get_style_context(solo_btns[i]),
                                "sm-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(solo_btns[i]),
                                "solo-btn");
    g_signal_connect(solo_btns[i], "toggled", G_CALLBACK(on_solo),
                     (gpointer)(intptr_t)i);

    mute_btns[i] = gtk_toggle_button_new_with_label("M");
    gtk_widget_set_tooltip_text(mute_btns[i], "Mute traccia");
    gtk_style_context_add_class(gtk_widget_get_style_context(mute_btns[i]),
                                "sm-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(mute_btns[i]),
                                "mute-btn");
    g_signal_connect(mute_btns[i], "toggled", G_CALLBACK(on_mute),
                     (gpointer)(intptr_t)i);

    gtk_box_pack_start(GTK_BOX(top), lbl, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(top), mute_btns[i], FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(top), solo_btns[i], FALSE, FALSE, 0);
    sliders[i] =
        gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 150.0, 1.0);
    gtk_range_set_value(GTK_RANGE(sliders[i]), i == STEM_CLICK ? 50.0 : 100.0);
    gtk_scale_set_draw_value(GTK_SCALE(sliders[i]), FALSE);
    g_signal_connect(sliders[i], "value-changed", G_CALLBACK(on_vol),
                     (gpointer)(intptr_t)i);
    vu_bars[i] = gtk_progress_bar_new();
    gtk_box_pack_start(GTK_BOX(ctrl), top, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ctrl), sliders[i], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ctrl), vu_bars[i], FALSE, FALSE, 0);
    wave_areas[i] = gtk_drawing_area_new();
    gtk_widget_set_size_request(wave_areas[i], -1, 46);
    gtk_widget_add_events(wave_areas[i], GDK_BUTTON_PRESS_MASK |
                                             GDK_BUTTON_RELEASE_MASK |
                                             GDK_POINTER_MOTION_MASK);
    g_signal_connect(wave_areas[i], "draw", G_CALLBACK(on_draw_wave),
                     (gpointer)(intptr_t)i);
    g_signal_connect(wave_areas[i], "button-press-event",
                     G_CALLBACK(on_wave_press), NULL);
    g_signal_connect(wave_areas[i], "motion-notify-event",
                     G_CALLBACK(on_wave_motion), NULL);
    g_signal_connect(wave_areas[i], "button-release-event",
                     G_CALLBACK(on_wave_release), NULL);
    gtk_box_pack_start(GTK_BOX(row), ctrl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), wave_areas[i], TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), row, FALSE, FALSE, 0);
    if (i == 4 || i == 5) {
      gtk_widget_set_no_show_all(row, TRUE);
      gtk_widget_hide(row);
    }
  }
  mixer_tick_id = g_timeout_add(50, on_mixer_tick, NULL);
  return vbox;
}
