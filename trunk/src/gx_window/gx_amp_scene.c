#include "gx_amp_scene.h"

#include <ctype.h>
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

#include "gx_window.h"

enum { KNOBS_MAX = 16, SHADOW_SIZE = 2048 };

#define KNOB_START_DEGREES 135.0f
#define KNOB_SWEEP_DEGREES 270.0f
#define FIELD_OF_VIEW_DEGREES 22.0f
#define FRAMING_MARGIN 1.08f
#define EXPOSURE 1.1f
#define SUN_INTENSITY 5.0f

//what the camera and the shadow cover, in the models' units
#define AMP_WIDTH 10.4f
#define AMP_HEIGHT 4.1f
static vec3 amp_centre = {4.8f, -0.4f, -2.0f};
#define AMP_RADIUS 6.0f

//of the exported knob, before the scale of its place
#define KNOB_RADIUS 0.3f

//of a knob's name: how far over the knob its baseline is, and the font's height
#define LABEL_RISE 0.445f
#define LABEL_HEIGHT 0.18f

typedef struct Knob {
  PModel model;
  char label[32];
  vec3 position;
  float scale;
  //which knob of the host this is, or -1 for a name the host does not know
  int name;
} Knob;

static PModel head;
static Knob knobs[KNOBS_MAX];
static int knob_count;
static PShader shader;
static PEnvironment lights;
static PShadowMap shadow;
static char label_font[1024];
static int label_pixels;

static _Atomic float positions[GX_KNOB_COUNT];
static const char *const knob_names[GX_KNOB_COUNT] = {
    "gain", "bass", "mid", "treble", "master", "presence", "depth"};

void gx_window_show_knob(enum GxKnobName knob, float position) {
  atomic_store(&positions[knob], position);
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
  return model->parts.count > 0;
}

