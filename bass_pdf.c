#include "bass_glyphs.h"
#include "bass_pdf.h"
#include "bass_score.h"
#include "library.h"
#include "metro_gen.h"
#include <cairo/cairo-pdf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void render_pdf_system(cairo_t *cr, int first_bar, int total_bars,
                              int tot_16th, int n_beats, double M, double W,
                              double top_y) {
  const double SC = 0.68, gap = 6.8, step_px = gap * 0.5;
  double staff_mid = top_y + 32.0, tab_top = top_y + 72.0, tab_gap = 10.5;

  cairo_set_source_rgb(cr, 0.25, 0.25, 0.25);
  cairo_set_line_width(cr, 0.75);
  for (int l = -2; l <= 2; l++) {
    cairo_move_to(cr, M, staff_mid + l * gap);
    cairo_line_to(cr, W - M, staff_mid + l * gap);
  }
  cairo_stroke(cr);
  cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
  bass_glyph_draw_clef(cr, M + 3.0, staff_mid - gap, gap, SC);

  const char *snames[4] = {"G", "D", "A", "E"};
  cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 8.5);
  for (int s = 0; s < 4; s++) {
    double y = tab_top + s * tab_gap;
    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    cairo_move_to(cr, M + 5, y + 2.8);
    cairo_show_text(cr, snames[s]);
    cairo_set_source_rgb(cr, 0.45, 0.45, 0.45);
    cairo_move_to(cr, M + 16, y);
    cairo_line_to(cr, W - M, y);
  }
  cairo_stroke(cr);

  double start_x = M + 38.0, col_w = (W - M - start_x) / 64.0;
  const char *prev_ch = "";

  for (int b = 0; b < 4; b++) {
    int bar = first_bar + b;
    if (bar >= total_bars)
      break;

    double bx = start_x + b * 16.0 * col_w;

    // Stanghetta verticale inizio misura (dal 2° quarto in poi) e chiusura
    // sistema
    if (b > 0) {
      cairo_set_source_rgb(cr, 0.20, 0.20, 0.20);
      cairo_set_line_width(cr, 1.0);
      cairo_move_to(cr, bx, staff_mid - 2 * gap);
      cairo_line_to(cr, bx, staff_mid + 2 * gap);
      cairo_move_to(cr, bx, tab_top);
      cairo_line_to(cr, bx, tab_top + 3 * tab_gap);
      cairo_stroke(cr);
    }

    // Numero di battuta
    cairo_set_font_size(cr, 7.5);
    cairo_set_source_rgb(cr, 0.4, 0.4, 0.4);
    char bnum[16];
    snprintf(bnum, sizeof(bnum), "%d", bar + 1);
    cairo_move_to(cr, bx + 2.0, staff_mid - 2 * gap - 14.0);
    cairo_show_text(cr, bnum);

    // Sigle accordi (ogni metà battuta, evitando duplicati consecutivi)
    for (int i = 0; i < 16; i += 8) {
      int b_idx = (bar * 4) + (i / 4);
      if (b_idx >= n_beats)
        break;
      const char *ch = metro_get_beat_chord(b_idx);
      if (ch && strcmp(ch, "--") != 0 && strcmp(ch, prev_ch) != 0) {
        prev_ch = ch;
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                               CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 9.0);
        cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
        cairo_move_to(cr, bx + i * col_w + 2.0, staff_mid - 2 * gap - 4.0);
        cairo_show_text(cr, ch);
      }
    }

    // 4 movimenti (quarti) della battuta
    for (int q = 0; q < 4; q++) {
      int q_start = bar * 16 + q * 4;
      if (q_start >= tot_16th)
        break;

      BeatBeamInfo bm;
      bass_glyph_calc_beam(q_start, bar * 16, tot_16th, bx, col_w, staff_mid,
                           step_px, SC, &bm);

      for (int s = 0; s < 4 && q_start + s < tot_16th; s++) {
        int idx = q_start + s;
        BassNote n = bass_score_get_note(idx);
        if (!n.is_attack || n.duration <= 0)
          continue;

        double cx = bx + ((idx - bar * 16) + 0.5) * col_w;
        cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
        if (n.midi < 0) {
          bass_glyph_draw_rest(cr, cx, staff_mid, gap, n.duration, SC);
          continue;
        }

        double ny = staff_mid - n.staff_step * step_px;
        cairo_set_line_width(cr, 0.8);
        for (int st = -6; st >= n.staff_step; st -= 2) {
          cairo_move_to(cr, cx - 5, staff_mid - st * step_px);
          cairo_line_to(cr, cx + 5, staff_mid - st * step_px);
        }
        for (int st = 6; st <= n.staff_step; st += 2) {
          cairo_move_to(cr, cx - 5, staff_mid - st * step_px);
          cairo_line_to(cr, cx + 5, staff_mid - st * step_px);
        }
        cairo_stroke(cr);

        cairo_save(cr);
        cairo_translate(cr, cx, ny);
        cairo_rotate(cr, -0.35);
        cairo_scale(cr, 1.22, 0.84);
        cairo_arc(cr, 0, 0, 2.7, 0, 2 * M_PI);
        if (n.duration >= 8) {
          cairo_set_line_width(cr, 1.2);
          cairo_stroke(cr);
        } else {
          cairo_fill(cr);
        }
        cairo_restore(cr);

        if (n.duration == 12 || n.duration == 6 || n.duration == 3) {
          cairo_arc(cr, cx + 5.5, ny - 1.0, 1.2, 0, 2 * M_PI);
          cairo_fill(cr);
        }
        if (n.sharp) {
          cairo_set_font_size(cr, 8.0);
          cairo_move_to(cr, cx - 8.5, ny + 2.8);
          cairo_show_text(cr, "#");
        }

        if (n.duration < 16) {
          bool in_bm = false;
          for (int k = 0; bm.use_beam && k < bm.beam_cnt; k++)
            if (bm.beam_idxs[k] == idx)
              in_bm = true;
          cairo_set_line_width(cr, 1.0);
          if (in_bm) {
            double sx = cx + (bm.beam_up ? 4.2 : -4.2) * SC;
            double t =
                (bm.bx1 > bm.bx0) ? ((sx - bm.bx0) / (bm.bx1 - bm.bx0)) : 0.0;
            cairo_move_to(cr, sx, ny);
            cairo_line_to(cr, sx, bm.by0 + t * (bm.by1 - bm.by0));
            cairo_stroke(cr);
          } else {
            bool up = (n.staff_step < 0);
            double sx = cx + (up ? 4.2 : -4.2) * SC,
                   sy_end = ny + (up ? -21.0 : 21.0) * SC;
            cairo_move_to(cr, sx, ny);
            cairo_line_to(cr, sx, sy_end);
            cairo_stroke(cr);
            if (n.duration <= 3)
              bass_glyph_draw_flag(cr, sx, sy_end, up,
                                   (n.duration == 1) ? 2 : 1, SC);
          }
        }

        if (n.tab_string >= 0 && n.tab_string < 4) {
          double ty = tab_top + n.tab_string * tab_gap;
          char ft[8];
          snprintf(ft, sizeof(ft), "%d", n.tab_fret);
          cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
          cairo_rectangle(cr, cx - 4.8, ty - 4.2, 9.6, 8.4);
          cairo_fill(cr);
          cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
          cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                                 CAIRO_FONT_WEIGHT_BOLD);
          cairo_set_font_size(cr, 8.0);
          cairo_move_to(cr, cx - (n.tab_fret >= 10 ? 4.4 : 2.3), ty + 2.8);
          cairo_show_text(cr, ft);
        }
      }
      cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
      bass_glyph_draw_beam(cr, &bm, bar * 16, bx, col_w, SC);
    }
  }

  // Stanghetta finale del sistema
  cairo_set_source_rgb(cr, 0.20, 0.20, 0.20);
  cairo_set_line_width(cr, 1.1);
  cairo_move_to(cr, W - M, staff_mid - 2 * gap);
  cairo_line_to(cr, W - M, staff_mid + 2 * gap);
  cairo_move_to(cr, W - M, tab_top);
  cairo_line_to(cr, W - M, tab_top + 3 * tab_gap);
  cairo_stroke(cr);
}

