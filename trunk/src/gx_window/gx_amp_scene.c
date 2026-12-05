#include "gx_amp_scene.h"
#include "gx_camera.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <pengine/engine.h>
#include <pengine/environment.h>
#include <pengine/files.h>
#include <pengine/macros.h>
#include <pengine/renderer/descriptor_set.h>
#include <pengine/renderer/draw.h>
#include <pengine/renderer/pipeline.h>
#include <pengine/renderer/shaders.h>
#include <pengine/renderer/shadow.h>
#include <pengine/renderer/uniform_buffer.h>
#include <pengine/text.h>
#include <pfonts/pfonts.h>
#include <pfonts/vulkan.h>

#include "gx_amp_selector.h"
#include "gx_cab_materials.h"
#include "gx_faceplate.h"
#include "gx_file_list.h"
#include "gx_options.h"
#include "gx_pedal_panel.h"
#include "gx_rig_bar.h"
#include "gx_top_bar.h"
#include "gx_knob_input.h"
#include "gx_window.h"

enum { KNOBS_MAX = 8, SHADOW_SIZE = 4096, DEPTH_SIZE = 2048 };

//how far a surface hides its neighbours from the light around
#define OCCLUSION_RADIUS 0.5f

#define KNOB_START_DEGREES 135.0f
#define KNOB_SWEEP_DEGREES 270.0f
#define EXPOSURE 1.1f
#define DIM_EXPOSURE 0.25f
#define SUN_INTENSITY 3.5f

//the middle of the rig, which the shadows cover
static vec3 rig_centre = {8.2f, -0.8f, -6.45f};
#define AMP_RADIUS 11.5f

//of the exported knob, before the scale of its place
#define KNOB_RADIUS 0.3f

//of a knob's name: how far over the knob its baseline is, and the font's height
#define LABEL_RISE 0.475f
#define LABEL_HEIGHT 0.19f

typedef struct Knob {
  PModel model;
  char label[32];
  vec3 position;
  float scale;
  //which knob of the host this is, or -1 for a name the host does not know
  int name;
} Knob;

typedef struct Amp {
  PModel head;
  Knob knobs[KNOBS_MAX];
  int knob_count;
} Amp;

static Amp amps[GX_AMP_COUNT];
static atomic_int shown_amp;
static atomic_int shown_cab = -1;
static atomic_uint changes;

unsigned gx_amp_scene_changes(void) { return atomic_load(&changes); }

void gx_amp_scene_changed(void) { atomic_fetch_add(&changes, 1); }
static bool loaded;
static PShader shader;
static PEnvironment lights;
//what a disabled knob is lit by
static PEnvironment dim_lights;
static PShadowMap shadow;
//what the camera sees, for the ambient occlusion
static PShadowMap view_depth;
static PModel cab_models[GX_CAB_SHAPES];
//a pedal is loaded and turned as a head is
static Amp pedals[GX_PEDALS];
//the small ones of the shelf and the one being dragged, and their tray
static Amp shelved[GX_PEDALS], carried[GX_PEDALS];
static PModel tray;
//how far from the camera those stand
#define TRAY_DISTANCE 2.0f
#define THUMB_DISTANCE 1.9f
#define CARRIED_DISTANCE 1.7f
//than on the shelf
#define CARRIED_GROWTH 1.6f
//leaned back, to show they are not flat
#define THUMB_LEAN_DEGREES 18.0f
//of a pedal model
#define PEDAL_HEIGHT 4.63f
//which pedals stand on the board, from the left
static atomic_int placed[GX_PEDALS] = {0, 1, 2, 3};
static atomic_int placed_count = 4;
static const struct {
  const char *key;
  const char *name;
} pedal_kinds[GX_PEDALS] = {{"pedal_od", "OVERDRIVE"},
                         {"pedal_dist", "DISTORTION"},
                         {"pedal_delay", "DELAY"},
                         {"pedal_reverb", "REVERB"},
                              {"pedal_comp", "COMPRESSOR"},
                              {"pedal_boost", "BOOST"},
                              {"pedal_chorus", "CHORUS"},
                              {"pedal_trem", "TREMOLO"}};
