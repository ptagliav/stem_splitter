#ifndef GUITAR_DRAW_H
#define GUITAR_DRAW_H

#include <cairo.h>

void guitar_draw_lead_render(cairo_t *cr, int w, int h, int cur_16th);
void guitar_draw_rhythm_render(cairo_t *cr, int w, int h, int cur_16th);

#endif
