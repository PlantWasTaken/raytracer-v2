#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <geometry3d/intersect/triangle.h>
#include <renderer3d/image/types.h>
#include <renderer3d/material/scatter.h>
#include <renderer3d/mesh/bvh.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/render/render.h>
#include <renderer3d/scene/intersect.h>
#include <renderer3d/scene/scene.h>
#include <renderer3d/texture/texture.h>
#include <vec3d/vec3d.h>

void test_renderer3d_mesh(void);

static void mesh_assert_near(float a, float b)
{
    assert(fabsf(a - b) < 1e-4f);
}

static void mesh_assert_vec3(vec3d a, vec3d b)
{
    mesh_assert_near(a.x, b.x);
    mesh_assert_near(a.y, b.y);
    mesh_assert_near(a.z, b.z);
}

static void test_mesh_bounds_compute(void)
{
    puts("Testing mesh bounds computation");

    const vec3d vertices[] = {
        {-2.0f, 1.0f, 5.0f},
        {3.0f, -4.0f, 2.0f},
        {0.5f, 2.5f, -1.0f}
    };

    const aabb3d bounds = mesh_bounds_compute(vertices, 3U);
    mesh_assert_vec3(bounds.min, (vec3d){-2.0f, -4.0f, -1.0f});
    mesh_assert_vec3(bounds.max, (vec3d){3.0f, 2.5f, 5.0f});

    const aabb3d empty = mesh_bounds_compute(NULL, 0U);
    mesh_assert_vec3(empty.min, (vec3d){0.0f, 0.0f, 0.0f});
    mesh_assert_vec3(empty.max, (vec3d){0.0f, 0.0f, 0.0f});
}

static void test_mesh_transform_apply(void)
{
    puts("Testing mesh transform apply");

    const mesh_transform identity = mesh_transform_identity();
    mesh_assert_vec3(identity.translation, (vec3d){0.0f, 0.0f, 0.0f});
    mesh_assert_vec3(identity.rotation, (vec3d){0.0f, 0.0f, 0.0f});
    mesh_assert_vec3(identity.scale, (vec3d){1.0f, 1.0f, 1.0f});

    vec3d vertices[] = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    vec3d normals[] = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };

    const float half_pi = 1.57079632679f;
    const mesh_transform transform = {
        .translation = {0.0f, 2.0f, 0.0f},
        .rotation = {0.0f, half_pi, 0.0f},
        .scale = {2.0f, 2.0f, 2.0f}
    };

    mesh_transform_apply(vertices, 2U, normals, transform);

    /* Scale, rotate Y +90 deg: (x,z) -> (z,-x), then translate. */
    mesh_assert_vec3(vertices[0], (vec3d){0.0f, 2.0f, -2.0f});
    mesh_assert_vec3(vertices[1], (vec3d){0.0f, 4.0f, 0.0f});
    mesh_assert_vec3(normals[0], (vec3d){0.0f, 0.0f, -1.0f});
    mesh_assert_vec3(normals[1], (vec3d){0.0f, 1.0f, 0.0f});

    /* Non-uniform scale uses inverse-transpose scaling for normals. */
    vec3d sparse_vertices[] = {
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f}
    };
    vec3d sparse_normals[] = {
        {1.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 0.0f}
    };
    const mesh_transform non_uniform = {
        .translation = {0.0f, 0.0f, 0.0f},
        .rotation = {0.0f, 0.0f, 0.0f},
        .scale = {2.0f, 1.0f, 1.0f}
    };

    mesh_transform_apply(
        sparse_vertices,
        2U,
        sparse_normals,
        non_uniform
    );

    mesh_assert_vec3(sparse_normals[0], (vec3d){1.0f, 0.0f, 0.0f});
    mesh_assert_vec3(
        sparse_normals[1],
        vec3d_normalize((vec3d){0.5f, 1.0f, 0.0f})
    );
}