//from the first knob of a pedal, as PEDAL_KNOBS and build_pedal() place them
static const float footswitch[3] = {0.52f, -0.34f, -2.6f};
static const float pedal_lamp[3] = {1.13f, -0.08f, -2.6f};
static const float pedal_title[3] = {0.52f, 0, -3.38f};
#define FOOTSWITCH_RADIUS 0.4f
#define PEDAL_LAMP_RADIUS 0.09f
//from the first knob to the middle of a pedal
static const float pedal_middle[3] = {0.52f, 0.26f, -1.365f};
//the board stands on the floor beside the cabinet, tilted toward the camera
#define BOARD_X 14.1f
#define BOARD_Y -1.6f
//of its middle, with its lower edge on the floor
#define BOARD_RISE 1.6f
#define BOARD_SCALE 0.55f
#define BOARD_SLOPE_DEGREES 25.0f
//two rows, filled from the upper left
enum { BOARD_COLUMNS = 4, BOARD_SLOTS = 2 * BOARD_COLUMNS };
#define BOARD_SLOT 3.0f
#define BOARD_ROW 5.2f
//half of a pedal, where the leads of the two end ones start
#define PEDAL_HALF 1.08f
//a lead at either end and a patch between each two pedals
enum { CABLES = BOARD_SLOTS + 1 };
static PModel cables[CABLES];
_Static_assert((int)GX_PEDALS <= (int)BOARD_SLOTS, "the board has no room");
static PModel board;
static PModel rug;
//how far each cabinet shape is raised to meet the head, which ends at -3.6
static const float cab_lifts[GX_CAB_SHAPES] = {
    [GX_CAB_SLANT] = 0.06f, [GX_CAB_VERTICAL] = 0.06f,
    [GX_CAB_WIDE] = 0.06f, [GX_CAB_SMALL] = 0.06f};
//a slanted top leans back from the head, so that cabinet stands forward
static const float cab_forward[GX_CAB_SHAPES] = {[GX_CAB_SLANT] = -1.12f};
//the height of the bottom of each cabinet shape, as exported
static const float floors[GX_CAB_SHAPES] = {
    [GX_CAB_SLANT] = -12.84f, [GX_CAB_VERTICAL] = -12.24f,
    [GX_CAB_WIDE] = -9.64f, [GX_CAB_SMALL] = -10.84f};
static atomic_int cab_color, cab_covering, cab_cloth;

static int choice_of(int choice, int count) {
  return choice >= 0 && choice < count ? choice : 0;
}

void gx_window_show_cab_finish(int color, int covering, int cloth) {
  atomic_store(&cab_color, choice_of(color, GX_CAB_COLORS));
  atomic_store(&cab_covering, choice_of(covering, GX_CAB_COVERINGS));
  atomic_store(&cab_cloth, choice_of(cloth, GX_CAB_CLOTHS));
  atomic_fetch_add(&changes, 1);
}
static char label_font[1024];
static int label_pixels;
//the names on the head grow with it, the flat controls only with the window
static PFontsFont *name_font;
static int ui_pixels;
//in gx_unit()
#define UI_TEXT 13.0f

static _Atomic float positions[GX_KNOB_COUNT];
static const char *const knob_names[GX_KNOB_COUNT] = {
    "gain",   "bass",   "mid",       "treble",      "master",
    "presence", "depth", "output",   "low",         "hg_mid",
    "high",   "post",   "resonance", "hg_presence",
    "rect_bass", "rect_mid",  "rect_treble", "rect_master", "rect_presence",
    "tri_bass",  "tri_mid",   "tri_treble",  "tri_master",  "tri_presence",
    "tri_resonance",
    "od_drive", "od_level", "od_tone", "dist_drive", "dist_level", "dist_high",
    "delay_tempo", "delay_repeats", "delay_level",
    "reverb_room", "reverb_mix",    "reverb_damp",
    "comp_threshold", "comp_ratio", "comp_attack", "boost",
    "chorus_level",   "chorus_rate",   "chorus_mix",
    "tremolo_rate",   "tremolo_depth", "tremolo_mix",
    //flat ones, not found in a layout
    "",       "",       ""};

void gx_window_show_amp(int amp) {
  atomic_store(&shown_amp, amp);
  atomic_fetch_add(&changes, 1);
}

void gx_window_show_cab(int cab) {
  atomic_store(&shown_cab, cab);
  atomic_fetch_add(&changes, 1);
}

static Amp *current_amp(void) { return &amps[atomic_load(&shown_amp)]; }

//an impulse has no model of its own and stands as a 4x12
static enum GxCabShape shape_of(int cab) {
  return cab == GX_CAB_COUNT ? GX_CAB_SLANT : gx_cab_shape(cab);
}

static PModel *current_cab(void) {
  int cab = atomic_load(&shown_cab);
  return cab < 0 ? NULL : &cab_models[shape_of(cab)];
}

static _Atomic float values[GX_KNOB_COUNT];
static atomic_bool enabled[GX_KNOB_COUNT];

void gx_window_show_knob(enum GxKnobName knob, float position, float value) {
  atomic_store(&positions[knob], position);
  atomic_store(&values[knob], value);
  atomic_fetch_add(&changes, 1);
}

void gx_window_enable_knob(enum GxKnobName knob, bool on) {
  atomic_store(&enabled[knob], on);
  atomic_fetch_add(&changes, 1);
}

void gx_amp_scene_turn_knob(int knob, float position) {
  atomic_store(&positions[knob], position);
}

