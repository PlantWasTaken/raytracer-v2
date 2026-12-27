#include <mat4/vector.h>

vec4d mat4_transform_vec4(mat4 m, vec4d v)
{
    return (vec4d){
        .x = m.m[0][0] * v.x + m.m[0][1] * v.y +
             m.m[0][2] * v.z + m.m[0][3] * v.w,
        .y = m.m[1][0] * v.x + m.m[1][1] * v.y +
             m.m[1][2] * v.z + m.m[1][3] * v.w,
        .z = m.m[2][0] * v.x + m.m[2][1] * v.y +
             m.m[2][2] * v.z + m.m[2][3] * v.w,
        .w = m.m[3][0] * v.x + m.m[3][1] * v.y +
             m.m[3][2] * v.z + m.m[3][3] * v.w
    };
}
