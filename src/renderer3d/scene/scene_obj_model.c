#include <stdlib.h>
#include <string.h>

#include <renderer3d/mesh/mesh.h>
#include <renderer3d/scene/scene.h>
#include <renderer3d/texture/texture.h>

static const texture2d *scene_load_optional_texture(
    scene *s,
    const char *path
)
{
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }
    return scene_load_texture(s, path);
}

int scene_add_obj_model(
    scene *s,
    const obj_model *model,
    mesh_transform transform
)
{
    if (s == NULL || model == NULL) {
        return 0;
    }

    int added = 0;
    for (uint32_t i = 0U; i < model->part_count; ++i) {
        const obj_mesh_part *part = &model->parts[i];
        if (part->vertices == NULL || part->indices == NULL ||
            part->vertex_count == 0U || part->triangle_count == 0U) {
            continue;
        }

        vec3d *vertices = malloc(
            (size_t)part->vertex_count * sizeof(*vertices)
        );
        if (vertices == NULL) {
            continue;
        }
        memcpy(
            vertices,
            part->vertices,
            (size_t)part->vertex_count * sizeof(*vertices)
        );

        vec3d *normals = NULL;
        if (part->vertex_normals != NULL) {
            normals = malloc(
                (size_t)part->vertex_count * sizeof(*normals)
            );
            if (normals == NULL) {
                free(vertices);
                continue;
            }
            memcpy(
                normals,
                part->vertex_normals,
                (size_t)part->vertex_count * sizeof(*normals)
            );
        }

        mesh_transform_apply(
            vertices,
            part->vertex_count,
            normals,
            transform
        );

        material mat = part->mat;
        mat.albedo_map = scene_load_optional_texture(
            s,
            part->albedo_map_path
        );
        mat.emission_map = scene_load_optional_texture(
            s,
            part->emission_map_path
        );
        mat.specular_map = scene_load_optional_texture(
            s,
            part->specular_map_path
        );
        mat.opacity_map = scene_load_optional_texture(
            s,
            part->opacity_map_path
        );
        mat.opacity_map_invert = part->opacity_map_invert;

        const int ok = scene_add_triangle_mesh(
            s,
            vertices,
            part->vertex_count,
            normals,
            part->uvs,
            part->indices,
            part->triangle_count,
            mat
        );

        free(vertices);
        free(normals);

        if (ok) {
            added = 1;
        }
    }

    return added;
}
