#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <renderer3d/texture/texture.h>

void test_renderer3d_texture(void);

static void tex_assert_near(float actual, float expected, float tolerance)
{
    assert(fabsf(actual - expected) <= tolerance);
}

static int write_test_ppm(
    const char *path,
    int width,
    int height,
    const unsigned char *rgb
)
{
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return 0;
    }
    if (fprintf(fp, "P6\n%d %d\n255\n", width, height) <= 0) {
        fclose(fp);
        return 0;
    }
    const size_t count = (size_t)width * (size_t)height * 3U;
    const size_t written = fwrite(rgb, 1U, count, fp);
    fclose(fp);
    return written == count ? 1 : 0;
}

static void test_texture_missing_and_invalid(void)
{
    puts("Testing texture loading failure paths");
    assert(texture2d_load(NULL) == NULL);
    assert(texture2d_load("") == NULL);
    assert(texture2d_load("_tmp_texture_missing_file.png") == NULL);

    FILE *fp = fopen("_tmp_texture_invalid.bin", "wb");
    assert(fp != NULL);
    assert(fputs("this is not an image", fp) >= 0);
    fclose(fp);
    assert(texture2d_load("_tmp_texture_invalid.bin") == NULL);
    remove("_tmp_texture_invalid.bin");

    texture2d_destroy(NULL);
}

static void test_texture_ppm_load_and_sampling(void)
{
    puts("Testing PPM texture load, flip, linearization and repeat sampling");

    /* Source rows: top red/green, bottom blue/white. */
    const unsigned char pixels[2 * 2 * 3] = {
        255, 0, 0,     0, 255, 0,
        0, 0, 255,     255, 255, 255
    };
    assert(write_test_ppm("_tmp_texture_2x2.ppm", 2, 2, pixels));

    texture2d *texture = texture2d_load("_tmp_texture_2x2.ppm");
    assert(texture != NULL);
    assert(texture->width == 2U);
    assert(texture->height == 2U);
    assert(texture->has_alpha == 0);

    /* Vertically flipped on load: stored row 0 is the source bottom row. */
    const color blue = texture2d_sample(texture, 0.25f, 0.25f);
    tex_assert_near(blue.r, 0.0f, 1e-4f);
    tex_assert_near(blue.g, 0.0f, 1e-4f);
    tex_assert_near(blue.b, 1.0f, 1e-4f);

    const color white = texture2d_sample(texture, 0.75f, 0.25f);
    tex_assert_near(white.r, 1.0f, 1e-4f);
    tex_assert_near(white.g, 1.0f, 1e-4f);
    tex_assert_near(white.b, 1.0f, 1e-4f);

    const color red = texture2d_sample(texture, 0.25f, 0.75f);
    tex_assert_near(red.r, 1.0f, 1e-4f);
    tex_assert_near(red.g, 0.0f, 1e-4f);
    tex_assert_near(red.b, 0.0f, 1e-4f);

    const color green = texture2d_sample(texture, 0.75f, 0.75f);
    tex_assert_near(green.r, 0.0f, 1e-4f);
    tex_assert_near(green.g, 1.0f, 1e-4f);
    tex_assert_near(green.b, 0.0f, 1e-4f);

    /* Repeat wrapping: integer UV shifts must return the same texel. */
    const color wrapped = texture2d_sample(texture, 1.25f, -1.75f);
    tex_assert_near(wrapped.r, 0.0f, 1e-4f);
    tex_assert_near(wrapped.g, 0.0f, 1e-4f);
    tex_assert_near(wrapped.b, 1.0f, 1e-4f);

    /* Opaque image alpha falls back to encoded luminance. */
    tex_assert_near(
        texture2d_sample_alpha(texture, 0.25f, 0.75f),
        0.2126f,
        1e-3f
    );
    tex_assert_near(
        texture2d_sample_alpha(texture, 0.75f, 0.25f),
        1.0f,
        1e-4f
    );

    /* Non-finite and huge coordinates must remain safe and finite. */
    const float weird_u[3] = {NAN, INFINITY, 1e30f};
    const float weird_v[3] = {-INFINITY, NAN, -1e30f};
    for (int i = 0; i < 3; ++i) {
        const color sample = texture2d_sample(
            texture,
            weird_u[i],
            weird_v[i]
        );
        assert(isfinite(sample.r));
        assert(isfinite(sample.g));
        assert(isfinite(sample.b));
        const float alpha = texture2d_sample_alpha(
            texture,
            weird_u[i],
            weird_v[i]
        );
        assert(isfinite(alpha));
        assert(alpha >= 0.0f);
        assert(alpha <= 1.0f);
    }

    texture2d_destroy(texture);
    remove("_tmp_texture_2x2.ppm");

    /* Mid-gray sRGB texel linearizes to about 0.2159. */
    const unsigned char gray[3] = {128, 128, 128};
    assert(write_test_ppm("_tmp_texture_gray.ppm", 1, 1, gray));
    texture2d *gray_texture = texture2d_load("_tmp_texture_gray.ppm");
    assert(gray_texture != NULL);
    const color linear = texture2d_sample(gray_texture, 0.5f, 0.5f);
    tex_assert_near(linear.r, 0.2158605f, 2e-3f);
    tex_assert_near(linear.g, 0.2158605f, 2e-3f);
    tex_assert_near(linear.b, 0.2158605f, 2e-3f);
    texture2d_destroy(gray_texture);
    remove("_tmp_texture_gray.ppm");
}

