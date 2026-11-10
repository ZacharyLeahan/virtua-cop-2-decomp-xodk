/* Lane R3D: 3D pipeline, matrix stack, projection. Structs and helpers shared by r3d_*.c.
 *
 * The PC port keeps the Saturn SGL programming model: a 3x4 matrix stack (slPushMatrix, slRotX,
 * slTranslate, ...), slPerspective / slWindow / slZdspLevel for the projection, and per-object
 * point/polygon tables. Much of 0x441a90-0x442000 is hand-written x87 asm in the original.
 *
 * FLOATING POINT: every function in a file that includes this header is compiled with
 * excess-precision=standard (pragma below). Then:
 *   - `float` variables and stores are rounded to single precision, exactly where the original does
 *     an `fstp dword` (an assignment never keeps hidden extra precision);
 *   - `long double` variables are x87 register temporaries (never rounded, also when spilled);
 *   - float expressions are evaluated in x87 registers, like MSVC.
 * Sums are written with the association order read from the disassembly (Ghidra often prints a
 * different one). Products and two-term sums are commutative, so only the grouping matters. */
#ifndef VC2_R3D_H
#define VC2_R3D_H
#pragma GCC optimize ("excess-precision=standard")
#include "game.h"
#include "../render/hgl_abi.h"

/* A 3x4 matrix as SGL stores it: three rotation rows (m[0..2], m[3..5], m[6..8]) and the
 * translation m[9..11]. A point transforms as p' = p.x*row0 + p.y*row1 + p.z*row2 + t. */
typedef float Mat34[12];

/* One projected point, 16 bytes. The layout is the HGL poly vertex (hgl_abi.h HglPoly):
 * screen x, y; a float depth (view z * g_depthScale + bias); and the HGL "w" word:
 * (w & 0x3ffff)/8 = depth, w >> 18 = priority layer (from g_priorityBase). w <= 0 = not drawable. */
typedef struct R3dScreenVert {
    float x, y;
    float depth;
    int32_t w;
} R3dScreenVert;

/* An SGL-style polygon model (PDATA-like). Point table, polygon table (4 u16 point indices + ...),
 * attribute table (one per polygon), point count, and a packed word: low 12 bits = polygon count,
 * top 2 bits = object kind for R3d_DrawObject (0 = polygon model, 1..3 = sprite-type objects). */
typedef struct R3dModel {
    const float *points;          /* +0x00 x,y,z per point */
    const uint16_t *polys;        /* +0x04 */
    const uint16_t *attrs;        /* +0x08 */
    uint16_t nPoints;             /* +0x0c */
    uint16_t flags;               /* +0x0e */
} R3dModel;

/* Polygon record (20 bytes): 4 point indices, then the face normal (model space). */
typedef struct R3dPolygon {
    uint16_t v[4];
    float normal[3];              /* +0x08; Mat_RotateVector reads obj+8 */
} R3dPolygon;

/* Polygon attribute record (10 bytes): becomes the HglPoly header. */
typedef struct R3dAttr {
    uint16_t flagsLo;             /* HglPoly flags bits 0-15; 0x8000 = double-sided (skip the backface test) */
    uint16_t tex;                 /* global texture id */
    uint16_t flagsHi;             /* HglPoly flags bits 16-31; 0x4000 (= 0x40000000) = no flat shading */
    uint16_t col555;
    uint16_t gouraud;             /* & 0x7ff: index into g_gouraudTable (4 offsets per entry) */
} R3dAttr;

/* HGL slot 11 (stdcall). */
#define R3D_HGL_DRAWPOLY(p) (((int (__stdcall *)(HglPoly *))MEM(void *, VA_g_hgl_DrawPoly))(p))

/* One CAMMOV rail key (16 bytes): consumed one per tick while the rail runs (30.3 keys/s). */
typedef struct CamKey {
    float pos[3];
    int16_t ry;                   /* +0x0c yaw */
    int16_t rx;                   /* +0x0e pitch */
} CamKey;

