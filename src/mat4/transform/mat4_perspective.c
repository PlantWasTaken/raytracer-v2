#include <math.h>

#include <mat4/transform.h>
#include <rt2constants.h>

mat4 mat4_perspective(
    float fov,
    float aspect,
    float near_plane,
    float far_plane
) {
    if (fov <= EPSILON || fov >= PI - EPSILON || aspect <= EPSILON) {
        return MAT4_ZERO;
    }

    const float depth = near_plane - far_plane;
    if (fabsf(depth) <= EPSILON) {
        return MAT4_ZERO;
    }

    const float f = 1.0f / tanf(fov * 0.5f);

    mat4 r = MAT4_ZERO;
    r.m[0][0] = f / aspect;
    r.m[1][1] = f;
    r.m[2][2] = (far_plane + near_plane) / depth;
    r.m[2][3] = (2.0f * far_plane * near_plane) / depth;
    r.m[3][2] = -1.0f;
    return r;
}
