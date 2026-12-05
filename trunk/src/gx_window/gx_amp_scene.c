#include "gx_amp_scene.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <cglm/clipspace/persp_rh_zo.h>
#include <cglm/clipspace/view_rh_zo.h>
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
#include "gx_rig_bar.h"
#include "gx_top_bar.h"
#include "gx_knob_input.h"
#include "gx_window.h"

enum { KNOBS_MAX = 8, SHADOW_SIZE = 4096, DEPTH_SIZE = 2048 };

//how far a surface hides its neighbours from the light around
#define OCCLUSION_RADIUS 0.5f

#define KNOB_START_DEGREES 135.0f
#define KNOB_SWEEP_DEGREES 270.0f
#define FIELD_OF_VIEW_DEGREES 22.0f
//how far down the camera looks, which shows the tops and the slant
#define CAMERA_PITCH_DEGREES 8.0f
#define FRAMING_MARGIN 1.02f
#define EXPOSURE 1.1f
#define DIM_EXPOSURE 0.25f
#define SUN_INTENSITY 3.5f

//what each view frames. selector_room is how much taller than that the view
//is, and lift how far up in it the amp sits, both to clear the flat controls
static const struct Framing {
  float width, height;
  vec3 centre;
  float selector_room, lift;
} framings[GX_VIEWS] = {
    [GX_VIEW_HEAD] = {10.4f, 4.1f, {4.8f, -0.4f, -2.0f}, 1.5f, 0.06f},
    [GX_VIEW_RIG] = {10.4f, 12.9f, {4.8f, -0.4f, -6.45f}, 1.22f, 0.04f},
    [GX_VIEW_PEDALS] = {6.4f, 5.2f, {5.0f, -0.4f, -6.45f}, 1.35f, 0},
};

//the middle of the rig, which the shadows cover
static vec3 rig_centre = {4.8f, -0.4f, -6.45f};
#define AMP_RADIUS 8.8f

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
enum { PEDALS = 2 };
static Amp pedals[PEDALS];
static const struct {
  const char *key;
  const char *name;
} pedal_kinds[PEDALS] = {{"pedal_od", "OVERDRIVE"},
                         {"pedal_dist", "DISTORTION"}};
//from the first knob of a pedal, as PEDAL_KNOBS and build_pedal() place them
static const float footswitch[3] = {0.52f, -0.34f, -2.6f};
static const float pedal_lamp[3] = {1.13f, -0.08f, -2.6f};
static const float pedal_title[3] = {0.52f, 0, -3.38f};
#define FOOTSWITCH_RADIUS 0.4f
#define PEDAL_LAMP_RADIUS 0.09f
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

//none in the pedal view; the head view only shows its top
static PModel *current_cab(void) {
  int cab = gx_view() != GX_VIEW_PEDALS ? atomic_load(&shown_cab) : -1;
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

static int shown_units(Amp *units[]);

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
  } sources[2 * GX_AMP_COUNT + PEDALS + 1]; //the pedals share one knob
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

//the models are right handed and Z up, unlike pengine's own camera, so the
//window looks through matrices of its own
static void camera_matrices(float width, float window_height, mat4 view,
                            mat4 projection) {
  const struct Framing *framing = &framings[gx_view()];
  float aspect = width / window_height;
  float half_tangent = tanf(glm_rad(FIELD_OF_VIEW_DEGREES) / 2);
  float height = fmaxf(framing->height * framing->selector_room,
                       framing->width / aspect) *
                 FRAMING_MARGIN;
  float distance = height / 2 / half_tangent;

  vec3 target = {framing->centre[0], framing->centre[1],
                 framing->centre[2] - framing->lift * height};
  float pitch = glm_rad(CAMERA_PITCH_DEGREES);
  vec3 eye = {target[0], target[1] - distance * cosf(pitch),
              target[2] + distance * sinf(pitch)};
  glm_lookat_rh_zo(eye, target, (vec3){0, 0, 1}, view);
  glm_perspective_rh_zo(glm_rad(FIELD_OF_VIEW_DEGREES), aspect, 0.1f,
                        distance * 3, projection);
  projection[1][1] *= -1;
}

static void window_point(mat4 view_projection, const vec3 world, vec2 out) {
  vec4 clip;
  glm_mat4_mulv(view_projection, (vec4){world[0], world[1], world[2], 1}, clip);
  out[0] = (clip[0] / clip[3] + 1) / 2 * pe_window_width;
  out[1] = (clip[1] / clip[3] + 1) / 2 * pe_window_height;
}

void gx_amp_scene_point(const float *world, float *out) {
  mat4 view, projection, view_projection;
  camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);
  window_point(view_projection, world, out);
}

