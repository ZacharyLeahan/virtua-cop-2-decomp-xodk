/* wasm-exact: x87 rounding for `long double` on wasm. The game code uses `long double` for the x87 register temporaries of the original
 * (the original runs with the Windows default control word 0x27f: precision control = 53-bit mantissa, extended exponent); on wasm clang makes it
 * IEEE binary128 (113-bit mantissa), so a sum with cancellation (Mat_TransformPoint, force/torque sums, ...) came out a few float ulps different.
 * Every binary128 add/sub/mul/div libcall is linked through --wrap (cmake/port_wasm.cmake) and its result is rounded to VC2_X87_BITS mantissa bits,
 * nearest-even, like the x87 does (53 under cw 0x27f; 64 would be the extended-precision cw 0x37f). */
#define VC2_X87_BITS 53
#ifdef VC2_WASM
#include <stdint.h>
#include <string.h>

long double __real___addtf3(long double, long double);
long double __real___subtf3(long double, long double);
long double __real___multf3(long double, long double);
long double __real___divtf3(long double, long double);

/* Round a binary128 value to VC2_X87_BITS mantissa bits. Layout (little endian): lo = fraction bits 63..0, hi = sign|exp15|fraction bits 111..64. */
long double vc2_ld64(long double x)
{
    uint64_t w[2];
    memcpy(w, &x, 16);
    uint64_t exp = (w[1] >> 48) & 0x7fff;
    if (exp == 0x7fff || exp == 0) return x;               /* inf / nan / zero / subnormal: left alone */
    const int sh = 113 - VC2_X87_BITS;                      /* fraction bits dropped (all inside lo while VC2_X87_BITS >= 49) */
    uint64_t mask = (1ull << sh) - 1, half = 1ull << (sh - 1);
    uint64_t drop = w[0] & mask;
    w[0] &= ~mask;
    if (drop > half || (drop == half && ((w[0] >> sh) & 1))) {
        w[0] += 1ull << sh;
        if (w[0] == 0) w[1] += 1;                          /* carry into the high fraction word, then into the exponent */
    }
    memcpy(&x, w, 16);
    return x;
}

/* libm replacements that must not run on the rounded binary128 operators: musl's rintl/atan2l/sqrtl for binary128 are written in long double
 * arithmetic (rintl = x + 2^112 - 2^112). x87 results are 53-bit under cw 0x27f, so the double functions are the right precision. */
long double vc2_rintl(long double x) { return (long double)__builtin_rint((double)x); }
long double vc2_atan2l(long double y, long double x) { return (long double)__builtin_atan2((double)y, (double)x); }
long double vc2_sqrtl(long double x) { return (long double)__builtin_sqrt((double)x); }

/* x87 invalid operation (0/0, inf-inf, 0*inf) gives the "real indefinite" NaN, which has the sign bit SET (float 0xffc00000); the soft-float one is positive.
 * A NaN operand propagates unchanged. */
static int isnan128(long double x)
{
    uint64_t w[2]; memcpy(w, &x, 16);
    return ((w[1] >> 48) & 0x7fff) == 0x7fff && ((w[1] & 0xffffffffffffull) | w[0]);
}
static long double fix(long double r, long double a, long double b)
{
    if (isnan128(r) && !isnan128(a) && !isnan128(b)) {
        uint64_t w[2] = { 0, 0xffff800000000000ull };      /* -qNaN */
        memcpy(&r, w, 16);
        return r;
    }
    return vc2_ld64(r);
}
long double __wrap___addtf3(long double a, long double b) { return fix(__real___addtf3(a, b), a, b); }
long double __wrap___subtf3(long double a, long double b) { return fix(__real___subtf3(a, b), a, b); }
long double __wrap___multf3(long double a, long double b) { return fix(__real___multf3(a, b), a, b); }
long double __wrap___divtf3(long double a, long double b) { return fix(__real___divtf3(a, b), a, b); }
#endif
