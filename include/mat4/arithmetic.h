#ifndef MAT4_ARITHMETIC_H
#define MAT4_ARITHMETIC_H

#include <stdbool.h>

#include <mat4/types.h>

/* Construct identity and zero matrices. */
mat4 mat4_identity(void);
mat4 mat4_zero(void);

/* Element-wise and matrix arithmetic. */
mat4 mat4_add(mat4 a, mat4 b);
mat4 mat4_sub(mat4 a, mat4 b);
mat4 mat4_mul(mat4 a, mat4 b);
mat4 mat4_scale(mat4 m, float scalar);
mat4 mat4_transpose(mat4 m);

/* Approximate comparisons using EPSILON tolerance. */
bool mat4_equal(mat4 a, mat4 b);
bool mat4_is_identity(mat4 m);

#endif
