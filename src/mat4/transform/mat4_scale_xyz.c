#include <mat4/transform.h>

mat4 mat4_scale_xyz(vec3d scale)
{
    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = scale.x;
    r.m[1][1] = scale.y;
    r.m[2][2] = scale.z;
    return r;
}
