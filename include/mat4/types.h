#ifndef MAT4_TYPES_H
#define MAT4_TYPES_H

/*
 * 4x4 Matrix Library (mat4)
 *
 * Storage layout: row-major 4x4 float array (`m[row][col]`).
 * Multiplication convention: column vectors (`v' = M * v`), so
 * `mat4_mul(a, b)` applies `b` first and then `a`.
 * Translation components live in the last column: (m[0][3], m[1][3], m[2][3]).
 * Coordinate space: right-handed (matching vec3d and camera3d).
 */

typedef struct {
    float x;
    float y;
    float z;
    float w;
} vec4d;

typedef struct {
    float x;
    float y;
    float z;
    float w;
} quat;

typedef struct {
    float m[4][4];
} mat4;

#define MAT4_ZERO ((mat4){{ \
    {0.0f, 0.0f, 0.0f, 0.0f}, \
    {0.0f, 0.0f, 0.0f, 0.0f}, \
    {0.0f, 0.0f, 0.0f, 0.0f}, \
    {0.0f, 0.0f, 0.0f, 0.0f}  \
}})

#define MAT4_IDENTITY ((mat4){{ \
    {1.0f, 0.0f, 0.0f, 0.0f}, \
    {0.0f, 1.0f, 0.0f, 0.0f}, \
    {0.0f, 0.0f, 1.0f, 0.0f}, \
    {0.0f, 0.0f, 0.0f, 1.0f}  \
}})

#endif
