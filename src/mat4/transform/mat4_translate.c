#include <mat4/transform.h>

mat4 mat4_translate(vec3d position)
{
    mat4 r = MAT4_IDENTITY;
    r.m[0][3] = position.x;
    r.m[1][3] = position.y;
    r.m[2][3] = position.z;
    return r;
}
