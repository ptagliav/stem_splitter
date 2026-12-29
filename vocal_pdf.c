// vocal_pdf.c
#include "bass_glyphs.h"
#include "library.h"
#include "piano_score.h"
#include "vocal_pdf.h"
#include "vocal_score.h"
#include <cairo-pdf.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void pdf_draw_treble_clef(cairo_t *cr, double x, double mid_y,
                                 double gap) {
  cairo_save(cr);
  cairo_set_line_width(cr, 1.5);
  double g_y = mid_y + gap;
  cairo_arc(cr, x + 7.5, g_y, gap * 0.85, -0.3, 1.45 * M_PI);
  cairo_curve_to(cr, x + 1.5, mid_y - 2.6 * gap, x + 11.5, mid_y - 3.0 * gap,
                 x + 8.5, mid_y - 1.2 * gap);
  cairo_line_to(cr, x + 7.2, mid_y + 2.9 * gap);
  cairo_arc(cr, x + 5.0, mid_y + 2.9 * gap, 2.3, 0, M_PI);
  cairo_stroke(cr);
  cairo_restore(cr);
}

bool vocal_pdf_export(const char *pdf_path, const char *song_title) {
  int tot_16th = vocal_score_get_total_sixteenths();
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
                                                      : "Spartito Voce");

      char sub[160];
      snprintf(sub, sizeof(sub),
               "Voce (Melodia)  |  Tempo: %s BPM  |  Tonalità: %s  |  Pag. %d",
               meta.bpm[0] ? meta.bpm : "120", meta.key[0] ? meta.key : "--",
               (sys / SYS_PER_PAGE) + 1);
      cairo_set_font_size(cr, 10.0);
      cairo_set_source_rgb(cr, 0.35, 0.38, 0.45);
      cairo_move_to(cr, M, M + 30);
      cairo_show_text(cr, sub);
    }

    double staff_mid_y = M + 86.0 + pos_in_page * 90.0;
    double gap = 6.5, step_px = gap * 0.5;

    cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
    cairo_set_line_width(cr, 0.7);
    for (int l = -2; l <= 2; l++) {
      cairo_move_to(cr, M, staff_mid_y + l * gap);
      cairo_line_to(cr, W - M, staff_mid_y + l * gap);
    }
    cairo_stroke(cr);

    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    pdf_draw_treble_clef(cr, M + 3.0, staff_mid_y, gap);

    double sx = M + 32.0;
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

      for (int hb = 0; hb < 2; hb++) {
        const char *ch = piano_score_get_bar_chord(bar_idx * 2 + hb);
        if (ch && strcmp(ch, "--") != 0) {
          cairo_set_font_size(cr, 8.5);
          cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
          cairo_move_to(cr, bx + hb * 8 * col_w + 3.0,
                        staff_mid_y - 2 * gap - 6.0);
          cairo_show_text(cr, ch);
        }
      }

      for (int s16 = 0; s16 < 16; s16++) {
        int idx = bar_idx * 16 + s16;
        if (idx >= tot_16th)
          break;
        VocalSlot sl = vocal_score_get_slot(idx);
        if (!sl.is_attack || sl.duration <= 0)
          continue;

        double cx = bx + (s16 + 0.5) * col_w;
        cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);

        if (sl.midi < 0) {
          bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 0.85);
          continue;
        }

        int st = sl.staff_step;
        double ny = staff_mid_y - st * step_px;

        cairo_set_line_width(cr, 0.8);
        for (int l = -6; l >= st; l -= 2) {
          cairo_move_to(cr, cx - 5, staff_mid_y - l * step_px);
          cairo_line_to(cr, cx + 5, staff_mid_y - l * step_px);
        }
        for (int l = 6; l <= st; l += 2) {
          cairo_move_to(cr, cx - 5, staff_mid_y - l * step_px);
          cairo_line_to(cr, cx + 5, staff_mid_y - l * step_px);
        }
        cairo_stroke(cr);

        cairo_save(cr);
        cairo_translate(cr, cx, ny);
        cairo_rotate(cr, -0.35);
        cairo_scale(cr, 1.22, 0.84);
        cairo_arc(cr, 0, 0, 2.9, 0, 2 * M_PI);
        if (sl.duration >= 8) {
          cairo_set_line_width(cr, 1.3);
          cairo_stroke(cr);
        } else {
          cairo_fill(cr);
        }
        cairo_restore(cr);

        if (sl.duration == 12 || sl.duration == 6 || sl.duration == 3) {
          cairo_arc(cr, cx + 6.0, ny - 1.2, 1.3, 0, 2 * M_PI);
          cairo_fill(cr);
        }
        if (sl.sharp) {
          cairo_set_font_size(cr, 8.5);
          cairo_move_to(cr, cx - 9.5, ny + 3.0);
          cairo_show_text(cr, "#");
        }
        if (sl.duration < 16) {
          bool up = (st < 0);
          double sx_stem = up ? (cx + 3.1) : (cx - 3.1);
          double sy_end = up ? (ny - 17.0) : (ny + 17.0);
          cairo_set_line_width(cr, 1.0);
          cairo_move_to(cr, sx_stem, ny);
          cairo_line_to(cr, sx_stem, sy_end);
          cairo_stroke(cr);
          if (sl.duration <= 3) {
            bass_glyph_draw_flag(cr, sx_stem, sy_end, up,
                                 (sl.duration == 1) ? 2 : 1, 0.82);
          }
        }
      }
    }
    cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, W - M, staff_mid_y - 2 * gap);
    cairo_line_to(cr, W - M, staff_mid_y + 2 * gap);
    cairo_stroke(cr);
  }

  cairo_show_page(cr);
  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  return true;
}
