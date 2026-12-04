#include "gx_knob_input.h"

#include <time.h>

#include <pengine/input.h>

#include "gx_amp_scene.h"

#define DRAG_PIXELS 200.0f
#define FINE_DRAG_PIXELS 1000.0f
#define SCROLL_STEP 0.02f
#define DOUBLE_CLICK_SECONDS 0.4

static int dragged = -1;
static float drag_position;
static float last_y;

static double seconds_now(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec * 1e-9;
}

static void turn(const GxWindowHost *host, int knob, float position) {
  position = position < 0 ? 0 : position > 1 ? 1 : position;
  gx_window_show_knob(knob, position);
  host->turn(host->context, knob, position);
}

static void press(const GxWindowHost *host) {
  static int last_knob = -1;
  static double last_press;

  int knob = gx_amp_scene_knob_at(mouse.x, mouse.y);
  if (knob < 0)
    return;

  double now = seconds_now();
  if (knob == last_knob && now - last_press < DOUBLE_CLICK_SECONDS) {
    host->reset(host->context, knob);
    last_knob = -1;
    return;
  }
  last_knob = knob;
  last_press = now;

  dragged = knob;
  drag_position = gx_amp_scene_knob_position(knob);
  last_y = mouse.y;
}

static void drag(const GxWindowHost *host) {
  if (mouse.y == last_y)
    return;

  float range = input.SHIFT.pressed ? FINE_DRAG_PIXELS : DRAG_PIXELS;
  drag_position += (last_y - mouse.y) / range;
  drag_position = drag_position < 0 ? 0 : drag_position > 1 ? 1 : drag_position;
  last_y = mouse.y;
  turn(host, dragged, drag_position);
}

void gx_knob_input(const GxWindowHost *host) {
  static bool was_pressed;
  bool pressed = mouse.left.pressed;

  if (pressed && !was_pressed)
    press(host);
  else if (!pressed)
    dragged = -1;
  else if (dragged >= 0)
    drag(host);
  was_pressed = pressed;

  if (mouse.wheel != 0) {
    int knob = gx_amp_scene_knob_at(mouse.x, mouse.y);
    if (knob >= 0)
      turn(host, knob,
           gx_amp_scene_knob_position(knob) + mouse.wheel * SCROLL_STEP);
    mouse.wheel = 0;
  }
}