float gx_amp_scene_knob_value(int knob) { return atomic_load(&values[knob]); }

bool gx_amp_scene_knob_enabled(int knob) {
  return atomic_load(&enabled[knob]);
}

//a head and the pedals
enum { UNITS_MAX = GX_PEDALS + 1 };

static int shown_units(Amp *units[]);
static bool moving;

static bool is_enabled(const Knob *knob) {
  return knob->name < 0 || atomic_load(&enabled[knob->name]);
}

float gx_amp_scene_knob_position(int knob) {
  return atomic_load(&positions[knob]);
}

static void create_shader(void) {
  PVertexAtrributes attributes;
  ZERO(attributes);
  attributes.has_attributes = true;
  attributes.position = true;
  attributes.color = true;
  attributes.normal = true;
  attributes.uv = true;
  VkPipelineVertexInputStateCreateInfo vertex_input =
      pe_vk_pipeline_get_default_vertex_input(&attributes);

  PCreateShaderInfo info;
  ZERO(info);
  info.out_shader = &shader;
  info.vertex_path = file_pbr_vert_spv;
  info.fragment_path = file_pbr_shadow_frag_spv;
  info.layout = pe_vk_pipeline_layout_pbr_shadow;
  info.vertex_input = &vertex_input;
  pe_vk_create_shader(&info);
}

static const char *art_path(const char *directory, const char *name) {
  static char path[1024];
  snprintf(path, sizeof(path), "%s/%s", directory, name);
  if (access(path, R_OK) != 0) {
    fprintf(stderr, "pengine window: can not read %s\n", path);
    return NULL;
  }
  return path;
}

static bool load_model(PModel *model, const char *directory, const char *name) {
  const char *path = art_path(directory, name);
  if (!path)
    return false;
  ZERO(*model);
  pe_vk_load_model(model, path);
  model->shader = shader;
  if (model->parts.count == 0)
    fprintf(stderr, "gx_window: no model of several materials in %s\n", path);
  return model->parts.count > 0;
}

//the amps share models: a file is loaded once and instanced after that
static bool place_model(PModel *model, const char *directory,
                        const char *name) {
  static struct {
    char name[64];
    PModel model;
  } sources[2 * GX_AMP_COUNT + GX_PEDALS + 8]; //and a knob and the cables
  static int source_count;

  for (int i = 0; i < source_count; i++)
    if (strcmp(sources[i].name, name) == 0) {
      pe_vk_model_instance(model, &sources[i].model);
      return true;
    }

  if (!load_model(&sources[source_count].model, directory, name))
    return false;
  snprintf(sources[source_count].name, sizeof(sources->name), "%s", name);
  pe_vk_model_instance(model, &sources[source_count++].model);
  return true;
}

static bool load_amp(Amp *amp, const char *directory, const char *key) {
  char layout_name[64];
  snprintf(layout_name, sizeof(layout_name), "studio3d_%s.layout", key);
  const char *path = art_path(directory, layout_name);
  FILE *layout = path ? fopen(path, "r") : NULL;
  if (!layout)
    return false;

  char head_file[64], knob_file[64], name[32], label[32];
  vec3 position;
  float scale;
  bool ok = fscanf(layout, "%63s %63s", head_file, knob_file) == 2 &&
            place_model(&amp->head, directory, head_file);

  amp->knob_count = 0;
  while (ok && amp->knob_count < KNOBS_MAX &&
         fscanf(layout, "%31s %31s %f %f %f %f", name, label, &position[0],
                &position[1], &position[2], &scale) == 6) {
    Knob *knob = &amp->knobs[amp->knob_count++];
    ok = place_model(&knob->model, directory, knob_file);
    glm_vec3_copy(position, knob->position);
    knob->scale = scale;
    snprintf(knob->label, sizeof(knob->label), "%s", label);
    knob->name = -1;
    for (int i = 0; i < GX_KNOB_COUNT; i++)
      if (strcmp(name, knob_names[i]) == 0)
        knob->name = i;
  }
  fclose(layout);
  return ok && amp->knob_count > 0;
}

static void knob_matrix(const Knob *knob, mat4 out) {
  float value =
      knob->name < 0 ? 0.5f : gx_amp_scene_knob_position(knob->name);
  float angle = -(KNOB_START_DEGREES + KNOB_SWEEP_DEGREES * value);
  glm_translate_make(out, (float *)knob->position);
  glm_rotate(out, glm_rad(angle), (vec3){0, -1, 0});
  glm_scale_uni(out, knob->scale);
}

static enum GxCabShape standing_shape(void) {
  int cab = atomic_load(&shown_cab);
  return cab < 0 ? GX_CAB_SLANT : shape_of(cab);
}

static float floor_height(void) {
  return floors[standing_shape()] + cab_lifts[standing_shape()];
}

