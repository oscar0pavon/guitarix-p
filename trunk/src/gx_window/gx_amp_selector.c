#include <string.h>
#include <stdio.h>
#include "gx_amp_selector.h"

#include <math.h>
#include <stdatomic.h>

#include <pfonts/vulkan.h>

#include <pengine/engine.h>
#include <pengine/input.h>
#include <pengine/text.h>

#include "gx_window.h"

//sizes in the units of a window 1220 wide and 1080 high
#define HEAD_CELL 76.0f
#define HEAD_WIDTH 66.0f
#define HEAD_HEIGHT 32.0f
#define CAB_CELL 100.0f
#define CAB_SIZE 48.0f
#define CAPTION_BASELINE 14.0f
#define CAB_BOTTOM 36.0f
#define HEAD_BOTTOM (CAB_BOTTOM + CAB_SIZE + 22.0f)
#define LINE 2.5f
#define NAME_RISE 10.0f
#define VIEW_CELL 64.0f
#define VIEW_WIDTH 44.0f
#define VIEW_HEIGHT 40.0f
#define VIEW_TOP 12.0f

//as amp_designs: what the art is called, the name shown and the faceplate
static const struct {
  const char *key;
  const char *name;
  bool dark_plate;
} amps[GX_AMP_COUNT] = {
    {"clean", "Crystal Clean", false}, {"blues", "Vintage Blues", false},
    {"rock", "Classic Rock", false},   {"metal", "Modern Metal", true},
    {"nam", "NAM Capture", true},      {"highgain", "High Gain", true},
    {"rhythm", "Combo Rhythm", false}, {"recto", "Rectifier", true},
    {"triple", "Triple Lead", true},
};

//as cabinet_models: the name and its speakers
static const struct {
  const char *name;
  int columns, rows;
  float radius;
  enum GxCabShape shape;
} cabs[GX_CAB_COUNT] = {
    {"4x12", 2, 2, 10, GX_CAB_SLANT},
    {"2x12", 2, 1, 10, GX_CAB_VERTICAL},
    {"1x12", 1, 1, 16, GX_CAB_SMALL},
    {"4x10", 2, 2, 8, GX_CAB_SLANT},
    {"2x10", 2, 1, 8, GX_CAB_WIDE},
    {"High Gain", 2, 2, 10, GX_CAB_SLANT},
    {"Twin", 2, 1, 10, GX_CAB_WIDE},
    {"Bassman", 2, 2, 8, GX_CAB_SLANT},
    {"Marshall", 2, 2, 10, GX_CAB_SLANT},
    {"AC-30", 2, 1, 10, GX_CAB_WIDE},
    {"Princeton", 1, 1, 16, GX_CAB_SMALL},
    {"A2", 1, 1, 16, GX_CAB_SMALL},
};

static const PColor white = {0.75f, 0.75f, 0.75f};
static const PColor black = {0.004f, 0.004f, 0.004f};

const char *gx_amp_key(int amp) { return amps[amp].key; }

static _Atomic int view = GX_VIEW_RIG;

enum GxView gx_view(void) { return atomic_load(&view); }

void gx_show_view(enum GxView shown) { atomic_store(&view, shown); }

bool gx_amp_has_dark_plate(int amp) { return amps[amp].dark_plate; }

const char *gx_cab_shape_file(enum GxCabShape shape) {
  static const char *const files[GX_CAB_SHAPES] = {
      "studio3d_cab_slant.glb", "studio3d_cab_vertical.glb",
      "studio3d_cab_wide.glb", "studio3d_cab_small.glb"};
  return files[shape];
}

enum GxCabShape gx_cab_shape(int cab) { return cabs[cab].shape; }

static float unit(void) {
  return fminf(pe_window_width / 1220.0f, pe_window_height / 1080.0f);
}

//the left edge of an icon in a centred row of cells
static float left_of(int index, int count, float cell, float width) {
  return pe_window_width / 2.0f +
         ((index - count / 2.0f) * cell + (cell - width) / 2) * unit();
}

static float top_of(float bottom, float height) {
  return pe_window_height - (bottom + height) * unit();
}

//the head row takes the place of the cabinet row where there is none
static float head_bottom(void) {
  return gx_view() == GX_VIEW_RIG ? HEAD_BOTTOM : CAB_BOTTOM;
}

static int icon_at(float x, float y, int count, float cell, float width,
                   float top, float height) {
  if (y < top || y > top + height * unit())
    return -1;
  for (int i = 0; i < count; i++) {
    float left = left_of(i, count, cell, width);
    if (x >= left && x <= left + width * unit())
      return i;
  }
  return -1;
}

static void rect(PColor color, float x, float y, float width, float height) {
  pfonts_vulkan_draw_rect(color, x, y, fmaxf(width, 1), fmaxf(height, 1));
}

