#ifndef MAT4_INVERSE_H
#define MAT4_INVERSE_H

#include <stdbool.h>

#include <mat4/types.h>

float mat4_determinant(mat4 m);

/* Returns MAT4_ZERO when `m` is singular (|det| <= EPSILON). */
mat4 mat4_inverse(mat4 m);

/* Returns true and writes the inverse to `*result` when invertible.
 * Returns false and writes MAT4_ZERO when singular. */
bool mat4_try_inverse(mat4 m, mat4 *result);

/* Returns true when the last row equals (0, 0, 0, 1) within EPSILON. */
bool mat4_is_affine(mat4 m);

#endif
