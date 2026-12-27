#include <float.h>

#include <geometry3d/intersect/aabb.h>
#include <geometry3d/intersect/triangle.h>
#include <ray3d/arithmetic.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/scene/intersect.h>
#include <vec3d/vec3d.h>
#include <rt2constants.h>

int scene_intersect_meshes(
    const scene *s,
    ray3d ray,
    hit_record *record
) {
    int any_hit = 0;

    for (size_t m = 0; m < s->mesh_count; ++m) {
        const triangle_mesh *mesh = &s->meshes[m];

        float bounds_t = FLT_MAX;
        if (!aabb3d_intersect_ray(mesh->bounds, ray, &bounds_t) ||
            bounds_t >= record->t) {
            continue;
        }

        for (uint32_t t = 0U; t < mesh->triangle_count; ++t) {
            const uint32_t i0 = mesh->indices[t * 3U + 0U];
            const uint32_t i1 = mesh->indices[t * 3U + 1U];
            const uint32_t i2 = mesh->indices[t * 3U + 2U];

            if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count ||
                i2 >= mesh->vertex_count) {
                continue;
            }

            const triangle3d tri = {
                .a = mesh->vertices[i0],
                .b = mesh->vertices[i1],
                .c = mesh->vertices[i2]
            };

            float hit_t = FLT_MAX;
            float u = 0.0f;
            float v = 0.0f;
            if (triangle3d_intersect_ray_barycentric(
                    tri,
                    ray,
                    &hit_t,
                    &u,
                    &v
                ) && hit_t < record->t) {
                const vec3d point = ray3d_at(ray, hit_t);

                const vec3d edge1 = vec3d_sub(tri.b, tri.a);
                const vec3d edge2 = vec3d_sub(tri.c, tri.a);
                vec3d geometric_normal = vec3d_cross(edge1, edge2);
                if (vec3d_length_sq(geometric_normal) > EPSILON) {
                    geometric_normal = vec3d_normalize(geometric_normal);
                }

                const vec3d normal = mesh_triangle_normal(
                    mesh,
                    i0,
                    i1,
                    i2,
                    u,
                    v,
                    geometric_normal
                );
                const vec2d uv = mesh_triangle_uv(
                    mesh,
                    i0,
                    i1,
                    i2,
                    u,
                    v
                );

                record->hit = 1;
                record->object_type = SCENE_OBJECT_MESH;
                record->object_index = m;
                record->t = hit_t;
                record->point = point;
                record->normal = normal;
                record->uv = uv;
                record->mat = mesh->material;
                any_hit = 1;
            }
        }
    }

    return any_hit;
}
