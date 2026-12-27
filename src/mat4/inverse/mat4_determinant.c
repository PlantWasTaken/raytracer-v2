#include <mat4/inverse.h>

float mat4_determinant(mat4 m)
{
    const float a = m.m[0][0];
    const float b = m.m[0][1];
    const float c = m.m[0][2];
    const float d = m.m[0][3];

    const float e = m.m[1][0];
    const float f = m.m[1][1];
    const float g = m.m[1][2];
    const float h = m.m[1][3];

    const float i = m.m[2][0];
    const float j = m.m[2][1];
    const float k = m.m[2][2];
    const float l = m.m[2][3];

    const float mm = m.m[3][0];
    const float n = m.m[3][1];
    const float o = m.m[3][2];
    const float p = m.m[3][3];

    const float kp_lo = k * p - l * o;
    const float jp_ln = j * p - l * n;
    const float jo_kn = j * o - k * n;
    const float ip_lm = i * p - l * mm;
    const float io_km = i * o - k * mm;
    const float in_jm = i * n - j * mm;

    return a * (f * kp_lo - g * jp_ln + h * jo_kn) -
           b * (e * kp_lo - g * ip_lm + h * io_km) +
           c * (e * jp_ln - f * ip_lm + h * in_jm) -
           d * (e * jo_kn - f * io_km + g * in_jm);
}