/* The game camera g_camera (0x4db8b0). Angles are 16-bit binary angles. Camera_ApplyView turns
 * it into the view matrix every tick; this struct (plus fov) is the whole per-tick camera state. */
typedef struct Camera {
    uint8_t flags;                /* +0x00 mode: 1 = tracking set up, 2 = look-at, 4 = scripted (0x4292f0);
                                     (flags & 0xf) == 0: the rail also drives rx/ry */
    uint8_t railActive;           /* +0x01 CAMMOV rail running */
    int16_t rx, ry, rz;           /* +0x02 pitch, +0x04 yaw, +0x06 roll */
    float pos[3];                 /* +0x08 world position */
    int16_t fov;                  /* +0x14 perspective angle (Gfx_SetPerspective) */
    int16_t fovTarget;            /* +0x16 default fov (0x182d) */
    int16_t fovSpeed;             /* +0x18 added to fov per tracking step */
    int16_t halfFovY;             /* +0x1a atan(halfH / focal), Camera_CalcHalfFovY */
    int16_t trackSteps;           /* +0x1c length of a tracking turn, in ticks */
    int16_t trackStep;            /* +0x1e */
    int16_t trackLeft;            /* +0x20 */
    int16_t _22;                  /* +0x22 Camera_ScriptWait countdown */
    const CamKey *key;            /* +0x24 next rail key */
    uint16_t keyIndex;            /* +0x28 = g_stageTimer (0x4db8d8): the stage script clock */
    uint16_t keyEnd;              /* +0x2a rail length: past it, the scene advances (0x429240) */
    int16_t railRx;               /* +0x2c pitch / yaw of the current rail key */
    int16_t railRy;               /* +0x2e */
    int16_t _30;
    int16_t trackDRx;             /* +0x32 per-tick turn while tracking */
    int16_t trackDRy;             /* +0x34 */
    int16_t _36;
    const uint16_t *stops;        /* +0x38 key indices where the rail pauses (railActive = 0) */
    void (__cdecl *update)(struct Camera *);   /* +0x3c per-tick behaviour callback */
    uint8_t _40[0x20];
    float vel[3];                 /* +0x60 used by Camera_Drift (0x429810) */
} Camera;

/* Rigid body for flying debris / knocked-back actors (0x404000 helpers). Lives inside an actor. */
typedef struct RigidBody {
    float rot[12];                /* +0x00 orientation, 3x4 (translation unused) */
    float invRot[12];             /* +0x30 its transpose */
    float angVel[3];              /* +0x60 rotation vector applied per tick (radians) */
    float p6c, p70;               /* +0x6c, +0x70 init params [1], [2] */
    float mass;                   /* +0x74 */
    float inertia[3];             /* +0x78 diagonal */
    float points[8][3];           /* +0x84 body points (init params [7..30]) */
    uint8_t _e4[0xc];
    float force[2][3];            /* +0xf0 queued forces (Body_AddForce) */
    float at[2][3];               /* +0x108 their points of application */
    int16_t nForces;              /* +0x120 */
    int16_t _122;
    uint8_t dirty;                /* +0x124 set by Body_AddForce */
    uint8_t kind;                 /* +0x125 init param [3] (byte) */
} RigidBody;

/* Calling at the original stack depth.
 * Some original code reads stale stack (0x442930, see docs/decomp-r3d.md section 4), so a few
 * replacements keep the original frame layout: their buffers live at the original addresses below
 * the return address, and every call is made with the original esp. r3d_call_at_sp(sp, c) calls
 * c->fn with c->args (pushed right to left) on a stack whose pointer is `sp` before the pushes, and
 * returns eax. Nothing between sp and our own frame may be live during the call. */
