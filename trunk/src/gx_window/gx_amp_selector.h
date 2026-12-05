#ifndef GX_AMP_SELECTOR_H
#define GX_AMP_SELECTOR_H

#include <stdbool.h>

/* The flat controls drawn over the scene: the two views at the top, and under
 * the amp the rows of head and cabinet icons. */

//what the window shows: the head alone, the stack of the rig, or its pedals
enum GxView { GX_VIEW_HEAD, GX_VIEW_RIG, GX_VIEW_PEDALS, GX_VIEWS };

//the sizes of the flat controls are in this many pixels
float gx_unit(void);
void gx_rect(bool lit, float x, float y, float width, float height);
void gx_outline(float x, float y, float width, float height);
//dimmed when not lit
void gx_circle(bool lit, float x, float y, float radius);
//a filled circle
void gx_dot(const float *rgb, float x, float y, float radius);
//a dark one, over a lamp that is off
void gx_cover(float x, float y, float radius);

//text drawn from x, in the middle of a row, cut to the width it has
void gx_text_fit(const char *text, const char *after, float x, float middle,
                 float width, bool lit);

enum GxView gx_view(void);
void gx_show_view(enum GxView view);
int gx_view_button_at(float x, float y);

const char *gx_amp_key(int amp);
bool gx_amp_has_dark_plate(int amp);

//the 3D models of the cabinets
enum GxCabShape { GX_CAB_SLANT, GX_CAB_VERTICAL, GX_CAB_WIDE, GX_CAB_SMALL,
                  GX_CAB_SHAPES };
const char *gx_cab_shape_file(enum GxCabShape shape);
enum GxCabShape gx_cab_shape(int cab);

/* Call between pe_text_begin() and pe_text_end(). */
void gx_amp_selector_draw(int amp, int cab);

/* The amp whose icon is under a point of the window, or -1. */
int gx_amp_selector_at(float x, float y);
int gx_cab_selector_at(float x, float y);

#endif
