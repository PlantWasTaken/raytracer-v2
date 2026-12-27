#ifndef RENDERER3D_TEXTURE_H
#define RENDERER3D_TEXTURE_H

#include <renderer3d/texture/types.h>

/* Load an image file (PNG, JPEG, BMP, TGA, PPM, ...) as a texture. */
texture2d *texture2d_load(const char *path);

/* Destroy a texture allocated by texture2d_load or manually built. */
void texture2d_destroy(texture2d *texture);

/* Bilinear sample with repeat wrapping. Returns white when texture is NULL. */
color texture2d_sample(const texture2d *texture, float u, float v);

/*
 * Bilinear alpha sample with repeat wrapping. Uses the image alpha channel
 * when the source had one, otherwise the luminance of the colour sample.
 * Returns 1 when texture is NULL.
 */
float texture2d_sample_alpha(const texture2d *texture, float u, float v);

#endif
