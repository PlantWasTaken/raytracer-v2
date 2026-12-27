#include <mat4/inverse.h>

mat4 mat4_inverse(mat4 m)
{
    mat4 result;
    if (!mat4_try_inverse(m, &result)) {
        return MAT4_ZERO;
    }
    return result;
}
