#ifndef GX_CAMERA_H
#define GX_CAMERA_H

#include <stdbool.h>
#include <cglm/cglm.h>

//follows the view that is shown, gliding there from where the camera was.
//board is the middle of the pedal board. true while the camera is on its way
bool gx_camera_update(const vec3 board);

void gx_camera_matrices(float width, float height, mat4 view, mat4 projection);

//drags the camera of the rig view a few degrees, and puts it back
void gx_camera_orbit(float yaw, float pitch);
void gx_camera_face_front(void);

#endif
