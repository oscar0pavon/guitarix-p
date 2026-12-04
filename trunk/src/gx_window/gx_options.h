#ifndef GX_OPTIONS_H
#define GX_OPTIONS_H

#include <stdbool.h>

#include "gx_window.h"

/* Amp and Cab buttons under the gig bar, each opening a panel that floats over
 * the window with the custom choices. Click the left end of a choice for the
 * previous value, elsewhere for the next. */

/* Call between pe_text_begin() and pe_text_end(). */
void gx_options_draw(void);

bool gx_options_click(const GxWindowHost *host, float x, float y);

#endif
