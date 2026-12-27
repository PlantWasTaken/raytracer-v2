#include <assert.h>
#include <math.h>
#include <stdio.h>

#include <camera3d/camera.h>
#include <mat4/mat4.h>
#include <mat4/comp.h>
#include <rt2constants.h>
#include <vec3d/comp.h>
#include <vec3d/rotate.h>

static void test_mat4_translate_and_scale(void)
{
    const mat4 t = mat4_translate((vec3d){3.0f, -4.0f, 5.5f});
    check_vec3d(
        mat4_transform_point(t, (vec3d){1.0f, 2.0f, 3.0f}),
        (vec3d){4.0f, -2.0f, 8.5f}
    );
    check_vec3d(
        mat4_transform_direction(t, (vec3d){1.0f, 2.0f, 3.0f}),
        (vec3d){1.0f, 2.0f, 3.0f}
    );

    const mat4 s = mat4_scale_xyz((vec3d){2.0f, 3.0f, -4.0f});
    check_vec3d(
        mat4_transform_point(s, (vec3d){1.5f, -2.0f, 0.5f}),
        (vec3d){3.0f, -6.0f, -2.0f}
    );
}

static void test_mat4_rotations_match_vec3d(void)
{
    const vec3d v = {1.3f, -2.7f, 3.1f};
    const float angle = 0.73f;

    check_vec3d(
        mat4_transform_point(mat4_rotate_x(angle), v),
        vec3d_rotate_x(v, angle)
    );
    check_vec3d(
        mat4_transform_point(mat4_rotate_y(angle), v),
        vec3d_rotate_y(v, angle)
    );
    check_vec3d(
        mat4_transform_point(mat4_rotate_z(angle), v),
        vec3d_rotate_z(v, angle)
    );

    const vec3d axis = {1.0f, 2.0f, -1.5f};
    check_vec3d(
        mat4_transform_point(mat4_rotate_axis(axis, angle), v),
        vec3d_rotate_axis(v, axis, angle)
    );

    /* Unnormalized axis gives same rotation as normalized axis. */
    const vec3d scaled_axis = {axis.x * 5.0f, axis.y * 5.0f, axis.z * 5.0f};
    check_mat4_tol(
        mat4_rotate_axis(axis, angle),
        mat4_rotate_axis(scaled_axis, angle),
        1e-5f
    );

    /* Zero axis falls back to identity. */
    check_mat4(mat4_rotate_axis((vec3d){0.0f, 0.0f, 0.0f}, angle), MAT4_IDENTITY);

    /* 120 degrees around (1,1,1) cycles X -> Y -> Z. */
    check_vec3d(
        mat4_transform_point(
            mat4_rotate_axis((vec3d){1.0f, 1.0f, 1.0f}, 120.0f * DEG_TO_RAD),
            (vec3d){1.0f, 0.0f, 0.0f}
        ),
        (vec3d){0.0f, 1.0f, 0.0f}
    );
}