static bool load_knobs(const char *directory) {
  static PModel source;
  if (!load_model(&source, directory, "studio3d_knob_rock.glb"))
    return false;

  const char *path = art_path(directory, "studio3d_rock.layout");
  FILE *layout = path ? fopen(path, "r") : NULL;
  if (!layout)
    return false;

  char name[32];
  vec3 position;
  float scale;
  knob_count = 0;
  while (knob_count < KNOBS_MAX &&
         fscanf(layout, "%31s %f %f %f %f", name, &position[0], &position[1],
                &position[2], &scale) == 5) {
    Knob *knob = &knobs[knob_count++];
    pe_vk_model_instance(&knob->model, &source);
    glm_vec3_copy(position, knob->position);
    knob->scale = scale;
    for (size_t i = 0; i <= strlen(name); i++)
      knob->label[i] = toupper((unsigned char)name[i]);
    knob->name = -1;
    for (int i = 0; i < GX_KNOB_COUNT; i++)
      if (strcmp(name, knob_names[i]) == 0)
        knob->name = i;
  }
  fclose(layout);
  return knob_count > 0;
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
  float aspect = width / window_height;
  float half_tangent = tanf(glm_rad(FIELD_OF_VIEW_DEGREES) / 2);
  float height = fmaxf(AMP_HEIGHT, AMP_WIDTH / aspect) * FRAMING_MARGIN;
  float distance = height / 2 / half_tangent;

  vec3 eye = {amp_centre[0], amp_centre[1] - distance, amp_centre[2]};
  glm_lookat_rh_zo(eye, amp_centre, (vec3){0, 0, 1}, view);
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

int gx_amp_scene_knob_at(float x, float y) {
  mat4 view, projection, view_projection;
  camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  for (int i = 0; i < knob_count; i++) {
    const Knob *knob = &knobs[i];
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
  return -1;
}

static void draw_model(PModel *model, mat4 matrix, mat4 view, mat4 projection,
                       VkCommandBuffer command, uint32_t image_index) {
  PUniformBufferObject *ubo = &model->uniform_buffer_object;
  glm_mat4_copy(matrix, ubo->model);
  glm_mat4_copy(view, ubo->view);
  glm_mat4_copy(projection, ubo->projection);
  pe_vk_send_uniform_buffer(model, image_index);

  PDrawModelCommand draw;
  ZERO(draw);
  draw.model = model;
  draw.layout = pe_vk_pipeline_layout_pbr_shadow;
  draw.environment = lights.set;
  draw.shadow = shadow.set;
  draw.command_buffer = command;
  draw.image_index = image_index;
  pe_vk_draw_model(&draw);
}

static void draw_labels(PRenderTarget *target, mat4 view_projection,
                        VkCommandBuffer command, uint32_t image_index) {
  vec3 ink = {0.006f, 0.005f, 0.004f};
  pe_text_begin(command, target, image_index);
  for (int i = 0; i < knob_count; i++) {
    vec3 anchor;
    glm_vec3_add(knobs[i].position, (vec3){0, 0, LABEL_RISE}, anchor);
    vec2 point;
    window_point(view_projection, anchor, point);
    pe_text_draw(knobs[i].label, ink,
                 point[0] - pe_text_width(knobs[i].label) / 2, point[1]);
  }
  pe_text_end();
}

//a glyph is rasterized at the size it is drawn at, so a window of another size
//needs the font loaded again
void gx_amp_scene_update(void) {
  if (knob_count == 0)
    return;

  mat4 view, projection, view_projection;
  camera_matrices(pe_window_width, pe_window_height, view, projection);
  glm_mat4_mul(projection, view, view_projection);

  vec3 top;
  glm_vec3_add(knobs[0].position, (vec3){0, 0, LABEL_HEIGHT}, top);
  vec2 low, high;
  window_point(view_projection, knobs[0].position, low);
  window_point(view_projection, top, high);

  int pixels = (int)lroundf(low[1] - high[1]);
  if (pixels < 1 || pixels == label_pixels)
    return;

  pe_text_shutdown();
  if (!pe_text_init(label_font, pixels))
    fprintf(stderr, "pengine window: no knob names without %s\n", label_font);
  label_pixels = pixels;
}

static void draw_amp(PRenderTarget *target, VkCommandBuffer *command,
                     uint32_t image_index) {
  mat4 view, projection, matrix;
  camera_matrices(target->extent.width, target->extent.height, view,
                  projection);

  glm_mat4_identity(matrix);
  draw_model(&head, matrix, view, projection, *command, image_index);
  for (int i = 0; i < knob_count; i++) {
    knob_matrix(&knobs[i], matrix);
    draw_model(&knobs[i].model, matrix, view, projection, *command,
               image_index);
  }

  mat4 view_projection;
  glm_mat4_mul(projection, view, view_projection);
  draw_labels(target, view_projection, *command, image_index);
}

static void cast_shadows(PRenderTarget *target, VkCommandBuffer *command,
                         uint32_t image_index) {
  mat4 matrix;
  pe_shadow_map_begin(&shadow, *command);
  glm_mat4_identity(matrix);
  pe_shadow_map_draw(&shadow, *command, &head, matrix);
  for (int i = 0; i < knob_count; i++) {
    knob_matrix(&knobs[i], matrix);
    pe_shadow_map_draw(&shadow, *command, &knobs[i].model, matrix);
  }
  pe_shadow_map_end(*command);
}

bool gx_amp_scene_load(const char *art_directory) {
  const char *path = art_path(art_directory, "studio3d_lights.hdr");
  if (!path || !pe_environment_load(&lights, path, EXPOSURE, SUN_INTENSITY))
    return false;

  snprintf(label_font, sizeof(label_font), "%s/studio3d_label.ttf",
           art_directory);
  label_pixels = 0;

  pe_shadow_map_create(&shadow, SHADOW_SIZE);
  pe_shadow_map_aim(&shadow, lights.block.sun_direction, amp_centre,
                    AMP_RADIUS);
  create_shader();

  if (!load_model(&head, art_directory, "studio3d_head_rock.glb") ||
      !load_knobs(art_directory))
    return false;

  pe_vk_draw_shadows = &cast_shadows;
  pe_vk_draw_scene = &draw_amp;
  return true;
}