static void test_mesh_triangle_normal(void)
{
    puts("Testing mesh triangle normal interpolation");

    const vec3d vertices[] = {
        {-1.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    const vec3d normals[] = {
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {1.0f, 0.0f, 0.0f}
    };
    const triangle_mesh mesh = {
        .vertices = (vec3d *)vertices,
        .vertex_count = 3U,
        .vertex_normals = (vec3d *)normals,
        .indices = NULL,
        .triangle_count = 0U,
        .bounds = {{-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
        .material = {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f},
                     MATERIAL_DIFFUSE, 1.0f}
    };
    const vec3d geometric = {0.0f, 0.0f, 1.0f};

    /* u = weight of i1, v = weight of i2, w = 1-u-v = weight of i0. */
    const vec3d normal = mesh_triangle_normal(
        &mesh,
        0U,
        1U,
        2U,
        0.2f,
        0.3f,
        geometric
    );
    const vec3d expected = vec3d_normalize(
        (vec3d){0.3f, 0.5f, 0.2f}
    );
    mesh_assert_vec3(normal, expected);
    mesh_assert_near(vec3d_length(normal), 1.0f);

    /* Normals must be oriented like the geometric winding normal. */
    const vec3d flipped_normals[] = {
        {0.0f, 0.0f, -1.0f},
        {0.0f, 0.0f, -1.0f},
        {0.0f, 0.0f, -1.0f}
    };
    triangle_mesh flipped_mesh = mesh;
    flipped_mesh.vertex_normals = (vec3d *)flipped_normals;
    const vec3d oriented = mesh_triangle_normal(
        &flipped_mesh,
        0U,
        1U,
        2U,
        0.2f,
        0.3f,
        geometric
    );
    mesh_assert_vec3(oriented, geometric);

    /* Zero-length interpolation falls back to the geometric normal. */
    const vec3d zero_normals[] = {
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f}
    };
    triangle_mesh zero_mesh = mesh;
    zero_mesh.vertex_normals = (vec3d *)zero_normals;
    mesh_assert_vec3(
        mesh_triangle_normal(&zero_mesh, 0U, 1U, 2U, 0.2f, 0.3f,
                             geometric),
        geometric
    );

    /* Missing vertex normals fall back to the geometric normal. */
    triangle_mesh flat_mesh = mesh;
    flat_mesh.vertex_normals = NULL;
    mesh_assert_vec3(
        mesh_triangle_normal(&flat_mesh, 0U, 1U, 2U, 0.2f, 0.3f,
                             geometric),
        geometric
    );
}

static void test_triangle_barycentric(void)
{
    puts("Testing triangle barycentric intersection");

    const triangle3d tri = {
        .a = {0.0f, 0.0f, 0.0f},
        .b = {1.0f, 0.0f, 0.0f},
        .c = {0.0f, 1.0f, 0.0f}
    };
    const ray3d ray = {
        .origin = {0.2f, 0.3f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };

    float t = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    assert(triangle3d_intersect_ray_barycentric(tri, ray, &t, &u, &v));
    mesh_assert_near(t, 5.0f);
    mesh_assert_near(u, 0.2f);
    mesh_assert_near(v, 0.3f);

    float plain_t = 0.0f;
    assert(triangle3d_intersect_ray(tri, ray, &plain_t));
    mesh_assert_near(plain_t, 5.0f);

    const ray3d miss = {
        .origin = {0.9f, 0.9f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };
    t = 1.0f;
    u = 1.0f;
    v = 1.0f;
    assert(!triangle3d_intersect_ray_barycentric(tri, miss, &t, &u, &v));
    mesh_assert_near(t, 0.0f);
    mesh_assert_near(u, 0.0f);
    mesh_assert_near(v, 0.0f);
}

static void test_triangle_barycentric_x8(void)
{
    puts("Testing x8 triangle barycentric intersection");

    triangle3dx8 packed;
    for (int component = 0; component < 3; ++component) {
        (void)component;
    }

    const triangle3d tri = {
        .a = {0.0f, 0.0f, 0.0f},
        .b = {1.0f, 0.0f, 0.0f},
        .c = {0.0f, 1.0f, 0.0f}
    };
    float tri_a[3] = {tri.a.x, tri.a.y, tri.a.z};
    float tri_b[3] = {tri.b.x, tri.b.y, tri.b.z};
    float tri_c[3] = {tri.c.x, tri.c.y, tri.c.z};
    for (int lane = 0; lane < 8; ++lane) {
        packed.a.x[lane] = tri_a[0];
        packed.a.y[lane] = tri_a[1];
        packed.a.z[lane] = tri_a[2];
        packed.b.x[lane] = tri_b[0];
        packed.b.y[lane] = tri_b[1];
        packed.b.z[lane] = tri_b[2];
        packed.c.x[lane] = tri_c[0];
        packed.c.y[lane] = tri_c[1];
        packed.c.z[lane] = tri_c[2];
    }

    ray3dx8 rays;
    float expected_u[8];
    float expected_v[8];
    for (int lane = 0; lane < 8; ++lane) {
        if (lane < 7) {
            expected_u[lane] = 0.05f * (float)(lane + 1);
            expected_v[lane] = 0.1f;
        } else {
            expected_u[lane] = 0.0f;
            expected_v[lane] = 0.0f;
        }
        rays.origin.x[lane] = (lane < 7) ? expected_u[lane] : 0.8f;
        rays.origin.y[lane] = (lane < 7) ? expected_v[lane] : 0.8f;
        rays.origin.z[lane] = 5.0f;
        rays.direction.x[lane] = 0.0f;
        rays.direction.y[lane] = 0.0f;
        rays.direction.z[lane] = -1.0f;
    }

    int hit[8];
    float t[8];
    float u[8];
    float v[8];
    triangle3dx8_intersect_ray_barycentric(
        &packed,
        &rays,
        hit,
        t,
        u,
        v
    );

    for (int lane = 0; lane < 8; ++lane) {
        if (lane < 7) {
            assert(hit[lane] == 1);
            mesh_assert_near(t[lane], 5.0f);
            mesh_assert_near(u[lane], expected_u[lane]);
            mesh_assert_near(v[lane], expected_v[lane]);
        } else {
            assert(hit[lane] == 0);
            mesh_assert_near(t[lane], 0.0f);
            mesh_assert_near(u[lane], 0.0f);
            mesh_assert_near(v[lane], 0.0f);
        }
    }

    /* The non-barycentric entry point must agree with the new one. */
    int plain_hit[8];
    float plain_t[8];
    triangle3dx8_intersect_ray(&packed, &rays, plain_hit, plain_t);
    for (int lane = 0; lane < 8; ++lane) {
        assert(plain_hit[lane] == hit[lane]);
        mesh_assert_near(plain_t[lane], t[lane]);
    }
}

static void test_scene_mesh_geometric_and_bounds(void)
{
    puts("Testing scene mesh intersection, bounds and ownership");
    scene s = scene_create();
    const material mat = {
        .albedo = {0.2f, 0.4f, 0.6f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    vec3d vertices[] = {
        {-1.0f, -1.0f, 0.0f},
        {1.0f, -1.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    uint32_t indices[] = {0U, 1U, 2U};

    assert(scene_add_triangle_mesh(
        &s,
        vertices,
        3U,
        NULL,
        NULL,
        indices,
        1U,
        mat
    ));
    assert(s.mesh_count == 1U);
    mesh_assert_vec3(s.meshes[0].bounds.min, (vec3d){-1.0f, -1.0f, 0.0f});
    mesh_assert_vec3(s.meshes[0].bounds.max, (vec3d){1.0f, 1.0f, 0.0f});

    /* Mutate caller data; the scene must own its copy. */
    vertices[0] = (vec3d){100.0f, 100.0f, 100.0f};
    indices[0] = 2U;

    hit_record record = {0};
    record.t = 1e30f;
    const ray3d ray = {
        .origin = {0.0f, 0.0f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };
    assert(scene_intersect_ray(&s, ray, &record) == 1);
    assert(record.hit == 1);
    assert(record.object_type == SCENE_OBJECT_MESH);
    assert(record.object_index == 0U);
    mesh_assert_near(record.t, 5.0f);
    mesh_assert_vec3(record.point, (vec3d){0.0f, 0.0f, 0.0f});
    mesh_assert_vec3(record.normal, (vec3d){0.0f, 0.0f, 1.0f});
    mesh_assert_near(record.mat.albedo.r, 0.2f);
    mesh_assert_near(record.mat.albedo.g, 0.4f);
    mesh_assert_near(record.mat.albedo.b, 0.6f);

    /* A ray outside the mesh bounds must be rejected. */
    hit_record miss = {0};
    miss.t = 1e30f;
    const ray3d outside = {
        .origin = {5.0f, 5.0f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };
    assert(scene_intersect_ray(&s, outside, &miss) == 0);
    assert(miss.hit == 0);

    scene_destroy(&s);
}

static void test_scene_mesh_smooth_normals(void)
{
    puts("Testing scene mesh smooth normal interpolation");
    scene s = scene_create();
    const material mat = {
        .albedo = {1.0f, 1.0f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.52f
    };

    vec3d vertices[] = {
        {-1.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    vec3d normals[] = {
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {1.0f, 0.0f, 0.0f}
    };
    uint32_t indices[] = {0U, 1U, 2U};

    assert(scene_add_triangle_mesh(
        &s,
        vertices,
        3U,
        normals,
        NULL,
        indices,
        1U,
        mat
    ));

    /* Hit at barycentric u = 0.2 (vertex 1), v = 0.3 (vertex 2),
     * w = 0.5 (vertex 0): point (-0.3, 0.3, 0). */
    hit_record record = {0};
    record.t = 1e30f;
    const ray3d ray = {
        .origin = {-0.3f, 0.3f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };
    assert(scene_intersect_ray(&s, ray, &record) == 1);
    const vec3d expected = vec3d_normalize((vec3d){0.3f, 0.5f, 0.2f});
    mesh_assert_vec3(record.normal, expected);
    mesh_assert_near(vec3d_length(record.normal), 1.0f);

    scene_destroy(&s);
}

static void test_scene_mesh_x8_parity_and_occlusion(void)
{
    puts("Testing x8 mesh intersection parity and occlusion");
    const material mesh_mat = {
        .albedo = {0.9f, 0.8f, 0.7f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.5f
    };
    const material plane_mat = {
        .albedo = {0.1f, 0.2f, 0.3f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    vec3d vertices[] = {
        {-1.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    vec3d normals[] = {
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {1.0f, 0.0f, 0.0f}
    };
    uint32_t indices[] = {0U, 1U, 2U};

    scene mesh_only = scene_create();
    assert(scene_add_triangle_mesh(
        &mesh_only,
        vertices,
        3U,
        normals,
        NULL,
        indices,
        1U,
        mesh_mat
    ));

    ray3dx8 rays;
    for (int lane = 0; lane < 8; ++lane) {
        if (lane < 7) {
            const float u = 0.05f * (float)(lane + 1);
            const float v = 0.1f;
            const float w = 1.0f - u - v;
            rays.origin.x[lane] = -w + u;
            rays.origin.y[lane] = v;
            rays.origin.z[lane] = 5.0f;
        } else {
            rays.origin.x[lane] = 5.0f;
            rays.origin.y[lane] = 5.0f;
            rays.origin.z[lane] = 5.0f;
        }
        rays.direction.x[lane] = 0.0f;
        rays.direction.y[lane] = 0.0f;
        rays.direction.z[lane] = -1.0f;
    }

    hit_recordx8 records = {0};
    scene_intersect_ray_x8(&mesh_only, &rays, &records);
    for (int lane = 0; lane < 8; ++lane) {
        if (lane < 7) {
            assert(records.hit[lane] == 1);
            assert(records.object_type[lane] == SCENE_OBJECT_MESH);
            assert(records.object_index[lane] == 0U);
            mesh_assert_near(records.t[lane], 5.0f);

            const ray3d scalar_ray = {
                .origin = {
                    rays.origin.x[lane],
                    rays.origin.y[lane],
                    rays.origin.z[lane]
                },
                .direction = {0.0f, 0.0f, -1.0f}
            };
            hit_record scalar_record = {0};
            scalar_record.t = 1e30f;
            assert(scene_intersect_ray(&mesh_only, scalar_ray,
                                       &scalar_record) == 1);
            assert(scalar_record.object_type == SCENE_OBJECT_MESH);
            mesh_assert_near(records.t[lane], scalar_record.t);
            mesh_assert_near(
                records.normal.x[lane],
                scalar_record.normal.x
            );
            mesh_assert_near(
                records.normal.y[lane],
                scalar_record.normal.y
            );
            mesh_assert_near(
                records.normal.z[lane],
                scalar_record.normal.z
            );
            mesh_assert_near(
                records.mat[lane].albedo.r,
                mesh_mat.albedo.r
            );
        } else {
            assert(records.hit[lane] == 0);
        }
    }

    /* A closer plane hit must not be overwritten by the mesh x8 pass. */
    scene with_plane = scene_create();
    assert(scene_add_triangle_mesh(
        &with_plane,
        vertices,
        3U,
        normals,
        NULL,
        indices,
        1U,
        mesh_mat
    ));
    assert(scene_add_plane(
        &with_plane,
        (plane3d){
            .point = {0.0f, 0.0f, 2.0f},
            .normal = {0.0f, 0.0f, 1.0f}
        },
        plane_mat
    ));

    hit_recordx8 occluded = {0};
    scene_intersect_ray_x8(&with_plane, &rays, &occluded);
    for (int lane = 0; lane < 8; ++lane) {
        assert(occluded.hit[lane] == 1);
        assert(occluded.object_type[lane] == SCENE_OBJECT_PLANE);
        mesh_assert_near(occluded.t[lane], 3.0f);
        mesh_assert_near(occluded.mat[lane].albedo.r, 0.1f);
    }

    scene_destroy(&with_plane);
    scene_destroy(&mesh_only);
}

static void test_scene_add_mesh_validation(void)
{
    puts("Testing mesh add validation");
    scene s = scene_create();
    const material mat = {
        .albedo = {1.0f, 1.0f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    vec3d vertices[] = {
        {0.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    uint32_t bad_indices[] = {0U, 1U, 3U};

    assert(!scene_add_triangle_mesh(
        &s,
        vertices,
        3U,
        NULL,
        NULL,
        bad_indices,
        1U,
        mat
    ));
    assert(s.mesh_count == 0U);
    assert(!scene_add_triangle_mesh(
        &s,
        NULL,
        3U,
        NULL,
        NULL,
        bad_indices,
        1U,
        mat
    ));
    assert(!scene_add_triangle_mesh(&s, vertices, 0U, NULL, NULL,
                                    bad_indices, 0U, mat));
    assert(s.mesh_count == 0U);

    scene_destroy(&s);
}

static void test_render_path_sees_mesh(void)
{
    puts("Testing path renderer sees mesh geometry");
    scene s = scene_create();
    const material black = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    vec3d vertices[] = {
        {-1000.0f, -1000.0f, -1.0f},
        {1000.0f, -1000.0f, -1.0f},
        {0.0f, 1000.0f, -1.0f}
    };
    uint32_t indices[] = {0U, 1U, 2U};
    assert(scene_add_triangle_mesh(
        &s,
        vertices,
        3U,
        NULL,
        NULL,
        indices,
        1U,
        black
    ));

    const camera3d camera = {
        .position = {0.0f, 0.0f, 0.0f},
        .forward = {0.0f, 0.0f, -1.0f},
        .right = {1.0f, 0.0f, 0.0f},
        .up = {0.0f, 1.0f, 0.0f},
        .fov = 1.0f,
        .half_height = 1.0f,
        .half_width = 1.0f
    };

    image output = {
        .width = 8U,
        .height = 1U,
        .pixels = calloc(8U, sizeof(color))
    };
    assert(output.pixels != NULL);

    const color background = {0.2f, 0.4f, 0.6f};
    renderer3d_render_path(&s, &camera, &output, background, 1U, 1U);

    for (size_t i = 0U; i < 8U; ++i) {
        /* The black diffuse mesh absorbs all incoming radiance. */
        mesh_assert_near(output.pixels[i].r, 0.0f);
        mesh_assert_near(output.pixels[i].g, 0.0f);
        mesh_assert_near(output.pixels[i].b, 0.0f);
    }

    free(output.pixels);
    scene_destroy(&s);
}

static void test_mesh_uv_interpolation_and_texture_resolve(void)
{
    puts("Testing mesh UV interpolation and texture material resolve");
    scene s = scene_create();
    color pixels[4] = {
        {.r = 1.0f, .g = 0.0f, .b = 0.0f},
        {.r = 0.0f, .g = 1.0f, .b = 0.0f},
        {.r = 0.0f, .g = 0.0f, .b = 1.0f},
        {.r = 1.0f, .g = 1.0f, .b = 1.0f}
    };
    texture2d texture = {
        .width = 2U,
        .height = 2U,
        .pixels = pixels,
        .alpha = NULL,
        .has_alpha = 0
    };
    material mat = {
        .albedo = {1.0f, 1.0f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    mat.albedo_map = &texture;

    vec3d vertices[3] = {
        {-1.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}
    };
    const vec2d uvs[3] = {
        {0.25f, 0.25f},
        {0.75f, 0.25f},
        {0.25f, 0.75f}
    };
    uint32_t indices[3] = {0U, 1U, 2U};
    assert(scene_add_triangle_mesh(
        &s,
        vertices,
        3U,
        NULL,
        uvs,
        indices,
        1U,
        mat
    ));

    /* u = 0.2 weights vertex 1, v = 0.3 weights vertex 2. */
    hit_record record = {0};
    record.t = 1e30f;
    const ray3d ray = {
        .origin = {-0.3f, 0.3f, 5.0f},
        .direction = {0.0f, 0.0f, -1.0f}
    };
    assert(scene_intersect_ray(&s, ray, &record) == 1);
    mesh_assert_near(record.uv.u, 0.35f);
    mesh_assert_near(record.uv.v, 0.40f);
    assert(record.mat.albedo_map == &texture);

    material resolved = material_resolve(record.mat, record.uv);
    assert(resolved.albedo_map == NULL);
    mesh_assert_near(resolved.albedo.r, 0.62f);
    mesh_assert_near(resolved.albedo.g, 0.20f);
    mesh_assert_near(resolved.albedo.b, 0.30f);

    /* x8 hits must carry the same UV as scalar hits in every lane. */
    ray3dx8 rays;
    for (int lane = 0; lane < 8; ++lane) {
        rays.direction.x[lane] = 0.0f;
        rays.direction.y[lane] = 0.0f;
        rays.direction.z[lane] = -1.0f;
        if (lane < 7) {
            const float u = 0.05f * (float)(lane + 1);
            const float v = 0.15f;
            const float w = 1.0f - u - v;
            rays.origin.x[lane] = w * vertices[0].x + u * vertices[1].x +
                v * vertices[2].x;
            rays.origin.y[lane] = w * vertices[0].y + u * vertices[1].y +
                v * vertices[2].y;
            rays.origin.z[lane] = 5.0f;
        } else {
            rays.origin.x[lane] = 5.0f;
            rays.origin.y[lane] = 5.0f;
            rays.origin.z[lane] = 5.0f;
        }
    }

    hit_recordx8 records = {0};
    scene_intersect_ray_x8(&s, &rays, &records);
    for (int lane = 0; lane < 8; ++lane) {
        if (lane < 7) {
            const float u = 0.05f * (float)(lane + 1);
            const float v = 0.15f;
            const float w = 1.0f - u - v;
            const float expected_u =
                w * uvs[0].u + u * uvs[1].u + v * uvs[2].u;
            const float expected_v =
                w * uvs[0].v + u * uvs[1].v + v * uvs[2].v;
            assert(records.hit[lane] == 1);
            assert(records.object_type[lane] == SCENE_OBJECT_MESH);
            mesh_assert_near(records.uv.u[lane], expected_u);
            mesh_assert_near(records.uv.v[lane], expected_v);
            assert(records.mat[lane].albedo_map == &texture);

            const ray3d scalar_ray = {
                .origin = {
                    rays.origin.x[lane],
                    rays.origin.y[lane],
                    rays.origin.z[lane]
                },
                .direction = {0.0f, 0.0f, -1.0f}
            };
            hit_record scalar_record = {0};
            scalar_record.t = 1e30f;
            assert(scene_intersect_ray(&s, scalar_ray, &scalar_record) == 1);
            mesh_assert_near(records.uv.u[lane], scalar_record.uv.u);
            mesh_assert_near(records.uv.v[lane], scalar_record.uv.v);
        } else {
            assert(records.hit[lane] == 0);
        }
    }

    scene_destroy(&s);

    /* A mesh without UVs reports (0,0). */
    scene flat_scene = scene_create();
    assert(scene_add_triangle_mesh(
        &flat_scene,
        vertices,
        3U,
        NULL,
        NULL,
        indices,
        1U,
        mat
    ));
    hit_record flat_record = {0};
    flat_record.t = 1e30f;
    assert(scene_intersect_ray(&flat_scene, ray, &flat_record) == 1);
    mesh_assert_near(flat_record.uv.u, 0.0f);
    mesh_assert_near(flat_record.uv.v, 0.0f);
    scene_destroy(&flat_scene);
}

static void test_mesh_bvh_parity(void)
{
    puts("Testing mesh BVH parity with linear scan");

    enum { GRID = 8, SIDE = GRID + 1 };
    vec3d vertices[SIDE * SIDE];
    vec2d uvs[SIDE * SIDE];
    uint32_t indices[GRID * GRID * 6U];
    uint32_t vertex_count = 0U;
    uint32_t index_count = 0U;

    for (int y = 0; y < SIDE; ++y) {
        for (int x = 0; x < SIDE; ++x) {
            const float fx = (float)x / (float)GRID;
            const float fy = (float)y / (float)GRID;
            vertices[vertex_count] = (vec3d){
                (fx - 0.5f) * 8.0f,
                (fy - 0.5f) * 8.0f,
                0.0f
            };
            uvs[vertex_count] = (vec2d){fx, fy};
            vertex_count++;
        }
    }
    for (int y = 0; y < GRID; ++y) {
        for (int x = 0; x < GRID; ++x) {
            const uint32_t i0 = (uint32_t)(y * SIDE + x);
            const uint32_t i1 = i0 + 1U;
            const uint32_t i2 = i0 + (uint32_t)SIDE;
            const uint32_t i3 = i2 + 1U;
            indices[index_count++] = i0;
            indices[index_count++] = i1;
            indices[index_count++] = i3;
            indices[index_count++] = i0;
            indices[index_count++] = i3;
            indices[index_count++] = i2;
        }
    }

    const material mat = {
        .albedo = {0.7f, 0.7f, 0.7f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f
    };

    scene s = scene_create();
    assert(scene_add_triangle_mesh(
        &s,
        vertices,
        vertex_count,
        NULL,
        uvs,
        indices,
        index_count / 3U,
        mat
    ));
    assert(s.mesh_count == 1U);
    assert(s.meshes[0].bvh_nodes != NULL);
    assert(s.meshes[0].bvh_triangles != NULL);
    assert(s.meshes[0].bvh_node_count > 0U);

    /* Same mesh data with the BVH disabled uses the linear-scan fallback. */
    triangle_mesh linear = s.meshes[0];
    linear.bvh_nodes = NULL;
    linear.bvh_triangles = NULL;
    linear.bvh_node_count = 0U;

    /* Cover direct hits, edges, misses, oblique rays and origins inside
     * the mesh bounds (z = 0 plane is inside the padded box). */
    const ray3d rays[] = {
        {{0.1f, 0.2f, 5.0f}, {0.0f, 0.0f, -1.0f}},
        {{-2.7f, 1.9f, 5.0f}, {0.0f, 0.0f, -1.0f}},
        {{3.2f, -3.1f, 4.0f}, {0.0f, 0.0f, -1.0f}},
        {{6.0f, 0.0f, 5.0f}, {0.0f, 0.0f, -1.0f}},
        {{0.0f, 0.0f, 5.0f}, {0.3f, -0.2f, -1.0f}},
        {{-4.0f, -4.0f, 5.0f}, {-0.25f, 0.15f, -1.0f}},
        {{1.2f, -0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}},
        {{1.2f, -0.5f, -0.5f}, {0.0f, 0.0f, -1.0f}},
        {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
        {{0.0f, 0.0f, 5.0f}, {0.0f, 1.0f, 0.0f}}
    };
    const size_t ray_count = sizeof(rays) / sizeof(rays[0]);

    for (size_t r = 0U; r < ray_count; ++r) {
        mesh_ray_hit bvh_hit = {0};
        mesh_ray_hit linear_hit = {0};
        const int bvh_ok = mesh_intersect_ray(
            &s.meshes[0],
            rays[r],
            1e30f,
            &bvh_hit
        );
        const int linear_ok = mesh_intersect_ray(
            &linear,
            rays[r],
            1e30f,
            &linear_hit
        );
        assert(bvh_ok == linear_ok);
        if (bvh_ok) {
            mesh_assert_near(bvh_hit.t, linear_hit.t);
            mesh_assert_vec3(bvh_hit.point, linear_hit.point);
            mesh_assert_vec3(bvh_hit.normal, linear_hit.normal);
            mesh_assert_near(bvh_hit.uv.u, linear_hit.uv.u);
            mesh_assert_near(bvh_hit.uv.v, linear_hit.uv.v);
        }
    }

    /* A ray starting inside the padded mesh bounds still finds the hit. */
    mesh_ray_hit inside_hit = {0};
    const ray3d inside_ray = {
        {1.2f, -0.5f, 5e-6f},
        {0.0f, 0.0f, -1.0f}
    };
    assert(mesh_intersect_ray(&s.meshes[0], inside_ray, 1e-4f, &inside_hit));
    mesh_assert_near(inside_hit.t, 5e-6f);

    /* max_t bounds are respected and exclude hits at or beyond the limit. */
    mesh_ray_hit bounded = {0};
    const ray3d straight = {{0.1f, 0.2f, 5.0f}, {0.0f, 0.0f, -1.0f}};
    assert(mesh_intersect_ray(&linear, straight, 5.5f, &bounded));
    mesh_assert_near(bounded.t, 5.0f);
    assert(!mesh_intersect_ray(&s.meshes[0], straight, 4.9f, &bounded));

    /* Small meshes stay on the linear path and manual build/destroy is safe. */
    triangle_mesh tiny = {
        .vertices = vertices,
        .vertex_count = 3U,
        .indices = indices,
        .triangle_count = 1U
    };
    assert(!mesh_bvh_build(&tiny));
    mesh_bvh_destroy(&tiny);
    mesh_bvh_destroy(&tiny);

    scene_destroy(&s);
}

void test_renderer3d_mesh(void)
{
    test_mesh_bounds_compute();
    test_mesh_transform_apply();
    test_mesh_triangle_normal();
    test_triangle_barycentric();
    test_triangle_barycentric_x8();
    test_scene_mesh_geometric_and_bounds();
    test_scene_mesh_smooth_normals();
    test_scene_mesh_x8_parity_and_occlusion();
    test_scene_add_mesh_validation();
    test_render_path_sees_mesh();
    test_mesh_uv_interpolation_and_texture_resolve();
    test_mesh_bvh_parity();
}
