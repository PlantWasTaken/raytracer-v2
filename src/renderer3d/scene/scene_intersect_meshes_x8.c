#include <float.h>
#include <immintrin.h>

#include <geometry3d/intersect/aabb.h>
#include <geometry3d/intersect/triangle.h>
#include <ray3d/arithmetic.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/scene/intersect.h>
#include <vec3d/vec3d.h>
#include <rt2constants.h>

static void pack_aabb_x8(aabb3d bounds, aabb3dx8 *out)
{
    _mm256_storeu_ps(out->min.x, _mm256_set1_ps(bounds.min.x));
    _mm256_storeu_ps(out->min.y, _mm256_set1_ps(bounds.min.y));
    _mm256_storeu_ps(out->min.z, _mm256_set1_ps(bounds.min.z));
    _mm256_storeu_ps(out->max.x, _mm256_set1_ps(bounds.max.x));
    _mm256_storeu_ps(out->max.y, _mm256_set1_ps(bounds.max.y));
    _mm256_storeu_ps(out->max.z, _mm256_set1_ps(bounds.max.z));
}

static void pack_triangle_x8(triangle3d tri, triangle3dx8 *out)
{
    _mm256_storeu_ps(out->a.x, _mm256_set1_ps(tri.a.x));
    _mm256_storeu_ps(out->a.y, _mm256_set1_ps(tri.a.y));
    _mm256_storeu_ps(out->a.z, _mm256_set1_ps(tri.a.z));
    _mm256_storeu_ps(out->b.x, _mm256_set1_ps(tri.b.x));
    _mm256_storeu_ps(out->b.y, _mm256_set1_ps(tri.b.y));
    _mm256_storeu_ps(out->b.z, _mm256_set1_ps(tri.b.z));
    _mm256_storeu_ps(out->c.x, _mm256_set1_ps(tri.c.x));
    _mm256_storeu_ps(out->c.y, _mm256_set1_ps(tri.c.y));
    _mm256_storeu_ps(out->c.z, _mm256_set1_ps(tri.c.z));
}

void scene_intersect_meshes_x8(
    const scene *s,
    const ray3dx8 *restrict rays,
    hit_recordx8 *restrict records
) {
    for (size_t m = 0; m < s->mesh_count; ++m) {
        const triangle_mesh *mesh = &s->meshes[m];

        aabb3dx8 packed_bounds;
        pack_aabb_x8(mesh->bounds, &packed_bounds);

        int bounds_hit[8];
        float bounds_t[8];
        aabb3dx8_intersect_ray(
            &packed_bounds,
            rays,
            bounds_hit,
            bounds_t
        );

        int any_bounds_hit = 0;
        for (int lane = 0; lane < 8; ++lane) {
            if (bounds_hit[lane] && bounds_t[lane] < records->t[lane]) {
                any_bounds_hit = 1;
                break;
            }
        }
        if (!any_bounds_hit) {
            continue;
        }

        for (uint32_t ti = 0U; ti < mesh->triangle_count; ++ti) {
            const uint32_t i0 = mesh->indices[ti * 3U + 0U];
            const uint32_t i1 = mesh->indices[ti * 3U + 1U];
            const uint32_t i2 = mesh->indices[ti * 3U + 2U];

            if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count ||
                i2 >= mesh->vertex_count) {
                continue;
            }

            const triangle3d tri = {
                .a = mesh->vertices[i0],
                .b = mesh->vertices[i1],
                .c = mesh->vertices[i2]
            };

            triangle3dx8 packed;
            pack_triangle_x8(tri, &packed);

            int hit[8];
            float t_dist[8];
            float u_bary[8];
            float v_bary[8];
            triangle3dx8_intersect_ray_barycentric(
                &packed,
                rays,
                hit,
                t_dist,
                u_bary,
                v_bary
            );

            const vec3d edge1 = vec3d_sub(tri.b, tri.a);
            const vec3d edge2 = vec3d_sub(tri.c, tri.a);
            vec3d geometric_normal = vec3d_cross(edge1, edge2);
            if (vec3d_length_sq(geometric_normal) > EPSILON) {
                geometric_normal = vec3d_normalize(geometric_normal);
            }

            for (int lane = 0; lane < 8; ++lane) {
                if (!hit[lane] || t_dist[lane] >= records->t[lane]) {
                    continue;
                }

                const vec3d normal = mesh_triangle_normal(
                    mesh,
                    i0,
                    i1,
                    i2,
                    u_bary[lane],
                    v_bary[lane],
                    geometric_normal
                );
                const vec2d uv = mesh_triangle_uv(
                    mesh,
                    i0,
                    i1,
                    i2,
                    u_bary[lane],
                    v_bary[lane]
                );

                records->hit[lane] = 1;
                records->object_type[lane] = SCENE_OBJECT_MESH;
                records->object_index[lane] = m;
                records->t[lane] = t_dist[lane];

                records->point.x[lane] = rays->origin.x[lane] +
                    rays->direction.x[lane] * t_dist[lane];
                records->point.y[lane] = rays->origin.y[lane] +
                    rays->direction.y[lane] * t_dist[lane];
                records->point.z[lane] = rays->origin.z[lane] +
                    rays->direction.z[lane] * t_dist[lane];

                records->normal.x[lane] = normal.x;
                records->normal.y[lane] = normal.y;
                records->normal.z[lane] = normal.z;
                records->uv.u[lane] = uv.u;
                records->uv.v[lane] = uv.v;
                records->mat[lane] = mesh->material;
            }
        }
    }
}
