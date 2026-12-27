#include <renderer3d/mesh/bvh.h>
#include <renderer3d/scene/scene.h>
#include <renderer3d/texture/texture.h>
#include <stdlib.h>

scene scene_create(void) {
    return (scene) {0};
}

void scene_destroy(scene *s) {
    if (s == NULL) {
        return;
    }

    free(s->spheres);
    free(s->planes);
    free(s->disks);
    free(s->rectangles);
    free(s->triangles);
    free(s->cylinders);
    free(s->cones);
    free(s->capsules);
    free(s->tori);
    free(s->aabbs);
    free(s->annuli);
    free(s->quads);

    /* Free per-mesh allocations before releasing the mesh array. */
    for (size_t i = 0U; i < s->mesh_count; ++i) {
        triangle_mesh *m = &s->meshes[i];
        free(m->vertices);
        free(m->vertex_normals);
        free(m->uvs);
        free(m->indices);
        mesh_bvh_destroy(m);
    }
    free(s->meshes);

    for (size_t i = 0U; i < s->texture_count; ++i) {
        texture2d_destroy(s->textures[i]);
        free(s->texture_paths[i]);
    }
    free(s->textures);
    free(s->texture_paths);

    free(s->directional_lights);

    *s = (scene) {0};
}
