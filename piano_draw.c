#include "bass_glyphs.h"
#include "piano_draw.h"
#include "piano_score.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void draw_treble_clef(cairo_t *cr, double x, double mid_y, double gap) {
  cairo_save(cr);
  cairo_set_line_width(cr, 2.0);
  double g_y = mid_y + gap;
  cairo_arc(cr, x + 10.0, g_y, gap * 0.85, -0.3, 1.45 * M_PI);
  cairo_curve_to(cr, x + 2.0, mid_y - 2.6 * gap, x + 15.0, mid_y - 3.0 * gap,
                 x + 11.0, mid_y - 1.2 * gap);
  cairo_line_to(cr, x + 9.5, mid_y + 2.9 * gap);
  cairo_arc(cr, x + 6.5, mid_y + 2.9 * gap, 3.0, 0, M_PI);
  cairo_stroke(cr);
  cairo_restore(cr);
}

// Disegna il doppio pentagramma (Grand Staff) con linea verticale e graffa a
// sinistra
static void draw_grand_staff_grid(cairo_t *cr, int w, double rh_mid_y,
                                  double lh_mid_y, double gap, double mid_x) {
  double top_y = rh_mid_y - 2 * gap;
  double bot_y = lh_mid_y + 2 * gap;

  cairo_set_source_rgb(cr, 0.42, 0.46, 0.54);
  cairo_set_line_width(cr, 1.1);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, 24, rh_mid_y + l * gap);
    cairo_line_to(cr, w - 16, rh_mid_y + l * gap);
    cairo_move_to(cr, 24, lh_mid_y + l * gap);
    cairo_line_to(cr, w - 16, lh_mid_y + l * gap);
  }
  cairo_stroke(cr);

  // Stanghetta iniziale, centrale e finale che unisce entrambi i pentagrammi
  cairo_set_source_rgb(cr, 0.65, 0.70, 0.80);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, 24, top_y);
  cairo_line_to(cr, 24, bot_y);
  cairo_move_to(cr, mid_x, top_y);
  cairo_line_to(cr, mid_x, bot_y);
  cairo_move_to(cr, w - 16, top_y);
  cairo_line_to(cr, w - 16, bot_y);
  cairo_stroke(cr);

  // Graffa elegante a sinistra del Grand Staff
  double center_y = (top_y + bot_y) * 0.5;
  cairo_set_line_width(cr, 2.3);
  cairo_move_to(cr, 20, top_y);
  cairo_curve_to(cr, 10, top_y + 16, 18, center_y - 14, 9, center_y);
  cairo_curve_to(cr, 18, center_y + 14, 10, bot_y - 16, 20, bot_y);
  cairo_stroke(cr);

  // Chiavi di Violino e Basso (glifo ufficiale bass_glyphs)
  cairo_set_source_rgb(cr, 0.92, 0.94, 0.97);
  draw_treble_clef(cr, 28.0, rh_mid_y, gap);
  bass_glyph_draw_clef(cr, 28.0, lh_mid_y - gap, gap, 1.0);
}

static void draw_piano_hand_notes(cairo_t *cr, double cx, double col_w,
                                  double staff_mid_y, double gap, int count,
                                  int duration, bool is_attack, bool tie_next,
                                  const int *steps, const bool *sharps,
                                  bool is_now, bool is_rh) {
  if (!is_attack || duration <= 0)
    return;

  double step_px = gap * 0.5;

  if (count <= 0) {
    cairo_set_source_rgb(cr, is_now ? 1.00 : 0.52, is_now ? 0.83 : 0.57,
                         is_now ? 0.23 : 0.65);
    bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, duration, 1.0);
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

    cairo_set_source_rgb(cr, 0.60, 0.65, 0.72);
    cairo_set_line_width(cr, 1.1);
    for (int l = -6; l >= st; l -= 2) {
      cairo_move_to(cr, cx - 8, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 8, staff_mid_y - l * step_px);
    }
    for (int l = 6; l <= st; l += 2) {
      cairo_move_to(cr, cx - 8, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 8, staff_mid_y - l * step_px);
    }
    cairo_stroke(cr);

    if (is_now)
      cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
    else if (is_rh)
      cairo_set_source_rgb(cr, 0.35, 0.82, 0.98);
    else
      cairo_set_source_rgb(cr, 0.45, 0.98, 0.62);

    double head_dx = 0.0;
    if (v > 0 && abs(steps[v] - steps[v - 1]) == 1)
      head_dx = 7.2;

    cairo_save(cr);
    cairo_translate(cr, cx + head_dx, ny);
    cairo_rotate(cr, -0.35);
    cairo_scale(cr, 1.22, 0.84);
    cairo_arc(cr, 0, 0, 3.8, 0, 2 * M_PI);
    if (duration >= 8) {
      cairo_set_line_width(cr, 1.6);
      cairo_stroke(cr);
    } else {
      cairo_fill(cr);
    }
    cairo_restore(cr);

    if (duration == 12 || duration == 6 || duration == 3) {
      cairo_arc(cr, cx + head_dx + 7.8, ny - 1.5, 1.7, 0, 2 * M_PI);
      cairo_fill(cr);
    }
    if (sharps[v]) {
      cairo_set_font_size(cr, 10.5);
      cairo_move_to(cr, cx - 13.0, ny + 3.8);
      cairo_show_text(cr, "#");
    }
  }

  if (duration < 16) {
    int avg_st = (min_st + max_st) / 2;
    bool up = (avg_st < 0);
    double sx = up ? (cx + 4.0) : (cx - 4.0);
    double y_bot = staff_mid_y - min_st * step_px;
    double y_top = staff_mid_y - max_st * step_px;
    double sy_start = up ? y_bot : y_top;
    double sy_end = up ? (y_top - 22.0) : (y_bot + 22.0);

    cairo_set_line_width(cr, 1.4);
    cairo_move_to(cr, sx, sy_start);
    cairo_line_to(cr, sx, sy_end);
    cairo_stroke(cr);

    if (duration <= 3) {
      bass_glyph_draw_flag(cr, sx, sy_end, up, (duration == 1) ? 2 : 1, 1.0);
    }
  }

  if (tie_next && count > 0) {
    int st = is_rh ? max_st : min_st;
    double ny = staff_mid_y - st * step_px;
    double x2 = cx + duration * col_w;
    double dir = (st < 0) ? 1.0 : -1.0;
    cairo_set_line_width(cr, 1.4);
    cairo_move_to(cr, cx + 3.0, ny + dir * 4.5);
    cairo_curve_to(cr, cx + (x2 - cx) * 0.35, ny + dir * 11.0,
                   cx + (x2 - cx) * 0.65, ny + dir * 11.0, x2 - 3.0,
                   ny + dir * 4.5);
    cairo_stroke(cr);
  }
}

