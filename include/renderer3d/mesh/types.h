#ifndef RENDERER3D_MESH_TYPES_H
#define RENDERER3D_MESH_TYPES_H

#include <stdint.h>

#include <geometry3d/types.h>
#include <renderer3d/material/types.h>
#include <vec2d/types.h>
#include <vec3d/types.h>

/*
 * Affine transform for baking mesh data into world space.
 *
 * Order of operations for vertices: scale, rotate (X then Y then Z),
 * translate. Base-vector normals use the inverse scale and the same
 * rotation, then are normalized.
 */
typedef struct {
    vec3d translation;
    vec3d rotation;     /* Euler angles in radians, applied X, then Y, then Z */
    vec3d scale;        /* Use {1,1,1} for no scaling */
} mesh_transform;

typedef struct mesh_bvh_node mesh_bvh_node;

typedef struct {
    vec3d *vertices;          /* vertex_count vertices */
    uint32_t vertex_count;
    vec3d *vertex_normals;    /* vertex_count normals (or NULL) */
    vec2d *uvs;               /* vertex_count texture coords (or NULL) */
    uint32_t *indices;        /* 3 * triangle_count indices */
    uint32_t triangle_count;
    aabb3d bounds;            /* World-space axis-aligned bounds */
    material material;

    /* Optional BVH acceleration structure; NULL means linear scan. */
    mesh_bvh_node *bvh_nodes;
    uint32_t *bvh_triangles;  /* triangle indices grouped by BVH leaf */
    uint32_t bvh_node_count;
} triangle_mesh;

#endif
