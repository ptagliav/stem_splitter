#include "bass_draw.h"
#include "bass_glyphs.h"
#include "bass_score.h"
#include "metro_gen.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

void bass_draw_render(cairo_t *cr, int w, int h, int cur_16th) {
  cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
  cairo_rectangle(cr, 0, 0, w, h);
  cairo_fill(cr);

  double gap = 10.0, step_px = gap * 0.5, staff_mid_y = 96.0, tab_top_y = 186.0,
         tab_gap = 18.0;
  cairo_set_source_rgb(cr, 0.42, 0.46, 0.54);
  cairo_set_line_width(cr, 1.1);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, 16, staff_mid_y + l * gap);
    cairo_line_to(cr, w - 16, staff_mid_y + l * gap);
  }
  cairo_stroke(cr);
  cairo_set_source_rgb(cr, 0.92, 0.94, 0.97);
  bass_glyph_draw_clef(cr, 20.0, staff_mid_y - gap, gap, 1.0);

  const char *snames[4] = {"G", "D", "A", "E"};
  cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 12.0);
  for (int s = 0; s < 4; s++) {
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

  int cur_bar = (cur_16th >= 0) ? (cur_16th / 16) : 0;
  int tot_16th = bass_score_get_total_sixteenths(),
      n_beats = metro_get_total_beats();
  double start_x = 72.0, col_w = (w - start_x - 20.0) / 32.0,
         mid_x = start_x + 16.0 * col_w;

  cairo_set_source_rgb(cr, 0.65, 0.70, 0.80);
  cairo_set_line_width(cr, 1.8);
  cairo_move_to(cr, mid_x, staff_mid_y - 2 * gap);
  cairo_line_to(cr, mid_x, staff_mid_y + 2 * gap);
  cairo_move_to(cr, mid_x, tab_top_y);
  cairo_line_to(cr, mid_x, tab_top_y + 3 * tab_gap);
  cairo_stroke(cr);

  cairo_set_font_size(cr, 11.0);
  char b_lbl[64];
  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (CORRENTE)", cur_bar + 1);
  cairo_set_source_rgb(cr, 0.95, 0.78, 0.15);
  cairo_move_to(cr, start_x, 18);
  cairo_show_text(cr, b_lbl);
  snprintf(b_lbl, sizeof(b_lbl), "BATTUTA %d (PROSSIMA)", cur_bar + 2);
  cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
  cairo_move_to(cr, mid_x + 8, 18);
  cairo_show_text(cr, b_lbl);

  const char *prev_shown_chord = "--";
  for (int i = 0; i < 32; i += 8) {
    int b_idx = (cur_bar * 4) + (i / 4);
    if (cur_16th < 0 || b_idx < 0 || b_idx >= n_beats)
      continue;
    const char *ch = metro_get_beat_chord(b_idx);
    if (!ch || strcmp(ch, "--") == 0)
      continue;
    // All'inizio della battuta (i == 0 o i == 16) mostra sempre l'accordo; a
    // metà battuta solo se cambia
    bool is_bar_start = (i == 0 || i == 16);
    if (!is_bar_start && strcmp(ch, prev_shown_chord) == 0)
      continue;
    prev_shown_chord = ch;

    double ax = start_x + i * col_w + 4.0;
    bool active = (cur_16th >= cur_bar * 16 + i / 2 &&
                   cur_16th < cur_bar * 16 + i / 2 + 8);
    cairo_set_source_rgb(cr, active ? 0.95 : 0.18, active ? 0.78 : 0.21,
                         active ? 0.15 : 0.27);
    cairo_rectangle(cr, ax, 28, 52, 20);
    cairo_fill(cr);
    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgb(cr, active ? 0.05 : 0.94, active ? 0.05 : 0.96,
                         active ? 0.05 : 0.98);
    cairo_move_to(cr, ax + 6.0, 43);
    cairo_show_text(cr, ch);
  }

  if (cur_16th >= 0 && cur_16th - cur_bar * 16 < 32) {
    double cx = start_x + ((cur_16th - cur_bar * 16) + 0.5) * col_w;
    cairo_set_source_rgba(cr, 0.95, 0.78, 0.15, 0.14);
    cairo_rectangle(cr, cx - col_w * 0.45, 52, col_w * 0.9, h - 60);
    cairo_fill(cr);
  }

  for (int q = 0; q < 8; q++) {
    int q_start = cur_bar * 16 + q * 4;
    if (q_start >= tot_16th)
      break;

    BeatBeamInfo bm;
    bass_glyph_calc_beam(q_start, cur_bar * 16, tot_16th, start_x, col_w,
                         staff_mid_y, step_px, 1.0, &bm);

    for (int s = 0; s < 4 && q_start + s < tot_16th; s++) {
      int idx = q_start + s;
      BassNote n = bass_score_get_note(idx);
      if (!n.is_attack || n.duration <= 0)
        continue;

      double cx = start_x + ((idx - cur_bar * 16) + 0.5) * col_w;
      bool is_now = (cur_16th >= idx && cur_16th < idx + n.duration);

      if (n.midi < 0) {
        cairo_set_source_rgb(cr, is_now ? 1.00 : 0.62, is_now ? 0.83 : 0.67,
                             is_now ? 0.23 : 0.75);
        bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, n.duration, 1.0);
        cairo_set_font_size(cr, 9.5);
        cairo_move_to(cr, cx - 5.0, h - 8.0);
        cairo_show_text(cr, "--");
        continue;
      }

      double ny = staff_mid_y - n.staff_step * step_px;
      cairo_set_source_rgb(cr, 0.60, 0.65, 0.72);
      cairo_set_line_width(cr, 1.1);
      for (int st = -6; st >= n.staff_step; st -= 2) {
        cairo_move_to(cr, cx - 8, staff_mid_y - st * step_px);
        cairo_line_to(cr, cx + 8, staff_mid_y - st * step_px);
      }
      for (int st = 6; st <= n.staff_step; st += 2) {
        cairo_move_to(cr, cx - 8, staff_mid_y - st * step_px);
        cairo_line_to(cr, cx + 8, staff_mid_y - st * step_px);
      }
      cairo_stroke(cr);

      if (is_now)
        cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
      else
        cairo_set_source_rgb(cr, 0.25, 0.72, 0.98);

      cairo_save(cr);
      cairo_translate(cr, cx, ny);
      cairo_rotate(cr, -0.35);
      cairo_scale(cr, 1.25, 0.85);
      cairo_arc(cr, 0, 0, 4.2, 0, 2 * M_PI);
      if (n.duration >= 8) {
        cairo_set_line_width(cr, 1.7);
        cairo_stroke(cr);
      } else {
        cairo_fill(cr);
      }
      cairo_restore(cr);

      if (n.duration == 12 || n.duration == 6 || n.duration == 3) {
        cairo_arc(cr, cx + 8.5, ny - 1.5, 1.9, 0, 2 * M_PI);
        cairo_fill(cr);
      }
      if (n.sharp) {
        cairo_set_font_size(cr, 11.5);
        cairo_move_to(cr, cx - 13.0, ny + 4.0);
        cairo_show_text(cr, "#");
      }

      if (n.duration < 16) {
        bool in_bm = false;
        for (int k = 0; bm.use_beam && k < bm.beam_cnt; k++)
          if (bm.beam_idxs[k] == idx)
            in_bm = true;
        cairo_set_line_width(cr, 1.5);
        if (in_bm) {
          double sx = cx + (bm.beam_up ? 4.4 : -4.4);
          double t =
              (bm.bx1 > bm.bx0) ? ((sx - bm.bx0) / (bm.bx1 - bm.bx0)) : 0.0;
          cairo_move_to(cr, sx, ny);
          cairo_line_to(cr, sx, bm.by0 + t * (bm.by1 - bm.by0));
          cairo_stroke(cr);
        } else {
          bool up = (n.staff_step < 0);
          double sx = up ? (cx + 4.4) : (cx - 4.4),
                 sy_end = up ? (ny - 22.5) : (ny + 22.5);
          cairo_move_to(cr, sx, ny);
          cairo_line_to(cr, sx, sy_end);
          cairo_stroke(cr);
          if (n.duration <= 3)
            bass_glyph_draw_flag(cr, sx, sy_end, up, (n.duration == 1) ? 2 : 1,
                                 1.0);
        }
      }

      if (n.tab_string >= 0 && n.tab_string < 4) {
        double ty = tab_top_y + n.tab_string * tab_gap;
        char ftxt[8];
        snprintf(ftxt, sizeof(ftxt), "%d", n.tab_fret);
        cairo_set_source_rgb(cr, 0.09, 0.10, 0.12);
        cairo_rectangle(cr, cx - 8, ty - 7, 16, 14);
        cairo_fill(cr);
        if (is_now)
          cairo_set_source_rgb(cr, 1.00, 0.83, 0.23);
        else
          cairo_set_source_rgb(cr, 0.39, 1.00, 0.53);
        cairo_set_font_size(cr, 12.0);
        cairo_move_to(cr, cx - (n.tab_fret >= 10 ? 7.0 : 3.8), ty + 4.2);
        cairo_show_text(cr, ftxt);
      }
      cairo_set_source_rgb(cr, 0.70, 0.74, 0.82);
      cairo_set_font_size(cr, 9.5);
      cairo_move_to(cr, cx - 8.5, h - 8.0);
      cairo_show_text(cr, n.name);
    }

    cairo_set_source_rgb(cr, 0.25, 0.72, 0.98);
    bass_glyph_draw_beam(cr, &bm, cur_bar * 16, start_x, col_w, 1.0);
  }
}