int gx_amp_scene_knob_at(float x, float y) {
  mat4 view, projection, view_projection;
  camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  Amp *units[PEDALS];
  int count = shown_units(units);
  for (int unit = 0; unit < count; unit++) {
  const Amp *amp = units[unit];
  for (int i = 0; i < amp->knob_count; i++) {
    const Knob *knob = &amp->knobs[i];
    if (knob->name < 0)
      continue;

    vec3 side;
    glm_vec3_copy((float *)knob->position, side);
    side[0] += KNOB_RADIUS * knob->scale;

    vec2 centre, edge;
    window_point(view_projection, knob->position, centre);
    window_point(view_projection, side, edge);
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
  Amp *units[PEDALS];
  int count = shown_units(units);
  for (int unit = 0; unit < count; unit++) {
    const Amp *amp = units[unit];
    //pedals are painted dark
    bool light = on_pedals || dark_plate;
    for (int i = 0; i < amp->knob_count; i++) {
      vec3 anchor;
      glm_vec3_add((float *)amp->knobs[i].position, (vec3){0, 0, LABEL_RISE}, anchor);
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
                                    : (on_pedals ? faded_paint
                                      : light ? faded_light : faded_dark);
      pe_text_draw(text, ink,
                   point[0] - pe_text_width(text) / 2, point[1]);
    }
  }
  draw_pedal_faces();
  if (!on_pedals)
    gx_faceplate_draw(dark_plate ? light_ink : dark_ink,
                      dark_plate ? faded_light : faded_dark);
  pfonts_use_font(flat_font);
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

  mat4 view, projection, view_projection;
  camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  vec3 top;
  Amp *units[PEDALS];
  shown_units(units);
  const Knob *first = &units[0]->knobs[0];
  glm_vec3_add((float *)first->position, (vec3){0, 0, LABEL_HEIGHT}, top);
  vec2 low, high;
  window_point(view_projection, first->position, low);
  window_point(view_projection, top, high);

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

//the head, or the pedals in their view
static int shown_units(Amp *units[]) {
  if (gx_view() != GX_VIEW_PEDALS) {
    units[0] = current_amp();
    return 1;
  }
  for (int i = 0; i < PEDALS; i++)
    units[i] = &pedals[i];
  return PEDALS;
}

static void draw_unit(Amp *unit, mat4 view, mat4 projection,
                      VkCommandBuffer command, uint32_t image_index) {
  mat4 matrix;
  glm_mat4_identity(matrix);
  draw_model(&unit->head, matrix, view, projection, &lights, command,
             image_index);
  for (int i = 0; i < unit->knob_count; i++) {
    Knob *knob = &unit->knobs[i];
    knob_matrix(knob, matrix);
    draw_model(&knob->model, matrix, view, projection,
               is_enabled(knob) ? &lights : &dim_lights, command, image_index);
  }
}

//a place on a pedal in the window, and how big a radius of it is there
static float pedal_place(int pedal, const float *offset, float radius,
                         float *centre) {
  float world[3], side[3], edge[2];
  glm_vec3_add(pedals[pedal].knobs[0].position, (float *)offset, world);
  glm_vec3_add(world, (vec3){radius, 0, 0}, side);
  gx_amp_scene_point(world, centre);
  gx_amp_scene_point(side, edge);
  return edge[0] - centre[0];
}

//the lamp and the name, with the name font in use
static void draw_pedal_faces(void) {
  static const float lit[3] = {1.0f, 0.05f, 0.02f};
  static const float unlit[3] = {0.03f, 0.008f, 0.008f};
  vec3 ink = {0.8f, 0.76f, 0.69f};
  if (gx_view() != GX_VIEW_PEDALS)
    return;

  for (int i = 0; i < PEDALS; i++) {
    float centre[2];
    float radius = pedal_place(i, pedal_lamp, PEDAL_LAMP_RADIUS, centre);
    bool on = is_enabled(&pedals[i].knobs[0]);
    gx_dot(on ? lit : unlit, centre[0], centre[1], radius);
    pedal_place(i, pedal_title, 0, centre);
    pe_text_draw(pedal_kinds[i].name, ink,
                 centre[0] - pe_text_width(pedal_kinds[i].name) / 2, centre[1]);
  }
}

bool gx_amp_scene_pedal_click(const GxWindowHost *host, float x, float y) {
  if (gx_view() != GX_VIEW_PEDALS)
    return false;

  for (int i = 0; i < PEDALS; i++) {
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
  camera_matrices(target->extent.width, target->extent.height, view,
                  projection);

  glm_mat4_identity(matrix);
  PModel *cab = current_cab();
  if (cab)
    draw_model(cab, matrix, view, projection, &lights, *command, image_index);
  Amp *units[PEDALS];
  int count = shown_units(units);
  for (int i = 0; i < count; i++)
    draw_unit(units[i], view, projection, *command, image_index);

  mat4 view_projection;
  glm_mat4_mul(projection, view, view_projection);
  draw_labels(target, view_projection, *command, image_index);
}

static void draw_depth(PShadowMap *map, VkCommandBuffer command) {
  Amp *units[PEDALS];
  int count = shown_units(units);
  PModel *cab = current_cab();
  mat4 matrix;

  pe_shadow_map_begin(map, command);
  glm_mat4_identity(matrix);
  if (cab)
    pe_shadow_map_draw(map, command, cab, matrix);
  for (int unit = 0; unit < count; unit++) {
    glm_mat4_identity(matrix);
    pe_shadow_map_draw(map, command, &units[unit]->head, matrix);
    for (int i = 0; i < units[unit]->knob_count; i++) {
      knob_matrix(&units[unit]->knobs[i], matrix);
      pe_shadow_map_draw(map, command, &units[unit]->knobs[i].model, matrix);
    }
  }
  pe_shadow_map_end(command);
}

//the camera moves with the shape of the window and with the view
static void follow_camera(const PRenderTarget *target) {
  static float seen_width, seen_height;
  static int seen_view = -1;
  float width = target->extent.width, height = target->extent.height;
  if (width == seen_width && height == seen_height && gx_view() == seen_view)
    return;
  seen_width = width;
  seen_height = height;
  seen_view = gx_view();

  mat4 view, projection, view_projection;
  camera_matrices(width, height, view, projection);
  glm_mat4_mul(projection, view, view_projection);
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
  for (int i = 0; i < PEDALS; i++)
    if (!load_amp(&pedals[i], art_directory, pedal_kinds[i].key))
      return false;
  for (int i = 0; i < GX_CAB_SHAPES; i++)
    if (!load_model(&cab_models[i], art_directory, gx_cab_shape_file(i)))
      return false;
  loaded = true;

  pe_vk_draw_shadows = &cast_shadows;
  pe_vk_draw_scene = &draw_amp;
  return true;
}
