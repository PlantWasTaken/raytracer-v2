#include <math.h>

#include <mat4/transform.h>

mat4 mat4_rotate_z(float angle)
{
    const float c = cosf(angle);
    const float s = sinf(angle);

    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = c;
    r.m[0][1] = -s;
    r.m[1][0] = s;
    r.m[1][1] = c;
    return r;
}
