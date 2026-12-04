#include "gx_amp_selector.h"

#include <math.h>

#include <pfonts/vulkan.h>

#include <pengine/engine.h>
#include <pengine/input.h>
#include <pengine/text.h>

#include "gx_window.h"

//sizes in the units of a window 1100 wide and 1080 high
#define CELL_WIDTH 76.0f
#define ICON_WIDTH 66.0f
#define HEAD_HEIGHT 30.0f
#define CABINET_HEIGHT 38.0f
#define GAP 4.0f
#define BOTTOM_MARGIN 22.0f
#define LINE 2.5f
#define SPEAKER_RADIUS 12.0f
#define NAME_RISE 14.0f

//as amp_designs: what the art is called, the name shown and the faceplate
static const struct {
  const char *key;
  const char *name;
  bool dark_plate;
} amps[GX_AMP_COUNT] = {
    {"clean", "Crystal Clean", false}, {"blues", "Vintage Blues", false},
    {"rock", "Classic Rock", false},   {"metal", "Modern Metal", true},
    {"nam", "NAM Capture", true},      {"highgain", "High Gain", true},
    {"rhythm", "Combo Rhythm", false},
};

static const PColor white = {0.75f, 0.75f, 0.75f};
static const PColor black = {0.004f, 0.004f, 0.004f};

const char *gx_amp_key(int amp) { return amps[amp].key; }

bool gx_amp_has_dark_plate(int amp) { return amps[amp].dark_plate; }

static float unit(void) {
  return fminf(pe_window_width / 1100.0f, pe_window_height / 1080.0f);
}

static float left_of(int amp) {
  return pe_window_width / 2.0f +
         (amp - GX_AMP_COUNT / 2.0f) * CELL_WIDTH * unit() +
         (CELL_WIDTH - ICON_WIDTH) / 2 * unit();
}

static float top(void) {
  return pe_window_height -
         (BOTTOM_MARGIN + HEAD_HEIGHT + GAP + CABINET_HEIGHT) * unit();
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
  float width = ICON_WIDTH - 12, height = HEAD_HEIGHT - 10;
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
  default: //vertical slats
    for (int column = 0; column < 11; column++)
      rect(color, x + column * 5 * u, y, 2 * u, height * u);
  }
}

static void icon(int amp, bool selected) {
  float u = unit(), line = LINE * u;
  float x = left_of(amp), y = top();
  float cabinet = y + (HEAD_HEIGHT + GAP) * u;
  PColor ink = selected ? black : white;

  if (selected) {
    rect(white, x, y, ICON_WIDTH * u, HEAD_HEIGHT * u);
    rect(white, x, cabinet, ICON_WIDTH * u, CABINET_HEIGHT * u);
  } else {
    outline(white, x, y, ICON_WIDTH * u, HEAD_HEIGHT * u, line);
    outline(white, x, cabinet, ICON_WIDTH * u, CABINET_HEIGHT * u, line);
  }

  grille(amp, ink, x, y, u);
  for (int speaker = 0; speaker < 2; speaker++)
    ring(ink, x + (speaker ? 0.73f : 0.27f) * ICON_WIDTH * u,
         cabinet + CABINET_HEIGHT / 2 * u, SPEAKER_RADIUS * u, line);
}

int gx_amp_selector_at(float x, float y) {
  float u = unit();
  if (y < top() || y > top() + (HEAD_HEIGHT + GAP + CABINET_HEIGHT) * u)
    return -1;
  for (int amp = 0; amp < GX_AMP_COUNT; amp++)
    if (x >= left_of(amp) && x <= left_of(amp) + ICON_WIDTH * u)
      return amp;
  return -1;
}

void gx_amp_selector_draw(int selected) {
  for (int amp = 0; amp < GX_AMP_COUNT; amp++)
    icon(amp, amp == selected);

  int hovered = gx_amp_selector_at(mouse.x, mouse.y);
  const char *name = amps[hovered >= 0 ? hovered : selected].name;
  vec3 color = {white.r, white.g, white.b};
  pe_text_draw(name, color, (pe_window_width - pe_text_width(name)) / 2,
               top() - NAME_RISE * unit());
}
