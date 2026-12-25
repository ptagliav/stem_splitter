#ifndef BASS_GLYPHS_H
#define BASS_GLYPHS_H

#include <cairo.h>
#include <stdbool.h>

typedef struct {
    int beam_idxs[4];
    int beam_cnt;
    bool use_beam;
    bool beam_up;
    double bx0, by0, bx1, by1;
} BeatBeamInfo;

void bass_glyph_draw_clef(cairo_t *cr, double x, double y_f, double gap, double scale);
void bass_glyph_draw_rest(cairo_t *cr, double cx, double mid_y, double gap, int dur, double scale);
void bass_glyph_draw_flag(cairo_t *cr, double sx, double sy_end, bool up, int flags, double scale);
void bass_glyph_calc_beam(int q_start, int bar_start, int tot_16th, double start_x, double col_w,
                          double staff_mid_y, double step_px, double scale, BeatBeamInfo *out);
void bass_glyph_draw_beam(cairo_t *cr, const BeatBeamInfo *bm, int bar_start,
                          double start_x, double col_w, double scale);

#endif