static void render_piano_common(cairo_t *cr, int w, int h, int cur_16th,
                                bool is_rhythm) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  double gap = 9.0;
  double rh_mid_y = 108.0;
  double lh_mid_y = 248.0;

  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = piano_score_get_total_sixteenths();
  double start_x = 76.0, col_w = (w - start_x - 20.0) / 32.0;
  double mid_x = start_x + 16.0 * col_w;

  draw_grand_staff_grid(cr, w, rh_mid_y, lh_mid_y, gap, mid_x);

  cairo_set_font_size(cr, 11.0);
  char b_lbl[64];
  snprintf(b_lbl, sizeof(b_lbl), "%s — BATTUTA %d (CORRENTE)",
           is_rhythm ? "PIANO ACCOMPAGNAMENTO" : "PIANO SOLISTA", cur_bar + 1);
  cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
  cairo_move_to(cr, start_x, 18);
  cairo_show_text(cr, b_lbl);

  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (PROSSIMA)", cur_bar + 2);
  cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
  cairo_move_to(cr, mid_x + 8, 18);
  cairo_show_text(cr, b_lbl);

  const char *prev_chord = "--";
  for (int i = 0; i < 32; i += 8) {
    int hb_idx = (cur_bar * 2) + (i / 8);
    const char *ch = piano_score_get_bar_chord(hb_idx);
    if (!ch || strcmp(ch, "--") == 0)
      continue;
    if (!(i == 0 || i == 16) && strcmp(ch, prev_chord) == 0)
      continue;
    prev_chord = ch;

    double ax = start_x + i * col_w + 4.0;
    bool active =
        (cur_16th >= cur_bar * 16 + i && cur_16th < cur_bar * 16 + i + 8);
    cairo_set_source_rgb(cr, active ? 0.95 : 0.18, active ? 0.78 : 0.21,
                         active ? 0.15 : 0.27);
    cairo_rectangle(cr, ax, 26, 62, 18);
    cairo_fill(cr);

    cairo_set_font_size(cr, 12.0);
    cairo_set_source_rgb(cr, active ? 0.05 : 0.94, active ? 0.05 : 0.96,
                         active ? 0.05 : 0.98);
    cairo_move_to(cr, ax + 6.0, 39);
    cairo_show_text(cr, ch);
  }

  if (cur_16th >= 0 && cur_16th - cur_bar * 16 < 32) {
    double cx = start_x + ((cur_16th - cur_bar * 16) + 0.5) * col_w;
    cairo_set_source_rgba(cr, 0.95, 0.78, 0.15, 0.14);
    cairo_rectangle(cr, cx - col_w * 0.45, 48, col_w * 0.9, h - 56);
    cairo_fill(cr);
  }

  for (int offset = 0; offset < 32; offset++) {
    int idx = cur_bar * 16 + offset;
    if (idx >= tot_16th)
      break;
    PianoSlot sl = is_rhythm ? piano_score_get_rhythm_slot(idx)
                             : piano_score_get_lead_slot(idx);
    double cx = start_x + (offset + 0.5) * col_w;

    bool rh_now = (cur_16th >= idx && cur_16th < idx + sl.rh_duration);
    draw_piano_hand_notes(cr, cx, col_w, rh_mid_y, gap, sl.rh_count,
                          sl.rh_duration, sl.rh_is_attack, sl.rh_tie_next,
                          sl.rh_step, sl.rh_sharp, rh_now, true);

    bool lh_now = (cur_16th >= idx && cur_16th < idx + sl.lh_duration);
    draw_piano_hand_notes(cr, cx, col_w, lh_mid_y, gap, sl.lh_count,
                          sl.lh_duration, sl.lh_is_attack, sl.lh_tie_next,
                          sl.lh_step, sl.lh_sharp, lh_now, false);
  }
}

void piano_draw_lead_render(cairo_t *cr, int w, int h, int cur_16th) {
  render_piano_common(cr, w, h, cur_16th, false);
}

void piano_draw_rhythm_render(cairo_t *cr, int w, int h, int cur_16th) {
  render_piano_common(cr, w, h, cur_16th, true);
}