static void cab_matrix(mat4 out) {
  glm_translate_make(out, (vec3){0, cab_forward[standing_shape()],
                                 cab_lifts[standing_shape()]});
}

static void rug_matrix(mat4 out) {
  glm_translate_make(out, (vec3){0, 0, floor_height()});
}

static void board_matrix(mat4 out) {
  glm_translate_make(out, (vec3){BOARD_X, BOARD_Y, floor_height() + BOARD_RISE});
  glm_rotate(out, glm_rad(BOARD_SLOPE_DEGREES - 90), (vec3){1, 0, 0});
  glm_scale_uni(out, BOARD_SCALE);
}

static float column_x(float column) {
  return (column - (BOARD_COLUMNS - 1) / 2.0f) * BOARD_SLOT;
}

static float slot_x(int slot) { return column_x(slot % BOARD_COLUMNS); }

//up, as the pedals see it
static float slot_z(int slot) {
  return (slot < BOARD_COLUMNS ? BOARD_ROW : -BOARD_ROW) / 2;
}

//cable 0 leads in, the last one out, and the others join a pedal to the one
//before it. The one that starts the lower row comes all the way back
static void cable_matrix(int cable, int count, mat4 out) {
  vec3 place = {0, 0, 0};
  if (cable == 0) {
    place[0] = slot_x(0) - PEDAL_HALF;
    place[2] = slot_z(0);
  } else if (cable == BOARD_SLOTS) {
    place[0] = slot_x(count - 1) + PEDAL_HALF;
    place[2] = slot_z(count - 1);
  } else if (cable != BOARD_COLUMNS) {
    place[0] = column_x(cable % BOARD_COLUMNS - 0.5f);
    place[2] = slot_z(cable);
  }
  board_matrix(out);
  glm_translate(out, place);
}

static bool has_cable(int cable, int count) {
  return count > 0 && (cable < count || cable == BOARD_SLOTS);
}

static int pedal_of(const Amp *unit) {
  for (int i = 0; i < GX_PEDALS; i++)
    if (unit == &pedals[i])
      return i;
  return -1;
}

int gx_amp_scene_board(int *out) {
  int count = atomic_load(&placed_count);
  for (int i = 0; i < count; i++)
    out[i] = atomic_load(&placed[i]);
  return count;
}

void gx_amp_scene_arrange(const int *order, int count) {
  for (int i = 0; i < count; i++)
    atomic_store(&placed[i], order[i]);
  atomic_store(&placed_count, count);
  gx_amp_scene_changed();
}

void gx_window_show_board(const int *order, int count) {
  gx_amp_scene_arrange(order, count);
}

const char *gx_amp_scene_pedal_name(int pedal) {
  return pedal_kinds[pedal].name;
}

static int slot_of(int pedal) {
  int order[GX_PEDALS];
  int count = gx_amp_scene_board(order);
  for (int i = 0; i < count; i++)
    if (order[i] == pedal)
      return i;
  return -1;
}

//only the pedal view works the pedals, and only the others the head
static bool in_reach(const Amp *unit) {
  return (pedal_of(unit) >= 0) == (gx_view() == GX_VIEW_PEDALS);
}

//where a head stands, as exported, or a pedal, in its slot of the board
static void unit_matrix(const Amp *unit, mat4 out) {
  int pedal = pedal_of(unit);
  int slot = pedal < 0 ? -1 : slot_of(pedal);
  if (slot < 0) {
    glm_mat4_identity(out);
    return;
  }
  board_matrix(out);
  glm_translate(out, (vec3){slot_x(slot), 0, slot_z(slot)});
  vec3 middle;
  glm_vec3_add((float *)unit->knobs[0].position, (float *)pedal_middle, middle);
  glm_vec3_negate(middle);
  glm_translate(out, middle);
}

//a point of a unit, in the world
static void unit_point(const Amp *unit, const vec3 local, vec3 out) {
  mat4 matrix;
  unit_matrix(unit, matrix);
  glm_mat4_mulv3(matrix, (float *)local, 1, out);
}

static void window_point(mat4 view_projection, const vec3 world, vec2 out) {
  vec4 clip;
  glm_mat4_mulv(view_projection, (vec4){world[0], world[1], world[2], 1}, clip);
  out[0] = (clip[0] / clip[3] + 1) / 2 * pe_window_width;
  out[1] = (clip[1] / clip[3] + 1) / 2 * pe_window_height;
}

void gx_amp_scene_point(const float *world, float *out) {
  mat4 view, projection, view_projection;
  gx_camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);
  window_point(view_projection, world, out);
}

