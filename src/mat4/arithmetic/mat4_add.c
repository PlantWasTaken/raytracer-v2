#include <mat4/arithmetic.h>

mat4 mat4_add(mat4 a, mat4 b)
{
    mat4 r;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            r.m[row][col] = a.m[row][col] + b.m[row][col];
        }
    }
    return r;
}
