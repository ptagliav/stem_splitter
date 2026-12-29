#include "bass_glyphs.h"
#include "guitar_pdf.h"
#include "guitar_score.h"
#include "library.h"
#include <cairo-pdf.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void draw_pdf_treble_clef(cairo_t *cr, double x, double mid_y,
                                 double gap) {
  cairo_save(cr);
  cairo_set_line_width(cr, 1.4);
  double g_y = mid_y + gap;
  cairo_arc(cr, x + 7.5, g_y, gap * 0.85, -0.3, 1.45 * M_PI);
  cairo_curve_to(cr, x + 1.5, mid_y - 2.6 * gap, x + 11.5, mid_y - 3.0 * gap,
                 x + 8.5, mid_y - 1.2 * gap);
  cairo_line_to(cr, x + 7.0, mid_y + 2.9 * gap);
  cairo_arc(cr, x + 4.8, mid_y + 2.9 * gap, 2.2, 0, M_PI);
  cairo_stroke(cr);

  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_ITALIC,
                         CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 7.5);
  cairo_move_to(cr, x + 4.8, mid_y + 3.9 * gap);
  cairo_show_text(cr, "8");
  cairo_restore(cr);
}

static void draw_pdf_chord_box(cairo_t *cr, double x, double y,
                               const int frets[6]) {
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
  double sw = 4.6, fh = 5.4;
  double w = sw * 5.0, h = fh * 4.0;

  cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
  if (base_fret == 1) {
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + w, y);
    cairo_stroke(cr);
  } else {
    cairo_set_font_size(cr, 6.5);
    char btxt[8];
    snprintf(btxt, sizeof(btxt), "%dfr", base_fret);
    cairo_move_to(cr, x + w + 2.0, y + 6.0);
    cairo_show_text(cr, btxt);
  }

  cairo_set_line_width(cr, 0.6);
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

  cairo_set_font_size(cr, 6.0);
  for (int c = 0; c < 6; c++) {
    int fret = frets[5 - c];
    double cx = x + c * sw;
    if (fret < 0) {
      cairo_move_to(cr, cx - 1.8, y - 1.5);
      cairo_show_text(cr, "x");
    } else if (fret == 0) {
      cairo_arc(cr, cx, y - 3.2, 1.5, 0, 2 * M_PI);
      cairo_stroke(cr);
    } else {
      int rel = fret - base_fret;
      if (rel >= 0 && rel < 4) {
        double fy = y + (rel + 0.5) * fh;
        cairo_arc(cr, cx, fy, 1.9, 0, 2 * M_PI);
        cairo_fill(cr);
      }
    }
  }
}

