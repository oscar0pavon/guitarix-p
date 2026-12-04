#include "gx_gig_bar.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include <pengine/engine.h>
#include <pengine/text.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"

enum { GIGS_MAX = 128, NAME_BYTES = 64, ROWS = 14 };

//in gx_unit()
#define TOP 14.0f
#define LEFT 14.0f
#define HEIGHT 36.0f
#define PADDING 10.0f
#define GAP 6.0f

enum Part { PREVIOUS, NAME, NEXT, SAVE, SAVE_AS, PARTS };

static const float widths[PARTS] = {32, 230, 32, 70, 104};

//the host writes the gigs, the input thread edits and the render thread reads
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char names[GIGS_MAX][NAME_BYTES];
static int count;
static int current = -1;
static bool list_open;
static int first_row;
static bool typing;
static char typed[NAME_BYTES];

void gx_window_show_gigs(const char *const *gigs, int gig_count, int loaded) {
  pthread_mutex_lock(&lock);
  count = gig_count < GIGS_MAX ? gig_count : GIGS_MAX;
  for (int i = 0; i < count; i++)
    snprintf(names[i], NAME_BYTES, "%s", gigs[i]);
  current = loaded < count ? loaded : -1;
  pthread_mutex_unlock(&lock);
  gx_amp_scene_changed();
}

static float left_of(int part) {
  float x = LEFT;
  for (int i = 0; i < part; i++)
    x += widths[i] + GAP;
  return x * gx_unit();
}

static bool inside(float x, float y, float left, float top, float width,
                   float height) {
  return x >= left && x <= left + width && y >= top && y <= top + height;
}

static float row_top(int row) {
  return (TOP + HEIGHT + GAP + row * HEIGHT) * gx_unit();
}

//drops characters until text and what follows it fit in width
static void draw_text(const char *text, const char *after, float x, float y,
                      float width, bool lit) {
  char fitted[NAME_BYTES + 8];
  int length = strlen(text);
  do {
    snprintf(fitted, sizeof(fitted), "%.*s%s", length, text, after);
    while (length > 0 && (text[--length] & 0xC0) == 0x80)
      ;
  } while (length > 0 && pe_text_width(fitted) > width);

  vec3 color = {0.75f, 0.75f, 0.75f};
  vec3 dim = {0.12f, 0.12f, 0.12f};
  pe_text_draw(fitted, lit ? color : dim,
               x, y + HEIGHT / 2 * gx_unit() + pe_text_ascent() * 0.36f);
}

static void button(int part, const char *text, bool enabled) {
  float u = gx_unit(), x = left_of(part), y = TOP * u;
  float width = widths[part] * u;
  gx_outline(x, y, width, HEIGHT * u);
  float indent = (width - pe_text_width(text)) / 2;
  draw_text(text, "", x + (indent > 0 ? indent : 0), y, width, enabled);
}

static void draw_list(void) {
  float u = gx_unit(), x = left_of(NAME), width = widths[NAME] * u;
  int rows = count - first_row < ROWS ? count - first_row : ROWS;

  gx_rect(false, x, row_top(0), width, rows * HEIGHT * u);
  gx_outline(x, row_top(0), width, rows * HEIGHT * u);
  for (int row = 0; row < rows; row++) {
    bool loaded = first_row + row == current;
    if (loaded)
      gx_rect(true, x + 4 * u, row_top(row) + HEIGHT * 0.2f * u, 3 * u,
              HEIGHT * 0.6f * u);
    draw_text(names[first_row + row], "", x + PADDING * u, row_top(row),
              width - 2 * PADDING * u, true);
  }
}

