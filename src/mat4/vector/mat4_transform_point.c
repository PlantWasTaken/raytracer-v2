#include <math.h>

#include <mat4/vector.h>
#include <rt2constants.h>

vec3d mat4_transform_point(mat4 m, vec3d point)
{
    const vec4d h = mat4_transform_vec4(
        m,
        (vec4d){point.x, point.y, point.z, 1.0f}
    );

    if (fabsf(h.w - 1.0f) > EPSILON && fabsf(h.w) > EPSILON) {
        const float inv_w = 1.0f / h.w;
        return (vec3d){h.x * inv_w, h.y * inv_w, h.z * inv_w};
    }

    return (vec3d){h.x, h.y, h.z};
}
