#include <immintrin.h>

#include <mat4/vector.h>
#include <rt2constants.h>

void mat4_transform_points_x8(
    const mat4 *restrict m,
    const vec3dx8 *restrict points,
    vec3dx8 *restrict ret
) {
    const __m256 px = _mm256_loadu_ps(points->x);
    const __m256 py = _mm256_loadu_ps(points->y);
    const __m256 pz = _mm256_loadu_ps(points->z);

    __m256 rx = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[0][0]), px),
            _mm256_mul_ps(_mm256_set1_ps(m->m[0][1]), py)
        ),
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[0][2]), pz),
            _mm256_set1_ps(m->m[0][3])
        )
    );
    __m256 ry = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[1][0]), px),
            _mm256_mul_ps(_mm256_set1_ps(m->m[1][1]), py)
        ),
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[1][2]), pz),
            _mm256_set1_ps(m->m[1][3])
        )
    );
    __m256 rz = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[2][0]), px),
            _mm256_mul_ps(_mm256_set1_ps(m->m[2][1]), py)
        ),
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[2][2]), pz),
            _mm256_set1_ps(m->m[2][3])
        )
    );
    const __m256 rw = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[3][0]), px),
            _mm256_mul_ps(_mm256_set1_ps(m->m[3][1]), py)
        ),
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[3][2]), pz),
            _mm256_set1_ps(m->m[3][3])
        )
    );

    const __m256 one = _mm256_set1_ps(1.0f);
    const __m256 eps = _mm256_set1_ps(EPSILON);
    const __m256 sign_mask = _mm256_set1_ps(-0.0f);
    const __m256 abs_w = _mm256_andnot_ps(sign_mask, rw);
    const __m256 abs_wm1 = _mm256_andnot_ps(sign_mask, _mm256_sub_ps(rw, one));
    const __m256 do_div = _mm256_and_ps(
        _mm256_cmp_ps(abs_wm1, eps, _CMP_GT_OQ),
        _mm256_cmp_ps(abs_w, eps, _CMP_GT_OQ)
    );

    const __m256 safe_w = _mm256_blendv_ps(one, rw, do_div);
    const __m256 inv_w = _mm256_div_ps(one, safe_w);

    rx = _mm256_blendv_ps(rx, _mm256_mul_ps(rx, inv_w), do_div);
    ry = _mm256_blendv_ps(ry, _mm256_mul_ps(ry, inv_w), do_div);
    rz = _mm256_blendv_ps(rz, _mm256_mul_ps(rz, inv_w), do_div);

    _mm256_storeu_ps(ret->x, rx);
    _mm256_storeu_ps(ret->y, ry);
    _mm256_storeu_ps(ret->z, rz);
}

void mat4_transform_directions_x8(
    const mat4 *restrict m,
    const vec3dx8 *restrict directions,
    vec3dx8 *restrict ret
) {
    const __m256 dx = _mm256_loadu_ps(directions->x);
    const __m256 dy = _mm256_loadu_ps(directions->y);
    const __m256 dz = _mm256_loadu_ps(directions->z);

    const __m256 rx = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[0][0]), dx),
            _mm256_mul_ps(_mm256_set1_ps(m->m[0][1]), dy)
        ),
        _mm256_mul_ps(_mm256_set1_ps(m->m[0][2]), dz)
    );
    const __m256 ry = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[1][0]), dx),
            _mm256_mul_ps(_mm256_set1_ps(m->m[1][1]), dy)
        ),
        _mm256_mul_ps(_mm256_set1_ps(m->m[1][2]), dz)
    );
    const __m256 rz = _mm256_add_ps(
        _mm256_add_ps(
            _mm256_mul_ps(_mm256_set1_ps(m->m[2][0]), dx),
            _mm256_mul_ps(_mm256_set1_ps(m->m[2][1]), dy)
        ),
        _mm256_mul_ps(_mm256_set1_ps(m->m[2][2]), dz)
    );

    _mm256_storeu_ps(ret->x, rx);
    _mm256_storeu_ps(ret->y, ry);
    _mm256_storeu_ps(ret->z, rz);
}
