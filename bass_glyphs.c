#include "bass_glyphs.h"
#include "bass_score.h"
#include <math.h>

void bass_glyph_draw_clef(cairo_t *cr, double x, double y_f, double gap, double scale) {
    cairo_arc(cr, x + 6.0 * scale, y_f, 3.8 * scale, 0, 2 * M_PI); cairo_fill(cr);
    cairo_set_line_width(cr, 2.5 * scale);
    cairo_move_to(cr, x + 6.0 * scale, y_f);
    cairo_curve_to(cr, x + 6.0 * scale, y_f - gap * 1.3, x + 24.0 * scale, y_f - gap * 1.1, x + 23.0 * scale, y_f + gap * 0.2);
    cairo_curve_to(cr, x + 22.0 * scale, y_f + gap * 1.3, x + 10.0 * scale, y_f + gap * 2.1, x + 2.0 * scale, y_f + gap * 2.6);
    cairo_stroke(cr);
    cairo_arc(cr, x + 29.0 * scale, y_f - gap * 0.45, 2.2 * scale, 0, 2 * M_PI);
    cairo_arc(cr, x + 29.0 * scale, y_f + gap * 0.45, 2.2 * scale, 0, 2 * M_PI);
    cairo_fill(cr);
}

void bass_glyph_draw_rest(cairo_t *cr, double cx, double mid_y, double gap, int dur, double scale) {
    if (dur >= 16) {
        cairo_rectangle(cr, cx - 6.0 * scale, mid_y - gap, 12.0 * scale, 4.2 * scale); cairo_fill(cr);
    } else if (dur >= 8) {
        cairo_rectangle(cr, cx - 6.0 * scale, mid_y - 4.2 * scale, 12.0 * scale, 4.2 * scale); cairo_fill(cr);
    } else if (dur >= 4) {
        cairo_set_line_width(cr, 2.0 * scale);
        cairo_move_to(cr, cx - 2.0 * scale, mid_y - 10.5 * scale);
        cairo_line_to(cr, cx + 3.0 * scale, mid_y - 3.8 * scale);
        cairo_line_to(cr, cx - 2.4 * scale, mid_y + 2.0 * scale);
        cairo_line_to(cr, cx + 3.0 * scale, mid_y + 7.8 * scale);
        cairo_curve_to(cr, cx - 1.0 * scale, mid_y + 6.8 * scale, cx - 3.4 * scale, mid_y + 9.8 * scale, cx + 0.5 * scale, mid_y + 12.5 * scale);
        cairo_stroke(cr);
    } else {
        int flags = (dur == 1) ? 2 : 1;
        cairo_set_line_width(cr, 1.6 * scale);
        for (int f = 0; f < flags; f++) {
            double fy = mid_y + (-3.8 + f * 5.8) * scale;
            cairo_arc(cr, cx - 2.8 * scale, fy, 2.2 * scale, 0, 2 * M_PI); cairo_fill(cr);
            cairo_move_to(cr, cx - 2.8 * scale, fy + 0.5 * scale);
            cairo_curve_to(cr, cx, fy + 1.8 * scale, cx + 2.4 * scale, fy - 0.5 * scale, cx + 3.8 * scale, fy - 2.4 * scale);
            cairo_stroke(cr);
        }
        cairo_move_to(cr, cx + 3.8 * scale, mid_y - 6.2 * scale);
        cairo_line_to(cr, cx - 1.5 * scale, mid_y + 10.2 * scale);
        cairo_stroke(cr);
    }
    if (dur == 12 || dur == 6 || dur == 3) {
        cairo_arc(cr, cx + 8.5 * scale, mid_y - 2.8 * scale, 1.9 * scale, 0, 2 * M_PI); cairo_fill(cr);
    }
}

void bass_glyph_draw_flag(cairo_t *cr, double sx, double sy_end, bool up, int flags, double scale) {
    cairo_set_line_width(cr, 1.7 * scale);
    for (int f = 0; f < flags; f++) {
        double off = (up ? 4.8 : -4.8) * f * scale;
        double d = up ? 1.0 : -1.0;
        cairo_move_to(cr, sx, sy_end + off);
        cairo_curve_to(cr, sx + 4.8 * scale, sy_end + off + 2.8 * d * scale,
                           sx + 6.8 * scale, sy_end + off + 7.8 * d * scale,
                           sx + 3.8 * scale, sy_end + off + 12.5 * d * scale);
        cairo_stroke(cr);
    }
}

