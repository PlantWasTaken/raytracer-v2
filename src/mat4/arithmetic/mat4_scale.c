#include <mat4/arithmetic.h>

mat4 mat4_scale(mat4 m, float scalar)
{
    mat4 r;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            r.m[row][col] = m.m[row][col] * scalar;
        }
    }
    return r;
}
