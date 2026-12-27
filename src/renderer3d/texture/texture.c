#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <renderer3d/texture/texture.h>

#include <stb_image.h>

#define TEXTURE_MAX_DIMENSION 16384

static float srgb_to_linear(unsigned char value)
{
    const float s = (float)value / 255.0f;
    if (s <= 0.04045f) {
        return s / 12.92f;
    }
    return powf((s + 0.055f) / 1.055f, 2.4f);
}

texture2d *texture2d_load(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }

    int width = 0;
    int height = 0;
    int channels = 0;

    stbi_set_flip_vertically_on_load(1);
    unsigned char *data = stbi_load(path, &width, &height, &channels, 4);
    if (data == NULL) {
        fprintf(
            stderr,
            "texture2d_load: could not load '%s': %s\n",
            path,
            stbi_failure_reason()
        );
        return NULL;
    }

    if (width <= 0 || height <= 0 ||
        width > TEXTURE_MAX_DIMENSION || height > TEXTURE_MAX_DIMENSION) {
        fprintf(stderr, "texture2d_load: invalid image size in '%s'\n", path);
        stbi_image_free(data);
        return NULL;
    }

    texture2d *texture = malloc(sizeof(*texture));
    if (texture == NULL) {
        stbi_image_free(data);
        return NULL;
    }

    const size_t pixel_count = (size_t)width * (size_t)height;
    texture->pixels = malloc(pixel_count * sizeof(*texture->pixels));
    texture->alpha = malloc(pixel_count * sizeof(*texture->alpha));
    if (texture->pixels == NULL || texture->alpha == NULL) {
        free(texture->pixels);
        free(texture->alpha);
        free(texture);
        stbi_image_free(data);
        return NULL;
    }

    texture->width = (uint32_t)width;
    texture->height = (uint32_t)height;
    texture->has_alpha = (channels == 2 || channels == 4) ? 1 : 0;

    for (size_t i = 0U; i < pixel_count; ++i) {
        const unsigned char *px = &data[i * 4U];
        texture->pixels[i] = (color){
            .r = srgb_to_linear(px[0]),
            .g = srgb_to_linear(px[1]),
            .b = srgb_to_linear(px[2])
        };
        if (texture->has_alpha) {
            texture->alpha[i] = (float)px[3] / 255.0f;
        } else {
            /* Grayscale masks use encoded luminance, not linear light. */
            texture->alpha[i] =
                (0.2126f * (float)px[0] +
                 0.7152f * (float)px[1] +
                 0.0722f * (float)px[2]) / 255.0f;
        }
    }

    stbi_image_free(data);
    return texture;
}

void texture2d_destroy(texture2d *texture)
{
    if (texture == NULL) {
        return;
    }
    free(texture->pixels);
    free(texture->alpha);
    free(texture);
}

static uint32_t texture_wrap(int index, uint32_t size)
{
    const int signed_size = (int)size;
    int wrapped = index % signed_size;
    if (wrapped < 0) {
        wrapped += signed_size;
    }
    return (uint32_t)wrapped;
}

static float bilinear(
    const float *values,
    uint32_t width,
    uint32_t height,
    int x0,
    int y0,
    float fx,
    float fy
) {
    const uint32_t wx0 = texture_wrap(x0, width);
    const uint32_t wx1 = texture_wrap(x0 + 1, width);
    const uint32_t wy0 = texture_wrap(y0, height);
    const uint32_t wy1 = texture_wrap(y0 + 1, height);

    const float v00 = values[(size_t)wy0 * width + wx0];
    const float v10 = values[(size_t)wy0 * width + wx1];
    const float v01 = values[(size_t)wy1 * width + wx0];
    const float v11 = values[(size_t)wy1 * width + wx1];

    const float top = v00 + (v10 - v00) * fx;
    const float bottom = v01 + (v11 - v01) * fx;
    return top + (bottom - top) * fy;
}

static float wrap_coordinate(float coordinate, uint32_t size)
{
    if (!isfinite(coordinate)) {
        return 0.0f;
    }
    const float extent = (float)size;
    const float scaled = coordinate * extent;
    if (!isfinite(scaled)) {
        return 0.0f;
    }
    return fmodf(scaled, extent);
}

static void texture_coords(
    const texture2d *texture,
    float u,
    float v,
    int *x0,
    int *y0,
    float *fx,
    float *fy
) {
    /* Reduce before converting to int; fmod keeps huge/negative values
     * inside the representable range and rejects non-finite inputs. */
    const float fu = wrap_coordinate(u, texture->width) - 0.5f;
    const float fv = wrap_coordinate(v, texture->height) - 0.5f;
    *x0 = (int)floorf(fu);
    *y0 = (int)floorf(fv);
    *fx = fu - (float)(*x0);
    *fy = fv - (float)(*y0);
}

color texture2d_sample(const texture2d *texture, float u, float v)
{
    if (texture == NULL || texture->pixels == NULL ||
        texture->width == 0U || texture->height == 0U) {
        return (color){1.0f, 1.0f, 1.0f};
    }

    int x0 = 0;
    int y0 = 0;
    float fx = 0.0f;
    float fy = 0.0f;
    texture_coords(texture, u, v, &x0, &y0, &fx, &fy);

    const uint32_t wx0 = texture_wrap(x0, texture->width);
    const uint32_t wx1 = texture_wrap(x0 + 1, texture->width);
    const uint32_t wy0 = texture_wrap(y0, texture->height);
    const uint32_t wy1 = texture_wrap(y0 + 1, texture->height);

    const color c00 = texture->pixels[(size_t)wy0 * texture->width + wx0];
    const color c10 = texture->pixels[(size_t)wy0 * texture->width + wx1];
    const color c01 = texture->pixels[(size_t)wy1 * texture->width + wx0];
    const color c11 = texture->pixels[(size_t)wy1 * texture->width + wx1];

    const color top = {
        c00.r + (c10.r - c00.r) * fx,
        c00.g + (c10.g - c00.g) * fx,
        c00.b + (c10.b - c00.b) * fx
    };
    const color bottom = {
        c01.r + (c11.r - c01.r) * fx,
        c01.g + (c11.g - c01.g) * fx,
        c01.b + (c11.b - c01.b) * fx
    };

    return (color){
        top.r + (bottom.r - top.r) * fy,
        top.g + (bottom.g - top.g) * fy,
        top.b + (bottom.b - top.b) * fy
    };
}

float texture2d_sample_alpha(const texture2d *texture, float u, float v)
{
    if (texture == NULL || texture->width == 0U || texture->height == 0U) {
        return 1.0f;
    }

    if (texture->alpha != NULL) {
        int x0 = 0;
        int y0 = 0;
        float fx = 0.0f;
        float fy = 0.0f;
        texture_coords(texture, u, v, &x0, &y0, &fx, &fy);
        return bilinear(
            texture->alpha,
            texture->width,
            texture->height,
            x0,
            y0,
            fx,
            fy
        );
    }

    const color sample = texture2d_sample(texture, u, v);
    return 0.2126f * sample.r + 0.7152f * sample.g + 0.0722f * sample.b;
}
