#ifndef MAT4_TRANSFORM_H
#define MAT4_TRANSFORM_H

#include <stdbool.h>

#include <mat4/types.h>
#include <vec3d/types.h>

/* Basic affine transform builders. Angles are in radians. */
mat4 mat4_translate(vec3d position);
mat4 mat4_rotate_x(float angle);
mat4 mat4_rotate_y(float angle);
mat4 mat4_rotate_z(float angle);
mat4 mat4_rotate_axis(vec3d axis, float angle);
mat4 mat4_scale_xyz(vec3d scale);

/* Orthonormal / general basis matrix with columns (right, up, forward). */
mat4 mat4_from_basis(vec3d right, vec3d up, vec3d forward);

/* Right-handed view matrix (world -> camera, camera looks along -Z). */
mat4 mat4_look_at(vec3d eye, vec3d target, vec3d up);

/* Right-handed projection matrices mapping view space to clip space
 * with NDC z in [-1, 1]. `fov` is vertical field of view in radians. */
mat4 mat4_perspective(float fov, float aspect, float near_plane, float far_plane);
mat4 mat4_orthographic(
    float left,
    float right,
    float bottom,
    float top,
    float near_plane,
    float far_plane
);

/* Compose a local -> world matrix matching mesh_transform order:
 * scale, rotate X then Y then Z, translate (T * Rz * Ry * Rx * S). */
mat4 mat4_model(vec3d translation, vec3d rotation, vec3d scale);

/* Decompose an affine matrix without shear into translation, XYZ Euler
 * angles (radians), and scale. Returns false if the matrix is not affine
 * or has a degenerate zero-scale axis. */
bool mat4_decompose(
    mat4 m,
    vec3d *translation,
    vec3d *rotation,
    vec3d *scale
);

/* Quaternion conversions (unit quaternion (x, y, z, w)). */
mat4 mat4_from_quat(quat q);
quat mat4_to_quat(mat4 m);

#endif
