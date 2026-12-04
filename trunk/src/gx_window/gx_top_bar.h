#ifndef GX_TOP_BAR_H
#define GX_TOP_BAR_H

#include <stdbool.h>

#include "gx_window.h"

/* At the top right: the input and output meters, the Input, Gate and Output
 * knobs and Mute. The knobs turn like those of the head; clicking the name of
 * one with a module switches it. */

/* Call between pe_text_begin() and pe_text_end(). */
void gx_top_bar_draw(void);

int gx_top_bar_knob_at(float x, float y);

/* Takes clicks on the names and on Mute. */
bool gx_top_bar_click(const GxWindowHost *host, float x, float y);

#endif
