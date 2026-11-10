/* Math helpers, 0x404000-0x405100. */
#include "r3d.h"   /* FP rules (excess-precision=standard) and helpers */
#if defined(VC2_WASM) || defined(VC2_PORTM)
long double vc2_rintl(long double); long double vc2_atan2l(long double, long double); long double vc2_sqrtl(long double);   /* wasm-exact: src/port/wasm_x87.c (PORTM natively: wasm_x87.c is not built, so these are macros below) */
#ifndef VC2_WASM
#define vc2_rintl(x) __builtin_rintl(x)
#define vc2_atan2l(y, x) __builtin_atan2l((y), (x))
#define vc2_sqrtl(x) __builtin_sqrtl(x)
#endif
#endif

/* The angle is a 16-bit binary angle (0x10000 = 360 deg). The sine table has one float per 4 angle
 * units (g_sinTable, 0x492a10); cos reads the same table a quarter turn further on (0x496a10).
 * Linear interpolation between neighbours with the fraction table g_lutFrac[angle & 3].
 * Returns in ST0 at full x87 precision (MSVC float return), hence long double. */
/* Written as naked asm on purpose: the x87 sequence must use exactly ONE stack register, like the original
 * (flds a; fsubs b; fmuls f; fadds b). GCC's C version computed the same value but kept a copy of table[i] on
 * the stack (fld st0 + faddp), i.e. two registers. Callers deep in x87 expressions can already hold 7 values,
 * so the extra slot overflowed the FPU stack and returned the indefinite NaN: freeplay-beginner draw t10951. */
#define LUT_INTERP(table_lo, table_hi)                                                        \
    "movswl 4(%esp), %ecx\n\t"      /* sign-extended angle */                               \
    "movl   %ecx, %eax\n\t"                                                                \
    "andl   $3, %ecx\n\t"           /* fraction index */                                    \
    "andl   $0xfffc, %eax\n\t"                                                             \
    "shrl   $2, %eax\n\t"           /* table index */                                       \
    "flds   " table_hi "(,%eax,4)\n\t"                                                      \
    "fsubs  " table_lo "(,%eax,4)\n\t"                                                      \
    "fmuls  0x4c8928(,%ecx,4)\n\t"  /* g_lutFrac */                                         \
    "fadds  " table_lo "(,%eax,4)\n\t"                                                      \
    "ret\n\t"

#if defined(VC2_WASM) || defined(VC2_PORTM)
/* portable C: same interpolation in long double (the x87 single-register concern does not exist off x86) */
static long double lut_interp(const float *t, short angle)
{
    int ang = angle;                         /* movswl: sign-extended */
    uint32_t i = ((uint32_t)ang & 0xfffc) >> 2;
    float f = MEM(float, 0x4c8928 + 4 * (ang & 3));   /* g_lutFrac */
    return ((long double)t[i + 1] - t[i]) * f + t[i];
}
long double __cdecl re_Math_SinLut(short angle) { return lut_interp((const float *)0x492a10, angle); }
long double __cdecl re_Math_CosLut(short angle) { return lut_interp((const float *)0x496a10, angle); }
#else
#ifdef VC2_WASM
long double __cdecl re_Math_SinLut(short angle)
{
    port_naked_todo("re_Math_SinLut"); return 0;
}
#else
__attribute__((naked)) long double __cdecl re_Math_SinLut(short angle)
{
    (void)angle;
    __asm__(LUT_INTERP("0x492a10", "0x492a14"));   /* g_sinTable */
}
#endif

#ifdef VC2_WASM
long double __cdecl re_Math_CosLut(short angle)
{
    port_naked_todo("re_Math_CosLut"); return 0;
}
#else
__attribute__((naked)) long double __cdecl re_Math_CosLut(short angle)
{
    (void)angle;
    __asm__(LUT_INTERP("0x496a10", "0x496a14"));   /* g_cosTable */
}
#endif
#endif

/* Linear congruential generator (the classic 1103515245 / 12345). Returns the new seed in eax. */
uint32_t __cdecl re_Rng_Next(void)
{
    g_rngSeed = g_rngSeed * 0x41c64e6d + 0x3039;
    return g_rngSeed;
}

/* 16 random bits: the high half of the next seed. */
uint32_t __cdecl re_Rng_Next16(void)
{
    return (Rng_Next() >> 16) & 0xffff;
}

/* Binary angle of the vector (a, b): atan2(b, a) * 32767 / 3.1415925, rounded to nearest (16-bit fistp, as the original). */
short __cdecl re_Math_Atan2(float a, float b)
{
    static const uint32_t kMulBits = 0x46fffe00u, kDivBits = 0x40490fdcu;   /* 32767.0f, 3.1415930f (not the nearest float pi) */
    short out;
#if defined(VC2_WASM) || defined(VC2_PORTM)   /* wasm-render: PORTM = compile the portable math natively. fpatan: ST1=b, ST0=a -> atan(b/a) = atan2l(y=b, x=a) (was swapped: wrong view angle, polys culled) */
    { float mul, div; memcpy(&mul, &kMulBits, 4); memcpy(&div, &kDivBits, 4);
      long double r = vc2_rintl(vc2_atan2l(b, a) * mul / div);   /* wasm-exact: fistps of NaN / out of range stores the indefinite 0x8000 (Enemy_AimAtCamera divides by sin = 0) */
      return (r >= -32768.0L && r <= 32767.0L) ? (short)(int)r : (short)0x8000; }
#else
    __asm__ ("flds %2\n\tflds %1\n\tfpatan\n\tfmuls %3\n\tfdivs %4\n\tfistps %0"
             : "=m"(out) : "m"(a), "m"(b), "m"(kMulBits), "m"(kDivBits) : "st", "st(1)");
    return out;
#endif
}

