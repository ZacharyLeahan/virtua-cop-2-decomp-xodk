/* Matrix stack (Saturn SGL style), 0x441730-0x442060. Most of these are hand-written x87 asm in
 * the original: they compute through the scratch matrix g_matScratch (0x4cef98), which is .data
 * and therefore part of the state hash, so we write it the same way. See r3d.h for the FP rules. */
#include "r3d.h"

/* Project the current matrix's origin (the object's position in view space) and test it against
 * the window: |x*f/z| <= halfW and |y*f/z| <= halfH, z > 0. */
int __cdecl re_R3d_IsOriginVisible(void)
{
    float *m = g_matTop;
    float x = m[9], y = m[10], z = m[11];
    if ((int32_t)r3d_fbits(z) <= 0)
        return 0;
    long double f = g_focal / (long double)z;
    int32_t sx = r3d_ftol(x * f);
    int32_t sy = r3d_ftol(f * y);
    int32_t hw = g_winHalfW, hh = g_winHalfH;
    if (hw < sx || -hw > sx) return 0;
    if (hh < sy) return 0;
    return -hh <= sy;
}

void __cdecl re_Mat_GetCurrent(float *dst)
{
    const float *m = g_matTop;
    for (int i = 0; i < 12; i++) ((uint32_t *)dst)[i] = ((const uint32_t *)m)[i];
}

void __cdecl re_Mat_ResetStack(void)
{
    g_matTop = &g_matStack[0];
    Mat_Copy(&g_matStack[0], g_matUnit);
}

/* current = m x current: the rows of m are combined from the rows of the current matrix, and
 * m's translation is transformed by it. */
void __cdecl re_Mat_Multiply(const float *m)
{
    float *s = g_matScratch, *d;
    for (int i = 0; i < 12; i++) ((uint32_t *)s)[i] = ((uint32_t *)g_matTop)[i];
    d = g_matTop;
    for (int r = 0; r < 3; r++) {
        const float *row = m + 3 * r;
        long double c0 = (long double)row[0] * s[0] + (long double)row[1] * s[3] + (long double)row[2] * s[6];
        long double c1 = (long double)row[0] * s[1] + (long double)row[1] * s[4] + (long double)row[2] * s[7];
        long double c2 = (long double)row[0] * s[2] + (long double)row[1] * s[5] + (long double)row[2] * s[8];
        d[3 * r] = c0; d[3 * r + 1] = c1; d[3 * r + 2] = c2;
    }
    {
        const float *t = m + 9;
        long double c0 = (long double)t[0] * s[0] + (long double)t[1] * s[3] + (long double)t[2] * s[6] + s[9];
        long double c1 = (long double)t[0] * s[1] + (long double)t[1] * s[4] + (long double)t[2] * s[7] + s[10];
        long double c2 = (long double)t[0] * s[2] + (long double)t[1] * s[5] + (long double)t[2] * s[8] + s[11];
        d[9] = c0; d[10] = c1; d[11] = c2;
    }
}

int __cdecl re_Mat_Pop(void)
{
    if ((uintptr_t)g_matTop > (uintptr_t)&g_matStack[0]) {
        g_matTop -= 12;
        return 1;
    }
    return 0;
}

int __cdecl re_Mat_Push(void)
{
    float *old = g_matTop;
    if ((uintptr_t)old < (uintptr_t)&g_matStack[360]) {
        g_matTop = old + 12;
        Mat_Copy(g_matTop, old);
        return 1;
    }
    return 0;
}

int __cdecl re_Mat_PushUnit(void)
{
    if ((uintptr_t)g_matTop < (uintptr_t)&g_matStack[360]) {
        g_matTop += 12;
        Mat_Copy(g_matTop, g_matUnit);
        return 1;
    }
    return 0;
}

/* Rotations: two rows (a, b) of the current matrix become a*c + b*s and a*(-s) + b*c.
 * The new rows go through the scratch matrix first. */
