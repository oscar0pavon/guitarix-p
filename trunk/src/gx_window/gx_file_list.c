#include "gx_file_list.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"

enum { ROWS = 18, SCROLL_ROWS = 3 };

//in gx_unit()
#define LEFT 14.0f
#define TOP 140.0f
#define WIDTH 460.0f
#define HEIGHT 28.0f
#define PADDING 10.0f
#define CLOSE 30.0f

//the host writes, the input thread scrolls and the render thread reads
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char title[GX_FILE_BYTES];
static char names[GX_FILES_MAX][GX_FILE_BYTES];
static int count;
static int first_row;
static bool open;

void gx_window_show_files(const char *shown_title, const char *const *shown,
                          int shown_count) {
  pthread_mutex_lock(&lock);
  open = shown_title != NULL;
  if (open) {
    snprintf(title, sizeof(title), "%s", shown_title);
    count = shown_count < GX_FILES_MAX ? shown_count : GX_FILES_MAX;
    for (int i = 0; i < count; i++)
      snprintf(names[i], GX_FILE_BYTES, "%s", shown[i]);
    first_row = 0;
  }
  pthread_mutex_unlock(&lock);
  gx_amp_scene_changed();
}

bool gx_file_list_open(void) {
  pthread_mutex_lock(&lock);
  bool result = open;
  pthread_mutex_unlock(&lock);
  return result;
}

static int shown_rows(void) {
  return count - first_row < ROWS ? count - first_row : ROWS;
}

//of a row, under the title
static float row_top(int row) { return TOP + (row + 1) * HEIGHT + PADDING; }

static float height(void) { return row_top(ROWS) - TOP + PADDING; }

static bool inside(float x, float y, float left, float top, float width,
                   float tall) {
  float u = gx_unit();
  return x >= left * u && x <= (left + width) * u && y >= top * u &&
         y <= (top + tall) * u;
}

static void text(const char *shown, float left, float top, float width) {
  float u = gx_unit();
  gx_text_fit(shown, "", left * u, (top + HEIGHT / 2) * u, width * u, true);
}

//the end of a folder's path says more than its start
static void draw_title(float width) {
  const char *shown = title;
  while (*shown && pe_text_width(shown) > width * gx_unit()) {
    const char *next = strchr(shown + 1, '/');
    if (!next)
      break;
    shown = next;
  }
  text(shown, LEFT + PADDING, TOP + PADDING / 2, width);
}

void gx_file_list_draw(void) {
  float u = gx_unit();

  pthread_mutex_lock(&lock);
  if (open) {
    gx_rect(false, LEFT * u, TOP * u, WIDTH * u, height() * u);
    gx_outline(LEFT * u, TOP * u, WIDTH * u, height() * u);
    draw_title(WIDTH - 2 * PADDING - CLOSE);
    text("x", LEFT + WIDTH - CLOSE, TOP + PADDING / 2, CLOSE);
    for (int row = 0; row < shown_rows(); row++)
      text(names[first_row + row], LEFT + PADDING, row_top(row),
           WIDTH - 2 * PADDING);
  }
  pthread_mutex_unlock(&lock);
}

bool gx_file_list_click(const GxWindowHost *host, float x, float y) {
  char picked[GX_FILE_BYTES] = "";
  bool taken = false;

  pthread_mutex_lock(&lock);
  if (open && inside(x, y, LEFT, TOP, WIDTH, height())) {
    taken = true;
    if (inside(x, y, LEFT + WIDTH - CLOSE - PADDING, TOP, CLOSE + PADDING,
               HEIGHT + PADDING / 2))
      open = false;
    for (int row = 0; row < shown_rows(); row++)
      if (inside(x, y, LEFT, row_top(row), WIDTH, HEIGHT))
        snprintf(picked, sizeof(picked), "%s", names[first_row + row]);
  }
  pthread_mutex_unlock(&lock);

  if (picked[0])
    host->pick(host->context, picked);
  if (taken)
    gx_amp_scene_changed();
  return taken;
}

bool gx_file_list_scroll(int notches) {
  pthread_mutex_lock(&lock);
  bool taken = open;
  if (taken) {
    int last = count > ROWS ? count - ROWS : 0;
    first_row -= notches * SCROLL_ROWS;
    first_row = first_row < 0 ? 0 : first_row > last ? last : first_row;
  }
  pthread_mutex_unlock(&lock);
  if (taken)
    gx_amp_scene_changed();
  return taken;
}
