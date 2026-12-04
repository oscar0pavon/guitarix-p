#include "gx_options.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"
#include "gx_file_list.h"

//in gx_unit()
#define LEFT 14.0f
#define TOP 62.0f
#define BUTTON_WIDTH 90.0f
#define WIDTH 330.0f
#define HEIGHT 32.0f
#define GAP 6.0f
#define PADDING 10.0f
#define ARROW 30.0f
#define PANEL_TOP 140.0f

static const char *const names[GX_PANELS] = {"Amp", "Cab"};
//only the input thread opens and closes
static atomic_int open_panel = -1;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static GxOption options[GX_OPTIONS_MAX];
static int count;
static char warning[160];

void gx_window_show_options(const GxOption *shown, int shown_count,
                            const char *text) {
  GxOption next[GX_OPTIONS_MAX];
  memset(next, 0, sizeof(next));
  for (int i = 0; i < shown_count && i < GX_OPTIONS_MAX; i++) {
    next[i].id = shown[i].id;
    next[i].panel = shown[i].panel;
    next[i].opens = shown[i].opens;
    snprintf(next[i].text, sizeof(next[i].text), "%s", shown[i].text);
  }

  pthread_mutex_lock(&lock);
  //the host asks often, and only a difference is worth drawing sooner
  bool changed = shown_count != count || strcmp(text, warning) != 0 ||
                 memcmp(next, options, sizeof(options)) != 0;
  memcpy(options, next, sizeof(options));
  count = shown_count < GX_OPTIONS_MAX ? shown_count : GX_OPTIONS_MAX;
  snprintf(warning, sizeof(warning), "%s", text);
  pthread_mutex_unlock(&lock);

  if (changed)
    gx_amp_scene_changed();
}

static bool inside(float x, float y, float left, float top, float width,
                   float height) {
  float u = gx_unit();
  return x >= left * u && x <= (left + width) * u && y >= top * u &&
         y <= (top + height) * u;
}

static float button_left(int panel) {
  return LEFT + panel * (BUTTON_WIDTH + GAP);
}

//of a row of the open panel, under its title
static float row_top(int row) {
  return PANEL_TOP + (row + 1) * (HEIGHT + GAP) + PADDING;
}

static int rows_of(int panel) {
  int rows = 0;
  for (int i = 0; i < count; i++)
    rows += options[i].panel == (enum GxPanel)panel;
  return rows;
}

static float panel_height(int panel) {
  return row_top(rows_of(panel)) - PANEL_TOP + PADDING - GAP;
}

static void text_at(const char *text, vec3 color, float x, float top) {
  float u = gx_unit();
  pe_text_draw(text, color, x * u,
               (top + HEIGHT / 2) * u + pe_text_ascent() * 0.36f);
}

static void centred(const char *text, vec3 color, float left, float width,
                    float top) {
  text_at(text, color, left + (width - pe_text_width(text) / gx_unit()) / 2,
          top);
}

static void box(float left, float top, float width, float height) {
  float u = gx_unit();
  gx_outline(left * u, top * u, width * u, height * u);
}

static void draw_panel(int panel) {
  float u = gx_unit(), width = WIDTH + 2 * PADDING;
  vec3 color = {0.75f, 0.75f, 0.75f};

  gx_rect(false, LEFT * u, PANEL_TOP * u, width * u, panel_height(panel) * u);
  box(LEFT, PANEL_TOP, width, panel_height(panel));
  text_at(names[panel], color, LEFT + PADDING, PANEL_TOP + GAP);
  text_at("x", color, LEFT + width - ARROW, PANEL_TOP + GAP);

  for (int i = 0, row = 0; i < count; i++) {
    if (options[i].panel != (enum GxPanel)panel)
      continue;
    float left = LEFT + PADDING, top = row_top(row++);
    box(left, top, WIDTH, HEIGHT);
    if (!options[i].opens) {
      text_at("<", color, left + 10, top);
      text_at(">", color, left + WIDTH - 18, top);
    }
    float room = (WIDTH - 2 * ARROW) * u;
    float indent = (room - pe_text_width(options[i].text)) / 2;
    gx_text_fit(options[i].text, "",
                (left + ARROW) * u + (indent > 0 ? indent : 0),
                (top + HEIGHT / 2) * u, room, true);
  }
}

void gx_options_draw(void) {
  vec3 color = {0.75f, 0.75f, 0.75f};
  vec3 dark = {0.004f, 0.004f, 0.004f};
  vec3 amber = {0.89f, 0.52f, 0.03f};
  float u = gx_unit();
  int open = atomic_load(&open_panel);

  pthread_mutex_lock(&lock);
  for (int panel = 0; panel < GX_PANELS; panel++) {
    if (panel == open)
      gx_rect(true, button_left(panel) * u, TOP * u, BUTTON_WIDTH * u,
              HEIGHT * u);
    else
      box(button_left(panel), TOP, BUTTON_WIDTH, HEIGHT);
    centred(names[panel], panel == open ? dark : color, button_left(panel),
            BUTTON_WIDTH, TOP);
  }
  box(button_left(GX_PANELS), TOP, BUTTON_WIDTH, HEIGHT);
  centred("Classic", color, button_left(GX_PANELS), BUTTON_WIDTH, TOP);
  if (warning[0])
    text_at(warning, amber, LEFT, TOP + HEIGHT + GAP);
  //the file list stands where the panel is
  if (open >= 0 && !gx_file_list_open())
    draw_panel(open);
  pthread_mutex_unlock(&lock);
}

bool gx_options_click(const GxWindowHost *host, float x, float y) {
  for (int panel = 0; panel < GX_PANELS; panel++)
    if (inside(x, y, button_left(panel), TOP, BUTTON_WIDTH, HEIGHT)) {
      atomic_store(&open_panel,
                   atomic_load(&open_panel) == panel ? -1 : panel);
      gx_window_show_files(NULL, NULL, 0);
      gx_amp_scene_changed();
      return true;
    }

  if (inside(x, y, button_left(GX_PANELS), TOP, BUTTON_WIDTH, HEIGHT)) {
    host->classic(host->context);
    return true;
  }

  int open = atomic_load(&open_panel), chosen = -1;
  bool opens = false;
  if (open < 0)
    return false;

  float width = WIDTH + 2 * PADDING;
  pthread_mutex_lock(&lock);
  bool taken = inside(x, y, LEFT, PANEL_TOP, width, panel_height(open));
  for (int i = 0, row = 0; i < count; i++)
    if (options[i].panel == (enum GxPanel)open &&
        inside(x, y, LEFT + PADDING, row_top(row++), WIDTH, HEIGHT)) {
      chosen = options[i].id;
      opens = options[i].opens;
    }
  pthread_mutex_unlock(&lock);

  if (inside(x, y, LEFT + width - ARROW - PADDING, PANEL_TOP, ARROW + PADDING,
             HEIGHT + GAP)) {
    atomic_store(&open_panel, -1);
    gx_amp_scene_changed();
  }
  if (chosen >= 0)
    host->choose(host->context, chosen,
                 !opens && x < (LEFT + PADDING + ARROW) * gx_unit() ? -1 : 1);
  return taken;
}