static inline void rot_rows(float *a, float *b, float *sa, float *sb, float s, float c)
{
    float ns = -s;
    for (int k = 0; k < 3; k++) {
        sa[k] = (long double)a[k] * c + (long double)b[k] * s;
        sb[k] = (long double)a[k] * ns + (long double)b[k] * c;
    }
    for (int k = 0; k < 3; k++) { ((uint32_t *)a)[k] = ((uint32_t *)sa)[k]; ((uint32_t *)b)[k] = ((uint32_t *)sb)[k]; }
}

void __cdecl re_Mat_RotX(short angle)
{
    float s, c, *m = g_matTop;
    r3d_sincos((uint16_t)angle, &s, &c);
    rot_rows(m + 3, m + 6, g_matScratch + 3, g_matScratch + 6, s, c);
}

/* slRotY: row0' = row0*c - row2*s, row2' = row0*s + row2*c */
void __cdecl re_Mat_RotY(short angle)
{
    float s, c, *m = g_matTop;
    r3d_sincos((uint16_t)angle, &s, &c);
    rot_rows(m + 0, m + 6, g_matScratch + 0, g_matScratch + 6, -s, c);
}

void __cdecl re_Mat_RotZ(short angle)
{
    float s, c, *m = g_matTop;
    r3d_sincos((uint16_t)angle, &s, &c);
    rot_rows(m + 0, m + 3, g_matScratch + 0, g_matScratch + 3, s, c);
}

void __cdecl re_Mat_Scale(float sx, float sy, float sz)
{
    float *m = g_matTop;
    for (int k = 0; k < 3; k++) m[k] = m[k] * sx;
    for (int k = 3; k < 6; k++) m[k] = m[k] * sy;
    for (int k = 6; k < 9; k++) m[k] = m[k] * sz;
}

/* t' = (row0*x + row1*y) + (row2*z + t), in exactly that grouping. */
void __cdecl re_Mat_Translate(float x, float y, float z)
{
    float *m = g_matTop;
    long double tx = ((long double)m[0] * x + (long double)m[3] * y) + ((long double)m[6] * z + m[9]);
    long double ty = ((long double)m[1] * x + (long double)m[4] * y) + ((long double)m[7] * z + m[10]);
    long double tz = ((long double)m[2] * x + (long double)m[5] * y) + ((long double)m[8] * z + m[11]);
    g_matScratch[9] = tx;
    m[10] = ty;
    m[9] = g_matScratch[9];
    m[11] = tz;
}

/* Rotation := its transpose (the inverse of a pure rotation), translation := 0. */
void __cdecl re_Mat_InvertRotation(void)
{
    const float *m = g_matTop;
    Mat34 t;
    t[0] = m[0]; t[1] = m[3]; t[2] = m[6];
    t[3] = m[1]; t[4] = m[4]; t[5] = m[7];
    t[6] = m[2]; t[7] = m[5]; t[8] = m[8];
    ((uint32_t *)t)[9] = ((uint32_t *)t)[10] = ((uint32_t *)t)[11] = 0;
    Mat_Copy(g_matTop, t);
}

void __cdecl re_Mat_SetUnit(float *dst)
{
    Mat_Copy(dst, g_matUnit);
}

/* out = the vector at obj+8 rotated by the current matrix (no translation). */
void __cdecl re_Mat_RotateVector(const void *obj, float *out)
{
    const float *v = (const float *)((const uint8_t *)obj + 8);
    const float *m = g_matTop;
    out[0] = (long double)m[0] * v[0] + (long double)m[3] * v[1] + (long double)m[6] * v[2];
    out[1] = (long double)m[1] * v[0] + (long double)m[4] * v[1] + (long double)m[7] * v[2];
    out[2] = (long double)m[2] * v[0] + (long double)m[5] * v[1] + (long double)m[8] * v[2];
}

void __cdecl re_Mat_Copy(float *dst, const float *src)
{
    for (int i = 0; i < 12; i++) ((uint32_t *)dst)[i] = ((const uint32_t *)src)[i];
}
