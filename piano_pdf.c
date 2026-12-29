#include "bass_glyphs.h"
#include "library.h"
#include "piano_pdf.h"
#include "piano_score.h"
#include <cairo-pdf.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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

static void pdf_draw_hand(cairo_t *cr, double cx, double col_w,
                          double staff_mid_y, double gap, int count,
                          int duration, bool is_attack, bool tie_next,
                          const int *steps, const bool *sharps, bool is_rh) {
  if (!is_attack || duration <= 0)
    return;

  double step_px = gap * 0.5;
  cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);

  if (count <= 0) {
    bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, duration, 0.85);
    return;
  }

  int min_st = 999, max_st = -999;
  for (int v = 0; v < count; v++) {
    int st = steps[v];
    if (st < min_st)
      min_st = st;
    if (st > max_st)
      max_st = st;

    double ny = staff_mid_y - st * step_px;
    cairo_set_line_width(cr, 0.8);
    for (int l = -6; l >= st; l -= 2) {
      cairo_move_to(cr, cx - 6, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 6, staff_mid_y - l * step_px);
    }
    for (int l = 6; l <= st; l += 2) {
      cairo_move_to(cr, cx - 6, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 6, staff_mid_y - l * step_px);
    }
    cairo_stroke(cr);

    double head_dx = (v > 0 && abs(steps[v] - steps[v - 1]) == 1) ? 5.5 : 0.0;

    cairo_save(cr);
    cairo_translate(cr, cx + head_dx, ny);
    cairo_rotate(cr, -0.35);
    cairo_scale(cr, 1.22, 0.84);
    cairo_arc(cr, 0, 0, 2.9, 0, 2 * M_PI);
    if (duration >= 8) {
      cairo_set_line_width(cr, 1.3);
      cairo_stroke(cr);
    } else {
      cairo_fill(cr);
    }
    cairo_restore(cr);

    if (duration == 12 || duration == 6 || duration == 3) {
      cairo_arc(cr, cx + head_dx + 6.0, ny - 1.2, 1.3, 0, 2 * M_PI);
      cairo_fill(cr);
    }
    if (sharps[v]) {
      cairo_set_font_size(cr, 8.5);
      cairo_move_to(cr, cx - 10.0, ny + 3.0);
      cairo_show_text(cr, "#");
    }
  }

  if (duration < 16) {
    int avg_st = (min_st + max_st) / 2;
    bool up = (avg_st < 0);
    double sx = up ? (cx + 3.1) : (cx - 3.1);
    double y_bot = staff_mid_y - min_st * step_px;
    double y_top = staff_mid_y - max_st * step_px;
    double sy_start = up ? y_bot : y_top;
    double sy_end = up ? (y_top - 17.0) : (y_bot + 17.0);

    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, sx, sy_start);
    cairo_line_to(cr, sx, sy_end);
    cairo_stroke(cr);

    if (duration <= 3) {
      bass_glyph_draw_flag(cr, sx, sy_end, up, (duration == 1) ? 2 : 1, 0.82);
    }
  }

  if (tie_next && count > 0) {
    int st = is_rh ? max_st : min_st;
    double ny = staff_mid_y - st * step_px;
    double x2 = cx + duration * col_w;
    double dir = (st < 0) ? 1.0 : -1.0;
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, cx + 2.5, ny + dir * 3.5);
    cairo_curve_to(cr, cx + (x2 - cx) * 0.35, ny + dir * 8.5,
                   cx + (x2 - cx) * 0.65, ny + dir * 8.5, x2 - 2.5,
                   ny + dir * 3.5);
    cairo_stroke(cr);
  }
}