bool guitar_pdf_export(const char *pdf_path, const char *song_folder,
                       bool is_rhythm) {
  int tot_16th = guitar_score_get_total_sixteenths();
  if (!pdf_path || tot_16th <= 0)
    return false;

  const double PW = 842.0, PH = 595.0, M = 36.0;
  cairo_surface_t *surf = cairo_pdf_surface_create(pdf_path, PW, PH);
  if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS)
    return false;
  cairo_t *cr = cairo_create(surf);

  SongMeta meta = {0};
  if (song_folder && *song_folder)
    library_get_meta(song_folder, &meta);
  const char *title =
      *meta.title ? meta.title
                  : (song_folder ? song_folder : "Trascrizione Chitarra");

  int total_bars = (tot_16th + 15) / 16;
  const int BARS_PER_SYS = 4;
  const int SYS_PER_PAGE = is_rhythm ? 4 : 3;
  int total_sys = (total_bars + BARS_PER_SYS - 1) / BARS_PER_SYS;
  int total_pages = (total_sys + SYS_PER_PAGE - 1) / SYS_PER_PAGE;

  const char *snames[6] = {"e", "B", "G", "D", "A", "E"};
  double start_x = M + 42.0, col_w = (PW - M - start_x) / 64.0;
  double gap = 6.2, step_px = gap * 0.5, tab_gap = 9.0;

  for (int page = 0; page < total_pages; page++) {
    if (page > 0)
      cairo_show_page(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_rectangle(cr, 0, 0, PW, PH);
    cairo_fill(cr);

    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 15.0);
    cairo_move_to(cr, M, M + 10);
    cairo_show_text(cr, title);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    char hdr[180];
    snprintf(
        hdr, sizeof(hdr),
        "%s   |   Tempo: %s BPM   |   Tonalità: %s   |   Pag. %d / %d",
        is_rhythm
            ? "Chitarra Accompagnamento (Accordi, Diteggiature & Tab Ritmica)"
            : "Chitarra Solista (Spartito Chiave di Violino 8vb & Tab 6 Corde)",
        *meta.bpm ? meta.bpm : "--", *meta.key ? meta.key : "--", page + 1,
        total_pages);
    cairo_move_to(cr, M, M + 25);
    cairo_show_text(cr, hdr);

    for (int s_idx = 0; s_idx < SYS_PER_PAGE; s_idx++) {
      int sys = page * SYS_PER_PAGE + s_idx;
      if (sys >= total_sys)
        break;

      double sys_h = is_rhythm ? 122.0 : 162.0;
      double sys_top = M + 46.0 + s_idx * sys_h;
      double staff_mid_y = sys_top + 46.0;
      double tab_top_y = is_rhythm ? (sys_top + 48.0) : (sys_top + 86.0);

      if (!is_rhythm) {
        cairo_set_source_rgb(cr, 0.30, 0.30, 0.30);
        cairo_set_line_width(cr, 0.75);
        for (int l = -2; l <= 2; l++) {
          cairo_move_to(cr, M, staff_mid_y + l * gap);
          cairo_line_to(cr, PW - M, staff_mid_y + l * gap);
        }
        cairo_stroke(cr);

        cairo_set_source_rgb(cr, 0.08, 0.08, 0.08);
        draw_pdf_treble_clef(cr, M + 3.0, staff_mid_y, gap);
      }

      cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                             CAIRO_FONT_WEIGHT_BOLD);
      cairo_set_font_size(cr, 8.0);
      for (int s = 0; s < 6; s++) {
        double y = tab_top_y + s * tab_gap;
        cairo_set_source_rgb(cr, 0.15, 0.15, 0.15);
        cairo_move_to(cr, M + 6, y + 2.8);
        cairo_show_text(cr, snames[s]);
        cairo_set_source_rgb(cr, 0.40, 0.40, 0.40);
        cairo_set_line_width(cr, 0.65);
        cairo_move_to(cr, M + 20, y);
        cairo_line_to(cr, PW - M, y);
        cairo_stroke(cr);
      }

      int first_bar = sys * BARS_PER_SYS;
      const char *prev_ch = "--";

      for (int b = 0; b < BARS_PER_SYS; b++) {
        int bar = first_bar + b;
        if (bar >= total_bars)
          break;

        double bx = start_x + b * 16 * col_w;
        cairo_set_source_rgb(cr, 0.25, 0.25, 0.25);
        cairo_set_line_width(cr, 0.9);
        if (!is_rhythm) {
          cairo_move_to(cr, bx, staff_mid_y - 2 * gap);
          cairo_line_to(cr, bx, staff_mid_y + 2 * gap);
        }
        cairo_move_to(cr, bx, tab_top_y);
        cairo_line_to(cr, bx, tab_top_y + 5 * tab_gap);
        cairo_stroke(cr);

        cairo_set_font_size(cr, 7.5);
        char bnum[16];
        snprintf(bnum, sizeof(bnum), "%d", bar + 1);
        cairo_move_to(cr, bx + 2,
                      (is_rhythm ? tab_top_y : (staff_mid_y - 2 * gap)) - 4);
        cairo_show_text(cr, bnum);

        // Accordi sopra ogni metà battuta (con box diagramma nella scheda
        // Accompagnamento)
        for (int hb = 0; hb < 2; hb++) {
          int hb_idx = bar * 2 + hb;
          const char *ch = guitar_score_get_bar_chord(hb_idx);
          if (!ch || strcmp(ch, "--") == 0)
            continue;
          if (hb == 1 && strcmp(ch, prev_ch) == 0)
            continue;
          prev_ch = ch;

          double ax = bx + hb * 8 * col_w + 4.0;
          cairo_set_source_rgb(cr, 0.05, 0.05, 0.05);
          cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                                 CAIRO_FONT_WEIGHT_BOLD);
          cairo_set_font_size(cr, 8.8);
          cairo_move_to(cr, ax, sys_top + 14);
          cairo_show_text(cr, ch);

          if (is_rhythm) {
            int frets[6];
            guitar_score_get_chord_voicing(ch, hb_idx, frets);
            draw_pdf_chord_box(cr, ax + 44.0, sys_top + 4.0, frets);
          }
        }

        // Contenuto battuta: Solista (pentagramma + tab) oppure Accompagnamento
        // (solo tab ritmica)
        for (int off = 0; off < 16; off++) {
          int idx = bar * 16 + off;
          if (idx >= tot_16th)
            break;
          GuitarSlot sl = is_rhythm ? guitar_score_get_rhythm_slot(idx)
                                    : guitar_score_get_lead_slot(idx);
          if (!sl.is_attack || sl.duration <= 0)
            continue;

          double cx = bx + (off + 0.5) * col_w;
          cairo_set_source_rgb(cr, 0.08, 0.08, 0.08);

          if (is_rhythm) {
            if (sl.count <= 0)
              continue;
            int frets[6];
            guitar_score_get_chord_voicing(sl.chord_name, idx / 8, frets);
            for (int str = 0; str < 6; str++) {
              if (frets[str] < 0)
                continue;
              double ty = tab_top_y + str * tab_gap;
              char ftxt[16];
              snprintf(ftxt, sizeof(ftxt), "%d", frets[str]);
              cairo_set_source_rgb(cr, 1, 1, 1);
              cairo_rectangle(cr, cx - 4.8, ty - 4.2, 9.6, 8.4);
              cairo_fill(cr);
              cairo_set_source_rgb(cr, 0.05, 0.05, 0.05);
              cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                                     CAIRO_FONT_WEIGHT_BOLD);
              cairo_set_font_size(cr, 7.8);
              cairo_move_to(cr, cx - (frets[str] >= 10 ? 4.4 : 2.3), ty + 2.6);
              cairo_show_text(cr, ftxt);
            }
            continue;
          }
          // Solista: pentagramma + tablatura
          if (sl.count <= 0) {
            bass_glyph_draw_rest(cr, cx, staff_mid_y, gap, sl.duration, 0.72);
            continue;
          }
          int st = sl.staff_step[0];
          double ny = staff_mid_y - st * step_px;
          cairo_set_line_width(cr, 0.7);
          for (int l = -6; l >= st; l -= 2) {
            cairo_move_to(cr, cx - 5.5, staff_mid_y - l * step_px);
            cairo_line_to(cr, cx + 5.5, staff_mid_y - l * step_px);
          }
          for (int l = 6; l <= st; l += 2) {
            cairo_move_to(cr, cx - 5.5, staff_mid_y - l * step_px);
            cairo_line_to(cr, cx + 5.5, staff_mid_y - l * step_px);
          }
          cairo_stroke(cr);
          cairo_save(cr);
          cairo_translate(cr, cx, ny);
          cairo_rotate(cr, -0.35);
          cairo_scale(cr, 1.22, 0.84);
          cairo_arc(cr, 0, 0, 2.6, 0, 2 * M_PI);
          if (sl.duration >= 8) {
            cairo_set_line_width(cr, 1.1);
            cairo_stroke(cr);
          } else {
            cairo_fill(cr);
          }
          cairo_restore(cr);
          if (sl.duration == 12 || sl.duration == 6 || sl.duration == 3) {
            cairo_arc(cr, cx + 5.2, ny - 1.0, 1.2, 0, 2 * M_PI);
            cairo_fill(cr);
          }
          if (sl.sharp[0]) {
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                                   CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 7.5);
            cairo_move_to(cr, cx - 8.5, ny + 2.5);
            cairo_show_text(cr, "#");
          }
          if (sl.duration < 16) {
            bool up = (st < 0);
            double sx = up ? (cx + 2.8) : (cx - 2.8);
            double sy_end = up ? (ny - 15.0) : (ny + 15.0);
            cairo_set_line_width(cr, 1.0);
            cairo_move_to(cr, sx, ny);
            cairo_line_to(cr, sx, sy_end);
            cairo_stroke(cr);
            if (sl.duration <= 3) {
              bass_glyph_draw_flag(cr, sx, sy_end, up,
                                   (sl.duration == 1) ? 2 : 1, 0.72);
            }
          }
          if (sl.tie_next) {
            double x2 = cx + sl.duration * col_w;
            double dir = (st < 0) ? 1.0 : -1.0;
            cairo_set_line_width(cr, 0.95);
            cairo_move_to(cr, cx + 2.2, ny + dir * 3.2);
            cairo_curve_to(cr, cx + (x2 - cx) * 0.35, ny + dir * 8.0,
                           cx + (x2 - cx) * 0.65, ny + dir * 8.0, x2 - 2.2,
                           ny + dir * 3.2);
            cairo_stroke(cr);
          }
          int str = sl.tab_string[0];
          int fret = sl.tab_fret[0];
          if (str >= 0 && str < 6 && !sl.is_tied_cont) {
            double ty = tab_top_y + str * tab_gap;
            char ftxt[16];
            snprintf(ftxt, sizeof(ftxt), "%d", fret);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_rectangle(cr, cx - 4.8, ty - 4.2, 9.6, 8.4);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 0.05, 0.05, 0.05);
            cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                                   CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 7.8);
            cairo_move_to(cr, cx - (fret >= 10 ? 4.4 : 2.3), ty + 2.6);
            cairo_show_text(cr, ftxt);
          }
        }
      }
    }
  }
  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  return true;
}