static void test_mat4_basis_and_look_at(void)
{
    const vec3d right = {0.0f, 1.0f, 0.0f};
    const vec3d up = {0.0f, 0.0f, 1.0f};
    const vec3d forward = {1.0f, 0.0f, 0.0f};
    const mat4 basis = mat4_from_basis(right, up, forward);

    check_vec3d(mat4_transform_direction(basis, (vec3d){1.0f, 0.0f, 0.0f}), right);
    check_vec3d(mat4_transform_direction(basis, (vec3d){0.0f, 1.0f, 0.0f}), up);
    check_vec3d(mat4_transform_direction(basis, (vec3d){0.0f, 0.0f, 1.0f}), forward);

    const vec3d eye = {2.0f, 3.0f, 5.0f};
    const vec3d target = {0.0f, 1.0f, 0.0f};
    const vec3d world_up = {0.0f, 1.0f, 0.0f};
    const mat4 view = mat4_look_at(eye, target, world_up);
    const camera3d cam = camera3d_look_at(eye, target, world_up, 1.0f, 1.0f);

    /* Eye maps to origin. */
    check_vec3d(mat4_transform_point(view, eye), (vec3d){0.0f, 0.0f, 0.0f});

    /* Basis points match camera3d_look_at axes (camera looks along -Z). */
    check_vec3d(
        mat4_transform_point(
            view,
            (vec3d){eye.x + cam.forward.x, eye.y + cam.forward.y, eye.z + cam.forward.z}
        ),
        (vec3d){0.0f, 0.0f, -1.0f}
    );
    check_vec3d(
        mat4_transform_point(
            view,
            (vec3d){eye.x + cam.right.x, eye.y + cam.right.y, eye.z + cam.right.z}
        ),
        (vec3d){1.0f, 0.0f, 0.0f}
    );
    check_vec3d(
        mat4_transform_point(
            view,
            (vec3d){eye.x + cam.up.x, eye.y + cam.up.y, eye.z + cam.up.z}
        ),
        (vec3d){0.0f, 1.0f, 0.0f}
    );

    /* Degenerate look_at cases return identity. */
    check_mat4(mat4_look_at(eye, eye, world_up), MAT4_IDENTITY);
    check_mat4(
        mat4_look_at((vec3d){0.0f, 0.0f, 0.0f}, (vec3d){0.0f, 1.0f, 0.0f}, world_up),
        MAT4_IDENTITY
    );
}

static void test_mat4_projections(void)
{
    const mat4 p = mat4_perspective(PI * 0.5f, 2.0f, 1.0f, 100.0f);
    check_vec3d(mat4_transform_point(p, (vec3d){0.0f, 0.0f, -1.0f}), (vec3d){0.0f, 0.0f, -1.0f});
    check_vec3d(mat4_transform_point(p, (vec3d){0.0f, 0.0f, -100.0f}), (vec3d){0.0f, 0.0f, 1.0f});
    /* Top edge of 90-degree vertical FOV at z = -1 maps to y = +1. */
    check_vec3d(mat4_transform_point(p, (vec3d){0.0f, 1.0f, -1.0f}), (vec3d){0.0f, 1.0f, -1.0f});
    /* Right edge with aspect 2.0 at z = -1 maps to x = +1. */
    check_vec3d(mat4_transform_point(p, (vec3d){2.0f, 0.0f, -1.0f}), (vec3d){1.0f, 0.0f, -1.0f});
    assert(!mat4_is_affine(p));

    /* Invalid perspective params return zero matrix. */
    check_mat4(mat4_perspective(0.0f, 1.0f, 1.0f, 10.0f), MAT4_ZERO);
    check_mat4(mat4_perspective(1.0f, 0.0f, 1.0f, 10.0f), MAT4_ZERO);
    check_mat4(mat4_perspective(1.0f, 1.0f, 5.0f, 5.0f), MAT4_ZERO);

    const mat4 o = mat4_orthographic(-2.0f, 4.0f, -3.0f, 5.0f, 1.0f, 11.0f);
    check_vec3d(mat4_transform_point(o, (vec3d){-2.0f, -3.0f, -1.0f}), (vec3d){-1.0f, -1.0f, -1.0f});
    check_vec3d(mat4_transform_point(o, (vec3d){ 4.0f,  5.0f, -11.0f}), (vec3d){ 1.0f,  1.0f,  1.0f});
    check_vec3d(mat4_transform_point(o, (vec3d){ 1.0f,  1.0f, -6.0f}), (vec3d){ 0.0f,  0.0f,  0.0f});
    check_mat4(mat4_orthographic(1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f), MAT4_ZERO);
}

