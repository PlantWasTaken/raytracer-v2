#include <mat4/transform.h>

mat4 mat4_from_basis(vec3d right, vec3d up, vec3d forward)
{
    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = right.x;
    r.m[1][0] = right.y;
    r.m[2][0] = right.z;

    r.m[0][1] = up.x;
    r.m[1][1] = up.y;
    r.m[2][1] = up.z;

    r.m[0][2] = forward.x;
    r.m[1][2] = forward.y;
    r.m[2][2] = forward.z;
    return r;
}
