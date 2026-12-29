#include "bass_glyphs.h"
#include "lrc_engine.h"
#include "piano_score.h"
#include "vocal_draw.h"
#include "vocal_score.h"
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
  cairo_restore(cr);
}

void vocal_draw_render(cairo_t *cr, int w, int h, int cur_16th) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  double gap = 10.0, step_px = gap * 0.5;
  double staff_mid_y = (h > 300) ? (h * 0.42) : (h * 0.46);

  cairo_set_source_rgb(cr, 0.42, 0.46, 0.54);
  cairo_set_line_width(cr, 1.1);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, 16, staff_mid_y + l * gap);
    cairo_line_to(cr, w - 16, staff_mid_y + l * gap);
  }
  cairo_stroke(cr);

  cairo_set_source_rgb(cr, 0.92, 0.94, 0.97);
  draw_treble_clef(cr, 20.0, staff_mid_y, gap);

  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = vocal_score_get_total_sixteenths();
  double start_x = 74.0, col_w = (w - start_x - 20.0) / 32.0;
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
  snprintf(b_lbl, sizeof(b_lbl), "VOCE (MELODIA) — BATTUTA %d (CORRENTE)",
           cur_bar + 1);
  cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
  cairo_move_to(cr, start_x, 22);
  cairo_show_text(cr, b_lbl);

  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (PROSSIMA)", cur_bar + 2);
  cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
  cairo_move_to(cr, mid_x + 8, 22);
  cairo_show_text(cr, b_lbl);

  // Sigle accordi di riferimento sopra il rigo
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
    cairo_rectangle(cr, ax, 32, 62, 18);
    cairo_fill(cr);

    cairo_set_font_size(cr, 12.0);
    cairo_set_source_rgb(cr, active ? 0.05 : 0.94, active ? 0.05 : 0.96,
                         active ? 0.05 : 0.98);
    cairo_move_to(cr, ax + 6.0, 45);
    cairo_show_text(cr, ch);
  }

  // Cursore verticale di riproduzione
  double lyrics_box_y = h - 78.0;
  if (cur_16th >= 0 && cur_16th - cur_bar * 16 < 32) {
    double cx = start_x + ((cur_16th - cur_bar * 16) + 0.5) * col_w;
    cairo_set_source_rgba(cr, 0.95, 0.78, 0.15, 0.14);
    cairo_rectangle(cr, cx - col_w * 0.45, 56, col_w * 0.9,
                    lyrics_box_y - 62.0);
    cairo_fill(cr);
  }

  // Disegno delle note della voce
  for (int offset = 0; offset < 32; offset++) {
    int idx = cur_bar * 16 + offset;
    if (idx >= tot_16th)
      break;
    VocalSlot sl = vocal_score_get_slot(idx);
    if (!sl.is_attack || sl.duration <= 0)
      continue;

    double cx = start_x + (offset + 0.5) * col_w;
    bool is_now = (cur_16th >= idx && cur_16th < idx + sl.duration);

    if (sl.midi < 0) {
      cairo_set_source_rgb(cr, is_now ? 1.00 : 0.62, is_now ? 0.83 : 0.67,
                           is_now ? 0.23 : 0.75);
      bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 1.05);
      continue;
    }

    int st = sl.staff_step;
    double ny = staff_mid_y - st * step_px;

    cairo_set_source_rgb(cr, 0.60, 0.65, 0.72);
    cairo_set_line_width(cr, 1.1);
    for (int l = -6; l >= st; l -= 2) {
      cairo_move_to(cr, cx - 9, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 9, staff_mid_y - l * step_px);
    }
    for (int l = 6; l <= st; l += 2) {
      cairo_move_to(cr, cx - 9, staff_mid_y - l * step_px);
      cairo_line_to(cr, cx + 9, staff_mid_y - l * step_px);
    }
    cairo_stroke(cr);

    if (is_now)
      cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
    else
      cairo_set_source_rgb(cr, 0.13, 0.85, 0.65);

    cairo_save(cr);
    cairo_translate(cr, cx, ny);
    cairo_rotate(cr, -0.35);
    cairo_scale(cr, 1.25, 0.85);
    cairo_arc(cr, 0, 0, 4.3, 0, 2 * M_PI);
    if (sl.duration >= 8) {
      cairo_set_line_width(cr, 1.8);
      cairo_stroke(cr);
    } else {
      cairo_fill(cr);
    }
    cairo_restore(cr);

    if (sl.duration == 12 || sl.duration == 6 || sl.duration == 3) {
      cairo_arc(cr, cx + 8.5, ny - 1.5, 1.9, 0, 2 * M_PI);
      cairo_fill(cr);
    }
    if (sl.sharp) {
      cairo_set_font_size(cr, 11.5);
      cairo_move_to(cr, cx - 14.0, ny + 4.0);
      cairo_show_text(cr, "#");
    }

    if (sl.duration < 16) {
      bool up = (st < 0);
      double sx = up ? (cx + 4.5) : (cx - 4.5);
      double sy_end = up ? (ny - 24.0) : (ny + 24.0);
      cairo_set_line_width(cr, 1.5);
      cairo_move_to(cr, sx, ny);
      cairo_line_to(cr, sx, sy_end);
      cairo_stroke(cr);
      if (sl.duration <= 3) {
        bass_glyph_draw_flag(cr, sx, sy_end, up, (sl.duration == 1) ? 2 : 1,
                             1.05);
      }
    }

    if (sl.tie_next) {
      double x2 = cx + sl.duration * col_w;
      double dir = (st < 0) ? 1.0 : -1.0;
      cairo_set_line_width(cr, 1.5);
      cairo_move_to(cr, cx + 3.0, ny + dir * 5.0);
      cairo_curve_to(cr, cx + (x2 - cx) * 0.35, ny + dir * 12.0,
                     cx + (x2 - cx) * 0.65, ny + dir * 12.0, x2 - 3.0,
                     ny + dir * 5.0);
      cairo_stroke(cr);
    }
  }

  // Riquadro testo sincronizzato (LRC) sotto il pentagramma
  int cur_beat = (cur_16th >= 0) ? (cur_16th / 4) : 0;
  int line_idx = lrc_engine_get_active_line(cur_beat);

  cairo_set_source_rgb(cr, 0.13, 0.15, 0.19);
  cairo_rectangle(cr, 16, lyrics_box_y, w - 32, 64);
  cairo_fill(cr);

  cairo_set_source_rgb(cr, 0.30, 0.35, 0.44);
  cairo_set_line_width(cr, 1.0);
  cairo_rectangle(cr, 16, lyrics_box_y, w - 32, 64);
  cairo_stroke(cr);

  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_BOLD);

  if (line_idx >= 0) {
    const char *cur_txt = lrc_engine_get_line_text(line_idx);
    const char *next_txt = lrc_engine_get_line_text(line_idx + 1);

    cairo_set_font_size(cr, 16.0);
    cairo_set_source_rgb(cr, 1.00, 0.85, 0.25);
    cairo_move_to(cr, 28, lyrics_box_y + 26);
    cairo_show_text(cr, (cur_txt && *cur_txt) ? cur_txt : "♪ ...");

    if (next_txt && *next_txt) {
      cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_ITALIC,
                             CAIRO_FONT_WEIGHT_NORMAL);
      cairo_set_font_size(cr, 13.0);
      cairo_set_source_rgb(cr, 0.62, 0.67, 0.76);
      cairo_move_to(cr, 28, lyrics_box_y + 50);
      cairo_show_text(cr, next_txt);
    }
  } else {
    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
    cairo_move_to(cr, 28, lyrics_box_y + 36);
    cairo_show_text(
        cr, "Nessun testo sincronizzato caricato (usa Editor Testo Brano)");
  }
}
