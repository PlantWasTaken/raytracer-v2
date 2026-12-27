#include <math.h>

#include <mat4/transform.h>
#include <rt2constants.h>

mat4 mat4_orthographic(
    float left,
    float right,
    float bottom,
    float top,
    float near_plane,
    float far_plane
) {
    const float width = right - left;
    const float height = top - bottom;
    const float depth = far_plane - near_plane;

    if (fabsf(width) <= EPSILON ||
        fabsf(height) <= EPSILON ||
        fabsf(depth) <= EPSILON) {
        return MAT4_ZERO;
    }

    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = 2.0f / width;
    r.m[0][3] = -(right + left) / width;

    r.m[1][1] = 2.0f / height;
    r.m[1][3] = -(top + bottom) / height;

    r.m[2][2] = -2.0f / depth;
    r.m[2][3] = -(far_plane + near_plane) / depth;
    return r;
}