void gx_gig_bar_draw(void) {
  pthread_mutex_lock(&lock);
  float u = gx_unit();

  button(PREVIOUS, "<", count > 0);
  button(NEXT, ">", count > 0);
  button(SAVE, "Save", true);
  button(SAVE_AS, "Save as", true);

  float x = left_of(NAME), y = TOP * u, width = widths[NAME] * u;
  gx_outline(x, y, width, HEIGHT * u);
  const char *name = current >= 0 ? names[current] : "No gig";
  draw_text(typing ? typed : name, typing ? "_" : "", x + PADDING * u, y,
            width - 2 * PADDING * u, typing || current >= 0);

  if (typing) {
    bool replaces = false;
    for (int i = 0; i < count; i++)
      replaces |= strcmp(names[i], typed) == 0;
    draw_text(replaces ? "Enter replaces this gig, Esc cancels"
                       : "Enter saves, Esc cancels",
              "", x, row_top(0), pe_window_width, true);
  } else if (list_open) {
    draw_list();
  }
  pthread_mutex_unlock(&lock);
}

//what to ask of the host, decided under the lock and asked outside it
static void choose(int part, char *load, char *save) {
  if ((part == PREVIOUS || part == NEXT) && count > 0) {
    int step = part == NEXT ? 1 : -1;
    int gig = current < 0 ? 0 : (current + step + count) % count;
    snprintf(load, NAME_BYTES, "%s", names[gig]);
  } else if (part == NAME) {
    list_open = !list_open && count > 0;
    first_row = 0;
  } else if (part == SAVE && current >= 0) {
    snprintf(save, NAME_BYTES, "%s", names[current]);
  } else if (part == SAVE || part == SAVE_AS) {
    typing = true;
    typed[0] = '\0';
  }
}

bool gx_gig_bar_click(const GxWindowHost *host, float x, float y) {
  char load[NAME_BYTES] = "", save[NAME_BYTES] = "";
  float u = gx_unit();
  bool taken = false;

  pthread_mutex_lock(&lock);
  if (list_open) {
    for (int row = 0; row < ROWS && first_row + row < count; row++)
      if (inside(x, y, left_of(NAME), row_top(row), widths[NAME] * u,
                 HEIGHT * u))
        snprintf(load, NAME_BYTES, "%s", names[first_row + row]);
    list_open = false;
    taken = true;
  }
  for (int part = 0; part < PARTS && !load[0]; part++)
    if (inside(x, y, left_of(part), TOP * u, widths[part] * u, HEIGHT * u)) {
      typing = false;
      if (!(taken && part == NAME))
        choose(part, load, save);
      taken = true;
    }
  pthread_mutex_unlock(&lock);

  if (load[0])
    host->load_gig(host->context, load);
  if (save[0])
    host->save_gig(host->context, save);
  if (taken)
    gx_amp_scene_changed();
  return taken;
}

bool gx_gig_bar_scroll(int notches) {
  pthread_mutex_lock(&lock);
  bool taken = list_open;
  if (taken) {
    int last = count > ROWS ? count - ROWS : 0;
    first_row -= notches;
    first_row = first_row < 0 ? 0 : first_row > last ? last : first_row;
  }
  pthread_mutex_unlock(&lock);
  return taken;
}

void gx_gig_bar_type(const GxWindowHost *host, const char *text, int len) {
  char save[NAME_BYTES] = "";

  pthread_mutex_lock(&lock);
  if (typing && len > 0) {
    size_t length = strlen(typed);
    if (text[0] == '\r') {
      if (length > 0) {
        snprintf(save, NAME_BYTES, "%s", typed);
        typing = false;
      }
    } else if (text[0] == '\x1b') {
      typing = false;
    } else if (text[0] == '\b') {
      while (length > 0 && (typed[--length] & 0xC0) == 0x80)
        ;
      typed[length] = '\0';
    } else if ((unsigned char)text[0] >= ' ' && text[0] != 0x7f &&
               length + len < NAME_BYTES) {
      memcpy(typed + length, text, len);
      typed[length + len] = '\0';
    }
  }
  pthread_mutex_unlock(&lock);

  if (save[0])
    host->save_gig(host->context, save);
  gx_amp_scene_changed();
}
