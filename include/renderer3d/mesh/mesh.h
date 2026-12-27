#ifndef RENDERER3D_MESH_H
#define RENDERER3D_MESH_H

#include <renderer3d/mesh/types.h>

/* Compute axis-aligned bounds of a vertex array. */
aabb3d mesh_bounds_compute(const vec3d *vertices, uint32_t vertex_count);

/* Identity transform: no rotation, unit scale, no translation. */
mesh_transform mesh_transform_identity(void);

/*
 * Build a transform that centers `bounds` on the X/Z origin, rests its
 * bottom on `ground_y` and scales it to `target_height` units tall.
 * A degenerate (zero-height) box gets unit scale.
 */
mesh_transform mesh_transform_fit_bounds(
    aabb3d bounds,
    float ground_y,
    float target_height
);

/*
 * Apply a transform in place to vertex positions and, when non-NULL,
 * vertex normals. Normals are renormalized; zero-length normals stay zero.
 */
void mesh_transform_apply(
    vec3d *vertices,
    uint32_t vertex_count,
    vec3d *vertex_normals,
    mesh_transform transform
);

/*
 * Compute the shading normal for a hit triangle.
 *
 * `u` and `v` are the Moller-Trumbore barycentrics: weight of vertex i1
 * and vertex i2 respectively; vertex i0 has weight (1 - u - v).
 * Falls back to `geometric_normal` when vertex normals are absent,
 * degenerate, or interpolate to zero length. The result is normalized and
 * oriented into the same hemisphere as `geometric_normal` when that
 * normal is non-degenerate.
 */
vec3d mesh_triangle_normal(
    const triangle_mesh *mesh,
    uint32_t i0,
    uint32_t i1,
    uint32_t i2,
    float u,
    float v,
    vec3d geometric_normal
);

/* Interpolate vertex texture coordinates using the same barycentrics. */
vec2d mesh_triangle_uv(
    const triangle_mesh *mesh,
    uint32_t i0,
    uint32_t i1,
    uint32_t i2,
    float u,
    float v
);

#endif
