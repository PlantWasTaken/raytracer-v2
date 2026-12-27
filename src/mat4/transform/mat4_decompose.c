#include <math.h>
#include <stddef.h>

#include <mat4/inverse.h>
#include <mat4/transform.h>
#include <rt2constants.h>
#include <vec3d/vector.h>

bool mat4_decompose(
    mat4 m,
    vec3d *translation,
    vec3d *rotation,
    vec3d *scale
) {
    if (!mat4_is_affine(m)) {
        return false;
    }

    const vec3d col0 = {m.m[0][0], m.m[1][0], m.m[2][0]};
    const vec3d col1 = {m.m[0][1], m.m[1][1], m.m[2][1]};
    const vec3d col2 = {m.m[0][2], m.m[1][2], m.m[2][2]};

    const float sx = vec3d_length(col0);
    const float sy = vec3d_length(col1);
    const float sz = vec3d_length(col2);

    if (sx <= EPSILON || sy <= EPSILON || sz <= EPSILON) {
        return false;
    }

    float r00 = col0.x / sx;
    float r10 = col0.y / sx;
    float r20 = col0.z / sx;

    float r01 = col1.x / sy;
    float r11 = col1.y / sy;
    float r21 = col1.z / sy;

    float r02 = col2.x / sz;
    float r12 = col2.y / sz;
    float r22 = col2.z / sz;

    /* Flip X scale if the basis is left-handed (negative determinant). */
    const float det =
        r00 * (r11 * r22 - r12 * r21) -
        r01 * (r10 * r22 - r12 * r20) +
        r02 * (r10 * r21 - r11 * r20);

    float final_sx = sx;
    if (det < 0.0f) {
        final_sx = -final_sx;
        r00 = -r00;
        r10 = -r10;
        r20 = -r20;
    }

    if (translation != NULL) {
        *translation = (vec3d){m.m[0][3], m.m[1][3], m.m[2][3]};
    }

    if (scale != NULL) {
        *scale = (vec3d){final_sx, sy, sz};
    }

    if (rotation != NULL) {
        float sin_y = -r20;
        if (sin_y > 1.0f) {
            sin_y = 1.0f;
        } else if (sin_y < -1.0f) {
            sin_y = -1.0f;
        }

        const float ry = asinf(sin_y);
        float rx;
        float rz;

        if (fabsf(sin_y) < 1.0f - 1e-5f) {
            rx = atan2f(r21, r22);
            rz = atan2f(r10, r00);
        } else {
            /* Gimbal lock: choose rz = 0 and solve for rx. */
            rx = atan2f(-r12, r11);
            rz = 0.0f;
        }

        *rotation = (vec3d){rx, ry, rz};
    }

    return true;
}
