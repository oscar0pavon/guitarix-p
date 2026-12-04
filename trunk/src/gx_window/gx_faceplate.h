#ifndef GX_FACEPLATE_H
#define GX_FACEPLATE_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "gx_window.h"

/* The switches of the head's faceplate: the power lamp, and Bright on the amps
 * that have it. */

/* Call between pe_text_begin() and pe_text_end(). */
void gx_faceplate_draw(vec3 ink, vec3 faded_ink);

bool gx_faceplate_click(const GxWindowHost *host, float x, float y);

#endif