void bass_glyph_calc_beam(int q_start, int bar_start, int tot_16th, double start_x, double col_w,
                          double staff_mid_y, double step_px, double scale, BeatBeamInfo *out) {
    out->beam_cnt = 0;
    for (int s = 0; s < 4 && q_start + s < tot_16th; s++) {
        BassNote bn = bass_score_get_note(q_start + s);
        if (bn.is_attack && bn.midi >= 0 && (bn.duration == 1 || bn.duration == 2)) {
            out->beam_idxs[out->beam_cnt++] = q_start + s;
        } else if (bn.is_attack) {
            if (out->beam_cnt >= 2) break;
            out->beam_cnt = 0;
        }
    }
    out->use_beam = (out->beam_cnt >= 2);
    if (!out->use_beam) return;

    double avg_step = 0.0;
    for (int k = 0; k < out->beam_cnt; k++) avg_step += bass_score_get_note(out->beam_idxs[k]).staff_step;
    out->beam_up = ((avg_step / out->beam_cnt) < 0.0);

    double stem_dx = (out->beam_up ? 4.4 : -4.4) * scale;
    double stem_h  = 22.5 * scale;
    int i0 = out->beam_idxs[0], i1 = out->beam_idxs[out->beam_cnt - 1];
    double y0 = staff_mid_y - bass_score_get_note(i0).staff_step * step_px;
    double y1 = staff_mid_y - bass_score_get_note(i1).staff_step * step_px;

    out->bx0 = start_x + ((i0 - bar_start) + 0.5) * col_w + stem_dx;
    out->bx1 = start_x + ((i1 - bar_start) + 0.5) * col_w + stem_dx;
    out->by0 = out->beam_up ? (y0 - stem_h) : (y0 + stem_h);
    out->by1 = out->beam_up ? (y1 - stem_h) : (y1 + stem_h);

    double max_slope = 6.8 * scale;
    if (out->by1 - out->by0 > max_slope) out->by1 = out->by0 + max_slope;
    if (out->by0 - out->by1 > max_slope) out->by1 = out->by0 - max_slope;

    double min_len = 17.5 * scale;
    for (int k = 0; k < out->beam_cnt; k++) {
        int idx = out->beam_idxs[k];
        double sx = start_x + ((idx - bar_start) + 0.5) * col_w + stem_dx;
        double t = (out->bx1 > out->bx0) ? ((sx - out->bx0) / (out->bx1 - out->bx0)) : 0.0;
        double ny = staff_mid_y - bass_score_get_note(idx).staff_step * step_px;
        double by = out->by0 + t * (out->by1 - out->by0);
        if (out->beam_up && ny - by < min_len) { double d = min_len - (ny - by); out->by0 -= d; out->by1 -= d; }
        if (!out->beam_up && by - ny < min_len) { double d = min_len - (by - ny); out->by0 += d; out->by1 += d; }
    }
}

void bass_glyph_draw_beam(cairo_t *cr, const BeatBeamInfo *bm, int bar_start,
                          double start_x, double col_w, double scale) {
    if (!bm->use_beam) return;
    cairo_set_line_width(cr, 3.3 * scale);
    cairo_move_to(cr, bm->bx0, bm->by0); cairo_line_to(cr, bm->bx1, bm->by1);
    cairo_stroke(cr);

    double stem_dx = (bm->beam_up ? 4.4 : -4.4) * scale;
    double off = (bm->beam_up ? 5.0 : -5.0) * scale;
    for (int k = 0; k < bm->beam_cnt; k++) {
        int idx = bm->beam_idxs[k];
        if (bass_score_get_note(idx).duration != 1) continue;
        double sx = start_x + ((idx - bar_start) + 0.5) * col_w + stem_dx;
        double x_a = (k == bm->beam_cnt - 1) ? (sx - col_w * 0.75) : sx;
        double x_b = (k == bm->beam_cnt - 1) ? sx : (sx + col_w * 0.75);
        if (x_a < bm->bx0) x_a = bm->bx0;
        if (x_b > bm->bx1) x_b = bm->bx1;
        double ta = (bm->bx1 > bm->bx0) ? ((x_a - bm->bx0) / (bm->bx1 - bm->bx0)) : 0.0;
        double tb = (bm->bx1 > bm->bx0) ? ((x_b - bm->bx0) / (bm->bx1 - bm->bx0)) : 0.0;
        cairo_move_to(cr, x_a, bm->by0 + ta * (bm->by1 - bm->by0) + off);
        cairo_line_to(cr, x_b, bm->by0 + tb * (bm->by1 - bm->by0) + off);
        cairo_stroke(cr);
    }
}

