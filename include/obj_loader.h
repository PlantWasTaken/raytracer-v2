#ifndef OBJ_LOADER_H
#define OBJ_LOADER_H

#include <stdint.h>

#include <renderer3d/material/types.h>
#include <vec2d/types.h>
#include <vec3d/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * One drawable piece of an OBJ model. Vertices are de-indexed per unique
 * (position, texcoord, normal) corner, so normals and UVs can vary per face.
 */
typedef struct {
    char *name;                 /* group / object name (may be NULL) */
    char *material_name;        /* usemtl name (may be NULL) */

    material mat;               /* parsed MTL values, texture pointers NULL */
    char *albedo_map_path;
    char *emission_map_path;
    char *specular_map_path;
    char *opacity_map_path;
    int opacity_map_invert;      /* map_Tr: sampled value is transparency */

    vec3d *vertices;
    vec3d *vertex_normals;      /* vertex_count entries, or NULL */
    vec2d *uvs;                 /* vertex_count entries, or NULL */
    uint32_t vertex_count;

    uint32_t *indices;          /* 3 * triangle_count entries */
    uint32_t triangle_count;
} obj_mesh_part;

typedef struct {
    obj_mesh_part *parts;
    uint32_t part_count;
} obj_model;

/*
 * Load a Wavefront OBJ file (and any MTL libraries it references) into a
 * multi-part model. Returns 0 on success, -1 on error.
 */
int obj_load_model(const char *path, obj_model *model);

/* Free all memory owned by a model loaded with obj_load_model. */
void obj_model_free(obj_model *model);

/* Legacy single-mesh API. Returns 0 on success, -1 on error. */
int obj_load(
    const char *path,
    vec3d **pvertices, uint32_t *pvertex_count,
    vec3d **pnormals, uint32_t *pnormal_count,
    uint32_t **pindices, uint32_t *pindex_count,
    uint32_t *ptriangle_count,
    vec3d **pvertex_normals
);

/* Free arrays allocated by obj_load */
void obj_free(
    vec3d *vertices,
    vec3d *normals,
    uint32_t *indices,
    vec3d *vertex_normals
);

/*
 * Load MTL material library. `pmaterial_count` is in/out: in = capacity,
 * out = number of materials stored. Texture paths are not attached.
 */
int obj_load_mtl(
    const char *path,
    material *materials,
    uint32_t *pmaterial_count
);

#ifdef __cplusplus
}
#endif

#endif /* OBJ_LOADER_H */