bool piano_pdf_export(const char *pdf_path, const char *song_title,
                      bool is_rhythm) {
  int tot_16th = piano_score_get_total_sixteenths();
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
  const int BARS_PER_SYS = 2;
  const int SYS_PER_PAGE = 5;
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
                                                      : "Spartito Pianoforte");

      char sub[160];
      snprintf(sub, sizeof(sub),
               "Pianoforte (%s)  |  Tempo: %s BPM  |  Tonalità: %s  |  Pag. %d",
               is_rhythm ? "Accompagnamento / Grand Staff"
                         : "Solista / Melodia",
               meta.bpm[0] ? meta.bpm : "120", meta.key[0] ? meta.key : "--",
               (sys / SYS_PER_PAGE) + 1);
      cairo_set_font_size(cr, 10.0);
      cairo_set_source_rgb(cr, 0.35, 0.38, 0.45);
      cairo_move_to(cr, M, M + 30);
      cairo_show_text(cr, sub);
    }

    double base_y = M + 74.0 + pos_in_page * 144.0;
    double gap = 6.2;
    double rh_mid_y = base_y + 18.0;
    double lh_mid_y = base_y + 84.0;
    double top_y = rh_mid_y - 2 * gap;
    double bot_y = lh_mid_y + 2 * gap;

    cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
    cairo_set_line_width(cr, 0.7);
    for (int l = -2; l <= 2; l++) {
      cairo_move_to(cr, M + 8, rh_mid_y + l * gap);
      cairo_line_to(cr, W - M, rh_mid_y + l * gap);
      cairo_move_to(cr, M + 8, lh_mid_y + l * gap);
      cairo_line_to(cr, W - M, lh_mid_y + l * gap);
    }
    cairo_stroke(cr);

    // Graffa e stanghette laterali
    double mid_g = (top_y + bot_y) * 0.5;
    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, M + 5, top_y);
    cairo_curve_to(cr, M - 2, top_y + 10, M + 4, mid_g - 8, M - 3, mid_g);
    cairo_curve_to(cr, M + 4, mid_g + 8, M - 2, bot_y - 10, M + 5, bot_y);
    cairo_stroke(cr);

    cairo_set_line_width(cr, 1.1);
    cairo_move_to(cr, M + 8, top_y);
    cairo_line_to(cr, M + 8, bot_y);
    cairo_move_to(cr, W - M, top_y);
    cairo_line_to(cr, W - M, bot_y);
    cairo_stroke(cr);

    pdf_draw_treble_clef(cr, M + 11.0, rh_mid_y, gap);
    bass_glyph_draw_clef(cr, M + 11.0, lh_mid_y - gap, gap, 0.72);

    double sx = M + 42.0;
    double bar_w = (W - M - sx) / (double)BARS_PER_SYS;
    double col_w = bar_w / 16.0;

    for (int b = 0; b < BARS_PER_SYS; b++) {
      int bar_idx = sys * BARS_PER_SYS + b;
      if (bar_idx >= total_bars)
        break;
      double bx = sx + b * bar_w;

      if (b > 0) {
        cairo_set_source_rgb(cr, 0.25, 0.28, 0.34);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, bx, top_y);
        cairo_line_to(cr, bx, bot_y);
        cairo_stroke(cr);
      }

      char bnum[16];
      snprintf(bnum, sizeof(bnum), "%d", bar_idx + 1);
      cairo_set_font_size(cr, 8.0);
      cairo_set_source_rgb(cr, 0.4, 0.4, 0.4);
      cairo_move_to(cr, bx + 2, top_y - 14.0);
      cairo_show_text(cr, bnum);

      // Sigle accordi sopra il pentagramma
      for (int hb = 0; hb < 2; hb++) {
        int hb_idx = bar_idx * 2 + hb;
        const char *ch = piano_score_get_bar_chord(hb_idx);
        if (ch && strcmp(ch, "--") != 0) {
          cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                                 CAIRO_FONT_WEIGHT_BOLD);
          cairo_set_font_size(cr, 9.5);
          cairo_set_source_rgb(cr, 0.08, 0.08, 0.12);
          cairo_move_to(cr, bx + hb * 8 * col_w + 4.0, top_y - 4.0);
          cairo_show_text(cr, ch);
        }
      }

      for (int s16 = 0; s16 < 16; s16++) {
        int idx = bar_idx * 16 + s16;
        if (idx >= tot_16th)
          break;
        PianoSlot sl = is_rhythm ? piano_score_get_rhythm_slot(idx)
                                 : piano_score_get_lead_slot(idx);
        double cx = bx + (s16 + 0.5) * col_w;

        pdf_draw_hand(cr, cx, col_w, rh_mid_y, gap, sl.rh_count, sl.rh_duration,
                      sl.rh_is_attack, sl.rh_tie_next, sl.rh_step, sl.rh_sharp,
                      true);
        pdf_draw_hand(cr, cx, col_w, lh_mid_y, gap, sl.lh_count, sl.lh_duration,
                      sl.lh_is_attack, sl.lh_tie_next, sl.lh_step, sl.lh_sharp,
                      false);
      }
    }
  }

  cairo_show_page(cr);
  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  return true;
}
