#include "gx_knob_input.h"

#include <stdatomic.h>
#include <time.h>

#include <pengine/input.h>

#include "gx_amp_scene.h"
#include "gx_camera.h"
#include "gx_amp_selector.h"
#include "gx_faceplate.h"
#include "gx_file_list.h"
#include "gx_rig_bar.h"
#include "gx_options.h"
#include "gx_pedal_panel.h"
#include "gx_top_bar.h"

#define DRAG_PIXELS 200.0f
#define FINE_DRAG_PIXELS 1000.0f
#define SCROLL_STEP 0.02f
#define ORBIT_DEGREES_PER_PIXEL 0.15f
#define DOUBLE_CLICK_SECONDS 0.4
//how long a scrolled knob still counts as being turned
#define SCROLL_SECONDS 1.0

static atomic_int dragged = -1;
static atomic_int scrolled = -1;
static _Atomic double scroll_end;
static float drag_position;
//the camera of the rig view is being dragged around
static bool orbiting;
static float last_x, orbit_y;
static float last_y;

static double seconds_now(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec * 1e-9;
}

static void turn(const GxWindowHost *host, int knob, float position) {
  position = position < 0 ? 0 : position > 1 ? 1 : position;
  gx_amp_scene_turn_knob(knob, position);
  host->turn(host->context, knob, position);
}

static void press(const GxWindowHost *host) {
  static int last_knob = -1;
  static double last_press;

  if (gx_rig_bar_click(host, mouse.x, mouse.y))
    return;

  if (gx_top_bar_click(host, mouse.x, mouse.y) ||
      gx_file_list_click(host, mouse.x, mouse.y) ||
      gx_options_click(host, mouse.x, mouse.y) ||
      gx_pedal_panel_click(mouse.x, mouse.y) ||
      gx_faceplate_click(host, mouse.x, mouse.y) ||
      gx_amp_scene_pedal_click(host, mouse.x, mouse.y))
    return;

  int view = gx_view_button_at(mouse.x, mouse.y);
  if (view >= 0) {
    gx_show_view(view);
    return;
  }

  int amp = gx_amp_selector_at(mouse.x, mouse.y);
  if (amp >= 0) {
    host->select(host->context, amp);
    return;
  }

  int cab = gx_cab_selector_at(mouse.x, mouse.y);
  if (cab >= 0) {
    host->select_cab(host->context, cab);
    return;
  }

  int knob = gx_amp_scene_knob_at(mouse.x, mouse.y);
  if (knob < 0 && gx_pedal_panel_grab(mouse.x, mouse.y))
    return;
  if (knob < 0) {
    static double last_empty;
    double pressed_at = seconds_now();
    if (pressed_at - last_empty < DOUBLE_CLICK_SECONDS)
      gx_camera_face_front();
    last_empty = pressed_at;
    orbiting = gx_view() == GX_VIEW_RIG;
    last_x = mouse.x;
    orbit_y = mouse.y;
    return;
  }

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

int gx_knob_input_turning(void) {
  if (dragged >= 0)
    return dragged;
  return seconds_now() < scroll_end ? scrolled : -1;
}

void gx_knob_input(const GxWindowHost *host) {
  static bool was_pressed;
  bool pressed = mouse.left.pressed;

  //a tap can be over before this reads the button as held
  bool released = key_released(&mouse.left);

  if ((pressed || released) && !was_pressed)
    press(host);

  if (pressed)
    gx_pedal_panel_drag(mouse.x, mouse.y);
  else
    gx_pedal_panel_drop(host);

  if (!pressed) {
    dragged = -1;
    orbiting = false;
  } else if (was_pressed && orbiting &&
             (mouse.x != last_x || mouse.y != orbit_y)) {
    gx_camera_orbit((last_x - mouse.x) * ORBIT_DEGREES_PER_PIXEL,
                       (mouse.y - orbit_y) * ORBIT_DEGREES_PER_PIXEL);
    last_x = mouse.x;
    orbit_y = mouse.y;
  }
  if (pressed && was_pressed && dragged >= 0)
    drag(host);
  was_pressed = pressed;

  if (mouse.wheel != 0 && (gx_rig_bar_scroll(mouse.wheel) ||
                           gx_file_list_scroll(mouse.wheel)))
    mouse.wheel = 0;

  if (mouse.wheel != 0) {
    int knob = gx_amp_scene_knob_at(mouse.x, mouse.y);
    if (knob >= 0) {
      scrolled = knob;
      scroll_end = seconds_now() + SCROLL_SECONDS;
      turn(host, knob,
           gx_amp_scene_knob_position(knob) + mouse.wheel * SCROLL_STEP);
    }
    mouse.wheel = 0;
  }
}
