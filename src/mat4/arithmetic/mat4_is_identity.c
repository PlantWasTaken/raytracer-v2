#include <mat4/arithmetic.h>

bool mat4_is_identity(mat4 m)
{
    return mat4_equal(m, MAT4_IDENTITY);
}
