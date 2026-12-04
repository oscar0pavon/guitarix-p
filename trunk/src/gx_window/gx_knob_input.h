#ifndef GX_KNOB_INPUT_H
#define GX_KNOB_INPUT_H

#include "gx_window.h"

/* Turns the knobs with the mouse, as the studio window does: drag up or down,
 * Shift for fine steps, scroll, double click to reset. Call after each batch
 * of input events. */
void gx_knob_input(const GxWindowHost *host);

/* The knob being turned, or -1. Safe to call from any thread. */
int gx_knob_input_turning(void);

#endif
