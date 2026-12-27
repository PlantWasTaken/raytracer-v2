#include <assert.h>
#include <math.h>
#include <stdio.h>

#include <mat4/mat4.h>
#include <mat4/comp.h>
#include <rt2constants.h>
#include <vec3d/comp.h>

static void test_mat4_determinant_cases(void)
{
    assert_near(mat4_determinant(MAT4_IDENTITY), 1.0f);
    assert_near(mat4_determinant(MAT4_ZERO), 0.0f);
    assert_near(mat4_determinant(mat4_scale_xyz((vec3d){2.0f, 3.0f, 4.0f})), 24.0f);
    assert_near(mat4_determinant(mat4_scale_xyz((vec3d){-2.0f, 3.0f, 4.0f})), -24.0f);
    assert_near(mat4_determinant(mat4_rotate_axis((vec3d){1.0f, 2.0f, 3.0f}, 0.9f)), 1.0f);

    const mat4 general = {{
        { 1.0f,  2.0f,  0.0f,  1.0f},
        { 0.0f,  1.0f,  3.0f, -1.0f},
        { 2.0f,  0.0f,  1.0f,  0.0f},
        { 1.0f, -1.0f,  2.0f,  3.0f}
    }};
    /* Laplace expansion along row 0 gives 2 + 42 + 0 + 9 = 53. */
    assert_near(mat4_determinant(general), 53.0f);
}

static void test_mat4_inverse_and_spaces(void)
{
    /* Affine model inverse and world <-> local round-trip. */
    const mat4 local_to_world = mat4_model(
        (vec3d){4.0f, -3.0f, 8.0f},
        (vec3d){0.35f, -1.1f, 0.25f},
        (vec3d){2.0f, 0.5f, 3.0f}
    );
    mat4 world_to_local;
    assert(mat4_try_inverse(local_to_world, &world_to_local));
    check_mat4_tol(mat4_mul(local_to_world, world_to_local), MAT4_IDENTITY, 1e-4f);
    check_mat4_tol(mat4_mul(world_to_local, local_to_world), MAT4_IDENTITY, 1e-4f);

    const vec3d local_pt = {1.2f, -0.8f, 2.4f};
    const vec3d world_pt = mat4_transform_point(local_to_world, local_pt);
    const vec3d round_trip = mat4_transform_point(world_to_local, world_pt);
    assert(fabsf(round_trip.x - local_pt.x) <= 1e-5f);
    assert(fabsf(round_trip.y - local_pt.y) <= 1e-5f);
    assert(fabsf(round_trip.z - local_pt.z) <= 1e-5f);

    /* Non-affine perspective matrix inverse. */
    const mat4 proj = mat4_perspective(60.0f * DEG_TO_RAD, 16.0f / 9.0f, 0.1f, 100.0f);
    assert(!mat4_is_affine(proj));
    const mat4 proj_inv = mat4_inverse(proj);
    check_mat4_tol(mat4_mul(proj, proj_inv), MAT4_IDENTITY, 1e-4f);

    /* View-projection composition check. */
    const mat4 view = mat4_look_at(
        (vec3d){0.0f, 2.0f, 5.0f},
        (vec3d){0.0f, 0.0f, 0.0f},
        (vec3d){0.0f, 1.0f, 0.0f}
    );
    const mat4 vp = mat4_mul(proj, view);
    mat4 vp_inv;
    assert(mat4_try_inverse(vp, &vp_inv));
    check_mat4_tol(mat4_mul(vp, vp_inv), MAT4_IDENTITY, 1e-4f);

    /* Singular matrices fail cleanly. */
    mat4 singular = mat4_scale_xyz((vec3d){1.0f, 0.0f, 1.0f});
    mat4 out = MAT4_IDENTITY;
    assert(!mat4_try_inverse(singular, &out));
    check_mat4(out, MAT4_ZERO);
    check_mat4(mat4_inverse(MAT4_ZERO), MAT4_ZERO);
    assert(!mat4_try_inverse(MAT4_IDENTITY, NULL));
}

void test_mat4_inverse(void);

void test_mat4_inverse(void)
{
    puts("Testing mat4 determinant");
    test_mat4_determinant_cases();

    puts("Testing mat4 inverse and coordinate spaces");
    test_mat4_inverse_and_spaces();
}
