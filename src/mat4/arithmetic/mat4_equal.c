#include <math.h>

#include <mat4/arithmetic.h>
#include <rt2constants.h>

bool mat4_equal(mat4 a, mat4 b)
{
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            if (fabsf(a.m[row][col] - b.m[row][col]) > EPSILON) {
                return false;
            }
        }
    }
    return true;
}
