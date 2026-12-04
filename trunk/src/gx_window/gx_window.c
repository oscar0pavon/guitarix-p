#include "gx_window.h"

#include <stdatomic.h>
#include <unistd.h>

#include <pengine/engine.h>

enum { ENGINE_MEMORY = 16 * 1024 * 1024, FRAME_MICROSECONDS = 16000 };

static atomic_bool close_requested;

static void window_init(void) {
  pe_change_background_color(0.05f, 0.05f, 0.06f, 1.0f);
}

//INFO pengine prefers mailbox presentation, which never waits for the screen,
//so the sleep is what keeps the loop from taking a core next to the audio
static void window_update(void) {
  if (atomic_load(&close_requested))
    pe_terminate();

  usleep(FRAME_MICROSECONDS);
}

static void window_input(void) {}

void gx_window_run(void) {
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
