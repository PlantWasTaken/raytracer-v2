#include <math.h>

#include <mat4/vector.h>
#include <rt2constants.h>
#include <vec3d/vector.h>

vec3d mat4_transform_normal(mat4 m, vec3d normal)
{
    const float a00 = m.m[0][0];
    const float a01 = m.m[0][1];
    const float a02 = m.m[0][2];
    const float a10 = m.m[1][0];
    const float a11 = m.m[1][1];
    const float a12 = m.m[1][2];
    const float a20 = m.m[2][0];
    const float a21 = m.m[2][1];
    const float a22 = m.m[2][2];

    /* Cofactors of the upper 3x3 give the transpose of its adjugate,
     * which equals det(M3) * (M3^-1)^T. */
    const float c00 = a11 * a22 - a12 * a21;
    const float c01 = -(a10 * a22 - a12 * a20);
    const float c02 = a10 * a21 - a11 * a20;

    const float c10 = -(a01 * a22 - a02 * a21);
    const float c11 = a00 * a22 - a02 * a20;
    const float c12 = -(a00 * a21 - a01 * a20);

    const float c20 = a01 * a12 - a02 * a11;
    const float c21 = -(a00 * a12 - a02 * a10);
    const float c22 = a00 * a11 - a01 * a10;

    const float det = a00 * c00 + a01 * c01 + a02 * c02;
    if (fabsf(det) <= EPSILON) {
        return (vec3d){0.0f, 0.0f, 0.0f};
    }

    const float inv_det = 1.0f / det;
    const vec3d transformed = {
        .x = (c00 * normal.x + c01 * normal.y + c02 * normal.z) * inv_det,
        .y = (c10 * normal.x + c11 * normal.y + c12 * normal.z) * inv_det,
        .z = (c20 * normal.x + c21 * normal.y + c22 * normal.z) * inv_det
    };

    if (vec3d_length_sq(transformed) <= EPSILON * EPSILON) {
        return (vec3d){0.0f, 0.0f, 0.0f};
    }
    return vec3d_normalize(transformed);
}