static void test_texture_manual_bilinear_and_alpha(void)
{
    puts("Testing manual texture bilinear sampling and alpha modes");
    const color pixels[4] = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {1.0f, 1.0f, 1.0f}
    };
    const float alpha[4] = {0.0f, 0.25f, 0.5f, 1.0f};
    const texture2d texture = {
        .width = 2U,
        .height = 2U,
        .pixels = (color *)pixels,
        .alpha = (float *)alpha,
        .has_alpha = 1
    };

    const color middle = texture2d_sample(&texture, 0.5f, 0.5f);
    tex_assert_near(middle.r, 0.5f, 1e-5f);
    tex_assert_near(middle.g, 0.5f, 1e-5f);
    tex_assert_near(middle.b, 0.5f, 1e-5f);
    tex_assert_near(
        texture2d_sample_alpha(&texture, 0.5f, 0.5f),
        0.4375f,
        1e-5f
    );

    const color wrapped = texture2d_sample(&texture, -1.25f, -1.25f);
    tex_assert_near(wrapped.r, 1.0f, 1e-5f);
    tex_assert_near(wrapped.g, 1.0f, 1e-5f);
    tex_assert_near(wrapped.b, 1.0f, 1e-5f);
    tex_assert_near(
        texture2d_sample_alpha(&texture, -1.25f, -1.25f),
        1.0f,
        1e-5f
    );

    /* No alpha array: alpha falls back to sampled linear luminance. */
    const texture2d no_alpha = {
        .width = 2U,
        .height = 2U,
        .pixels = (color *)pixels,
        .alpha = NULL,
        .has_alpha = 0
    };
    tex_assert_near(
        texture2d_sample_alpha(&no_alpha, 0.25f, 0.25f),
        0.2126f,
        1e-4f
    );

    const color null_sample = texture2d_sample(NULL, 0.5f, 0.5f);
    tex_assert_near(null_sample.r, 1.0f, 1e-5f);
    tex_assert_near(null_sample.g, 1.0f, 1e-5f);
    tex_assert_near(null_sample.b, 1.0f, 1e-5f);
    tex_assert_near(texture2d_sample_alpha(NULL, 0.5f, 0.5f), 1.0f, 1e-5f);

    const texture2d empty = {0};
    const color empty_sample = texture2d_sample(&empty, 0.5f, 0.5f);
    tex_assert_near(empty_sample.r, 1.0f, 1e-5f);
    tex_assert_near(texture2d_sample_alpha(&empty, 0.5f, 0.5f), 1.0f, 1e-5f);
}

void test_renderer3d_texture(void)
{
    test_texture_missing_and_invalid();
    test_texture_ppm_load_and_sampling();
    test_texture_manual_bilinear_and_alpha();
}