int gx_amp_scene_slot_at(float x, float y) {
  for (int i = 0; i < BOARD_SLOTS; i++) {
    mat4 matrix;
    vec3 middle, next, below;
    board_matrix(matrix);
    glm_mat4_mulv3(matrix, (vec3){slot_x(i), 0, slot_z(i)}, 1, middle);
    glm_mat4_mulv3(matrix, (vec3){slot_x(i) + BOARD_SLOT, 0, slot_z(i)}, 1,
                   next);
    glm_mat4_mulv3(matrix, (vec3){slot_x(i), 0, slot_z(i) - BOARD_ROW}, 1,
                   below);
    float centre[2], beside[2], under[2];
    gx_amp_scene_point(middle, centre);
    gx_amp_scene_point(next, beside);
    gx_amp_scene_point(below, under);
    if (fabsf(x - centre[0]) <= (beside[0] - centre[0]) / 2 &&
        fabsf(y - centre[1]) <= (under[1] - centre[1]) / 2)
      return i;
  }
  return -1;
}

int gx_amp_scene_knob_at(float x, float y) {
  mat4 view, projection, view_projection;
  gx_camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  Amp *units[UNITS_MAX];
  int count = shown_units(units);
  for (int unit = 0; unit < count; unit++) {
  const Amp *amp = units[unit];
  if (!in_reach(amp))
    continue;
  for (int i = 0; i < amp->knob_count; i++) {
    const Knob *knob = &amp->knobs[i];
    if (knob->name < 0)
      continue;

    vec3 side;
    glm_vec3_copy((float *)knob->position, side);
    side[0] += KNOB_RADIUS * knob->scale;

    vec3 world;
    vec2 centre, edge;
    unit_point(amp, knob->position, world);
    window_point(view_projection, world, centre);
    unit_point(amp, side, world);
    window_point(view_projection, world, edge);
    if (glm_vec2_distance((vec2){x, y}, centre) <=
        glm_vec2_distance(edge, centre))
      return knob->name;
  }
  }
  return gx_top_bar_knob_at(x, y);
}

static void draw_model(PModel *model, mat4 matrix, mat4 view, mat4 projection,
                       const PEnvironment *environment, VkCommandBuffer command,
                       uint32_t image_index) {
  PUniformBufferObject *ubo = &model->uniform_buffer_object;
  glm_mat4_copy(matrix, ubo->model);
  glm_mat4_copy(view, ubo->view);
  glm_mat4_copy(projection, ubo->projection);
  pe_vk_send_uniform_buffer(model, image_index);

  PDrawModelCommand draw;
  ZERO(draw);
  draw.model = model;
  draw.layout = pe_vk_pipeline_layout_pbr_shadow;
  draw.environment = environment->set;
  draw.shadow = shadow.set;
  draw.command_buffer = command;
  draw.image_index = image_index;
  pe_vk_draw_model(&draw);
}

static void draw_pedal_faces(void);

static void draw_labels(PRenderTarget *target, mat4 view_projection,
                        VkCommandBuffer command, uint32_t image_index) {
  vec3 dark_ink = {0.006f, 0.005f, 0.004f}, faded_dark = {0.09f, 0.065f, 0.025f};
  vec3 light_ink = {0.8f, 0.76f, 0.69f}, faded_light = {0.14f, 0.14f, 0.15f};
  bool dark_plate = gx_amp_has_dark_plate(atomic_load(&shown_amp));
  vec3 faded_paint = {0.36f, 0.34f, 0.3f};
  int turning = gx_knob_input_turning();
  bool on_pedals = gx_view() == GX_VIEW_PEDALS;
  pe_text_begin(command, target, image_index);
  PFontsFont *flat_font = pfonts_use_font(name_font);
  Amp *units[UNITS_MAX];
  int count = shown_units(units);
  //names wait for the camera to arrive, where their size is known
  for (int unit = 0; unit < count && !moving; unit++) {
    const Amp *amp = units[unit];
    //pedals are painted dark
    bool pedal = pedal_of(amp) >= 0;
    bool light = pedal || dark_plate;
    int named = in_reach(amp) ? amp->knob_count : 0;
    for (int i = 0; i < named; i++) {
      vec3 raised, anchor;
      glm_vec3_add((float *)amp->knobs[i].position, (vec3){0, 0, LABEL_RISE}, raised);
      unit_point(amp, raised, anchor);
      vec2 point;
      window_point(view_projection, anchor, point);

      const Knob *knob = &amp->knobs[i];
      char value[16];
      const char *text = knob->label;
      if (knob->name >= 0 && knob->name == turning) {
        snprintf(value, sizeof(value), "%.2f", atomic_load(&values[turning]));
        text = value;
      }
      float *ink = is_enabled(knob) ? (light ? light_ink : dark_ink)
                                    : (pedal ? faded_paint
                                      : light ? faded_light : faded_dark);
      pe_text_draw(text, ink,
                   point[0] - pe_text_width(text) / 2, point[1]);
    }
  }
  draw_pedal_faces();
  if (!on_pedals && !moving)
    gx_faceplate_draw(dark_plate ? light_ink : dark_ink,
                      dark_plate ? faded_light : faded_dark);
  pfonts_use_font(flat_font);
  gx_pedal_panel_draw();
  gx_options_draw();
  gx_file_list_draw();
  gx_amp_selector_draw(atomic_load(&shown_amp), atomic_load(&shown_cab));
  gx_top_bar_draw();
  gx_rig_bar_draw();
  pe_text_end();
}