/* out = (x, y, z) transformed by the current matrix (rotation + translation). Same result as the
 * loop in R3d_TransformVerts, but this asm-era helper groups the sums differently per component. */
void __cdecl re_Mat_TransformPoint(float x, float y, float z, float *out)
{
    const float *m = g_matTop;
    out[0] = (long double)m[6] * z + (long double)m[3] * y + (long double)m[0] * x + m[9];
    out[1] = (long double)m[1] * x + (long double)m[7] * z + (long double)m[4] * y + m[10];
    out[2] = (long double)m[5] * y + (long double)m[2] * x + (long double)m[8] * z + m[11];
}

/* Packs the decimal digits of v into nibbles (8 digits, BCD), for the HUD number printers.
 * The top "digit" is v / 10^7 unreduced, as in the original. */
uint32_t __cdecl re_Num_ToBcd(uint32_t v)
{
    static const uint32_t pow10[7] = { 10000000, 1000000, 100000, 10000, 1000, 100, 10 };
    uint32_t r = 0;
    for (int i = 0; i < 7; i++) {
        uint32_t d = v / pow10[i];
        v -= d * pow10[i];
        r += d << (28 - 4 * i);
    }
    return r + v;
}

/* Dot product, left in ST0 unrounded: (a.y*b.y + a.z*b.z) + a.x*b.x. */
long double __cdecl re_Vec_Dot(const float *a, const float *b)
{
    return (long double)b[1] * a[1] + (long double)b[2] * a[2] + (long double)b[0] * a[0];
}

/* Square root rounded to float (returned in ST0). */
long double __cdecl re_Math_Sqrtf(float x)
{
    long double r = x;
#if defined(VC2_WASM) || defined(VC2_PORTM)
    r = vc2_sqrtl(r);
#else
    __asm__ ("fsqrt" : "+t"(r));
#endif
    float f = r;
    return f;
}

/* Determinant of a 3x3 (row-major) matrix, in ST0, with the original's product grouping. */
long double __cdecl re_Mat3_Det(const float *m)
{
    long double a = (long double)m[4] * m[0] * m[8];
    long double b = (long double)m[5] * m[0] * m[7];
    long double c = (long double)m[2] * m[4] * m[6];
    long double d = (long double)m[1] * m[3] * m[8];
    long double e = (long double)m[5] * m[1] * m[6];
    long double f = (long double)m[2] * m[3] * m[7];
    return a - b - c - d + e + f;
}

/* Flush components with |v| < eps to +0. |v| comes from the sign of the bit pattern. */
void __cdecl re_Vec_ZeroSmall(float *v, float eps)
{
    for (int i = 0; i < 3; i++) {
        float t = ((int32_t)r3d_fbits(v[i]) > 0) ? v[i] : -v[i];
        if (!(t >= eps))
            ((uint32_t *)v)[i] = 0;
    }
}

/* Rotation matrix from a rotation vector (axis * angle in radians), Rodrigues form:
 * angle = |v| * 65536/(2 pi) as a binary angle, n = v/|v|, m = n n^T (1 - c) + I c + [n]x s.
 * Translation = 0. A zero (binary) angle gives the identity through the matrix stack. */
void __cdecl re_Mat_FromRotVec(const float *v, float *out)
{
    const float kRadToAng = r3d_bitsf(0x4622f983u);     /* .rdata 0x44d148: 10430.378 */
    float xx = (long double)v[0] * v[0];
    float yy = (long double)v[1] * v[1];
    float zz = (long double)v[2] * v[2];
    float sum = (long double)yy + xx + zz;
    long double len = Math_Sqrtf(sum);
    int16_t angle = (int16_t)r3d_ftol(kRadToAng * len);
    float nx = v[0] / len, ny = v[1] / len, nz = v[2] / len;
    float nx2 = (long double)nx * nx, ny2 = (long double)ny * ny, nz2 = (long double)nz * nz;
    if (angle == 0) {
        Mat_PushUnit();
        Mat_GetCurrent(out);
        Mat_Pop();
        return;
    }
    float s = Math_SinLut(angle);
    long double c = Math_CosLut(angle);
    long double t = 1.0f - c;
    out[8] = (1.0f - (long double)nz2) * c + nz2;
    out[0] = (1.0f - (long double)nx2) * c + nx2;
    out[4] = (1.0f - (long double)ny2) * c + ny2;
    long double a = (long double)ny * nx * t;          /* xy(1-c) */
    long double b = (long double)ny * nz * t;          /* yz(1-c) */
    long double cc = (long double)nz * nx * t;         /* zx(1-c) */
    long double snz = (long double)s * nz;
    long double snx = (long double)s * nx;
    float sny_f = (long double)s * ny;                 /* the original spills these two as floats */
    float snz_f = snz;
    out[1] = snz + a;
    out[3] = a - snz_f;
    out[2] = cc - sny_f;
    out[5] = snx + b;
    out[7] = b - snx;
    out[6] = cc + sny_f;
    ((uint32_t *)out)[11] = ((uint32_t *)out)[10] = ((uint32_t *)out)[9] = 0;
}
