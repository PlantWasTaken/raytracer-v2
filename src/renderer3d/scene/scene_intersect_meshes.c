#include <renderer3d/mesh/bvh.h>
#include <renderer3d/scene/intersect.h>

int scene_intersect_meshes(
    const scene *s,
    ray3d ray,
    hit_record *record
) {
    int any_hit = 0;

    for (size_t m = 0; m < s->mesh_count; ++m) {
        const triangle_mesh *mesh = &s->meshes[m];

        mesh_ray_hit hit;
        if (!mesh_intersect_ray(mesh, ray, record->t, &hit)) {
            continue;
        }

        record->hit = 1;
        record->object_type = SCENE_OBJECT_MESH;
        record->object_index = m;
        record->t = hit.t;
        record->point = hit.point;
        record->normal = hit.normal;
        record->uv = hit.uv;
        record->mat = mesh->material;
        any_hit = 1;
    }

    return any_hit;
}
