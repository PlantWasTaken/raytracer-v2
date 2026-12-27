#include <math.h>

#include <renderer3d/mesh/mesh.h>
#include <vec3d/vec3d.h>
#include <rt2constants.h>

mesh_transform mesh_transform_identity(void)
{
    return (mesh_transform){
        .translation = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f}
    };
}

mesh_transform mesh_transform_fit_bounds(
    aabb3d bounds,
    float ground_y,
    float target_height
) {
    const float height = bounds.max.y - bounds.min.y;
    const float target = (target_height > 0.0f) ? target_height : 1.0f;
    const float scale = (height > 1e-6f) ? target / height : 1.0f;
    const float center_x = (bounds.min.x + bounds.max.x) * 0.5f;
    const float center_z = (bounds.min.z + bounds.max.z) * 0.5f;

    return (mesh_transform){
        .translation = {
            -center_x * scale,
            ground_y - bounds.min.y * scale,
            -center_z * scale
        },
        .rotation = {0.0f, 0.0f, 0.0f},
        .scale = {scale, scale, scale}
    };
}

static vec3d mesh_rotate_xyz(vec3d v, vec3d rotation)
{
    v = vec3d_rotate_x(v, rotation.x);
    v = vec3d_rotate_y(v, rotation.y);
    v = vec3d_rotate_z(v, rotation.z);
    return v;
}

void mesh_transform_apply(
    vec3d *vertices,
    uint32_t vertex_count,
    vec3d *vertex_normals,
    mesh_transform transform
) {
    if (vertices != NULL) {
        for (uint32_t i = 0U; i < vertex_count; ++i) {
            vec3d v = vertices[i];
            v.x *= transform.scale.x;
            v.y *= transform.scale.y;
            v.z *= transform.scale.z;
            v = mesh_rotate_xyz(v, transform.rotation);
            v.x += transform.translation.x;
            v.y += transform.translation.y;
            v.z += transform.translation.z;
            vertices[i] = v;
        }
    }

    if (vertex_normals != NULL) {
        /* Normals transform by inverse-transpose. With scale-then-rotate,
         * that is inverse scale followed by rotation. */
        const float inv_x = (fabsf(transform.scale.x) > EPSILON)
            ? 1.0f / transform.scale.x
            : 1.0f;
        const float inv_y = (fabsf(transform.scale.y) > EPSILON)
            ? 1.0f / transform.scale.y
            : 1.0f;
        const float inv_z = (fabsf(transform.scale.z) > EPSILON)
            ? 1.0f / transform.scale.z
            : 1.0f;

        for (uint32_t i = 0U; i < vertex_count; ++i) {
            vec3d n = vertex_normals[i];
            n.x *= inv_x;
            n.y *= inv_y;
            n.z *= inv_z;
            n = mesh_rotate_xyz(n, transform.rotation);

            if (vec3d_length_sq(n) > EPSILON) {
                n = vec3d_normalize(n);
            } else {
                n = (vec3d){0.0f, 0.0f, 0.0f};
            }

            vertex_normals[i] = n;
        }
    }
}