//a glyph is rasterized at the size it is drawn at, so another size needs the
//font loaded again
static void load_fonts(int flat, int names) {
  pe_text_shutdown();
  pfonts_close_font(name_font);
  name_font = NULL;
  if (!pe_text_init(label_font, flat) ||
      !(name_font = pfonts_open_font(label_font, names)))
    fprintf(stderr, "pengine window: no text without %s\n", label_font);
  ui_pixels = flat;
  label_pixels = names;
}

void gx_amp_scene_update(void) {
  if (!loaded)
    return;

  int cab = atomic_load(&shown_cab);
  if (cab >= 0)
    gx_cab_materials_apply(&cab_models[shape_of(cab)], shape_of(cab),
                           atomic_load(&cab_color), atomic_load(&cab_covering),
                           atomic_load(&cab_cloth));

  vec3 board_centre = {BOARD_X, BOARD_Y, floor_height() + BOARD_RISE};
  moving = gx_camera_update(board_centre);
  if (moving) {
    gx_amp_scene_changed();
    if (name_font)
      return;
  }

  mat4 view, projection, view_projection;
  gx_camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  const Amp *named = gx_view() == GX_VIEW_PEDALS && atomic_load(&placed_count)
                         ? &pedals[atomic_load(&placed[0])]
                         : current_amp();
  const Knob *first = &named->knobs[0];
  vec3 top, bottom_world, top_world;
  glm_vec3_add((float *)first->position, (vec3){0, 0, LABEL_HEIGHT}, top);
  unit_point(named, first->position, bottom_world);
  unit_point(named, top, top_world);
  vec2 low, high;
  window_point(view_projection, bottom_world, low);
  window_point(view_projection, top_world, high);

  int pixels = (int)lroundf(low[1] - high[1]);
  int flat = (int)lroundf(UI_TEXT * gx_unit());
  if (pixels >= 1 && flat >= 1 &&
      (pixels != label_pixels || flat != ui_pixels))
    load_fonts(flat, pixels);

  //pengine syncs the atlas of the font in use, which is the flat one
  PFontsFont *flat_font = pfonts_use_font(name_font);
  pfonts_vulkan_sync_atlas();
  pfonts_use_font(flat_font);
}

//the head, then the pedals of the board
static int shown_units(Amp *units[]) {
  int order[GX_PEDALS];
  int count = gx_amp_scene_board(order);
  units[0] = current_amp();
  for (int i = 0; i < count; i++)
    units[i + 1] = &pedals[order[i]];
  return count + 1;
}

static void draw_unit(Amp *unit, mat4 place, const PEnvironment *environment,
                      mat4 view, mat4 projection, VkCommandBuffer command,
                      uint32_t image_index) {
  mat4 matrix;
  draw_model(&unit->head, place, view, projection, environment, command,
             image_index);
  for (int i = 0; i < unit->knob_count; i++) {
    Knob *knob = &unit->knobs[i];
    knob_matrix(knob, matrix);
    glm_mat4_mul(place, matrix, matrix);
    draw_model(&knob->model, matrix, view, projection,
               is_enabled(knob) ? environment : &dim_lights, command,
               image_index);
  }
}

//facing the camera at a distance from it, over a point of the window. a size of
//one covers a pixel there for each unit of the model
static void before_camera(mat4 view, mat4 projection, const float *point,
                          float distance, mat4 out, float *pixel) {
  float x = 2 * point[0] / pe_window_width - 1;
  float y = 2 * point[1] / pe_window_height - 1;
  glm_mat4_inv(view, out);
  glm_translate(out, (vec3){x * distance / projection[0][0],
                            y * distance / projection[1][1], -distance});
  *pixel = 2 * distance / fabsf(projection[1][1]) / pe_window_height;
}

static void draw_thumb(Amp *thumb, const float *point, float height,
                       float distance, const PEnvironment *environment,
                       mat4 view, mat4 projection, VkCommandBuffer command,
                       uint32_t image_index) {
  mat4 place;
  float pixel;
  before_camera(view, projection, point, distance, place, &pixel);
  glm_rotate(place, glm_rad(-90 - THUMB_LEAN_DEGREES), (vec3){1, 0, 0});
  glm_scale_uni(place, height * pixel / PEDAL_HEIGHT);
  vec3 middle;
  glm_vec3_add(thumb->knobs[0].position, (float *)pedal_middle, middle);
  glm_vec3_negate(middle);
  glm_translate(place, middle);
  draw_unit(thumb, place, environment, view, projection, command, image_index);
}

