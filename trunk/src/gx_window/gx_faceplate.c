#include "gx_faceplate.h"

#include <math.h>
#include <stdatomic.h>

#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"

//where the lamp and the switch are on the models, and their radius
static const float lamp[3] = {8.87f, -0.64f, -2.98f};
static const float bright_switch[3] = {2.2f, -0.47f, -2.98f};
#define LAMP_RADIUS 0.12f
#define SWITCH_RADIUS 0.2f
//how far over them their names are
#define NAME_RISE 0.475f
//POWER would run into the screw at the corner of the plate
#define POWER_ASIDE -0.16f

static atomic_bool powered;
static atomic_int bright = -1;

void gx_window_show_switches(bool power, int bright_state) {
  atomic_store(&powered, power);
  atomic_store(&bright, bright_state);
  gx_amp_scene_changed();
}

//the centre of a place in the window, and how big a radius of it is there
static float place(const float *world, float radius, float *centre) {
  float side[3] = {world[0] + radius, world[1], world[2]}, edge[2];
  gx_amp_scene_point(world, centre);
  gx_amp_scene_point(side, edge);
  return edge[0] - centre[0];
}

static void name(const char *text, const float *world, float aside,
                 vec3 color) {
  float over[3] = {world[0] + aside, world[1], world[2] + NAME_RISE}, point[2];
  gx_amp_scene_point(over, point);
  pe_text_draw(text, color, point[0] - pe_text_width(text) / 2, point[1]);
}

void gx_faceplate_draw(vec3 ink, vec3 faded_ink) {
  float centre[2];
  float radius = place(lamp, LAMP_RADIUS, centre);
  bool on = atomic_load(&powered);
  if (!on)
    gx_cover(centre[0], centre[1], radius);
  name("POWER", lamp, POWER_ASIDE, on ? ink : faded_ink);

  int state = atomic_load(&bright);
  if (state < 0)
    return;
  radius = place(bright_switch, SWITCH_RADIUS, centre);
  gx_cover(centre[0], centre[1], radius);
  gx_circle(true, centre[0], centre[1], radius);
  if (state)
    for (float inner = radius * 0.15f; inner < radius * 0.55f; inner += 1)
      gx_circle(true, centre[0], centre[1], inner);
  name("BRIGHT", bright_switch, 0, state ? ink : faded_ink);
}

static bool hit(const float *world, float radius, float x, float y) {
  float centre[2];
  float reach = place(world, radius, centre);
  return hypotf(x - centre[0], y - centre[1]) <= reach;
}

bool gx_faceplate_click(const GxWindowHost *host, float x, float y) {
  if (gx_view() == GX_VIEW_PEDALS)
    return false;
  if (hit(lamp, SWITCH_RADIUS, x, y)) {
    host->power(host->context);
    return true;
  }
  if (atomic_load(&bright) >= 0 && hit(bright_switch, SWITCH_RADIUS, x, y)) {
    host->bright(host->context);
    return true;
  }
  return false;
}
