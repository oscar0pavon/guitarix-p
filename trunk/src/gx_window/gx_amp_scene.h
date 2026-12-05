#ifndef GX_AMP_SCENE_H
#define GX_AMP_SCENE_H

#include "gx_window.h"
#include <stdbool.h>

/* The amp in 3D. Call after the renderer is up: it loads the models from
 * art_directory and sets itself as what pengine draws. */
bool gx_amp_scene_load(const char *art_directory);

/* Follows the size of the window. Call between frames, from the thread that
 * draws. */
void gx_amp_scene_update(void);

/* Counts what the host has changed. Safe to call from any thread. */
unsigned gx_amp_scene_changes(void);
void gx_amp_scene_changed(void);

/* The working knob under a point of the window, or -1. */
int gx_amp_scene_knob_at(float x, float y);

float gx_amp_scene_knob_position(int knob);
float gx_amp_scene_knob_value(int knob);
bool gx_amp_scene_knob_enabled(int knob);

/* Where a point of the models is in the window. */
void gx_amp_scene_point(const float *world, float *out);

/* Takes clicks on the footswitches. */
bool gx_amp_scene_pedal_click(const GxWindowHost *host, float x, float y);

/* Moves the camera of the rig view around it by some degrees, or back. */
void gx_amp_scene_orbit(float yaw, float pitch);
void gx_amp_scene_face_front(void);

/* Moves a knob ahead of the host's answer. */
void gx_amp_scene_turn_knob(int knob, float position);

#endif
