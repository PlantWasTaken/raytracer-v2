#include <renderer3d/mesh/mesh.h>

aabb3d mesh_bounds_compute(const vec3d *vertices, uint32_t vertex_count)
{
    if (vertices == NULL || vertex_count == 0U) {
        return (aabb3d){
            .min = {0.0f, 0.0f, 0.0f},
            .max = {0.0f, 0.0f, 0.0f}
        };
    }

    vec3d min = vertices[0];
    vec3d max = vertices[0];

    for (uint32_t i = 1U; i < vertex_count; ++i) {
        const vec3d v = vertices[i];
        if (v.x < min.x) { min.x = v.x; }
        if (v.y < min.y) { min.y = v.y; }
        if (v.z < min.z) { min.z = v.z; }
        if (v.x > max.x) { max.x = v.x; }
        if (v.y > max.y) { max.y = v.y; }
        if (v.z > max.z) { max.z = v.z; }
    }

    return (aabb3d){
        .min = min,
        .max = max
    };
}
