#ifndef VEC2D_TYPES_H
#define VEC2D_TYPES_H

#include <stdint.h>

typedef struct {
    float u;
    float v;
} vec2d;

typedef struct {
    float u[8];
    float v[8];
} vec2dx8;

#endif
