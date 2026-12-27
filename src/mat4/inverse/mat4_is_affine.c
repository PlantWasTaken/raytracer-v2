#include <math.h>

#include <mat4/inverse.h>
#include <rt2constants.h>

bool mat4_is_affine(mat4 m)
{
    return fabsf(m.m[3][0]) <= EPSILON &&
           fabsf(m.m[3][1]) <= EPSILON &&
           fabsf(m.m[3][2]) <= EPSILON &&
           fabsf(m.m[3][3] - 1.0f) <= EPSILON;
}
