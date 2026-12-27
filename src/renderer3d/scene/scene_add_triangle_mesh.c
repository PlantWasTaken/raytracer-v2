#include <renderer3d/mesh/bvh.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/scene/scene.h>
#include <stddef.h>
#include <stdlib.h>

int scene_add_triangle_mesh(
    scene *s,
    const vec3d *vertices,
    uint32_t vertex_count,
    const vec3d *vertex_normals,
    const vec2d *uvs,
    const uint32_t *indices,
    uint32_t triangle_count,
    material mat
) {
    if (s == NULL || vertices == NULL || indices == NULL ||
        vertex_count == 0U || triangle_count == 0U) {
        return 0;
    }

    /* Reject out-of-range indices up front so intersection can trust them. */
    for (uint32_t i = 0U; i < triangle_count * 3U; ++i) {
        if (indices[i] >= vertex_count) {
            return 0;
        }
    }

    triangle_mesh *meshes = realloc(
        s->meshes,
        (s->mesh_count + 1) * sizeof(*meshes)
    );
    if (meshes == NULL) {
        return 0;
    }
    s->meshes = meshes;

    vec3d *new_vertices = malloc(vertex_count * sizeof(*new_vertices));
    vec3d *new_normals = NULL;
    vec2d *new_uvs = NULL;
    uint32_t *new_indices = malloc(
        triangle_count * 3U * sizeof(*new_indices)
    );

    if (new_vertices == NULL || new_indices == NULL) {
        free(new_vertices);
        free(new_indices);
        return 0;
    }

    if (vertex_normals != NULL) {
        new_normals = malloc(vertex_count * sizeof(*new_normals));
        if (new_normals == NULL) {
            free(new_vertices);
            free(new_indices);
            return 0;
        }
        for (uint32_t i = 0U; i < vertex_count; ++i) {
            new_normals[i] = vertex_normals[i];
        }
    }

    if (uvs != NULL) {
        new_uvs = malloc(vertex_count * sizeof(*new_uvs));
        if (new_uvs == NULL) {
            free(new_vertices);
            free(new_normals);
            free(new_indices);
            return 0;
        }
        for (uint32_t i = 0U; i < vertex_count; ++i) {
            new_uvs[i] = uvs[i];
        }
    }

    for (uint32_t i = 0U; i < vertex_count; ++i) {
        new_vertices[i] = vertices[i];
    }
    for (uint32_t i = 0U; i < triangle_count * 3U; ++i) {
        new_indices[i] = indices[i];
    }

    triangle_mesh built = {
        .vertices = new_vertices,
        .vertex_count = vertex_count,
        .vertex_normals = new_normals,
        .uvs = new_uvs,
        .indices = new_indices,
        .triangle_count = triangle_count,
        .bounds = mesh_bounds_compute(new_vertices, vertex_count),
        .material = mat,
        .bvh_nodes = NULL,
        .bvh_triangles = NULL,
        .bvh_node_count = 0U
    };
    (void)mesh_bvh_build(&built);
    s->meshes[s->mesh_count] = built;
    s->mesh_count++;

    return 1;
}
