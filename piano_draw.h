#ifndef PIANO_DRAW_H
#define PIANO_DRAW_H

#include <cairo.h>

void piano_draw_lead_render(cairo_t *cr, int w, int h, int cur_16th);
void piano_draw_rhythm_render(cairo_t *cr, int w, int h, int cur_16th);

#endif
