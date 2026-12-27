#include <mat4/arithmetic.h>
#include <mat4/transform.h>

mat4 mat4_model(vec3d translation, vec3d rotation, vec3d scale)
{
    const mat4 t = mat4_translate(translation);
    const mat4 rx = mat4_rotate_x(rotation.x);
    const mat4 ry = mat4_rotate_y(rotation.y);
    const mat4 rz = mat4_rotate_z(rotation.z);
    const mat4 s = mat4_scale_xyz(scale);

    return mat4_mul(t, mat4_mul(rz, mat4_mul(ry, mat4_mul(rx, s))));
}
