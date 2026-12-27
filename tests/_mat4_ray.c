#include <assert.h>
#include <math.h>
#include <stdio.h>

#include <mat4/mat4.h>
#include <ray3d/arithmetic.h>
#include <rt2constants.h>
#include <vec3d/comp.h>
#include <vec3d/vector.h>

static void test_ray3d_transform_cases(void)
{
    const ray3d ray = {
        .origin = {1.0f, 2.0f, 3.0f},
        .direction = {0.0f, 2.0f, 0.0f} /* intentionally unnormalized */
    };

    /* Translation moves origin only. */
    const ray3d rt = ray3d_transform(ray, mat4_translate((vec3d){5.0f, -1.0f, 2.0f}));
    check_vec3d(rt.origin, (vec3d){6.0f, 1.0f, 5.0f});
    check_vec3d(rt.direction, ray.direction);

    /* Rotation rotates origin and direction, preserves length. */
    const ray3d rr = ray3d_transform(ray, mat4_rotate_z(HALF_PI));
    check_vec3d(rr.origin, (vec3d){-2.0f, 1.0f, 3.0f});
    check_vec3d(rr.direction, (vec3d){-2.0f, 0.0f, 0.0f});

    /* Uniform scaling scales origin and direction (preserves unnormalized length). */
    const ray3d ru = ray3d_transform(ray, mat4_scale_xyz((vec3d){3.0f, 3.0f, 3.0f}));
    check_vec3d(ru.origin, (vec3d){3.0f, 6.0f, 9.0f});
    check_vec3d(ru.direction, (vec3d){0.0f, 6.0f, 0.0f});

    /* Non-uniform scaling. */
    const ray3d rn = ray3d_transform(ray, mat4_scale_xyz((vec3d){2.0f, 0.5f, 4.0f}));
    check_vec3d(rn.origin, (vec3d){2.0f, 1.0f, 12.0f});
    check_vec3d(rn.direction, (vec3d){0.0f, 1.0f, 0.0f});

    /* World-space ray -> object-space ray preserves hit parameter `t`. */
    const mat4 local_to_world = mat4_model(
        (vec3d){4.0f, -2.0f, 1.0f},
        (vec3d){0.3f, 0.7f, -0.2f},
        (vec3d){2.0f, 0.5f, 3.0f}
    );
    const mat4 world_to_local = mat4_inverse(local_to_world);
    const ray3d world_ray = {
        .origin = {2.0f, 3.0f, -4.0f},
        .direction = {0.5f, -0.25f, 1.2f}
    };
    const ray3d local_ray = ray3d_transform(world_ray, world_to_local);
    const float t = 3.5f;
    const vec3d recovered =
        mat4_transform_point(local_to_world, ray3d_at(local_ray, t));
    const vec3d expected_world = ray3d_at(world_ray, t);
    assert(fabsf(recovered.x - expected_world.x) <= 1e-5f);
    assert(fabsf(recovered.y - expected_world.y) <= 1e-5f);
    assert(fabsf(recovered.z - expected_world.z) <= 1e-5f);
}

static void test_ray3dx8_transform_parity(void)
{
    const mat4 m = mat4_model(
        (vec3d){-2.0f, 4.0f, 1.5f},
        (vec3d){0.2f, -0.9f, 0.5f},
        (vec3d){1.5f, 0.75f, 2.5f}
    );

    const ray3dx8 rays = {
        .origin = {
            {0, 1, -2, 3, -4, 5, 0.5f, -1.5f},
            {1, -1, 2, -2, 3, -3, 0.25f, 2.5f},
            {2, 0, -1, 1, -3, 4, -2.0f, 3.0f}
        },
        .direction = {
            {1, 0, 0, 1, -1, 2, 0.3f, -0.7f},
            {0, 1, 0, 2, 1, -1, -0.5f, 0.2f},
            {0, 0, 1, -1, 2, 0.5f, 1.2f, -1.1f}
        }
    };

    ray3dx8 out;
    ray3dx8_transform(&rays, &m, &out);

    for (int i = 0; i < 8; ++i) {
        const ray3d lane = {
            .origin = {rays.origin.x[i], rays.origin.y[i], rays.origin.z[i]},
            .direction = {rays.direction.x[i], rays.direction.y[i], rays.direction.z[i]}
        };
        const ray3d exp = ray3d_transform(lane, m);
        check_vec3d(
            (vec3d){out.origin.x[i], out.origin.y[i], out.origin.z[i]},
            exp.origin
        );
        check_vec3d(
            (vec3d){out.direction.x[i], out.direction.y[i], out.direction.z[i]},
            exp.direction
        );
    }
}

void test_mat4_ray(void);

void test_mat4_ray(void)
{
    puts("Testing ray3d_transform");
    test_ray3d_transform_cases();

    puts("Testing ray3dx8_transform parity");
    test_ray3dx8_transform_parity();
}
