#include <math.h>

#include <mat4/transform.h>
#include <rt2constants.h>
#include <vec3d/vector.h>

mat4 mat4_rotate_axis(vec3d axis, float angle)
{
    const float len_sq = vec3d_length_sq(axis);
    if (len_sq <= EPSILON * EPSILON) {
        return MAT4_IDENTITY;
    }

    const vec3d a = vec3d_normalize(axis);
    const float c = cosf(angle);
    const float s = sinf(angle);
    const float t = 1.0f - c;

    const float x = a.x;
    const float y = a.y;
    const float z = a.z;

    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = t * x * x + c;
    r.m[0][1] = t * x * y - s * z;
    r.m[0][2] = t * x * z + s * y;

    r.m[1][0] = t * x * y + s * z;
    r.m[1][1] = t * y * y + c;
    r.m[1][2] = t * y * z - s * x;

    r.m[2][0] = t * x * z - s * y;
    r.m[2][1] = t * y * z + s * x;
    r.m[2][2] = t * z * z + c;
    return r;
}
