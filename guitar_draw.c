#include "bass_glyphs.h"
#include "guitar_draw.h"
#include "guitar_score.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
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

  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_ITALIC,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 9.5);
  cairo_move_to(cr, x + 6.5, mid_y + 3.9 * gap);
  cairo_show_text(cr, "8");
  cairo_restore(cr);
}

static void draw_chord_diagram(cairo_t *cr, double x, double y,
                               const int frets[6], bool active) {
  int min_f = 99, max_f = 0;
  bool any = false;
  for (int s = 0; s < 6; s++) {
    if (frets[s] >= 0)
      any = true;
    if (frets[s] > 0) {
      if (frets[s] < min_f)
        min_f = frets[s];
      if (frets[s] > max_f)
        max_f = frets[s];
    }
  }
  if (!any)
    return;

  int base_fret = (max_f <= 4) ? 1 : min_f;
  double sw = 8.0;
  double fh = 10.0;
  double w = sw * 5.0;
  double h = fh * 4.0;

  cairo_set_source_rgb(cr, 0.14, 0.16, 0.20);
  cairo_rectangle(cr, x - 6, y - 12, w + 24, h + 18);
  cairo_fill(cr);

  cairo_set_source_rgb(cr, 0.85, 0.88, 0.92);
  if (base_fret == 1) {
    cairo_set_line_width(cr, 2.6);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + w, y);
    cairo_stroke(cr);
  } else {
    cairo_set_font_size(cr, 9.0);
    char btxt[8];
    snprintf(btxt, sizeof(btxt), "%dfr", base_fret);
    cairo_move_to(cr, x + w + 3.0, y + 9.0);
    cairo_show_text(cr, btxt);
  }

  cairo_set_source_rgb(cr, 0.50, 0.55, 0.63);
  cairo_set_line_width(cr, 0.9);
  for (int c = 0; c < 6; c++) {
    double cx = x + c * sw;
    cairo_move_to(cr, cx, y);
    cairo_line_to(cr, cx, y + h);
  }
  for (int f = 0; f <= 4; f++) {
    double fy = y + f * fh;
    cairo_move_to(cr, x, fy);
    cairo_line_to(cr, x + w, fy);
  }
  cairo_stroke(cr);

  cairo_set_font_size(cr, 9.0);
  for (int c = 0; c < 6; c++) {
    int fret = frets[5 - c];
    double cx = x + c * sw;
    if (fret < 0) {
      cairo_set_source_rgb(cr, 0.80, 0.45, 0.45);
      cairo_move_to(cr, cx - 2.8, y - 2.5);
      cairo_show_text(cr, "x");
    } else if (fret == 0) {
      cairo_set_source_rgb(cr, 0.45, 0.95, 0.62);
      cairo_arc(cr, cx, y - 5.2, 2.4, 0, 2 * M_PI);
      cairo_stroke(cr);
    } else {
      int rel = fret - base_fret;
      if (rel >= 0 && rel < 4) {
        double fy = y + (rel + 0.5) * fh;
        cairo_set_source_rgb(cr, active ? 1.00 : 0.35, active ? 0.82 : 0.82,
                             active ? 0.20 : 0.98);
        cairo_arc(cr, cx, fy, 3.2, 0, 2 * M_PI);
        cairo_fill(cr);
      }
    }
  }
}

static void draw_6_strings_grid(cairo_t *cr, int w, double tab_top_y,
                                double tab_gap) {
  const char *snames[6] = {"e", "B", "G", "D", "A", "E"};
  cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 11.5);
  for (int s = 0; s < 6; s++) {
    double y = tab_top_y + s * tab_gap;
    cairo_set_source_rgb(cr, 0.75, 0.80, 0.88);
    cairo_move_to(cr, 22, y + 4);
    cairo_show_text(cr, snames[s]);
    cairo_set_source_rgb(cr, 0.35, 0.39, 0.46);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 40, y);
    cairo_line_to(cr, w - 16, y);
    cairo_stroke(cr);
  }
}

