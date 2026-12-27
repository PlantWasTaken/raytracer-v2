#include <mat4/vector.h>
#include <ray3d/arithmetic.h>

ray3d ray3d_transform(ray3d ray, mat4 m)
{
    return (ray3d){
        .origin = mat4_transform_point(m, ray.origin),
        .direction = mat4_transform_direction(m, ray.direction)
    };
}

void ray3dx8_transform(
    const ray3dx8 *restrict ray,
    const mat4 *restrict m,
    ray3dx8 *restrict ret
) {
    mat4_transform_points_x8(m, &ray->origin, &ret->origin);
    mat4_transform_directions_x8(m, &ray->direction, &ret->direction);
}