static void outline(PColor color, float x, float y, float width, float height,
                    float line) {
  rect(color, x, y, width, line);
  rect(color, x, y + height - line, width, line);
  rect(color, x, y, line, height);
  rect(color, x + width - line, y, line, height);
}

float gx_unit(void) { return unit(); }

void gx_rect(bool lit, float x, float y, float width, float height) {
  rect(lit ? white : black, x, y, width, height);
}

void gx_outline(float x, float y, float width, float height) {
  outline(white, x, y, width, height, LINE * unit());
}

static void ring(PColor color, float x, float y, float radius, float line) {
  int steps = (int)(radius * 7) + 8;
  for (int i = 0; i < steps; i++) {
    float angle = 2 * (float)M_PI * i / steps;
    rect(color, x + cosf(angle) * radius - line / 2,
         y + sinf(angle) * radius - line / 2, line, line);
  }
}

//each head has its own grille, to tell the icons apart
static void grille(int amp, PColor color, float x, float y, float u) {
  float width = HEAD_WIDTH - 12, height = HEAD_HEIGHT - 10;
  x += 6 * u;
  y += 5 * u;

  switch (amp) {
  case 0: //one line
    rect(color, x, y + height / 2 * u, width * u, 2 * u);
    break;
  case 1: //horizontal slats
    for (int row = 0; row < 4; row++)
      rect(color, x, y + row * 5.5f * u, width * u, 2 * u);
    break;
  case 2: //plate with knobs
    rect(color, x, y + 9 * u, width * u, 2 * u);
    for (int knob = 0; knob < 7; knob++)
      rect(color, x + (knob * 8 + 1) * u, y + 15 * u, 4 * u, 4 * u);
    break;
  case 3: //mesh
  case 5: //wide mesh
  {
    float pitch = amp == 3 ? 5 : 8;
    for (int row = 0; row * pitch < height; row++)
      for (int column = 0; column * pitch + (row & 1) * pitch / 2 < width;
           column++)
        rect(color, x + (column * pitch + (row & 1) * pitch / 2) * u,
             y + row * pitch * u, pitch / 2 * u, pitch / 2 * u);
    break;
  }
  case 4: //a capture: a waveform
    for (int bar = 0; bar < 14; bar++) {
      float size = 4 + 16 * fabsf(sinf(bar * 0.9f));
      rect(color, x + bar * 4 * u, y + (height - size) / 2 * u, 2 * u,
           size * u);
    }
    break;
  case 7: //slots around a badge
    for (int column = 0; column < 11; column++)
      if (column < 4 || column > 6)
        rect(color, x + column * 5 * u, y + 5 * u, 2 * u, (height - 10) * u);
    rect(color, x + 21 * u, y + 8 * u, 12 * u, (height - 16) * u);
    break;
  case 8: //three channels
    for (int channel = 0; channel < 3; channel++) {
      rect(color, x + (channel * 19 + 2) * u, y + 3 * u, 14 * u, 3 * u);
      rect(color, x + (channel * 19 + 6) * u, y + 12 * u, 6 * u, 6 * u);
    }
    break;
  default: //vertical slats
    for (int column = 0; column < 11; column++)
      rect(color, x + column * 5 * u, y, 2 * u, height * u);
  }
}

static void box(bool selected, float x, float y, float width, float height) {
  if (selected)
    rect(white, x, y, width, height);
  else
    outline(white, x, y, width, height, LINE * unit());
}

static void head_icon(int amp, bool selected) {
  float u = unit();
  float x = left_of(amp, GX_AMP_COUNT, HEAD_CELL, HEAD_WIDTH);
  float y = top_of(head_bottom(), HEAD_HEIGHT);
  box(selected, x, y, HEAD_WIDTH * u, HEAD_HEIGHT * u);
  grille(amp, selected ? black : white, x, y, u);
}

static void cab_icon(int cab, bool selected) {
  float u = unit();
  float x = left_of(cab, GX_CAB_COUNT, CAB_CELL, CAB_SIZE);
  float y = top_of(CAB_BOTTOM, CAB_SIZE);
  box(selected, x, y, CAB_SIZE * u, CAB_SIZE * u);

  for (int row = 0; row < cabs[cab].rows; row++)
    for (int column = 0; column < cabs[cab].columns; column++)
      ring(selected ? black : white,
           x + (column + 0.5f) / cabs[cab].columns * CAB_SIZE * u,
           y + (row + 0.5f) / cabs[cab].rows * CAB_SIZE * u,
           cabs[cab].radius * u, LINE * u);
}

