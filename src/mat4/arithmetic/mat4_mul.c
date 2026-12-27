#include <immintrin.h>

#include <mat4/arithmetic.h>

mat4 mat4_mul(mat4 a, mat4 b)
{
    mat4 r;
    const __m128 b0 = _mm_loadu_ps(b.m[0]);
    const __m128 b1 = _mm_loadu_ps(b.m[1]);
    const __m128 b2 = _mm_loadu_ps(b.m[2]);
    const __m128 b3 = _mm_loadu_ps(b.m[3]);

    for (int row = 0; row < 4; ++row) {
        const __m128 a0 = _mm_set1_ps(a.m[row][0]);
        const __m128 a1 = _mm_set1_ps(a.m[row][1]);
        const __m128 a2 = _mm_set1_ps(a.m[row][2]);
        const __m128 a3 = _mm_set1_ps(a.m[row][3]);

        __m128 res = _mm_mul_ps(a0, b0);
        res = _mm_add_ps(res, _mm_mul_ps(a1, b1));
        res = _mm_add_ps(res, _mm_mul_ps(a2, b2));
        res = _mm_add_ps(res, _mm_mul_ps(a3, b3));
        _mm_storeu_ps(r.m[row], res);
    }

    return r;
}
