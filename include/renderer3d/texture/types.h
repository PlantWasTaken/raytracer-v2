#ifndef RENDERER3D_TEXTURE_TYPES_H
#define RENDERER3D_TEXTURE_TYPES_H

#include <stdint.h>

#include <renderer3d/image/types.h>

/*
 * 2D image texture, owned by a scene (or manually freed by the caller).
 * RGB is stored in linear light; alpha, when present, stays in [0, 1].
 */
typedef struct {
    uint32_t width;
    uint32_t height;
    color *pixels;      /* width * height, linear RGB */
    float *alpha;       /* width * height or NULL */
    int has_alpha;      /* non-zero when the source image had an alpha channel */
} texture2d;

#endif
