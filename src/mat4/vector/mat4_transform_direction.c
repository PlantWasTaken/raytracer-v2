#include <mat4/vector.h>

vec3d mat4_transform_direction(mat4 m, vec3d direction)
{
    return (vec3d){
        .x = m.m[0][0] * direction.x +
             m.m[0][1] * direction.y +
             m.m[0][2] * direction.z,
        .y = m.m[1][0] * direction.x +
             m.m[1][1] * direction.y +
             m.m[1][2] * direction.z,
        .z = m.m[2][0] * direction.x +
             m.m[2][1] * direction.y +
             m.m[2][2] * direction.z
    };
}