static void draw_shelf(mat4 view, mat4 projection, VkCommandBuffer command,
                       uint32_t image_index) {
  float rect[4], point[2], height, pixel;
  if (gx_pedal_panel_shelf(rect)) {
    mat4 place;
    float middle[2] = {rect[0] + rect[2] / 2, rect[1] + rect[3] / 2};
    before_camera(view, projection, middle, TRAY_DISTANCE, place, &pixel);
    glm_rotate(place, glm_rad(-90), (vec3){1, 0, 0});
    glm_scale(place, (vec3){rect[2] * pixel, 1, rect[3] * pixel});
    draw_model(&tray, place, view, projection, &lights, command, image_index);
    for (int i = 0; i < GX_PEDALS; i++) {
      gx_pedal_panel_place(i, point, &height);
      draw_thumb(&shelved[i], point, height, THUMB_DISTANCE,
                 slot_of(i) < 0 ? &lights : &dim_lights, view, projection,
                 command, image_index);
    }
  }
  int held = gx_pedal_panel_held(point);
  if (held >= 0) {
    gx_pedal_panel_place(held, (float[2]){0}, &height);
    draw_thumb(&carried[held], point, height * CARRIED_GROWTH,
               CARRIED_DISTANCE, &lights, view,
               projection, command, image_index);
  }
}

//a place on a pedal in the window, and how big a radius of it is there
static float pedal_place(int pedal, const float *offset, float radius,
                         float *centre) {
  float world[3], side[3], edge[2];
  glm_vec3_add(pedals[pedal].knobs[0].position, (float *)offset, world);
  glm_vec3_add(world, (vec3){radius, 0, 0}, side);
  vec3 placed;
  unit_point(&pedals[pedal], world, placed);
  gx_amp_scene_point(placed, centre);
  unit_point(&pedals[pedal], side, placed);
  gx_amp_scene_point(placed, edge);
  return edge[0] - centre[0];
}

//the lamp and the name, with the name font in use
static void draw_pedal_faces(void) {
  static const float lit[3] = {1.0f, 0.05f, 0.02f};
  static const float unlit[3] = {0.03f, 0.008f, 0.008f};
  vec3 ink = {0.8f, 0.76f, 0.69f};
  int order[GX_PEDALS];
  int count = gx_amp_scene_board(order);
  for (int slot = 0; slot < count; slot++) {
    int i = order[slot];
    float centre[2];
    float radius = pedal_place(i, pedal_lamp, PEDAL_LAMP_RADIUS, centre);
    bool on = is_enabled(&pedals[i].knobs[0]);
    gx_dot(on ? lit : unlit, centre[0], centre[1], radius);
    if (gx_view() != GX_VIEW_PEDALS || moving)
      continue;
    pedal_place(i, pedal_title, 0, centre);
    pe_text_draw(pedal_kinds[i].name, ink,
                 centre[0] - pe_text_width(pedal_kinds[i].name) / 2, centre[1]);
  }
}

bool gx_amp_scene_pedal_click(const GxWindowHost *host, float x, float y) {
  if (gx_view() != GX_VIEW_PEDALS)
    return false;

  int order[GX_PEDALS];
  int count = gx_amp_scene_board(order);
  for (int slot = 0; slot < count; slot++) {
    int i = order[slot];
    float centre[2];
    float radius = pedal_place(i, footswitch, FOOTSWITCH_RADIUS, centre);
    if (glm_vec2_distance((vec2){x, y}, centre) <= radius) {
      host->toggle(host->context, pedals[i].knobs[0].name);
      return true;
    }
  }
  return false;
}

static void draw_amp(PRenderTarget *target, VkCommandBuffer *command,
                     uint32_t image_index) {
  mat4 view, projection, matrix;
  gx_camera_matrices(target->extent.width, target->extent.height, view,
                  projection);

  cab_matrix(matrix);
  PModel *cab = current_cab();
  if (cab)
    draw_model(cab, matrix, view, projection, &lights, *command, image_index);
  rug_matrix(matrix);
  draw_model(&rug, matrix, view, projection, &lights, *command, image_index);
  board_matrix(matrix);
  draw_model(&board, matrix, view, projection, &lights, *command,
             image_index);
  int pedal_count = atomic_load(&placed_count);
  for (int i = 0; i < CABLES; i++) {
    if (!has_cable(i, pedal_count))
      continue;
    cable_matrix(i, pedal_count, matrix);
    draw_model(&cables[i], matrix, view, projection, &lights, *command,
               image_index);
  }
  Amp *units[UNITS_MAX];
  int count = shown_units(units);
  for (int i = 0; i < count; i++) {
    mat4 place;
    unit_matrix(units[i], place);
    draw_unit(units[i], place, &lights, view, projection, *command,
              image_index);
  }
  draw_shelf(view, projection, *command, image_index);

  mat4 view_projection;
  glm_mat4_mul(projection, view, view_projection);
  draw_labels(target, view_projection, *command, image_index);
}

