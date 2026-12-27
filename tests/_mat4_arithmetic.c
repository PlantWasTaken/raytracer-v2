#include <assert.h>
#include <stdio.h>

#include <mat4/arithmetic.h>
#include <mat4/comp.h>
#include <rt2constants.h>

static void test_mat4_identity_and_zero(void)
{
    const mat4 id = mat4_identity();
    const mat4 zero = mat4_zero();

    check_mat4(id, MAT4_IDENTITY);
    check_mat4(zero, MAT4_ZERO);
    assert(mat4_is_identity(id));
    assert(!mat4_is_identity(zero));
    assert(mat4_equal(id, MAT4_IDENTITY));
    assert(!mat4_equal(id, zero));

    /* Perturbation inside EPSILON still compares equal; outside does not. */
    mat4 almost = id;
    almost.m[0][0] += EPSILON * 0.5f;
    assert(mat4_is_identity(almost));
    almost.m[2][3] += EPSILON * 10.0f;
    assert(!mat4_is_identity(almost));
}

static void test_mat4_add_sub_scale(void)
{
    const mat4 a = {{
        { 1.0f,  2.0f,  3.0f,  4.0f},
        { 5.0f,  6.0f,  7.0f,  8.0f},
        { 9.0f, 10.0f, 11.0f, 12.0f},
        {13.0f, 14.0f, 15.0f, 16.0f}
    }};
    const mat4 b = {{
        {16.0f, 15.0f, 14.0f, 13.0f},
        {12.0f, 11.0f, 10.0f,  9.0f},
        { 8.0f,  7.0f,  6.0f,  5.0f},
        { 4.0f,  3.0f,  2.0f,  1.0f}
    }};

    const mat4 sum_expected = {{
        {17.0f, 17.0f, 17.0f, 17.0f},
        {17.0f, 17.0f, 17.0f, 17.0f},
        {17.0f, 17.0f, 17.0f, 17.0f},
        {17.0f, 17.0f, 17.0f, 17.0f}
    }};
    check_mat4(mat4_add(a, b), sum_expected);
    check_mat4(mat4_sub(sum_expected, b), a);
    check_mat4(mat4_sub(a, a), MAT4_ZERO);
    check_mat4(mat4_scale(a, 0.0f), MAT4_ZERO);
    check_mat4(mat4_scale(a, 1.0f), a);
    check_mat4(mat4_add(a, a), mat4_scale(a, 2.0f));
}

static void test_mat4_mul_and_transpose(void)
{
    const mat4 a = {{
        {1.0f, 2.0f, 0.0f, 1.0f},
        {0.0f, 1.0f, 3.0f, 0.0f},
        {2.0f, 0.0f, 1.0f, 4.0f},
        {0.0f, 0.0f, 0.0f, 1.0f}
    }};
    const mat4 b = {{
        { 2.0f, 0.0f, 1.0f, -1.0f},
        { 1.0f, 3.0f, 0.0f,  2.0f},
        {-1.0f, 2.0f, 1.0f,  0.0f},
        { 0.0f, 0.0f, 0.0f,  1.0f}
    }};
    const mat4 c = {{
        {0.0f, 1.0f,  2.0f, 3.0f},
        {1.0f, 0.0f, -1.0f, 2.0f},
        {2.0f, 3.0f,  0.0f, 1.0f},
        {0.0f, 0.0f,  0.0f, 1.0f}
    }};

    const mat4 expected_ab = {{
        { 4.0f,  6.0f, 1.0f, 4.0f},
        {-2.0f,  9.0f, 3.0f, 2.0f},
        { 3.0f,  2.0f, 3.0f, 2.0f},
        { 0.0f,  0.0f, 0.0f, 1.0f}
    }};
    check_mat4(mat4_mul(a, b), expected_ab);
    check_mat4(mat4_mul(a, MAT4_IDENTITY), a);
    check_mat4(mat4_mul(MAT4_IDENTITY, a), a);
    check_mat4(mat4_mul(a, MAT4_ZERO), MAT4_ZERO);
    check_mat4(mat4_mul(MAT4_ZERO, a), MAT4_ZERO);

    /* Non-commutativity. */
    assert(!mat4_equal(mat4_mul(a, b), mat4_mul(b, a)));

    /* Associativity: (A * B) * C == A * (B * C). */
    check_mat4_tol(
        mat4_mul(mat4_mul(a, b), c),
        mat4_mul(a, mat4_mul(b, c)),
        1e-4f
    );

    /* Transpose properties. */
    check_mat4(mat4_transpose(mat4_transpose(a)), a);
    check_mat4(
        mat4_transpose(mat4_mul(a, b)),
        mat4_mul(mat4_transpose(b), mat4_transpose(a))
    );
}

void test_mat4_arithmetic(void);

void test_mat4_arithmetic(void)
{
    puts("Testing mat4 identity and zero");
    test_mat4_identity_and_zero();

    puts("Testing mat4 add, sub, scale");
    test_mat4_add_sub_scale();

    puts("Testing mat4 mul and transpose");
    test_mat4_mul_and_transpose();
}