typedef struct R3dFrameCall { void *fn; uint32_t nargs; uint32_t args[5]; } R3dFrameCall;
#if defined(VC2_WASM) || defined(VC2_PORTNC) || defined(VC2_PORTNC1)
/* wasm: there is no machine stack to place; call with the arguments in the normal way (stale-stack residue is not reproduced). */
static inline uint32_t r3d_call_at_sp(void *sp, const R3dFrameCall *c)
{
    const uint32_t *a = c->args; (void)sp;
    typedef uint32_t (*F)();
    switch (c->nargs) {
    case 0: return ((F)c->fn)();
    case 1: return ((F)c->fn)(a[0]);
    case 2: return ((F)c->fn)(a[0], a[1]);
    case 3: return ((F)c->fn)(a[0], a[1], a[2]);
    case 4: return ((F)c->fn)(a[0], a[1], a[2], a[3]);
    default: return ((F)c->fn)(a[0], a[1], a[2], a[3], a[4]);
    }
}
#else
static inline uint32_t r3d_call_at_sp(void *sp, const R3dFrameCall *c)
{
    uint32_t r;
    __asm__ volatile(
        "mov %%esp, %%esi\n\t"
        "mov %1, %%esp\n\t"
        "mov 4(%2), %%ecx\n"
        "1:\n\t"
        "push 4(%2,%%ecx,4)\n\t"
        "dec %%ecx\n\t"
        "jnz 1b\n\t"
        "call *(%2)\n\t"
        "mov %%esi, %%esp"
        : "=a"(r) : "b"(sp), "D"(c) : "esi", "ecx", "edx", "memory", "cc");
    return r;
}
#endif

/* Touch every stack page from hi down to lo (reads only, contents unchanged), like the original's
 * __chkstk, so the frame we use below our esp is committed on real Windows. */
static inline void r3d_probe_stack(const uint8_t *hi, const uint8_t *lo)
{
    for (const volatile uint8_t *p = hi; p > lo; p -= 0x1000) (void)*p;
    (void)*(const volatile uint8_t *)lo;
}

#ifdef VC2_WASM
long double vc2_rintl(long double);   /* src/port/wasm_x87.c */
#endif
/* MSVC __ftol: truncate through a 64-bit fistp and keep the low dword (out-of-range values give
 * the low half of the 64-bit result, not 0x80000000). */
#ifdef VC2_WASM   /* web-opt: x87 out-of-range fistp gives 0x8000000000000000 (low dword 0), not a saturated value */
static inline int32_t r3d_ftol(long double x) { return (x > -9223372036854775808.0L && x < 9223372036854775808.0L) ? (int32_t)(int64_t)x : 0; }
#else
static inline int32_t r3d_ftol(long double x) { return (int32_t)(int64_t)x; }
#endif

/* fistp with the current rounding mode (round to nearest in the game). */
static inline int32_t r3d_fistp(long double x)
{
#ifdef VC2_WASM
    /* web-opt: fistp of an out-of-range value stores the "integer indefinite" 0x80000000. A bare (int32_t)rintl(x) is saturating (INT_MAX for +huge) at -O0
     * but the optimiser turns it into lrintl, which differs: the back-face test of far polygons (`<= 0`) came out differently at -O2 (proving-ground-f3 t777). */
    long double r = vc2_rintl(x);   /* wasm-exact: musl's rintl is a long double add/sub trick that the 53-bit x87 rounding of wasm_x87.c would destroy */
    return (r >= -2147483648.0L && r < 2147483648.0L) ? (int32_t)r : (int32_t)0x80000000u;
#else
    int32_t r;
    __asm__ ("fistpl %0" : "=m"(r) : "t"(x) : "st");
    return r;
#endif
}

static inline uint32_t r3d_fbits(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }
static inline float r3d_bitsf(uint32_t u) { union { float f; uint32_t u; } c; c.u = u; return c.f; }

/* The inline sin/cos of Mat_RotX/Y/Z: the Math_SinLut interpolation, rounded to float. */
static inline void r3d_sincos(uint16_t angle, float *s, float *c)
{
    uint32_t i = (angle & 0xfffc) >> 2;
    float f = g_lutFrac[angle & 3];
    *s = ((long double)g_sinTable[i + 1] - g_sinTable[i]) * f + g_sinTable[i];
    *c = ((long double)g_cosTable[i + 1] - g_cosTable[i]) * f + g_cosTable[i];
}

#endif