void gx_text_fit(const char *text, const char *after, float x, float middle,
                 float width, bool lit) {
  char fitted[GX_FILE_BYTES + 8];
  int length = strlen(text);
  do {
    snprintf(fitted, sizeof(fitted), "%.*s%s", length, text, after);
    while (length > 0 && (text[--length] & 0xC0) == 0x80)
      ;
  } while (length > 0 && pe_text_width(fitted) > width);

  vec3 color = {0.75f, 0.75f, 0.75f};
  vec3 dim = {0.12f, 0.12f, 0.12f};
  pe_text_draw(fitted, lit ? color : dim, x,
               middle + pe_text_ascent() * 0.36f);
}

void gx_circle(bool lit, float x, float y, float radius) {
  static const PColor faded = {0.12f, 0.12f, 0.12f};
  ring(lit ? white : faded, x, y, radius, LINE * unit());
}

void gx_dot(const float *rgb, float x, float y, float radius) {
  PColor color = {rgb[0], rgb[1], rgb[2]};
  for (float row = -radius; row < radius; row++) {
    float half = sqrtf(radius * radius - row * row);
    pfonts_vulkan_draw_rect(color, x - half, y + row, 2 * half, 1);
  }
}

void gx_cover(float x, float y, float radius) {
  static const float off[3] = {0.03f, 0.008f, 0.008f};
  gx_dot(off, x, y, radius);
}

int gx_amp_selector_at(float x, float y) {
  if (gx_view() == GX_VIEW_PEDALS)
    return -1;
  return icon_at(x, y, GX_AMP_COUNT, HEAD_CELL, HEAD_WIDTH,
                 top_of(head_bottom(), HEAD_HEIGHT), HEAD_HEIGHT);
}

int gx_cab_selector_at(float x, float y) {
  if (gx_view() != GX_VIEW_RIG)
    return -1;
  return icon_at(x, y, GX_CAB_COUNT, CAB_CELL, CAB_SIZE,
                 top_of(CAB_BOTTOM, CAB_SIZE), CAB_SIZE);
}

int gx_view_button_at(float x, float y) {
  return icon_at(x, y, GX_VIEWS, VIEW_CELL, VIEW_WIDTH, VIEW_TOP * unit(),
                 VIEW_HEIGHT);
}

//a head alone, a head on its cabinet, and two pedals
static void view_button(enum GxView shown) {
  float u = unit(), line = LINE * u;
  float x = left_of(shown, GX_VIEWS, VIEW_CELL, VIEW_WIDTH), y = VIEW_TOP * u;
  float width = VIEW_WIDTH * u;

  if (shown == GX_VIEW_HEAD) {
    outline(white, x, y + 10 * u, width, 20 * u, line);
    rect(white, x + 7 * u, y + 22 * u, width - 14 * u, line);
  } else if (shown == GX_VIEW_PEDALS) {
    for (int pedal = 0; pedal < 2; pedal++) {
      float left = x + (3 + pedal * 22) * u;
      outline(white, left, y + 4 * u, 17 * u, 34 * u, line);
      ring(white, left + 8.5f * u, y + 29 * u, 4 * u, line);
      rect(white, left + 4 * u, y + 11 * u, 9 * u, line);
    }
  } else {
    outline(white, x, y, width, 12 * u, line);
    outline(white, x, y + 15 * u, width, 25 * u, line);
    ring(white, x + width * 0.3f, y + 27.5f * u, 7 * u, line);
    ring(white, x + width * 0.7f, y + 27.5f * u, 7 * u, line);
  }

  if (shown == gx_view())
    rect(white, x + width / 2 - 3 * u, y + (VIEW_HEIGHT + 5) * u, 6 * u, 6 * u);
}

static void centred_text(const char *text, float centre, float baseline) {
  vec3 color = {white.r, white.g, white.b};
  pe_text_draw(text, color, centre - pe_text_width(text) / 2, baseline);
}

void gx_amp_selector_draw(int amp, int cab) {
  for (int i = 0; i < GX_VIEWS; i++)
    view_button(i);

  if (gx_view() == GX_VIEW_PEDALS)
    return;

  for (int i = 0; i < GX_AMP_COUNT; i++)
    head_icon(i, i == amp);
  int hovered = gx_amp_selector_at(mouse.x, mouse.y);
  centred_text(amps[hovered >= 0 ? hovered : amp].name, pe_window_width / 2.0f,
               top_of(head_bottom(), HEAD_HEIGHT) - NAME_RISE * unit());

  if (gx_view() != GX_VIEW_RIG)
    return;

  for (int i = 0; i < GX_CAB_COUNT; i++) {
    cab_icon(i, i == cab);
    centred_text(cabs[i].name,
                 left_of(i, GX_CAB_COUNT, CAB_CELL, CAB_SIZE) +
                     CAB_SIZE / 2 * unit(),
                 pe_window_height - CAPTION_BASELINE * unit());
  }
}
