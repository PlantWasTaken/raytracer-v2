#ifndef RENDERER3D_MESH_BVH_H
#define RENDERER3D_MESH_BVH_H

#include <stdint.h>

#include <ray3d/types.h>
#include <renderer3d/mesh/types.h>

/*
 * Bounding volume hierarchy over a triangle mesh.
 *
 * Internal nodes have `count == 0` and point at their two children through
 * `left` and `right`. Leaves have `count > 0` and reference
 * `mesh->bvh_triangles[start .. start + count)`.
 */
struct mesh_bvh_node {
    aabb3d bounds;
    uint32_t left;   /* internal node: left child index */
    uint32_t right;  /* internal node: right child index */
    uint32_t start;  /* leaf: first entry in mesh->bvh_triangles */
    uint32_t count;  /* leaf: triangle entry count; 0 for internal nodes */
};

typedef struct {
    float t;
    vec3d point;
    vec3d normal;
    vec2d uv;
} mesh_ray_hit;

/*
 * Build the BVH in place. Returns 1 when a BVH was built, or 0 when the
 * mesh is too small or allocation failed (the mesh stays usable through the
 * linear-scan fallback). Existing BVH arrays on the mesh are released first.
 */
int mesh_bvh_build(triangle_mesh *mesh);

/* Release BVH arrays and reset the BVH fields. Safe on zeroed meshes. */
void mesh_bvh_destroy(triangle_mesh *mesh);

/*
 * Find the nearest triangle intersection with `t < max_t`.
 *
 * Uses the BVH when present and falls back to a linear scan otherwise.
 * Returns 1 when a hit was found and writes the closest hit to `hit`.
 */
int mesh_intersect_ray(
    const triangle_mesh *mesh,
    ray3d ray,
    float max_t,
    mesh_ray_hit *hit
);

#endif
