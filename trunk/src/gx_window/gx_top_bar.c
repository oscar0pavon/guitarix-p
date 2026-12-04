#include "gx_top_bar.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>

#include <pfonts/vulkan.h>

#include <pengine/engine.h>
#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"
#include "gx_knob_input.h"

//in gx_unit()
#define TOP 12.0f
#define RIGHT 14.0f
#define COLUMN 92.0f
#define RADIUS 18.0f
#define LABEL_BASELINE 66.0f
#define METER_WIDTH 9.0f
#define METER_HEIGHT 56.0f
#define MUTE_WIDTH 78.0f
#define MUTE_HEIGHT 36.0f
#define GAP 10.0f

enum { KNOBS = 3 };

static const struct {
  enum GxKnobName knob;
  const char *label;
  const char *format;
} knobs[KNOBS] = {
    {GX_KNOB_INPUT, "INPUT", "%.1f"},
    {GX_KNOB_GATE, "GATE", "%.3f"},
    {GX_KNOB_LEVEL, "OUTPUT", "%.1f"},
};

static _Atomic float filled[GX_METERS];
static _Atomic int levels[GX_METERS];
static atomic_bool muted;

//INFO the meters move all the time while playing and do not count as a change,
//so they alone do not raise the frame rate
void gx_window_show_meter(enum GxMeter meter, float fill, enum GxLevel level) {
  atomic_store(&filled[meter], fill);
  atomic_store(&levels[meter], level);
}

void gx_window_show_mute(bool on) {
  atomic_store(&muted, on);
  gx_amp_scene_changed();
}

//from the right edge: Mute, the output meter, the knobs, the input meter
static float mute_left(void) {
  return pe_window_width - (RIGHT + MUTE_WIDTH) * gx_unit();
}

static float output_meter_left(void) {
  return mute_left() - (GAP + METER_WIDTH) * gx_unit();
}

static float column_centre(int column) {
  return output_meter_left() - ((KNOBS - column - 0.5f) * COLUMN) * gx_unit();
}

static float input_meter_left(void) {
  return output_meter_left() - (KNOBS * COLUMN + METER_WIDTH) * gx_unit();
}

static float knob_middle(void) { return (TOP + RADIUS + 4) * gx_unit(); }

static void meter(enum GxMeter which, float x) {
  static const PColor background = {0.02f, 0.02f, 0.024f};
  static const PColor colors[] = {
      {0.75f, 0.75f, 0.72f}, {0.89f, 0.52f, 0.03f}, {1.0f, 0.02f, 0.01f}};
  float u = gx_unit(), height = METER_HEIGHT * u;
  float lit = height * atomic_load(&filled[which]);

  pfonts_vulkan_draw_rect(background, x, TOP * u, METER_WIDTH * u, height);
  if (lit >= 1)
    pfonts_vulkan_draw_rect(colors[atomic_load(&levels[which])], x,
                            TOP * u + height - lit, METER_WIDTH * u, lit);
}

static void centred(const char *text, float centre, float baseline, bool lit) {
  vec3 color = {0.75f, 0.75f, 0.75f};
  vec3 dim = {0.12f, 0.12f, 0.12f};
  pe_text_draw(text, lit ? color : dim, centre - pe_text_width(text) / 2,
               baseline);
}

static void knob(int column) {
  float u = gx_unit(), x = column_centre(column), y = knob_middle();
  enum GxKnobName name = knobs[column].knob;
  bool on = gx_amp_scene_knob_enabled(name);

  gx_circle(on, x, y, RADIUS * u);
  float angle =
      glm_rad(135.0f + 270.0f * gx_amp_scene_knob_position(name));
  for (float along = 0.45f; along <= 0.8f; along += 0.07f)
    gx_circle(on, x + cosf(angle) * RADIUS * along * u,
              y + sinf(angle) * RADIUS * along * u, 0.8f * u);

  char value[16];
  const char *text = knobs[column].label;
  if (gx_knob_input_turning() == (int)name) {
    snprintf(value, sizeof(value), knobs[column].format,
             gx_amp_scene_knob_value(name));
    text = value;
  }
  centred(text, x, LABEL_BASELINE * u, on);
}

void gx_top_bar_draw(void) {
  float u = gx_unit();
  meter(GX_METER_INPUT, input_meter_left());
  for (int column = 0; column < KNOBS; column++)
    knob(column);
  meter(GX_METER_OUTPUT, output_meter_left());

  bool on = atomic_load(&muted);
  float x = mute_left(), y = TOP * u, width = MUTE_WIDTH * u;
  if (on)
    gx_rect(true, x, y, width, MUTE_HEIGHT * u);
  else
    gx_outline(x, y, width, MUTE_HEIGHT * u);

  const char *text = on ? "Muted" : "Mute";
  vec3 color = {0.75f, 0.75f, 0.75f};
  vec3 dark = {0.004f, 0.004f, 0.004f};
  pe_text_draw(text, on ? dark : color,
               x + (width - pe_text_width(text)) / 2,
               y + MUTE_HEIGHT / 2 * u + pe_text_ascent() * 0.36f);
}

int gx_top_bar_knob_at(float x, float y) {
  for (int column = 0; column < KNOBS; column++)
    if (hypotf(x - column_centre(column), y - knob_middle()) <=
        RADIUS * gx_unit())
      return knobs[column].knob;
  return -1;
}

bool gx_top_bar_click(const GxWindowHost *host, float x, float y) {
  float u = gx_unit();

  if (x >= mute_left() && x <= mute_left() + MUTE_WIDTH * u && y >= TOP * u &&
      y <= (TOP + MUTE_HEIGHT) * u) {
    host->mute(host->context);
    return true;
  }

  if (y <= knob_middle() + RADIUS * u || y > (LABEL_BASELINE + 8) * u)
    return false;
  for (int column = 0; column < KNOBS; column++)
    if (fabsf(x - column_centre(column)) <= COLUMN / 2 * u) {
      host->toggle(host->context, knobs[column].knob);
      return true;
    }
  return false;
}
