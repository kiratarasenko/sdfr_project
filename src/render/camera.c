#include "render/camera.h"

void camera_look_at(Camera *cam, Vec3 eye, Vec3 target, float fov_deg, float aspect)
{
    cam->pos = eye;
    cam->fwd = v3_norm(v3_sub(target, eye));
    cam->right = v3_norm(v3_cross(cam->fwd, v3(0, 1, 0)));
    cam->up = v3_cross(cam->right, cam->fwd);
    cam->tan_half_fov = tanf(radiansf(fov_deg) * 0.5f);
    cam->aspect = aspect;
}

void camera_orbit(Camera *cam, Vec3 target, float dist, float yaw_deg, float pitch_deg,
                  float fov_deg, float aspect)
{
    float yaw = radiansf(yaw_deg);
    float pitch = radiansf(clampf(pitch_deg, -89.0f, 89.0f));
    Vec3 offset = v3(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch));
    camera_look_at(cam, v3_madd(target, offset, dist), target, fov_deg, aspect);
}
