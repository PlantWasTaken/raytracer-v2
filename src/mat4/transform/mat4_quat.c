#include <math.h>

#include <mat4/transform.h>
#include <rt2constants.h>

mat4 mat4_from_quat(quat q)
{
    const float len_sq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (len_sq <= EPSILON * EPSILON) {
        return MAT4_IDENTITY;
    }

    const float inv_len = 1.0f / sqrtf(len_sq);
    const float x = q.x * inv_len;
    const float y = q.y * inv_len;
    const float z = q.z * inv_len;
    const float w = q.w * inv_len;

    const float xx = x * x;
    const float yy = y * y;
    const float zz = z * z;
    const float xy = x * y;
    const float xz = x * z;
    const float yz = y * z;
    const float wx = w * x;
    const float wy = w * y;
    const float wz = w * z;

    mat4 r = MAT4_IDENTITY;
    r.m[0][0] = 1.0f - 2.0f * (yy + zz);
    r.m[0][1] = 2.0f * (xy - wz);
    r.m[0][2] = 2.0f * (xz + wy);

    r.m[1][0] = 2.0f * (xy + wz);
    r.m[1][1] = 1.0f - 2.0f * (xx + zz);
    r.m[1][2] = 2.0f * (yz - wx);

    r.m[2][0] = 2.0f * (xz - wy);
    r.m[2][1] = 2.0f * (yz + wx);
    r.m[2][2] = 1.0f - 2.0f * (xx + yy);
    return r;
}

quat mat4_to_quat(mat4 m)
{
    const float m00 = m.m[0][0];
    const float m11 = m.m[1][1];
    const float m22 = m.m[2][2];
    const float trace = m00 + m11 + m22;

    quat q;
    if (trace > 0.0f) {
        const float s = sqrtf(trace + 1.0f) * 2.0f;
        const float inv_s = 1.0f / s;
        q.w = 0.25f * s;
        q.x = (m.m[2][1] - m.m[1][2]) * inv_s;
        q.y = (m.m[0][2] - m.m[2][0]) * inv_s;
        q.z = (m.m[1][0] - m.m[0][1]) * inv_s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        const float inv_s = 1.0f / s;
        q.w = (m.m[2][1] - m.m[1][2]) * inv_s;
        q.x = 0.25f * s;
        q.y = (m.m[0][1] + m.m[1][0]) * inv_s;
        q.z = (m.m[0][2] + m.m[2][0]) * inv_s;
    } else if (m11 > m22) {
        const float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        const float inv_s = 1.0f / s;
        q.w = (m.m[0][2] - m.m[2][0]) * inv_s;
        q.x = (m.m[0][1] + m.m[1][0]) * inv_s;
        q.y = 0.25f * s;
        q.z = (m.m[1][2] + m.m[2][1]) * inv_s;
    } else {
        const float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        const float inv_s = 1.0f / s;
        q.w = (m.m[1][0] - m.m[0][1]) * inv_s;
        q.x = (m.m[0][2] + m.m[2][0]) * inv_s;
        q.y = (m.m[1][2] + m.m[2][1]) * inv_s;
        q.z = 0.25f * s;
    }

    const float len_sq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (len_sq > EPSILON * EPSILON) {
        const float inv_len = 1.0f / sqrtf(len_sq);
        q.x *= inv_len;
        q.y *= inv_len;
        q.z *= inv_len;
        q.w *= inv_len;
    } else {
        q = (quat){0.0f, 0.0f, 0.0f, 1.0f};
    }
    return q;
}
