#include <math.h>

#include <mat4/transform.h>

mat4 mat4_rotate_x(float angle)
{
    const float c = cosf(angle);
    const float s = sinf(angle);

    mat4 r = MAT4_IDENTITY;
    r.m[1][1] = c;
    r.m[1][2] = -s;
    r.m[2][1] = s;
    r.m[2][2] = c;
    return r;
}
