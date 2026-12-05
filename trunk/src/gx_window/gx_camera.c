//the models are right handed and Z up, unlike pengine's own camera, so the
//window looks through matrices of its own
#include "gx_camera.h"

#include <stdatomic.h>
#include <time.h>

#include <cglm/clipspace/persp_rh_zo.h>
#include <cglm/clipspace/view_rh_zo.h>

#include "gx_amp_scene.h"
#include "gx_amp_selector.h"

#define FIELD_OF_VIEW_DEGREES 22.0f
#define FRAMING_MARGIN 1.02f
//the camera of the rig view starts a little to the side, to show its depth,
//and can be dragged this far from straight ahead
#define RIG_YAW_DEGREES 17.0f
#define RIG_YAW_LIMIT 30.0f
#define RIG_PITCH_LIMIT 8.0f
//from one view to another
#define GLIDE_SECONDS 0.7

//what each view frames. selector_room is how much taller than that the view
//is, and lift how far up in it the amp sits, both to clear the flat controls
static const struct Framing {
  float width, height;
  //the pedal view frames the board instead, wherever it stands
  vec3 centre;
  float selector_room, lift;
  //how far down the camera looks, which shows the tops and the slant
  float pitch;
} framings[GX_VIEWS] = {
    [GX_VIEW_HEAD] = {10.4f, 4.1f, {4.8f, -0.4f, -2.0f}, 1.5f, 0.06f, 8},
    [GX_VIEW_RIG] = {10.4f, 12.9f, {4.8f, -0.4f, -6.45f}, 1.22f, 0.04f, 8},
    //square to the faces of the pedals
    [GX_VIEW_PEDALS] = {7.2f, 6.2f, {0, 0, 0}, 1.4f, -0.165f, 65},
};

//where the camera looks from, apart from the shape of the window
typedef struct Pose {
  vec3 centre;
  float width, height, selector_room, lift, pitch, yaw;
} Pose;

static _Atomic float rig_yaw = RIG_YAW_DEGREES, rig_pitch;
static vec3 board_centre;
static int heading = -1;
static Pose departure;
static double departed;

static double seconds_now(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec * 1e-9;
}

static Pose pose_of(int view) {
  const struct Framing *framing = &framings[view];
  Pose pose = {.width = framing->width,
               .height = framing->height,
               .selector_room = framing->selector_room,
               .lift = framing->lift,
               .pitch = framing->pitch};
  glm_vec3_copy(view == GX_VIEW_PEDALS ? board_centre
                                       : (float *)framing->centre,
                pose.centre);
  if (view == GX_VIEW_RIG) {
    pose.pitch += atomic_load(&rig_pitch);
    pose.yaw = atomic_load(&rig_yaw);
  }
  return pose;
}

static float progress(void) {
  return glm_clamp((seconds_now() - departed) / GLIDE_SECONDS, 0, 1);
}

static Pose current_pose(void) {
  Pose to = pose_of(heading < 0 ? (int)gx_view() : heading);
  float t = progress();
  if (t >= 1)
    return to;

  t = glm_smooth(t);
  Pose pose;
  glm_vec3_lerp(departure.centre, to.centre, t, pose.centre);
  pose.width = glm_lerp(departure.width, to.width, t);
  pose.height = glm_lerp(departure.height, to.height, t);
  pose.selector_room = glm_lerp(departure.selector_room, to.selector_room, t);
  pose.lift = glm_lerp(departure.lift, to.lift, t);
  pose.pitch = glm_lerp(departure.pitch, to.pitch, t);
  pose.yaw = glm_lerp(departure.yaw, to.yaw, t);
  return pose;
}

bool gx_camera_update(const vec3 board) {
  glm_vec3_copy((float *)board, board_centre);
  int view = gx_view();
  if (view != heading) {
    if (heading >= 0) {
      departure = current_pose();
      departed = seconds_now();
    }
    heading = view;
  }
  return progress() < 1;
}

void gx_camera_matrices(float width, float window_height, mat4 view,
                        mat4 projection) {
  Pose pose = current_pose();
  float aspect = width / window_height;
  float half_tangent = tanf(glm_rad(FIELD_OF_VIEW_DEGREES) / 2);
  float height =
      fmaxf(pose.height * pose.selector_room, pose.width / aspect) *
      FRAMING_MARGIN;
  float distance = height / 2 / half_tangent;

  vec3 target = {pose.centre[0], pose.centre[1],
                 pose.centre[2] - pose.lift * height};
  float pitch = glm_rad(pose.pitch), yaw = glm_rad(pose.yaw);
  vec3 eye = {target[0] + distance * cosf(pitch) * sinf(yaw),
              target[1] - distance * cosf(pitch) * cosf(yaw),
              target[2] + distance * sinf(pitch)};
  glm_lookat_rh_zo(eye, target, (vec3){0, 0, 1}, view);
  glm_perspective_rh_zo(glm_rad(FIELD_OF_VIEW_DEGREES), aspect, 0.1f,
                        distance * 3, projection);
  projection[1][1] *= -1;
}

static void look(float yaw, float pitch) {
  atomic_store(&rig_yaw, glm_clamp(yaw, -RIG_YAW_LIMIT, RIG_YAW_LIMIT));
  atomic_store(&rig_pitch, glm_clamp(pitch, -RIG_PITCH_LIMIT, RIG_PITCH_LIMIT));
  gx_amp_scene_changed();
}

void gx_camera_orbit(float yaw, float pitch) {
  look(atomic_load(&rig_yaw) + yaw, atomic_load(&rig_pitch) + pitch);
}

void gx_camera_face_front(void) { look(RIG_YAW_DEGREES, 0); }
