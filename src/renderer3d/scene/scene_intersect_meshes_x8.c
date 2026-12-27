#include <immintrin.h>

#include <geometry3d/intersect/aabb.h>
#include <renderer3d/mesh/bvh.h>
#include <renderer3d/scene/intersect.h>

static void pack_aabb_x8(aabb3d bounds, aabb3dx8 *out)
{
    _mm256_storeu_ps(out->min.x, _mm256_set1_ps(bounds.min.x));
    _mm256_storeu_ps(out->min.y, _mm256_set1_ps(bounds.min.y));
    _mm256_storeu_ps(out->min.z, _mm256_set1_ps(bounds.min.z));
    _mm256_storeu_ps(out->max.x, _mm256_set1_ps(bounds.max.x));
    _mm256_storeu_ps(out->max.y, _mm256_set1_ps(bounds.max.y));
    _mm256_storeu_ps(out->max.z, _mm256_set1_ps(bounds.max.z));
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

        for (int lane = 0; lane < 8; ++lane) {
            if (!bounds_hit[lane] || bounds_t[lane] >= records->t[lane]) {
                continue;
            }

            const ray3d lane_ray = {
                .origin = {
                    rays->origin.x[lane],
                    rays->origin.y[lane],
                    rays->origin.z[lane]
                },
                .direction = {
                    rays->direction.x[lane],
                    rays->direction.y[lane],
                    rays->direction.z[lane]
                }
            };

            mesh_ray_hit hit;
            if (!mesh_intersect_ray(
                    mesh,
                    lane_ray,
                    records->t[lane],
                    &hit
                )) {
                continue;
            }

            records->hit[lane] = 1;
            records->object_type[lane] = SCENE_OBJECT_MESH;
            records->object_index[lane] = m;
            records->t[lane] = hit.t;
            records->point.x[lane] = hit.point.x;
            records->point.y[lane] = hit.point.y;
            records->point.z[lane] = hit.point.z;
            records->normal.x[lane] = hit.normal.x;
            records->normal.y[lane] = hit.normal.y;
            records->normal.z[lane] = hit.normal.z;
            records->uv.u[lane] = hit.uv.u;
            records->uv.v[lane] = hit.uv.v;
            records->mat[lane] = mesh->material;
        }
    }
}
