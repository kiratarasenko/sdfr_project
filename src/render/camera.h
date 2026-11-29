#ifndef SDFR_CAMERA_H
#define SDFR_CAMERA_H

#include "math/vec3.h"

typedef struct Camera {
    Vec3  pos;
    Vec3  fwd;
    Vec3  right;
    Vec3  up;
    float tan_half_fov;
    float aspect;
} Camera;

void camera_look_at(Camera *cam, Vec3 eye, Vec3 target, float fov_deg, float aspect);
void camera_orbit(Camera *cam, Vec3 target, float dist, float yaw_deg, float pitch_deg,
                  float fov_deg, float aspect);

static inline Vec3 camera_ray(const Camera *cam, float sx, float sy)
{
    Vec3 d = cam->fwd;
    d = v3_madd(d, cam->right, sx * cam->aspect * cam->tan_half_fov);
    d = v3_madd(d, cam->up, sy * cam->tan_half_fov);
    return v3_norm(d);
}

#endif
