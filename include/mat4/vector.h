#ifndef MAT4_VECTOR_H
#define MAT4_VECTOR_H

#include <mat4/types.h>
#include <vec3d/types.h>

/* Transform a 4D homogeneous vector: r = M * v. */
vec4d mat4_transform_vec4(mat4 m, vec4d v);

/* Transform a 3D point (w = 1) with perspective divide when w != 0, 1. */
vec3d mat4_transform_point(mat4 m, vec3d point);

/* Transform a 3D direction (w = 0). Preserves unnormalized length. */
vec3d mat4_transform_direction(mat4 m, vec3d direction);

/* Transform a 3D surface normal using the inverse-transpose of the upper
 * 3x3 submatrix and re-normalize. Returns zero vector if singular. */
vec3d mat4_transform_normal(mat4 m, vec3d normal);

/* AVX2 SIMD batch transforms for 8 points or directions by the same matrix. */
void mat4_transform_points_x8(
    const mat4 *restrict m,
    const vec3dx8 *restrict points,
    vec3dx8 *restrict ret
);

void mat4_transform_directions_x8(
    const mat4 *restrict m,
    const vec3dx8 *restrict directions,
    vec3dx8 *restrict ret
);

#endif
