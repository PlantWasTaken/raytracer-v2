#include <assert.h>
#include <math.h>
#include <stdio.h>

#include <mat4/comp.h>
#include <rt2constants.h>

void check_vec4d(vec4d actual, vec4d expected)
{
    if (fabsf(actual.x - expected.x) > EPSILON ||
        fabsf(actual.y - expected.y) > EPSILON ||
        fabsf(actual.z - expected.z) > EPSILON ||
        fabsf(actual.w - expected.w) > EPSILON) {
        printf(
            "Expected vec4d: (%f, %f, %f, %f)\n"
            "Actual   vec4d: (%f, %f, %f, %f)\n",
            (double)expected.x, (double)expected.y,
            (double)expected.z, (double)expected.w,
            (double)actual.x, (double)actual.y,
            (double)actual.z, (double)actual.w
        );
    }

    assert(fabsf(actual.x - expected.x) <= EPSILON);
    assert(fabsf(actual.y - expected.y) <= EPSILON);
    assert(fabsf(actual.z - expected.z) <= EPSILON);
    assert(fabsf(actual.w - expected.w) <= EPSILON);
}

void check_mat4_tol(mat4 actual, mat4 expected, float tol)
{
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            const float diff = fabsf(actual.m[row][col] - expected.m[row][col]);
            if (diff > tol) {
                printf(
                    "mat4 mismatch at [%d][%d]: expected %f, actual %f "
                    "(diff %f, tol %f)\n",
                    row, col,
                    (double)expected.m[row][col],
                    (double)actual.m[row][col],
                    (double)diff,
                    (double)tol
                );
            }
            assert(diff <= tol);
        }
    }
}

void check_mat4(mat4 actual, mat4 expected)
{
    check_mat4_tol(actual, expected, EPSILON);
}