static void test_mat4_model_and_decompose(void)
{
    const vec3d t = {3.0f, -2.0f, 7.0f};
    const vec3d r = {0.3f, -0.5f, 0.8f};
    const vec3d s = {2.0f, 0.5f, 4.0f};

    const mat4 model = mat4_model(t, r, s);
    assert(mat4_is_affine(model));

    /* Order matches mesh_transform_apply: scale, rotate X -> Y -> Z, translate. */
    const vec3d p = {1.0f, -2.0f, 0.5f};
    vec3d expected = {p.x * s.x, p.y * s.y, p.z * s.z};
    expected = vec3d_rotate_x(expected, r.x);
    expected = vec3d_rotate_y(expected, r.y);
    expected = vec3d_rotate_z(expected, r.z);
    expected.x += t.x;
    expected.y += t.y;
    expected.z += t.z;
    check_vec3d(mat4_transform_point(model, p), expected);

    /* Round-trip decompose. */
    vec3d out_t, out_r, out_s;
    assert(mat4_decompose(model, &out_t, &out_r, &out_s));
    check_vec3d(out_t, t);
    check_vec3d(out_r, r);
    check_vec3d(out_s, s);
    check_mat4_tol(mat4_model(out_t, out_r, out_s), model, 1e-4f);

    /* Negative scale (reflection) round-trip. */
    const mat4 reflected = mat4_model(t, r, (vec3d){-2.0f, 1.5f, 3.0f});
    assert(mat4_decompose(reflected, &out_t, &out_r, &out_s));
    check_mat4_tol(mat4_model(out_t, out_r, out_s), reflected, 1e-4f);

    /* Gimbal lock (+90 deg Y). */
    const mat4 gimbal = mat4_model(t, (vec3d){0.4f, HALF_PI, 0.0f}, (vec3d){1.0f, 2.0f, 3.0f});
    assert(mat4_decompose(gimbal, &out_t, &out_r, &out_s));
    check_mat4_tol(mat4_model(out_t, out_r, out_s), gimbal, 1e-4f);

    /* NULL outputs are permitted. */
    assert(mat4_decompose(model, NULL, NULL, NULL));

    /* Non-affine and degenerate scale fail cleanly. */
    assert(!mat4_decompose(mat4_perspective(1.0f, 1.0f, 0.1f, 10.0f), &out_t, &out_r, &out_s));
    assert(!mat4_decompose(mat4_scale_xyz((vec3d){1.0f, 0.0f, 1.0f}), &out_t, &out_r, &out_s));
}

static void test_mat4_quaternions(void)
{
    /* Identity quaternion. */
    check_mat4(mat4_from_quat((quat){0.0f, 0.0f, 0.0f, 1.0f}), MAT4_IDENTITY);
    check_mat4(mat4_from_quat((quat){0.0f, 0.0f, 0.0f, 0.0f}), MAT4_IDENTITY);

    /* All 4 Shepperd branches in mat4_to_quat via rotations of 180 deg / general. */
    const mat4 mats[] = {
        mat4_rotate_axis((vec3d){1.0f, 2.0f, 3.0f}, 0.6f),     /* trace > 0 */
        mat4_rotate_x(PI),                                      /* m00 dominant */
        mat4_rotate_y(PI),                                      /* m11 dominant */
        mat4_rotate_z(PI)                                       /* m22 dominant */
    };

    for (size_t i = 0U; i < sizeof(mats) / sizeof(mats[0]); ++i) {
        const quat q = mat4_to_quat(mats[i]);
        const float len_sq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        assert(fabsf(len_sq - 1.0f) <= 1e-4f);
        check_mat4_tol(mat4_from_quat(q), mats[i], 1e-4f);
    }

    /* Unnormalized quaternion produces same rotation matrix. */
    const quat q = {1.0f, -2.0f, 3.0f, 4.0f};
    const quat q_scaled = {q.x * 7.0f, q.y * 7.0f, q.z * 7.0f, q.w * 7.0f};
    check_mat4_tol(mat4_from_quat(q), mat4_from_quat(q_scaled), 1e-5f);
}

void test_mat4_transform(void);

void test_mat4_transform(void)
{
    puts("Testing mat4 translate and scale");
    test_mat4_translate_and_scale();

    puts("Testing mat4 rotations match vec3d");
    test_mat4_rotations_match_vec3d();

    puts("Testing mat4 basis and look_at");
    test_mat4_basis_and_look_at();

    puts("Testing mat4 projections");
    test_mat4_projections();

    puts("Testing mat4 model and decompose");
    test_mat4_model_and_decompose();

    puts("Testing mat4 quaternion conversions");
    test_mat4_quaternions();
}
