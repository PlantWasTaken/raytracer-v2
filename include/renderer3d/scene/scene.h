#ifndef RENDERER3D_SCENE_SCENE_H
#define RENDERER3D_SCENE_SCENE_H

#include <obj_loader.h>
#include <renderer3d/scene/types.h>

scene scene_create(void);
void scene_destroy(scene *s);

int scene_add_sphere(scene *s, sphere3d geometry, material material);
int scene_add_plane(scene *s, plane3d geometry, material material);
int scene_add_disk(scene *s, disk3d geometry, material material);
int scene_add_rectangle(scene *s, rectangle3d geometry, material material);
int scene_add_triangle(scene *s, triangle3d geometry, material material);
int scene_add_cylinder(scene *s, cylinder3d geometry, material material);
int scene_add_cone(scene *s, cone3d geometry, material material);
int scene_add_capsule(scene *s, capsule3d geometry, material material);
int scene_add_torus(scene *s, torus3d geometry, material material);
int scene_add_aabb(scene *s, aabb3d geometry, material material);
int scene_add_annulus(scene *s, annulus3d geometry, material material);
int scene_add_quad(scene *s, quad3d geometry, material material);

/*
 * Copy and register a triangle mesh. `vertex_normals` and `uvs` are
 * optional (either may be NULL). Returns 1 on success.
 */
int scene_add_triangle_mesh(
    scene *s,
    const vec3d *vertices,
    uint32_t vertex_count,
    const vec3d *vertex_normals,
    const vec2d *uvs,
    const uint32_t *indices,
    uint32_t triangle_count,
    material mat
);

/*
 * Copy every mesh part of an OBJ model into the scene after applying
 * `transform`, resolving its material and loading referenced textures
 * into the scene. Returns 1 when at least one part was added.
 */
int scene_add_obj_model(
    scene *s,
    const obj_model *model,
    mesh_transform transform
);

/*
 * Load an image texture into the scene (cached by path). Returns NULL if
 * the image cannot be decoded. The scene owns the returned texture.
 */
const texture2d *scene_load_texture(scene *s, const char *path);

/* Take ownership of a texture and register it with the scene. */
int scene_add_texture(scene *s, texture2d *texture);

int scene_add_directional_light(scene *s, directional_light light);

#endif
