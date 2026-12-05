#ifndef GX_PEDAL_PANEL_H
#define GX_PEDAL_PANEL_H

#include <stdbool.h>

#include "gx_window.h"

/* A Pedals button in the pedal view opens a floating shelf of the pedals,
 * grouped by what they do. Drag one onto the board; drag one along the board to
 * move it, or off to remove it. The scene draws the shelf and its small pedals
 * where these say, in pixels of the window. */

/* Left, top, width and height of the open shelf. */
bool gx_pedal_panel_shelf(float *rect);
/* The middle of a pedal on the open shelf, and how tall it is there. */
void gx_pedal_panel_place(int pedal, float *centre, float *height);
/* The pedal being dragged, and where, or -1. */
int gx_pedal_panel_held(float *centre);

/* Call between pe_text_begin() and pe_text_end(). */
void gx_pedal_panel_draw(void);

/* Takes clicks on the button and the shelf, which can start a drag. */
bool gx_pedal_panel_click(float x, float y);

/* Starts dragging the pedal of the board under a point. */
bool gx_pedal_panel_grab(float x, float y);

/* Follows the mouse while something is dragged. */
void gx_pedal_panel_drag(float x, float y);
void gx_pedal_panel_drop(const GxWindowHost *host);

#endif
