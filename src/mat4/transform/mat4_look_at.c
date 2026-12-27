#include <mat4/transform.h>
#include <rt2constants.h>
#include <vec3d/arithmetic.h>
#include <vec3d/vector.h>

mat4 mat4_look_at(vec3d eye, vec3d target, vec3d up)
{
    const vec3d diff = vec3d_sub(target, eye);
    if (vec3d_length_sq(diff) <= EPSILON * EPSILON) {
        return MAT4_IDENTITY;
    }

    const vec3d forward = vec3d_normalize(diff);
    const vec3d raw_right = vec3d_cross(forward, up);
    if (vec3d_length_sq(raw_right) <= EPSILON * EPSILON) {
        return MAT4_IDENTITY;
    }

    const vec3d right = vec3d_normalize(raw_right);
    const vec3d cam_up = vec3d_normalize(vec3d_cross(right, forward));

    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = right.x;
    r.m[0][1] = right.y;
    r.m[0][2] = right.z;
    r.m[0][3] = -vec3d_dot(right, eye);

    r.m[1][0] = cam_up.x;
    r.m[1][1] = cam_up.y;
    r.m[1][2] = cam_up.z;
    r.m[1][3] = -vec3d_dot(cam_up, eye);

    r.m[2][0] = -forward.x;
    r.m[2][1] = -forward.y;
    r.m[2][2] = -forward.z;
    r.m[2][3] = vec3d_dot(forward, eye);
    return r;
}
