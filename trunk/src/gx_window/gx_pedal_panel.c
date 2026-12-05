#include "gx_pedal_panel.h"

#include <stdatomic.h>
#include <string.h>

#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"

//in gx_unit(), the button next to those of gx_options.c
#define BUTTON_LEFT 206.0f
#define BUTTON_TOP 62.0f
#define BUTTON_WIDTH 90.0f
#define BUTTON_HEIGHT 32.0f
#define PANEL_LEFT 14.0f
#define PANEL_TOP 140.0f
#define CHIP_WIDTH 130.0f
#define CHIP_HEIGHT 56.0f
#define GAP 8.0f
#define HEADING 28.0f

//as PEDALS of studio_shapes.py, brightened for a flat dot
static const float paint[GX_PEDALS][3] = {{0.045f, 0.16f, 0.075f},
                                          {0.17f, 0.028f, 0.022f},
                                          {0.025f, 0.07f, 0.17f},
                                          {0.085f, 0.035f, 0.14f}};

static atomic_bool open;
static atomic_int held = -1;
static _Atomic float held_x, held_y;
//the board without the held pedal, which the preview adds to it
static int rest[GX_PEDALS], rest_count;

static bool inside(float x, float y, float left, float top, float width,
                   float height) {
  float u = gx_unit();
  return x >= left * u && x <= (left + width) * u && y >= top * u &&
         y <= (top + height) * u;
}

static float chip_left(int pedal) {
  return PANEL_LEFT + GAP + pedal * (CHIP_WIDTH + GAP);
}

static float panel_width(void) {
  return GX_PEDALS * (CHIP_WIDTH + GAP) + GAP;
}

static float panel_height(void) { return HEADING + CHIP_HEIGHT + GAP; }

static bool on_board(int pedal) {
  int board[GX_PEDALS];
  int count = gx_amp_scene_board(board);
  for (int i = 0; i < count; i++)
    if (board[i] == pedal)
      return true;
  return false;
}

static void text_at(const char *text, vec3 color, float x, float middle) {
  float u = gx_unit();
  pe_text_draw(text, color, x * u, middle * u + pe_text_ascent() * 0.36f);
}

static void centred(const char *text, vec3 color, float left, float width,
                    float middle) {
  text_at(text, color, left + (width - pe_text_width(text) / gx_unit()) / 2,
          middle);
}

void gx_pedal_panel_draw(void) {
  if (gx_view() != GX_VIEW_PEDALS)
    return;

  float u = gx_unit();
  vec3 color = {0.75f, 0.75f, 0.75f}, faded = {0.16f, 0.16f, 0.16f};
  vec3 dark = {0.004f, 0.004f, 0.004f};
  bool shown = atomic_load(&open);

  if (shown)
    gx_rect(true, BUTTON_LEFT * u, BUTTON_TOP * u, BUTTON_WIDTH * u,
            BUTTON_HEIGHT * u);
  else
    gx_outline(BUTTON_LEFT * u, BUTTON_TOP * u, BUTTON_WIDTH * u,
               BUTTON_HEIGHT * u);
  centred("Pedals", shown ? dark : color, BUTTON_LEFT, BUTTON_WIDTH,
          BUTTON_TOP + BUTTON_HEIGHT / 2);

  if (shown) {
    gx_rect(false, PANEL_LEFT * u, PANEL_TOP * u, panel_width() * u,
            panel_height() * u);
    gx_outline(PANEL_LEFT * u, PANEL_TOP * u, panel_width() * u,
               panel_height() * u);
    text_at("Drag onto the board, or off it to remove", color, PANEL_LEFT + GAP,
            PANEL_TOP + HEADING / 2);
    text_at("x", color, PANEL_LEFT + panel_width() - 3 * GAP,
            PANEL_TOP + HEADING / 2);
    for (int i = 0; i < GX_PEDALS; i++) {
      float left = chip_left(i), top = PANEL_TOP + HEADING;
      bool taken = on_board(i);
      gx_outline(left * u, top * u, CHIP_WIDTH * u, CHIP_HEIGHT * u);
      gx_dot(paint[i], (left + CHIP_WIDTH / 2) * u, (top + 18) * u, 9 * u);
      centred(gx_amp_scene_pedal_name(i), taken ? faded : color, left,
              CHIP_WIDTH, top + CHIP_HEIGHT - 13);
    }
  }

  int pedal = atomic_load(&held);
  if (pedal >= 0) {
    float x = atomic_load(&held_x), y = atomic_load(&held_y);
    gx_dot(paint[pedal], x, y, 9 * u);
    pe_text_draw(gx_amp_scene_pedal_name(pedal), color, x + 14 * u,
                 y + pe_text_ascent() * 0.36f);
  }
}

static void preview(float x, float y) {
  int pedal = atomic_load(&held), board[GX_PEDALS], count = 0;
  int slot = gx_amp_scene_slot_at(x, y);
  if (slot > rest_count)
    slot = rest_count;
  for (int i = 0; i <= rest_count; i++) {
    if (i == slot)
      board[count++] = pedal;
    if (i < rest_count)
      board[count++] = rest[i];
  }
  gx_amp_scene_arrange(board, count);
}

static void hold(int pedal, float x, float y) {
  int board[GX_PEDALS];
  int count = gx_amp_scene_board(board);
  rest_count = 0;
  for (int i = 0; i < count; i++)
    if (board[i] != pedal)
      rest[rest_count++] = board[i];
  atomic_store(&held, pedal);
  atomic_store(&held_x, x);
  atomic_store(&held_y, y);
}

bool gx_pedal_panel_click(float x, float y) {
  if (gx_view() != GX_VIEW_PEDALS)
    return false;

  bool shown = atomic_load(&open);
  if (inside(x, y, BUTTON_LEFT, BUTTON_TOP, BUTTON_WIDTH, BUTTON_HEIGHT)) {
    atomic_store(&open, !shown);
    gx_amp_scene_changed();
    return true;
  }
  if (!shown || !inside(x, y, PANEL_LEFT, PANEL_TOP, panel_width(),
                        panel_height()))
    return false;

  if (inside(x, y, PANEL_LEFT + panel_width() - 5 * GAP, PANEL_TOP, 5 * GAP,
             HEADING))
    atomic_store(&open, false);
  for (int i = 0; i < GX_PEDALS; i++)
    if (!on_board(i) && inside(x, y, chip_left(i), PANEL_TOP + HEADING,
                               CHIP_WIDTH, CHIP_HEIGHT))
      hold(i, x, y);
  gx_amp_scene_changed();
  return true;
}

bool gx_pedal_panel_grab(float x, float y) {
  if (gx_view() != GX_VIEW_PEDALS)
    return false;

  int board[GX_PEDALS];
  int slot = gx_amp_scene_slot_at(x, y);
  if (slot < 0 || slot >= gx_amp_scene_board(board))
    return false;
  hold(board[slot], x, y);
  return true;
}

void gx_pedal_panel_drag(float x, float y) {
  if (atomic_load(&held) < 0 ||
      (x == atomic_load(&held_x) && y == atomic_load(&held_y)))
    return;
  atomic_store(&held_x, x);
  atomic_store(&held_y, y);
  preview(x, y);
}

void gx_pedal_panel_drop(const GxWindowHost *host) {
  if (atomic_load(&held) < 0)
    return;
  preview(atomic_load(&held_x), atomic_load(&held_y));
  atomic_store(&held, -1);
  int board[GX_PEDALS];
  int count = gx_amp_scene_board(board);
  host->arrange(host->context, board, count);
  gx_amp_scene_changed();
}
