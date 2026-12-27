#include <float.h>
#include <immintrin.h>

#include <renderer3d/scene/intersect.h>

int scene_intersect_ray(
    const scene *s,
    ray3d ray,
    hit_record *record
) {
    *record = (hit_record){0};
    record->t = FLT_MAX;

    scene_intersect_spheres(s, ray, record);
    scene_intersect_planes(s, ray, record);
    scene_intersect_disks(s, ray, record);
    scene_intersect_rectangles(s, ray, record);
    scene_intersect_triangles(s, ray, record);
    scene_intersect_meshes(s, ray, record);
    scene_intersect_cylinders(s, ray, record);
    scene_intersect_cones(s, ray, record);
    scene_intersect_capsules(s, ray, record);
    scene_intersect_tori(s, ray, record);
    scene_intersect_aabbs(s, ray, record);
    scene_intersect_annuli(s, ray, record);
    scene_intersect_quads(s, ray, record);

    if (record->hit && record->object_type != SCENE_OBJECT_MESH) {
        record->uv = (vec2d){0.0f, 0.0f};
    }

    return record->hit;
}

void scene_intersect_ray_x8(
    const scene *s,
    const ray3dx8 *restrict rays,
    hit_recordx8 *restrict records
) {
    *records = (hit_recordx8){0};

    _mm256_storeu_ps(
        records->t,
        _mm256_set1_ps(FLT_MAX)
    );

    scene_intersect_spheres_x8(s, rays, records);
    scene_intersect_planes_x8(s, rays, records);
    scene_intersect_disks_x8(s, rays, records);
    scene_intersect_rectangles_x8(s, rays, records);
    scene_intersect_triangles_x8(s, rays, records);
    scene_intersect_meshes_x8(s, rays, records);
    scene_intersect_cylinders_x8(s, rays, records);
    scene_intersect_cones_x8(s, rays, records);
    scene_intersect_capsules_x8(s, rays, records);
    scene_intersect_tori_x8(s, rays, records);
    scene_intersect_aabbs_x8(s, rays, records);
    scene_intersect_annuli_x8(s, rays, records);
    scene_intersect_quads_x8(s, rays, records);

    for (int lane = 0; lane < 8; ++lane) {
        if (!records->hit[lane] ||
            records->object_type[lane] != SCENE_OBJECT_MESH) {
            records->uv.u[lane] = 0.0f;
            records->uv.v[lane] = 0.0f;
        }
    }
}
