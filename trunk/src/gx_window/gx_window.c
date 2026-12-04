#include "gx_window.h"

#include <stdatomic.h>
#include <unistd.h>

#include <pengine/engine.h>

#include "gx_amp_scene.h"
#include "gx_knob_input.h"

//the vertices of the models are kept in the engine's arena
enum { ENGINE_MEMORY = 128 * 1024 * 1024, FRAME_MICROSECONDS = 16000 };

static atomic_bool close_requested;
static const char *art;
static GxWindowHost host;

static void window_init(void) {
  gx_amp_scene_load(art);
}

//INFO pengine prefers mailbox presentation, which never waits for the screen,
//so the sleep is what keeps the loop from taking a core next to the audio
static void window_update(void) {
  if (atomic_load(&close_requested))
    pe_terminate();

  gx_amp_scene_update();
  usleep(FRAME_MICROSECONDS);
}

static void window_input(void) {
  gx_knob_input(&host);
}

void gx_window_run(const char *art_directory, GxWindowHost window_host) {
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
}

void gx_window_close(void) {
  atomic_store(&close_requested, true);
}
