#ifndef GX_AMP_SELECTOR_H
#define GX_AMP_SELECTOR_H

#include <stdbool.h>

/* The rows of head and cabinet icons under the amp, drawn flat over the scene. */

const char *gx_amp_key(int amp);
bool gx_amp_has_dark_plate(int amp);

/* Call between pe_text_begin() and pe_text_end(). */
void gx_amp_selector_draw(int amp, int cab);

/* The amp whose icon is under a point of the window, or -1. */
int gx_amp_selector_at(float x, float y);
int gx_cab_selector_at(float x, float y);

#endif
