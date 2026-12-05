#ifndef GX_RIG_BAR_H
#define GX_RIG_BAR_H

#include <stdbool.h>

#include "gx_window.h"

/* The rig controls at the top left: step through the rigs or pick one from
 * the list, save, and save under a typed name. */

/* Call between pe_text_begin() and pe_text_end(), after what it may cover. */
void gx_rig_bar_draw(void);

/* These return whether the bar took the event. */
bool gx_rig_bar_click(const GxWindowHost *host, float x, float y);
bool gx_rig_bar_scroll(int notches);

/* Typed text, for the name field. */
void gx_rig_bar_type(const GxWindowHost *host, const char *text, int len);

#endif
