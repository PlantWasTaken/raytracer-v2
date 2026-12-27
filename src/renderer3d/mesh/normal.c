#include <renderer3d/mesh/mesh.h>
#include <vec3d/vec3d.h>
#include <rt2constants.h>

vec3d mesh_triangle_normal(
    const triangle_mesh *mesh,
    uint32_t i0,
    uint32_t i1,
    uint32_t i2,
    float u,
    float v,
    vec3d geometric_normal
) {
    if (mesh == NULL || mesh->vertex_normals == NULL) {
        return geometric_normal;
    }

    const vec3d n0 = mesh->vertex_normals[i0];
    const vec3d n1 = mesh->vertex_normals[i1];
    const vec3d n2 = mesh->vertex_normals[i2];

    /* A face without valid normals on every corner shades flat. */
    if (vec3d_length_sq(n0) <= EPSILON ||
        vec3d_length_sq(n1) <= EPSILON ||
        vec3d_length_sq(n2) <= EPSILON) {
        return geometric_normal;
    }

    /* u weights i1, v weights i2, (1 - u - v) weights i0. */
    const float w = 1.0f - u - v;
    vec3d normal = {
        n0.x * w + n1.x * u + n2.x * v,
        n0.y * w + n1.y * u + n2.y * v,
        n0.z * w + n1.z * u + n2.z * v
    };

    if (vec3d_length_sq(normal) <= EPSILON) {
        return geometric_normal;
    }

    normal = vec3d_normalize(normal);

    /* Keep interpolated normals on the same side as the winding-derived
     * geometric normal so dielectrics can reliably detect entering/exiting. */
    if (vec3d_length_sq(geometric_normal) > EPSILON &&
        vec3d_dot(normal, geometric_normal) < 0.0f) {
        normal = vec3d_neg(normal);
    }

    return normal;
}

vec2d mesh_triangle_uv(
    const triangle_mesh *mesh,
    uint32_t i0,
    uint32_t i1,
    uint32_t i2,
    float u,
    float v
) {
    if (mesh == NULL || mesh->uvs == NULL) {
        return (vec2d){0.0f, 0.0f};
    }

    const float w = 1.0f - u - v;
    const vec2d uv0 = mesh->uvs[i0];
    const vec2d uv1 = mesh->uvs[i1];
    const vec2d uv2 = mesh->uvs[i2];

    return (vec2d){
        .u = uv0.u * w + uv1.u * u + uv2.u * v,
        .v = uv0.v * w + uv1.v * u + uv2.v * v
    };
}