static void draw_depth(PShadowMap *map, VkCommandBuffer command) {
  Amp *units[UNITS_MAX];
  int count = shown_units(units);
  PModel *cab = current_cab();
  mat4 matrix;

  pe_shadow_map_begin(map, command);
  cab_matrix(matrix);
  if (cab)
    pe_shadow_map_draw(map, command, cab, matrix);
  rug_matrix(matrix);
  pe_shadow_map_draw(map, command, &rug, matrix);
  board_matrix(matrix);
  pe_shadow_map_draw(map, command, &board, matrix);
  int pedal_count = atomic_load(&placed_count);
  for (int i = 0; i < CABLES; i++) {
    if (!has_cable(i, pedal_count))
      continue;
    cable_matrix(i, pedal_count, matrix);
    pe_shadow_map_draw(map, command, &cables[i], matrix);
  }
  for (int unit = 0; unit < count; unit++) {
    mat4 place;
    unit_matrix(units[unit], place);
    pe_shadow_map_draw(map, command, &units[unit]->head, place);
    for (int i = 0; i < units[unit]->knob_count; i++) {
      knob_matrix(&units[unit]->knobs[i], matrix);
      glm_mat4_mul(place, matrix, matrix);
      pe_shadow_map_draw(map, command, &units[unit]->knobs[i].model, matrix);
    }
  }
  pe_shadow_map_end(command);
}

//the occlusion looks along with the camera
static void follow_camera(const PRenderTarget *target) {
  static mat4 seen;
  mat4 view, projection, view_projection;
  gx_camera_matrices(target->extent.width, target->extent.height, view,
                     projection);
  glm_mat4_mul(projection, view, view_projection);
  if (memcmp(seen, view_projection, sizeof(seen)) == 0)
    return;
  glm_mat4_copy(view_projection, seen);
  pe_shadow_map_look(&shadow, &view_depth, view_projection);
}

static void cast_shadows(PRenderTarget *target, VkCommandBuffer *command,
                         uint32_t image_index) {
  follow_camera(target);
  draw_depth(&shadow, *command);
  draw_depth(&view_depth, *command);
}

bool gx_amp_scene_load(const char *art_directory) {
  const char *path = art_path(art_directory, "studio3d_lights.hdr");
  if (!path || !pe_environment_load(&lights, path, EXPOSURE, SUN_INTENSITY) ||
      !pe_environment_load(&dim_lights, path, DIM_EXPOSURE, SUN_INTENSITY))
    return false;

  snprintf(label_font, sizeof(label_font), "%s/studio3d_label.ttf",
           art_directory);
  label_pixels = 0;

  pe_shadow_map_create(&shadow, SHADOW_SIZE);
  pe_shadow_map_aim(&shadow, lights.block.sun_direction, rig_centre,
                    AMP_RADIUS);
  pe_shadow_map_create(&view_depth, DEPTH_SIZE);
  pe_shadow_map_occlude(&shadow, &view_depth, OCCLUSION_RADIUS);
  create_shader();
  if (!gx_cab_materials_load(art_directory))
    return false;

  for (int i = 0; i < GX_AMP_COUNT; i++)
    if (!load_amp(&amps[i], art_directory, gx_amp_key(i)))
      return false;
  for (int i = 0; i < GX_PEDALS; i++)
    if (!load_amp(&pedals[i], art_directory, pedal_kinds[i].key) ||
        !load_amp(&shelved[i], art_directory, pedal_kinds[i].key) ||
        !load_amp(&carried[i], art_directory, pedal_kinds[i].key))
      return false;
  if (!load_model(&board, art_directory, "studio3d_board.glb") ||
      !load_model(&rug, art_directory, "studio3d_rug.glb") ||
      !load_model(&tray, art_directory, "studio3d_shelf.glb"))
    return false;
  for (int i = 0; i < CABLES; i++)
    if (!place_model(&cables[i], art_directory,
                     i == 0        ? "studio3d_cable_left.glb"
                     : i == BOARD_SLOTS ? "studio3d_cable_right.glb"
                    : i == BOARD_COLUMNS ? "studio3d_cable_return.glb"
                                   : "studio3d_cable_patch.glb"))
      return false;
  for (int i = 0; i < GX_CAB_SHAPES; i++)
    if (!load_model(&cab_models[i], art_directory, gx_cab_shape_file(i)))
      return false;
  loaded = true;

  pe_vk_draw_shadows = &cast_shadows;
  pe_vk_draw_scene = &draw_amp;
  return true;
}
