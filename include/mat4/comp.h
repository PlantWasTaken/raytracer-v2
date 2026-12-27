#ifndef MAT4_COMP_H
#define MAT4_COMP_H

#include <mat4/types.h>

void check_vec4d(vec4d actual, vec4d expected);
void check_mat4(mat4 actual, mat4 expected);
void check_mat4_tol(mat4 actual, mat4 expected, float tol);

#endif
