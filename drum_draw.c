// drum_draw.c
#include "bass_glyphs.h"
#include "drum_draw.h"
#include "drum_score.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

static void draw_percussion_clef(cairo_t *cr, double x, double mid_y,
                                 double gap) {
  cairo_save(cr);
  cairo_set_line_width(cr, 3.2);
  cairo_move_to(cr, x + 6.0, mid_y - gap);
  cairo_line_to(cr, x + 6.0, mid_y + gap);
  cairo_move_to(cr, x + 13.0, mid_y - gap);
  cairo_line_to(cr, x + 13.0, mid_y + gap);
  cairo_stroke(cr);
  cairo_restore(cr);
}

static void draw_x_notehead(cairo_t *cr, double cx, double ny, double r) {
  cairo_save(cr);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, cx - r, ny - r);
  cairo_line_to(cr, cx + r, ny + r);
  cairo_move_to(cr, cx - r, ny + r);
  cairo_line_to(cr, cx + r, ny - r);
  cairo_stroke(cr);
  cairo_restore(cr);
}

void drum_draw_render(cairo_t *cr, int w, int h, int cur_16th) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  double gap = 11.0, step_px = gap * 0.5;
  double staff_mid_y = h * 0.52;

  cairo_set_source_rgb(cr, 0.42, 0.46, 0.54);
  cairo_set_line_width(cr, 1.1);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, 16, staff_mid_y + l * gap);
    cairo_line_to(cr, w - 16, staff_mid_y + l * gap);
  }
  cairo_stroke(cr);

  cairo_set_source_rgb(cr, 0.92, 0.94, 0.97);
  draw_percussion_clef(cr, 22.0, staff_mid_y, gap);

  // Legenda rapida a sinistra
  cairo_set_font_size(cr, 9.5);
  cairo_set_source_rgb(cr, 0.95, 0.80, 0.15);
  cairo_move_to(cr, 46, staff_mid_y - 5 * step_px + 3);
  cairo_show_text(cr, "HH");
  cairo_set_source_rgb(cr, 0.96, 0.35, 0.45);
  cairo_move_to(cr, 46, staff_mid_y - 1 * step_px + 3);
  cairo_show_text(cr, "SN");
  cairo_set_source_rgb(cr, 1.00, 0.57, 0.17);
  cairo_move_to(cr, 46, staff_mid_y + 3 * step_px + 3);
  cairo_show_text(cr, "KD");

  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = drum_score_get_total_sixteenths();
  double start_x = 76.0, col_w = (w - start_x - 20.0) / 32.0;
  double mid_x = start_x + 16.0 * col_w;

  cairo_set_source_rgb(cr, 0.65, 0.70, 0.80);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, 16, staff_mid_y - 2 * gap);
  cairo_line_to(cr, 16, staff_mid_y + 2 * gap);
  cairo_move_to(cr, mid_x, staff_mid_y - 2 * gap);
  cairo_line_to(cr, mid_x, staff_mid_y + 2 * gap);
  cairo_move_to(cr, w - 16, staff_mid_y - 2 * gap);
  cairo_line_to(cr, w - 16, staff_mid_y + 2 * gap);
  cairo_stroke(cr);

  cairo_set_font_size(cr, 11.5);
  char b_lbl[64];
  snprintf(b_lbl, sizeof(b_lbl),
           "BATTERIA (DRUM GROOVE) — BATTUTA %d (CORRENTE)", cur_bar + 1);
  cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
  cairo_move_to(cr, start_x, 22);
  cairo_show_text(cr, b_lbl);

  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (PROSSIMA)", cur_bar + 2);
  cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
  cairo_move_to(cr, mid_x + 8, 22);
  cairo_show_text(cr, b_lbl);

  if (cur_16th >= 0 && cur_16th - cur_bar * 16 < 32) {
    double cx = start_x + ((cur_16th - cur_bar * 16) + 0.5) * col_w;
    cairo_set_source_rgba(cr, 0.95, 0.78, 0.15, 0.14);
    cairo_rectangle(cr, cx - col_w * 0.45, 36, col_w * 0.9, h - 52);
    cairo_fill(cr);
  }

  for (int offset = 0; offset < 32; offset++) {
    int idx = cur_bar * 16 + offset;
    if (idx >= tot_16th)
      break;
    DrumSlot sl = drum_score_get_slot(idx);
    if (!sl.is_attack || sl.duration <= 0)
      continue;

    double cx = start_x + (offset + 0.5) * col_w;
    bool is_now = (cur_16th >= idx && cur_16th < idx + sl.duration);
    bool any_hit = (sl.kick || sl.snare || sl.hihat);

    if (!any_hit) {
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.62, is_now ? 0.83 : 0.67,
                           is_now ? 0.23 : 0.75);
      bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 1.05);
      continue;
    }

    // Posizioni standard Drum Notation:
    // Hi-Hat: step +5 (sopra 5° rigo), Snare: step +1 (3° spazio), Kick: step
    // -3 (1° spazio)
    double y_top = 1e9, y_bot = -1e9;

    if (sl.hihat) {
      double ny = staff_mid_y - 5 * step_px;
      if (ny < y_top)
        y_top = ny;
      if (ny > y_bot)
        y_bot = ny;
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.95, is_now ? 0.95 : 0.80,
                           is_now ? 0.40 : 0.15);
      draw_x_notehead(cr, cx, ny, 4.2);
    }
    if (sl.snare) {
      double ny = staff_mid_y - 1 * step_px;
      if (ny < y_top)
        y_top = ny;
      if (ny > y_bot)
        y_bot = ny;
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.96, is_now ? 0.83 : 0.35,
                           is_now ? 0.23 : 0.45);
      cairo_save(cr);
      cairo_translate(cr, cx, ny);
      cairo_rotate(cr, -0.35);
      cairo_scale(cr, 1.25, 0.85);
      cairo_arc(cr, 0, 0, 4.2, 0, 2 * M_PI);
      cairo_fill(cr);
      cairo_restore(cr);
    }
    if (sl.kick) {
      double ny = staff_mid_y + 3 * step_px;
      if (ny < y_top)
        y_top = ny;
      if (ny > y_bot)
        y_bot = ny;
      cairo_set_source_rgb(cr, is_now ? 1.00 : 1.00, is_now ? 0.83 : 0.57,
                           is_now ? 0.23 : 0.17);
      cairo_save(cr);
      cairo_translate(cr, cx, ny);
      cairo_rotate(cr, -0.35);
      cairo_scale(cr, 1.25, 0.85);
      cairo_arc(cr, 0, 0, 4.2, 0, 2 * M_PI);
      cairo_fill(cr);
      cairo_restore(cr);
    }

    // Gambo unico verso l'alto
    if (sl.duration < 16) {
      double sx = cx + 4.2;
      double sy_end = y_top - 22.0;
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.82, is_now ? 0.85 : 0.86,
                           is_now ? 0.30 : 0.92);
      cairo_set_line_width(cr, 1.4);
      cairo_move_to(cr, sx, y_bot);
      cairo_line_to(cr, sx, sy_end);
      cairo_stroke(cr);

      if (sl.duration <= 3) {
        bass_glyph_draw_flag(cr, sx, sy_end, true, (sl.duration == 1) ? 2 : 1,
                             1.0);
      }
    }
  }
}
