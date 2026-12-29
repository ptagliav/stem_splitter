#include "bass_glyphs.h"
#include "drum_pdf.h"
#include "drum_score.h"
#include "library.h"
#include <cairo-pdf.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void pdf_draw_perc_clef(cairo_t *cr, double x, double mid_y,
                               double gap) {
  cairo_save(cr);
  cairo_set_line_width(cr, 2.4);
  cairo_move_to(cr, x + 4.0, mid_y - gap);
  cairo_line_to(cr, x + 4.0, mid_y + gap);
  cairo_move_to(cr, x + 9.5, mid_y - gap);
  cairo_line_to(cr, x + 9.5, mid_y + gap);
  cairo_stroke(cr);
  cairo_restore(cr);
}

static void pdf_draw_x(cairo_t *cr, double cx, double ny, double r) {
  cairo_set_line_width(cr, 1.3);
  cairo_move_to(cr, cx - r, ny - r);
  cairo_line_to(cr, cx + r, ny + r);
  cairo_move_to(cr, cx - r, ny + r);
  cairo_line_to(cr, cx + r, ny - r);
  cairo_stroke(cr);
}

static void pdf_draw_round(cairo_t *cr, double cx, double ny, int duration) {
  cairo_save(cr);
  cairo_translate(cr, cx, ny);
  cairo_rotate(cr, -0.35);
  cairo_scale(cr, 1.25, 0.85);
  cairo_arc(cr, 0, 0, 3.0, 0, 2 * M_PI);
  if (duration >= 8) {
    cairo_set_line_width(cr, 1.3);
    cairo_stroke(cr);
  } else {
    cairo_fill(cr);
  }
  cairo_restore(cr);
}

bool drum_pdf_export(const char *pdf_path, const char *song_title) {
  int tot_16th = drum_score_get_total_sixteenths();
  if (tot_16th <= 0 || !pdf_path)
    return false;

  const double W = 595.0, H = 842.0, M = 36.0;
  cairo_surface_t *surf = cairo_pdf_surface_create(pdf_path, W, H);
  if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS)
    return false;
  cairo_t *cr = cairo_create(surf);

  SongMeta meta = {0};
  if (song_title && *song_title)
    library_get_meta(song_title, &meta);

  int total_bars = (tot_16th + 15) / 16;
  const int BARS_PER_SYS = 4;
  const int SYS_PER_PAGE = 8;
  int total_sys = (total_bars + BARS_PER_SYS - 1) / BARS_PER_SYS;

  for (int sys = 0; sys < total_sys; sys++) {
    int pos_in_page = sys % SYS_PER_PAGE;
    if (sys > 0 && pos_in_page == 0)
      cairo_show_page(cr);

    if (pos_in_page == 0) {
      cairo_set_source_rgb(cr, 0.08, 0.08, 0.10);
      cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                             CAIRO_FONT_WEIGHT_BOLD);
      cairo_set_font_size(cr, 16.0);
      cairo_move_to(cr, M, M + 14);
      cairo_show_text(cr, (song_title && *song_title) ? song_title
                                                      : "Spartito Batteria");

      char sub[160];
      snprintf(sub, sizeof(sub),
               "Batteria (Notazione GM)  |  Tempo: %s BPM  |  Pag. %d",
               meta.bpm[0] ? meta.bpm : "120", (sys / SYS_PER_PAGE) + 1);
      cairo_set_font_size(cr, 10.0);
      cairo_set_source_rgb(cr, 0.35, 0.38, 0.45);
      cairo_move_to(cr, M, M + 30);
      cairo_show_text(cr, sub);
    }

    double staff_mid_y = M + 76.0 + pos_in_page * 88.0;
    double gap = 6.8, step_px = gap * 0.5;

    cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
    cairo_set_line_width(cr, 0.75);
    for (int l = -2; l <= 2; l++) {
      cairo_move_to(cr, M, staff_mid_y + l * gap);
      cairo_line_to(cr, W - M, staff_mid_y + l * gap);
    }
    cairo_stroke(cr);

    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    pdf_draw_perc_clef(cr, M + 4.0, staff_mid_y, gap);

    double sx = M + 26.0;
    double bar_w = (W - M - sx) / (double)BARS_PER_SYS;
    double col_w = bar_w / 16.0;

    for (int b = 0; b < BARS_PER_SYS; b++) {
      int bar_idx = sys * BARS_PER_SYS + b;
      if (bar_idx >= total_bars)
        break;
      double bx = sx + b * bar_w;

      cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
      cairo_set_line_width(cr, 0.9);
      cairo_move_to(cr, bx, staff_mid_y - 2 * gap);
      cairo_line_to(cr, bx, staff_mid_y + 2 * gap);
      cairo_stroke(cr);

      char bnum[16];
      snprintf(bnum, sizeof(bnum), "%d", bar_idx + 1);
      cairo_set_font_size(cr, 7.5);
      cairo_set_source_rgb(cr, 0.4, 0.4, 0.4);
      cairo_move_to(cr, bx + 2, staff_mid_y - 2 * gap - 6.0);
      cairo_show_text(cr, bnum);

      cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
      for (int s16 = 0; s16 < 16; s16++) {
        int idx = bar_idx * 16 + s16;
        if (idx >= tot_16th)
          break;
        DrumSlot sl = drum_score_get_slot(idx);
        if (!sl.is_attack || sl.duration <= 0)
          continue;

        double cx = bx + (s16 + 0.5) * col_w;
        if (!sl.kick && !sl.snare && !sl.hihat) {
          bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 0.85);
          continue;
        }

        int min_st = 99, max_st = -99;
        if (sl.kick) {
          min_st = -3;
          if (-3 > max_st)
            max_st = -3;
          pdf_draw_round(cr, cx, staff_mid_y - (-3) * step_px, sl.duration);
        }
        if (sl.snare) {
          if (1 < min_st)
            min_st = 1;
          if (1 > max_st)
            max_st = 1;
          pdf_draw_round(cr, cx, staff_mid_y - 1 * step_px, sl.duration);
        }
        if (sl.hihat) {
          if (5 < min_st)
            min_st = 5;
          if (5 > max_st)
            max_st = 5;
          pdf_draw_x(cr, cx, staff_mid_y - 5 * step_px, 3.1);
        }

        if (sl.duration < 16 && min_st <= max_st) {
          double st_x = cx + 3.1;
          double y_bot = staff_mid_y - min_st * step_px;
          double y_top = staff_mid_y - max_st * step_px - 16.0;
          cairo_set_line_width(cr, 1.0);
          cairo_move_to(cr, st_x, y_bot);
          cairo_line_to(cr, st_x, y_top);
          cairo_stroke(cr);
          if (sl.duration <= 3) {
            bass_glyph_draw_flag(cr, st_x, y_top, true,
                                 (sl.duration == 1) ? 2 : 1, 0.82);
          }
        }
      }
    }
  }

  cairo_show_page(cr);
  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  return true;
}
