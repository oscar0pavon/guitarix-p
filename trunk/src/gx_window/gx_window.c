#include <string.h>
#include <wayland-client.h>
#include "gx_window.h"

#include <stdatomic.h>
#include <time.h>
#include <unistd.h>

#include <pengine/engine.h>
#include <pengine/input.h>

#include "gx_amp_scene.h"
#include "gx_rig_bar.h"
#include "gx_knob_input.h"

//the vertices of the models are kept in the engine's arena
enum {
  ENGINE_MEMORY = 384 * 1024 * 1024,
  //between frames while something moves, and while nothing does
  BUSY_MICROSECONDS = 33000,
  IDLE_MICROSECONDS = 100000,
  //how often an idle window looks for a reason to draw sooner
  WAKE_MICROSECONDS = 10000
};

//how long after a change the window keeps drawing at the full rate
#define BUSY_SECONDS 1.5

static atomic_bool close_requested;
static bool load_failed;
static const char *art;
static GxWindowHost host;

static double seconds_now(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec * 1e-9;
}

static _Atomic double busy_until;

static void stay_busy(void) {
  atomic_store(&busy_until, seconds_now() + BUSY_SECONDS);
}

static void window_text(const char *text, int len) {
  gx_rig_bar_type(&host, text, len);
}

static void window_init(void) {
  pe_input_text = &window_text;
  load_failed = !gx_amp_scene_load(art);
}

//INFO pengine prefers mailbox presentation, which never waits for the screen,
//so the sleeps are what keep the window from taking a core and the whole GPU
//next to the audio
static void window_update(void) {
  if (atomic_load(&close_requested) || load_failed)
    pe_terminate();

  gx_amp_scene_update();

  static unsigned seen;
  unsigned changes = gx_amp_scene_changes();
  if (changes != seen) {
    seen = changes;
    stay_busy();
  }

  usleep(BUSY_MICROSECONDS);
  for (int waited = BUSY_MICROSECONDS;
       waited < IDLE_MICROSECONDS && seconds_now() > atomic_load(&busy_until) &&
       gx_amp_scene_changes() == seen && !atomic_load(&close_requested);
       waited += WAKE_MICROSECONDS)
    usleep(WAKE_MICROSECONDS);
}

//pengine calls this whether or not there was anything to read
static bool mouse_moved(void) {
  static float x, y;
  static bool pressed;
  bool moved = mouse.x != x || mouse.y != y || mouse.left.pressed != pressed ||
               mouse.wheel != 0;
  x = mouse.x;
  y = mouse.y;
  pressed = mouse.left.pressed;
  return moved;
}

static void window_input(void) {
  if (mouse_moved())
    stay_busy();
  gx_knob_input(&host);
}

static void find_global(void *found, struct wl_registry *registry,
                        uint32_t name, const char *interface,
                        uint32_t version) {
  if (strcmp(interface, wl_seat_interface.name) == 0)
    *(bool *)found = true;
}

static void lose_global(void *found, struct wl_registry *registry,
                        uint32_t name) {}

bool gx_window_available(void) {
  static const struct wl_registry_listener listener = {find_global,
                                                       lose_global};
  struct wl_display *display = wl_display_connect(NULL);
  if (!display)
    return false;

  bool has_seat = false;
  struct wl_registry *registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &listener, &has_seat);
  wl_display_roundtrip(display);
  wl_registry_destroy(registry);
  wl_display_disconnect(display);
  return has_seat;
}

bool gx_window_run(const char *art_directory, GxWindowHost window_host) {
  art = art_directory;
  host = window_host;

  PGame window;
  ZERO(window);
  window.name = "guitarix";
  window.memory_size = ENGINE_MEMORY;
  window.init = &window_init;
  window.update = &window_update;
  window.input = &window_input;

  pengine_run(&window);
  return !load_failed;
}

void gx_window_close(void) {
  atomic_store(&close_requested, true);
}