// =========================================================================
// SCHEDA 1: CHITARRA SOLISTA (Pentagramma Chiave Violino 8vb + Tab 6 Corde)
// =========================================================================
void guitar_draw_lead_render(cairo_t *cr, int w, int h, int cur_16th) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  double gap = 9.5, step_px = gap * 0.5;
  double staff_mid_y = 98.0;
  double tab_top_y = 188.0, tab_gap = 16.0;

  cairo_set_source_rgb(cr, 0.42, 0.46, 0.54);
  cairo_set_line_width(cr, 1.1);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, 16, staff_mid_y + l * gap);
    cairo_line_to(cr, w - 16, staff_mid_y + l * gap);
  }
  cairo_stroke(cr);

  cairo_set_source_rgb(cr, 0.92, 0.94, 0.97);
  draw_treble_clef(cr, 18.0, staff_mid_y, gap);
  draw_6_strings_grid(cr, w, tab_top_y, tab_gap);

  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = guitar_score_get_total_sixteenths();
  double start_x = 72.0, col_w = (w - start_x - 20.0) / 32.0;
  double mid_x = start_x + 16.0 * col_w;

  cairo_set_source_rgb(cr, 0.65, 0.70, 0.80);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, mid_x, staff_mid_y - 2 * gap);
  cairo_line_to(cr, mid_x, staff_mid_y + 2 * gap);
  cairo_move_to(cr, mid_x, tab_top_y);
  cairo_line_to(cr, mid_x, tab_top_y + 5 * tab_gap);
  cairo_stroke(cr);

  cairo_set_font_size(cr, 11.0);
  char b_lbl[64];
  snprintf(b_lbl, sizeof(b_lbl), "SOLISTA — BATTUTA %d (CORRENTE)",
           cur_bar + 1);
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
    const char *ch = guitar_score_get_bar_chord(hb_idx);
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
    GuitarSlot sl = guitar_score_get_lead_slot(idx);
    if (!sl.is_attack || sl.duration <= 0)
      continue;

    double cx = start_x + (offset + 0.5) * col_w;
    bool is_now = (cur_16th >= idx && cur_16th < idx + sl.duration);

    if (sl.count <= 0) {
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.62, is_now ? 0.83 : 0.67,
                           is_now ? 0.23 : 0.75);
      bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 1.0);
      continue;
    }

    int st = sl.staff_step[0];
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
    else
      cairo_set_source_rgb(cr, 0.35, 0.82, 0.98);

    cairo_save(cr);
    cairo_translate(cr, cx, ny);
    cairo_rotate(cr, -0.35);
    cairo_scale(cr, 1.25, 0.85);
    cairo_arc(cr, 0, 0, 4.0, 0, 2 * M_PI);
    if (sl.duration >= 8) {
      cairo_set_line_width(cr, 1.7);
      cairo_stroke(cr);
    } else {
      cairo_fill(cr);
    }
    cairo_restore(cr);

    if (sl.duration == 12 || sl.duration == 6 || sl.duration == 3) {
      cairo_arc(cr, cx + 8.0, ny - 1.5, 1.8, 0, 2 * M_PI);
      cairo_fill(cr);
    }
    if (sl.sharp[0]) {
      cairo_set_font_size(cr, 11.0);
      cairo_move_to(cr, cx - 13.0, ny + 4.0);
      cairo_show_text(cr, "#");
    }

    if (sl.duration < 16) {
      bool up = (st < 0);
      double sx = up ? (cx + 4.2) : (cx - 4.2);
      double sy_end = up ? (ny - 22.0) : (ny + 22.0);
      cairo_set_line_width(cr, 1.4);
      cairo_move_to(cr, sx, ny);
      cairo_line_to(cr, sx, sy_end);
      cairo_stroke(cr);
      if (sl.duration <= 3) {
        bass_glyph_draw_flag(cr, sx, sy_end, up, (sl.duration == 1) ? 2 : 1,
                             1.0);
      }
    }

    if (sl.tie_next) {
      double x2 = cx + sl.duration * col_w;
      double dir = (st < 0) ? 1.0 : -1.0;
      cairo_set_line_width(cr, 1.4);
      cairo_move_to(cr, cx + 3.0, ny + dir * 4.5);
      cairo_curve_to(cr, cx + (x2 - cx) * 0.35, ny + dir * 11.5,
                     cx + (x2 - cx) * 0.65, ny + dir * 11.5, x2 - 3.0,
                     ny + dir * 4.5);
      cairo_stroke(cr);
    }
    int str = sl.tab_string[0];
    int fret = sl.tab_fret[0];
    if (str >= 0 && str < 6 && !sl.is_tied_cont) {
      double ty = tab_top_y + str * tab_gap;
      char ftxt[16];
      snprintf(ftxt, sizeof(ftxt), "%d", fret);
      cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
      cairo_rectangle(cr, cx - 8, ty - 7, 16, 14);
      cairo_fill(cr);
      if (is_now)
        cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
      else
        cairo_set_source_rgb(cr, 0.45, 0.98, 0.62);
      cairo_set_font_size(cr, 11.5);
      cairo_move_to(cr, cx - (fret >= 10 ? 6.8 : 3.6), ty + 4.0);
      cairo_show_text(cr, ftxt);
    }
  }
}
// =========================================================================
// SCHEDA 2: CHITARRA ACCOMPAGNAMENTO (Solo Diagrammi Accordi + Tab Ritmica)
// =========================================================================
void guitar_draw_rhythm_render(cairo_t *cr, int w, int h, int cur_16th) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);
  double tab_top_y = 148.0, tab_gap = 20.0;
  draw_6_strings_grid(cr, w, tab_top_y, tab_gap);
  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = guitar_score_get_total_sixteenths();
  double start_x = 72.0, col_w = (w - start_x - 20.0) / 32.0;
  double mid_x = start_x + 16.0 * col_w;
  cairo_set_source_rgb(cr, 0.65, 0.70, 0.80);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, mid_x, tab_top_y);
  cairo_line_to(cr, mid_x, tab_top_y + 5 * tab_gap);
  cairo_stroke(cr);
  cairo_set_font_size(cr, 11.5);
  char b_lbl[64];
  snprintf(b_lbl, sizeof(b_lbl), "ACCOMPAGNAMENTO — BATTUTA %d (CORRENTE)",
           cur_bar + 1);
  cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
  cairo_move_to(cr, start_x, 20);
  cairo_show_text(cr, b_lbl);
  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (PROSSIMA)", cur_bar + 2);
  cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
  cairo_move_to(cr, mid_x + 8, 20);
  cairo_show_text(cr, b_lbl);
  const char *prev_chord = "--";
  for (int i = 0; i < 32; i += 8) {
    int hb_idx = (cur_bar * 2) + (i / 8);
    const char *ch = guitar_score_get_bar_chord(hb_idx);
    if (!ch || strcmp(ch, "--") == 0)
      continue;
    if (!(i == 0 || i == 16) && strcmp(ch, prev_chord) == 0)
      continue;
    prev_chord = ch;
    double ax = start_x + i * col_w + 6.0;
    bool active =
        (cur_16th >= cur_bar * 16 + i && cur_16th < cur_bar * 16 + i + 8);
    cairo_set_source_rgb(cr, active ? 0.95 : 0.18, active ? 0.78 : 0.21,
                         active ? 0.15 : 0.27);
    cairo_rectangle(cr, ax, 32, 74, 24);
    cairo_fill(cr);
    cairo_set_font_size(cr, 15.0);
    cairo_set_source_rgb(cr, active ? 0.05 : 0.94, active ? 0.05 : 0.96,
                         active ? 0.05 : 0.98);
    cairo_move_to(cr, ax + 8.0, 50);
    cairo_show_text(cr, ch);
    int frets[6];
    guitar_score_get_chord_voicing(ch, hb_idx, frets);
    draw_chord_diagram(cr, ax + 86.0, 44.0, frets, active);
  }
  if (cur_16th >= 0 && cur_16th - cur_bar * 16 < 32) {
    double cx = start_x + ((cur_16th - cur_bar * 16) + 0.5) * col_w;
    cairo_set_source_rgba(cr, 0.95, 0.78, 0.15, 0.14);
    cairo_rectangle(cr, cx - col_w * 0.45, 118, col_w * 0.9, h - 126);
    cairo_fill(cr);
  }
  for (int offset = 0; offset < 32; offset++) {
    int idx = cur_bar * 16 + offset;
    if (idx >= tot_16th)
      break;
    GuitarSlot sl = guitar_score_get_rhythm_slot(idx);
    if (!sl.is_attack || sl.duration <= 0 || sl.count <= 0)
      continue;
    double cx = start_x + (offset + 0.5) * col_w;
    bool is_now = (cur_16th >= idx && cur_16th < idx + sl.duration);
    int frets[6];
    guitar_score_get_chord_voicing(sl.chord_name, idx / 8, frets);
    for (int str = 0; str < 6; str++) {
      if (frets[str] < 0)
        continue;
      double ty = tab_top_y + str * tab_gap;
      char ftxt[16];
      snprintf(ftxt, sizeof(ftxt), "%d", frets[str]);
      cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
      cairo_rectangle(cr, cx - 8.5, ty - 7.5, 17, 15);
      cairo_fill(cr);
      if (is_now)
        cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
      else
        cairo_set_source_rgb(cr, 0.45, 0.98, 0.62);
      cairo_set_font_size(cr, 12.5);
      cairo_move_to(cr, cx - (frets[str] >= 10 ? 7.2 : 3.8), ty + 4.4);
      cairo_show_text(cr, ftxt);
    }
  }
}
