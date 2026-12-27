#ifndef RENDERER3D_HIT_TYPES_H
#define RENDERER3D_HIT_TYPES_H

#include <stddef.h>

#include <vec2d/types.h>
#include <vec3d/types.h>
#include <renderer3d/material/types.h>

typedef enum {
    SCENE_OBJECT_SPHERE,
    SCENE_OBJECT_PLANE,
    SCENE_OBJECT_DISK,
    SCENE_OBJECT_RECTANGLE,
    SCENE_OBJECT_TRIANGLE,
    SCENE_OBJECT_CYLINDER,
    SCENE_OBJECT_CONE,
    SCENE_OBJECT_CAPSULE,
    SCENE_OBJECT_TORUS,
    SCENE_OBJECT_AABB,
    SCENE_OBJECT_ANNULUS,
    SCENE_OBJECT_QUAD,
    SCENE_OBJECT_MESH
} scene_object_type;

typedef struct {
    int hit;
    scene_object_type object_type;
    size_t object_index;
    float t;
    vec3d point;
    vec3d normal;
    vec2d uv;
    material mat;
} hit_record;

typedef struct {
    int hit[8];
    scene_object_type object_type[8];
    size_t object_index[8];
    float t[8];
    vec3dx8 point;
    vec3dx8 normal;
    vec2dx8 uv;
    material mat[8];
} hit_recordx8;

#endif