#include <assert.h>
#include <math.h>
#include <stdio.h>

#include <mat4/mat4.h>
#include <mat4/comp.h>
#include <rt2constants.h>
#include <vec3d/comp.h>
#include <vec3d/vector.h>

static void test_mat4_vec4_and_homogeneous(void)
{
    const mat4 m = {{
        {2.0f, 0.0f, 0.0f, 3.0f},
        {0.0f, 3.0f, 0.0f, 4.0f},
        {0.0f, 0.0f, 4.0f, 5.0f},
        {0.0f, 0.0f, 1.0f, 2.0f}
    }};

    const vec4d v = {1.0f, 2.0f, 3.0f, 1.0f};
    check_vec4d(mat4_transform_vec4(m, v), (vec4d){5.0f, 10.0f, 17.0f, 5.0f});

    /* Perspective divide by w = 5. */
    check_vec3d(
        mat4_transform_point(m, (vec3d){1.0f, 2.0f, 3.0f}),
        (vec3d){1.0f, 2.0f, 17.0f / 5.0f}
    );

    /* Direction ignores translation and last row, preserves length. */
    const vec3d dir = {1.0f, 1.0f, 1.0f};
    check_vec3d(mat4_transform_direction(m, dir), (vec3d){2.0f, 3.0f, 4.0f});
}

static void test_mat4_normals(void)
{
    /* Non-uniform scale must preserve orthogonality between tangent and normal. */
    const mat4 m = mat4_mul(
        mat4_rotate_axis((vec3d){1.0f, 1.0f, 0.0f}, 0.55f),
        mat4_scale_xyz((vec3d){3.0f, 0.5f, 2.0f})
    );
    const vec3d tangent = vec3d_normalize((vec3d){1.0f, 1.0f, 0.0f});
    const vec3d normal = vec3d_normalize((vec3d){-1.0f, 1.0f, 0.0f});

    const vec3d t_out = mat4_transform_direction(m, tangent);
    const vec3d n_out = mat4_transform_normal(m, normal);

    assert(fabsf(vec3d_length(n_out) - 1.0f) <= 1e-4f);
    assert(fabsf(vec3d_dot(t_out, n_out)) <= 1e-4f);

    /* Singular upper 3x3 returns zero vector. */
    const mat4 flat = mat4_scale_xyz((vec3d){1.0f, 0.0f, 1.0f});
    check_vec3d(mat4_transform_normal(flat, (vec3d){0.0f, 1.0f, 0.0f}), (vec3d){0.0f, 0.0f, 0.0f});

    /* Reflection preserves outward orientation (dot with transformed tangent still 0). */
    const mat4 reflect = mat4_scale_xyz((vec3d){-2.0f, 1.0f, 1.0f});
    const vec3d rn = mat4_transform_normal(reflect, (vec3d){1.0f, 0.0f, 0.0f});
    check_vec3d(rn, (vec3d){-1.0f, 0.0f, 0.0f});
}

static void test_mat4_transform_x8_parity(void)
{
    const mat4 affine = mat4_model(
        (vec3d){3.0f, -2.0f, 5.0f},
        (vec3d){0.4f, -0.7f, 0.2f},
        (vec3d){1.5f, 2.0f, 0.5f}
    );
    const mat4 proj = mat4_perspective(1.0f, 1.6f, 0.5f, 50.0f);

    const vec3dx8 input = {
        {-3.0f, -1.5f, 0.0f, 1.2f, 2.5f, -0.7f, 4.0f, 0.3f},
        { 1.0f, -2.0f, 0.5f, 3.0f, -1.0f, 2.2f, -0.4f, 1.8f},
        {-2.0f, -5.0f, -10.0f, -3.5f, -20.0f, -1.0f, -8.0f, -4.5f}
    };

    vec3dx8 out_pts, exp_pts;
    vec3dx8 out_dirs, exp_dirs;

    mat4_transform_points_x8(&affine, &input, &out_pts);
    mat4_transform_directions_x8(&affine, &input, &out_dirs);

    for (int i = 0; i < 8; ++i) {
        const vec3d v = {input.x[i], input.y[i], input.z[i]};
        const vec3d p = mat4_transform_point(affine, v);
        const vec3d d = mat4_transform_direction(affine, v);
        exp_pts.x[i] = p.x;
        exp_pts.y[i] = p.y;
        exp_pts.z[i] = p.z;
        exp_dirs.x[i] = d.x;
        exp_dirs.y[i] = d.y;
        exp_dirs.z[i] = d.z;
    }
    check_vec3dx8(&out_pts, &exp_pts);
    check_vec3dx8(&out_dirs, &exp_dirs);

    /* Projective parity (perspective divide across all 8 lanes). */
    mat4_transform_points_x8(&proj, &input, &out_pts);
    for (int i = 0; i < 8; ++i) {
        const vec3d v = {input.x[i], input.y[i], input.z[i]};
        const vec3d p = mat4_transform_point(proj, v);
        exp_pts.x[i] = p.x;
        exp_pts.y[i] = p.y;
        exp_pts.z[i] = p.z;
    }
    check_vec3dx8(&out_pts, &exp_pts);
}

void test_mat4_vector(void);

void test_mat4_vector(void)
{
    puts("Testing mat4 vec4 and homogeneous transforms");
    test_mat4_vec4_and_homogeneous();

    puts("Testing mat4 normal transforms");
    test_mat4_normals();

    puts("Testing mat4 x8 SIMD transform parity");
    test_mat4_transform_x8_parity();
}