bool bass_pdf_export(const char *pdf_path, const char *folder) {
  int tot_16th = bass_score_get_total_sixteenths(),
      n_beats = metro_get_total_beats();
  if (!pdf_path || tot_16th <= 0)
    return false;

  const double W = 595.0, H = 842.0, M = 28.0;
  cairo_surface_t *surf = cairo_pdf_surface_create(pdf_path, W, H);
  if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS)
    return false;
  cairo_t *cr = cairo_create(surf);

  SongMeta meta = {0};
  if (folder && *folder)
    library_get_meta(folder, &meta);

  int total_bars = (tot_16th + 15) / 16;
  for (int bar = 0; bar < total_bars; bar += 4) {
    int sys_idx = (bar / 4) % 5, page_num = (bar / 4) / 5 + 1;
    if (bar > 0 && sys_idx == 0)
      cairo_show_page(cr);

    if (sys_idx == 0) {
      cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                             CAIRO_FONT_WEIGHT_BOLD);
      cairo_set_font_size(cr, 15.0);
      cairo_set_source_rgb(cr, 0.05, 0.05, 0.05);
      char hdr[320];
      snprintf(hdr, sizeof(hdr), "%s%s%s",
               *meta.title ? meta.title : "Spartito Basso",
               *meta.band ? " - " : "", meta.band);
      cairo_move_to(cr, M, 34.0);
      cairo_show_text(cr, hdr);

      cairo_set_font_size(cr, 9.5);
      cairo_set_source_rgb(cr, 0.35, 0.35, 0.35);
      snprintf(hdr, sizeof(hdr),
               "Basso (Chiave di Fa & Tab 4 Corde)   |   Tempo: %s BPM   |   "
               "Tonalità: %s   |   Pag. %d",
               *meta.bpm ? meta.bpm : "---", *meta.key ? meta.key : "--",
               page_num);
      cairo_move_to(cr, M, 50.0);
      cairo_show_text(cr, hdr);
    }
    render_pdf_system(cr, bar, total_bars, tot_16th, n_beats, M, W,
                      82.0 + sys_idx * 144.0);
  }

  cairo_show_page(cr);
  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  return true;
}
