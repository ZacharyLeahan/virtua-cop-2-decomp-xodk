/* Lane MISC batch misc-b24 (coverage-driven): stage-object helpers at 0x41c7a0-0x41cf50 and 0x41ebf0-0x41f490.
 *
 *  - 0x41c7a0 / 0x41cae0: per-tick part break-away and spring tilt of a stage object (o) with a script/work block (w).
 *  - 0x41cc80-0x41cf50: stage script ops: w+0xc is the op pointer (dword stream); each op reads its operands, may arm itself
 *    with flag 0x80 in w+4, and advances the pointer when done.  (o, w) = (stage object, script state).
 *  - 0x41ebf0 / 0x41ece0: timed stage-object states (b08 = phase, b09 = counter) that slide pos.y / pos2.z.
 *  - 0x41ef80 / 0x41f210 / 0x41f2d0 / 0x41f320: rigid-body debris objects (work area o+0x730 is a RigidBody).
 *  - 0x41f370 / 0x41f440 / 0x41f490: spring-kicked props (work area o+0x730 is a Spring).
 *
 * Stale stack: the originals of 0x41c7a0, 0x41cae0, 0x41f370 and 0x41f490 build a 3-float vector in a local but never write
 * the middle (y) float; it is copied into the spring velocity.  It lives at entry esp - 8, so the naked entries hand that slot to
 * the C body.  0x41f440 is a verbatim naked port: its inner call to 0x41f370 reads the slot where its own earlier call to
 * Spring_Init left a return address. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))   /* a float constant in the EXE's .rdata, read as a float like the original's fld dword */

/* Original game functions, by address (all cdecl). */
#define B24_TEST(o)          CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o)       /* asset-ready test */
#define B24_TRIGGER()        CALL(void, __cdecl, 0x41bfa0, (void))()
#define B24_SND(x)           CALL(void, __cdecl, 0x431ee0, (uint32_t))(x)
#define B24_DRAW(o)          CALL(void, __cdecl, 0x41aec0, (StageObj *))(o)         /* StageObj_Draw */
#define B24_FACING(o)        CALL(void, __cdecl, 0x41b030, (StageObj *))(o)         /* StageObj_UpdateFacingFlag */
#define B24_PARTDRAW(o, n)   CALL(void, __cdecl, 0x41bb90, (StageObj *, uint32_t))(o, n)
#define B24_BODYDRAW(o, w)   CALL(void, __cdecl, 0x41bc40, (StageObj *, void *))(o, w)
#define B24_BODYUPD(o, w)    CALL(void, __cdecl, 0x404640, (StageObj *, void *))(o, w)
#define B24_ADDFORCE(w, p, f) CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(w, p, f)
#define B24_HITMARK(a, x, y, z) CALL(void, __cdecl, 0x412060, (uint32_t, uint32_t, uint32_t, uint32_t))(a, x, y, z)
#define B24_RUN(o, w)        CALL(void, __cdecl, 0x41b2b0, (StageObj *, void *))(o, w)
#define B24_SETMODE(o, w)    CALL(void, __cdecl, 0x41b2a0, (StageObj *, void *))(o, w)
#define B24_SPRSET(sp, pv, v) CALL(void, __cdecl, 0x410870, (void *, void *, void *))(sp, pv, v)
#define B24_SPRSTEP(sp)      CALL(void, __cdecl, 0x4108b0, (void *))(sp)
#define B24_ANGLE(bits)      ((int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))((bits), 0x4622f983))
#define B24_PARTSET(o, a, b) CALL(void, __cdecl, 0x41aba0, (StageObj *, uint32_t, uint32_t))(o, a, b)
#define B24_PARTVEL(o, src, a, b) CALL(void, __cdecl, 0x41b0e0, (StageObj *, const void *, uint32_t, uint32_t))(o, src, a, b)
#define B24_PARTFALL(o, fy, a, b) CALL(uint32_t, __cdecl, 0x41b160, (StageObj *, uint32_t, uint32_t, uint32_t))(o, fy, a, b)
#define B24_SQRT(x)          CALL(long double, __cdecl, 0x4050f0, (float))(x)
#define B24_ATAN2(a, b)      ((int16_t)CALL(int32_t, __cdecl, 0x404e60, (uint32_t, uint32_t))((a), (b)))
#define B24_PUSHUNIT()       CALL(int, __cdecl, 0x441ac0, (void))()
#define B24_POP()            CALL(int, __cdecl, 0x441a70, (void))()
#define B24_ROTX(a)          CALL(void, __cdecl, 0x441af0, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define B24_ROTZ(a)          CALL(void, __cdecl, 0x441d00, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define B24_XFORM(x, y, z, o) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, o)
#define B24_SPRINIT(sp, k, d) CALL(void, __cdecl, 0x410820, (void *, void *, uint32_t))(sp, k, d)

/* MSVC __ftol: truncate through a 64-bit fistp and keep the low dword. */
static inline int32_t b24_ftol(long double x) { return (int32_t)(int64_t)x; }
#define B24_RAND(k)   b24_ftol((long double)KF(0x4ea200) * (long double)KF(k))   /* random float of the tick * scale, truncated */

#define STAGE_TIMER (*(uint16_t *)(uintptr_t)0x4db8d8)

/* ---------------------------------------------------------------------------------------------------------------------
 * 0x41c7a0 Obj_PartsBreak41c7a0(o, w): the break-away of a multi-part object.
 *   Parts 7..10 each run a phase in w+0x8c[i]: 0 = wait for the countdown in w+0x97[i] (only once the asset is ready and
 *   o.b13 == 0), 1 = spawn the part's debris (0x41aba0 / 0x41b0e0, half the object's velocity added to the part's), 2 = let it
 *   fall (0x41b160) until its bit in o+0x18 is set.
 *   Parts 3..6: the one selected by o.b11 counts its timer down; at 0 the object switches to state 0x41d990, else it arms the
 *   tilt spring (w+0x44) once and plays the stage-dependent sound (0 = course 1, 2 = course 3).
 * Frame: sub 0x10 + 4 pushes; the local vector for 0x410870 has a stale y at entry esp - 8. */
__attribute__((used)) void __cdecl misc_PartsBreak41c7a0(StageObj *o, uint8_t *w, uint32_t staleKy)
{
    uint8_t ready = B24_TEST(o);
    uint8_t i;

    if (ready && o->b13 == 0) {
        int stage = STAGE_NUM;
        if (stage == 0)
            B24_SND(0xa01304ffu);
        else if (stage == 2)
            B24_SND(0xa01a00ffu);
    }
    if (ready && o->b13 != 0)
        B24_TRIGGER();

    for (i = 7; i < 0xb; i++) {
        uint8_t ph = w[0x8c + i];
        int adv = 0;
        if (ph == 0) {
            if (ready && o->b13 == 0 && --w[0x97 + i] == 0)
                adv = 1;
        } else if (ph == 1) {
            float *dst = (float *)((uint8_t *)o + 0x17c + i * 12);
            B24_PARTSET(o, i, i);
            B24_PARTVEL(o, (const void *)(uintptr_t)(0x48afe8u + i * 0x14u), i, i);
            dst[0] = (float)((long double)F32(o, 0x17c) * KF(0x44d5a4) + dst[0]);
            dst[1] = (float)((long double)F32(o, 0x180) * KF(0x44d5a4) + dst[1]);
            dst[2] = (float)((long double)F32(o, 0x184) * KF(0x44d5a4) + dst[2]);
            o->savedMode &= ~(1u << i);
            adv = 1;
        } else if (ph == 2) {
            B24_PARTFALL(o, o->recArg, i, i);
            if (!(o->mode & (1u << i)))
                adv = 1;
        }
        if (adv)
            w[0x8c + i]++;
    }

    for (i = 3; i < 7; i++) {
        if (ready && o->b12 != 0xff && (int8_t)o->b11 == i) {
            uint8_t t = --w[0x97 + i];
            int stage;
            if (t == 0) {
                int doit = 0;
                stage = STAGE_NUM;
                if (stage == 0) {
                    uint8_t v = (uint8_t)o->variant;
                    if (o->type != 9 && v != 0xd && v != 0xe && v != 0x10 && v != 0x11)
                        doit = 1;
                } else if (stage == 2) {
                    if ((uint8_t)o->variant != 3)
                        doit = 1;
                }
                if (doit) {
                    o->fn = (StageObjFn)(uintptr_t)0x41d990;
                    o->savedMode &= ~(1u << i);
                }
            } else {
                if (w[0x8c + i] == 0) {
                    uint32_t v[3];
                    stage = STAGE_NUM;
                    if (stage == 0)
                        U32(o, 0x3c + (int8_t)o->b11 * 4) = 0x656ab0;
                    else if (stage == 2)
                        U32(o, 0x3c + (int8_t)o->b11 * 4) = 0x676a60;
                    v[0] = 0x3cf5c28f; v[1] = staleKy; v[2] = 0x3cf5c28f;
                    B24_SPRSET(w + 0x44, w + 0x5c, v);
                    w[4] |= 0x20;
                    w[0x8c + i]++;
                }
                stage = STAGE_NUM;
                if (stage == 0) {
                    if (!(U32(o, 0x17c) & 0x7fffffff) && !(U32(o, 0x180) & 0x7fffffff) && !(U32(o, 0x184) & 0x7fffffff))
                        B24_SND(0xa01304ffu);
                    else
                        B24_SND(0xa01302ffu);
                } else if (stage == 2) {
                    if (!(U32(o, 0x17c) & 0x7fffffff) && !(U32(o, 0x180) & 0x7fffffff) && !(U32(o, 0x184) & 0x7fffffff))
                        B24_SND(0xa01a00ffu);
                    else
                        B24_SND(0xa0190effu);
                }
            }
        }
    }
}
#ifdef VC2_WASM
void __cdecl re_Obj_PartsBreak41c7a0(StageObj *o, uint8_t *w)
{
    misc_PartsBreak41c7a0(o, w, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_PartsBreak41c7a0(StageObj *o, uint8_t *w)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 12(%esp)\n\t"
                     "pushl 12(%esp)\n\t"
                     "call _misc_PartsBreak41c7a0\n\t"
                     "addl $12, %esp\n\t"
                     "ret");
}
#endif

/* 0x41cae0 Obj_SpringTilt41cae0(o, w): once the tilt spring is armed (w+4 bit 0x20) and the object has velocity (o+0x17c..0x184,
 * sign ignored): every 16th tick re-kick the spring, step it, store its x/z angles into rot[2] / rot[0] (the mirrored copies
 * at +0x282 / +0x27e too), then rotate the part anchor points (typeInfo[1] + 0x18, parts 3..6) by -x / -z into o+0x8c + i*12. */
__attribute__((used)) void __cdecl misc_SpringTilt41cae0(StageObj *o, uint8_t *w, uint32_t staleKy)
{
    uint8_t *sp;
    int16_t a;
    uint32_t *p;
    uint8_t i;

    if (!(w[4] & 0x20))
        return;
    if (!((U32(o, 0x17c) | U32(o, 0x180) | U32(o, 0x184)) & 0x7fffffff))
        return;
    sp = w + 0x44;
    if ((MEM(int32_t, 0x4cf168) & 0xf) == 0) {
        uint32_t v[3];
        v[0] = 0x3ca3d70a; v[1] = staleKy; v[2] = 0x3ca3d70a;
        B24_SPRSET(sp, w + 0x5c, v);
    }
    B24_SPRSTEP(sp);
    S16(o, 0x27c) = B24_ANGLE(U32(sp, 0x20));
    a = B24_ANGLE(U32(sp, 0x18));
    S16(o, 0x282) = (int16_t)-S16(o, 0x27c);
    S16(o, 0x278) = (int16_t)(S16(o, 0x278) + a);
    S16(o, 0x27e) = (int16_t)-a;
    B24_PUSHUNIT();
    B24_ROTX((int16_t)-a);
    B24_ROTZ((int16_t)-S16(o, 0x27c));
    p = (uint32_t *)(uintptr_t)(U32((uint8_t *)U32(o, 0x14), 4) + 0x18);
    for (i = 3; i < 7; i++, p += 3) {
        B24_XFORM(p[0], p[1], p[2], (uint8_t *)o + 0x8c + i * 12);
        S16(o, 0x27c + i * 6) = (int16_t)-S16(o, 0x27c);
    }
    B24_POP();
}
#ifdef VC2_WASM
void __cdecl re_Obj_SpringTilt41cae0(StageObj *o, uint8_t *w)
{
    misc_SpringTilt41cae0(o, w, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_SpringTilt41cae0(StageObj *o, uint8_t *w)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 12(%esp)\n\t"
                     "pushl 12(%esp)\n\t"
                     "call _misc_SpringTilt41cae0\n\t"
                     "addl $12, %esp\n\t"
                     "ret");
}
#endif

/* 0x41cc30 Obj_Trigger41cc30(o): once the asset is ready, parts 4 and 5 fire the trigger event (0x41bfa0); part 4 first sets its
 * +0x30a angle word to 0x1000 (b13 == 0) or 0xf000 (b13 != 0). */
void __cdecl re_Obj_Trigger41cc30(StageObj *o)
{
    if (B24_TEST(o)) {
        int8_t b = (int8_t)o->b11;
        if (b == 4) {
            if (o->b13 == 0) {
                S16(o, 0x30a) = 0x1000;
                B24_TRIGGER();
                return;
            }
            S16(o, 0x30a) = (int16_t)0xf000;
            B24_TRIGGER();
        } else if (b == 5) {
            B24_TRIGGER();
        }
    }
}

/* ---- stage script ops (w+0xc = op pointer, operands at op[3], op[5], op[7]) ---- */

/* 0x41cc80 Scr_LoadVec41cc80(_, w): w+0x10/0x14/0x18 = op[3], op[5], op[7]; op += 0x20. */
void __cdecl re_Scr_LoadVec41cc80(void *unused, uint8_t *w)
{
    uint32_t *op = (uint32_t *)(uintptr_t)U32(w, 0xc);
    U32(w, 0x10) = op[3];
    U32(w, 0x14) = op[5];
    U32(w, 0x18) = op[7];
    U32(w, 0xc) = (uint32_t)(uintptr_t)op + 0x20;
}

/* 0x41ccb0 Scr_SetPos41ccb0(o, w): o.pos = op[3], op[5], op[7]; op += 0x20. */
void __cdecl re_Scr_SetPos41ccb0(StageObj *o, uint8_t *w)
{
    uint32_t *op = (uint32_t *)(uintptr_t)U32(w, 0xc);
    U32(o, 0x8c) = op[3];
    U32(o, 0x90) = op[5];
    U32(o, 0x94) = op[7];
    U32(w, 0xc) += 0x20;
}

/* 0x41ccf0 Scr_SetVelY41ccf0(o, w): o+0x180 = op[3]; op += 0x10. */
void __cdecl re_Scr_SetVelY41ccf0(StageObj *o, uint8_t *w)
{
    U32(o, 0x180) = *(uint32_t *)(uintptr_t)(U32(w, 0xc) + 0xc);
    U32(w, 0xc) += 0x10;
}

/* 0x41cd10 Scr_SetVelY41cd10(o, w): o+0x270 = op[3]; op += 0x10. */
void __cdecl re_Scr_SetVelY41cd10(StageObj *o, uint8_t *w)
{
    U32(o, 0x270) = *(uint32_t *)(uintptr_t)(U32(w, 0xc) + 0xc);
    U32(w, 0xc) += 0x10;
}

/* 0x41cd30 Scr_Move41cd30(o, w): move the object along the direction w+0x10..0x18 (xz-normalised) by op[3] per tick, adding
 * to its velocity at o+0x26c..0x274.  First call (w+4 bit 0x80 clear): normalise, add, remember the start pos (w+0x24..0x2c)
 * and the squared travel distance (op[5]^2 at w+0x20).  Done once the xz distance from the start is >= that: velocity zeroed,
 * flag cleared, op += 0x18.  The divisor is the unrounded sqrt result (x87). */
void __cdecl re_Scr_Move41cd30(StageObj *o, uint8_t *w)
{
    long double dx, dz;
    if (!(w[4] & 0x80)) {
        long double s = B24_SQRT((float)((long double)F32(w, 0x18) * F32(w, 0x18) + (long double)F32(w, 0x10) * F32(w, 0x10)));
        float *op;
        F32(o, 0x26c) = (float)(((long double)F32(w, 0x10) / s) * F32((uint8_t *)U32(w, 0xc), 0xc) + F32(o, 0x26c));
        F32(o, 0x270) = (float)(((long double)F32(w, 0x14) / s) * F32((uint8_t *)U32(w, 0xc), 0xc) + F32(o, 0x270));
        F32(o, 0x274) = (float)(((long double)F32(w, 0x18) / s) * F32((uint8_t *)U32(w, 0xc), 0xc) + F32(o, 0x274));
        U32(w, 0x24) = U32(o, 0x8c);
        U32(w, 0x28) = U32(o, 0x90);
        U32(w, 0x2c) = U32(o, 0x94);
        op = (float *)(uintptr_t)(U32(w, 0xc) + 0x14);
        w[4] |= 0x80;
        F32(w, 0x20) = (float)((long double)*op * *op);
    }
    dx = (long double)F32(o, 0x8c) - F32(w, 0x24);
    dz = (long double)F32(o, 0x94) - F32(w, 0x2c);
    if (dx * dx + dz * dz >= (long double)F32(w, 0x20)) {
        U32(o, 0x274) = 0;
        U32(o, 0x270) = 0;
        U32(o, 0x26c) = 0;
        w[4] &= 0x7f;
        U32(w, 0xc) += 0x18;
    }
}

/* 0x41ce30 Scr_CopyVec41ce30(_, w): w+0x30..0x38 = w+0x10..0x18; op += 8. */
void __cdecl re_Scr_CopyVec41ce30(void *unused, uint8_t *w)
{
    U32(w, 0x30) = U32(w, 0x10);
    U32(w, 0x34) = U32(w, 0x14);
    U32(w, 0x38) = U32(w, 0x18);
    U32(w, 0xc) += 8;
}

/* 0x41ce60 Scr_Turn41ce60(o, w): circle around the saved point: the speed ratio w+0x1c = |(o+0x17c, o+0x184)| / op[3], and a
 * turn counter w+0x3e (angle of w+0x38/w+0x30 relative to rot[1], sign by the ratio's sign bit).  Each tick o's velocity
 * (+0x26c, +0x274) = (-vz, vx) * ratio and the counter drops by ftol(ratio * k); when it goes negative the op ends (op += 0x10). */
void __cdecl re_Scr_Turn41ce60(StageObj *o, uint8_t *w)
{
    int16_t cnt;
    if (!(w[4] & 0x80)) {
        long double s = B24_SQRT((float)((long double)F32(o, 0x184) * F32(o, 0x184) + (long double)F32(o, 0x17c) * F32(o, 0x17c)));
        int16_t ang;
        F32(w, 0x1c) = (float)(s / (long double)F32((uint8_t *)U32(w, 0xc), 0xc));
        ang = B24_ATAN2(U32(w, 0x38), U32(w, 0x30));
        if (U32(w, 0x1c) <= 0x80000000u)
            S16(w, 0x3e) = (int16_t)(S16(o, 0x27a) - ang);
        else
            S16(w, 0x3e) = (int16_t)(ang - S16(o, 0x27a));
        w[4] |= 0x80;
    }
    F32(o, 0x26c) = (float)(-(long double)F32(o, 0x184) * F32(w, 0x1c));
    F32(o, 0x274) = (float)((long double)F32(o, 0x17c) * F32(w, 0x1c));
    cnt = S16(w, 0x3e);
    cnt = (int16_t)(cnt - (int16_t)b24_ftol((long double)F32(w, 0x1c) * KF(0x44d5b0)));
    S16(w, 0x3e) = cnt;
    if (cnt < 0) {
        U32(o, 0x274) = 0;
        U32(o, 0x270) = 0;
        U32(o, 0x26c) = 0;
        w[4] &= 0x7f;
        U32(w, 0xc) += 0x10;
    }
}

/* 0x41cf50 Scr_MoveFollow41cf50(o, w): like Scr_Move but the speed ratio is |(o+0x17c, o+0x184)| / op[3], the velocity is
 * (-vz, vx) * ratio, and the op ends when the xz distance from the start reaches op[5] (squared at w+0x20); op += 0x18. */
void __cdecl re_Scr_MoveFollow41cf50(StageObj *o, uint8_t *w)
{
    long double dx, dz;
    if (!(w[4] & 0x80)) {
        long double s = B24_SQRT((float)((long double)F32(o, 0x17c) * F32(o, 0x17c) + (long double)F32(o, 0x184) * F32(o, 0x184)));
        float *op;
        F32(w, 0x1c) = (float)(s / (long double)F32((uint8_t *)U32(w, 0xc), 0xc));
        U32(w, 0x24) = U32(o, 0x8c);
        U32(w, 0x28) = U32(o, 0x90);
        U32(w, 0x2c) = U32(o, 0x94);
        op = (float *)(uintptr_t)(U32(w, 0xc) + 0x14);
        w[4] |= 0x80;
        F32(w, 0x20) = (float)((long double)*op * *op);
    }
    F32(o, 0x26c) = (float)(-(long double)F32(o, 0x184) * F32(w, 0x1c));
    F32(o, 0x274) = (float)((long double)F32(o, 0x17c) * F32(w, 0x1c));
    dx = (long double)F32(o, 0x8c) - F32(w, 0x24);
    dz = (long double)F32(o, 0x94) - F32(w, 0x2c);
    if (dx * dx + dz * dz >= (long double)F32(w, 0x20)) {
        U32(o, 0x274) = 0;
        U32(o, 0x270) = 0;
        U32(o, 0x26c) = 0;
        w[4] &= 0x7f;
        U32(w, 0xc) += 0x18;
    }
}

/* ---- timed stage-object states ---- */

/* Common tail: fire the trigger event if the asset just became ready, then draw. */
static inline void b24_tail(StageObj *o)
{
    if (B24_TEST(o))
        B24_TRIGGER();
    B24_DRAW(o);
}

/* 0x41ebf0 Obj_State41ebf0(o): phases by b08: 0 wait for stage timer 0x2b2; 1 slide (pos.z -= k, pos2.z += k) for 0x42 ticks;
 * 2 wait 0x65 ticks then play sound 0xa01703ff; 3 slide back for 0xa5 ticks. */
void __cdecl re_Obj_State41ebf0(StageObj *o)
{
    uint8_t ph = o->b08;
    uint8_t t;
    switch (ph) {
    case 0:
        if (STAGE_TIMER == 0x2b2) {
            o->b09 = 0;
            o->b08 = (uint8_t)(ph + 1);
        }
        break;
    case 1:
        t = o->b09;
        o->b09 = (uint8_t)(t + 1);
        if (t >= 0x41)
            o->b08 = (uint8_t)(ph + 1);
        F32(o, 0x94) = (float)((long double)F32(o, 0x94) - KF(0x44d614));
        F32(o, 0xa0) = (float)((long double)F32(o, 0xa0) + KF(0x44d618));
        break;
    case 2:
        t = o->b09;
        o->b09 = (uint8_t)(t + 1);
        if (t >= 0x64) {
            B24_SND(0xa01703ffu);
            o->b08 = (uint8_t)(o->b08 + 1);
        }
        break;
    case 3:
        t = o->b09;
        o->b09 = (uint8_t)(t + 1);
        if (t >= 0xa5)
            o->b08 = (uint8_t)(ph + 1);
        F32(o, 0x94) = (float)((long double)F32(o, 0x94) + KF(0x44d614));
        F32(o, 0xa0) = (float)((long double)F32(o, 0xa0) - KF(0x44d618));
        break;
    default:
        break;
    }
    b24_tail(o);
}

/* 0x41ece0 Obj_State41ece0(o): phases by b08: 0 wait for stage timer 0x389 (then phase 2); 2 slide (pos.z += k, pos2.z -= k)
 * for 0x29 ticks then phase 6; 6 clear flag 0x80 (the object stops running). */
void __cdecl re_Obj_State41ece0(StageObj *o)
{
    uint8_t ph = o->b08;
    if (ph == 0) {
        if (STAGE_TIMER == 0x389) {
            o->b09 = 0;
            o->b08 = 2;
        }
    } else if (ph == 2) {
        uint8_t t = o->b09;
        o->b09 = (uint8_t)(t + 1);
        if (t > 0x28)
            o->b08 = 6;
        F32(o, 0x94) = (float)((long double)F32(o, 0x94) + KF(0x44d61c));
        F32(o, 0xa0) = (float)((long double)F32(o, 0xa0) - KF(0x44d620));
    } else if (ph == 6) {
        o->flags &= 0xffffff7fu;
    }
    b24_tail(o);
}

/* ---- rigid-body debris objects (work area o+0x730) ---- */

/* On the tick the asset becomes ready: kick the body (random point of the 8 force slots at w+0x84), play 0xa0160cff, and spawn
 * the hit marker for b0a (once). */
static void b24_body_kick(StageObj *o, uint8_t *w)
{
    B24_ADDFORCE(w, w + 0xe4, w + (B24_RAND(0x44d5f8) & 7) * 12 + 0x84);
    B24_SND(0xa0160cffu);
    if (o->b0a != 0) {
        B24_HITMARK(o->b0a, U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
        o->b0a = 0;
    }
}

/* 0x41ef80 Obj_State41ef80(o): rigid-body prop.  On ready: set flag 0x80000000 and kick the body.  While that flag is set the
 * model (o+0x3c) flickers between two tables by (random & 3), stage 7 using the 0x4aec28/0x4aec38 tables and the others
 * 0x46bba8/0x46bbb8, indexed by variant.  Then body update, facing flag, draw. */
void __cdecl re_Obj_State41ef80(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    if (B24_TEST(o)) {
        o->flags |= 0x80000000u;
        b24_body_kick(o, w);
    }
    if (o->flags & 0x80000000u) {
        int32_t r = b24_ftol((long double)KF(0x4ea200));
        int tab;
        if (STAGE_NUM == 7)
            tab = (r & 3) ? 0x4aec38 : 0x4aec28;
        else
            tab = (r & 3) ? 0x46bbb8 : 0x46bba8;
        o->model = (void *)(uintptr_t)((uint32_t *)(uintptr_t)tab)[(int8_t)o->variant];
    }
    B24_BODYUPD(o, w);
    B24_FACING(o);
    B24_BODYDRAW(o, w);
}

/* 0x41f210 Obj_State41f210(o): like 0x41ef80 but on ready it picks the model (stage 7: 0x656a60, else 0x676a80) instead of
 * flickering and does not set the 0x80000000 flag. */
void __cdecl re_Obj_State41f210(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    if (B24_TEST(o)) {
        o->model = (void *)(uintptr_t)(STAGE_NUM == 7 ? 0x656a60 : 0x676a80);
        b24_body_kick(o, w);
    }
    B24_BODYUPD(o, w);
    B24_FACING(o);
    B24_BODYDRAW(o, w);
}

/* 0x41f2d0 Obj_State41f2d0(o): b08 0: once ready pick model 0x657090 and go to phase 1; phase 3: nothing; other phases: the
 * two-phase break-apart step (0x41b2b0).  Always draws. */
void __cdecl re_Obj_State41f2d0(StageObj *o)
{
    uint8_t ph = o->b08;
    uint8_t *w = (uint8_t *)o + 0x730;
    if (ph == 0) {
        if (B24_TEST(o)) {
            o->model = (void *)(uintptr_t)0x657090;
            o->b08++;
        }
    } else if (ph != 3) {
        B24_RUN(o, w);
    }
    B24_DRAW(o);
}

/* 0x41f320 Obj_Init41f320(o): break-apart table at w: 1,1,1, 0xfffff, table 0x48affc, sound 0xa0160aff; mode byte via 0x41b2a0;
 * state 0x41f2d0, run once. */
void __cdecl re_Obj_Init41f320(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    w[0] = 1;
    U32(w, 4) = 0xfffff;
    w[2] = 1;
    w[1] = 1;
    U32(w, 8) = 0x48affc;
    U32(w, 0xc) = 0xa0160aff;
    B24_SETMODE(o, w);
    o->fn = (StageObjFn)(uintptr_t)0x41f2d0;
    CALL(void, __cdecl, 0x41f2d0, (StageObj *))(o);
}

/* ---- spring-kicked props (work area o+0x730 is a Spring) ---- */

/* Common tail: step the spring, take the x / z angles into rot[0] / rot[2], facing flag, draw the part when not hidden. */
static void b24_spring_tail(StageObj *o, uint8_t *w)
{
    B24_SPRSTEP(w);
    S16(o, 0x278) = B24_ANGLE(U32(w, 0x18));
    S16(o, 0x27c) = B24_ANGLE(U32(w, 0x20));
    B24_FACING(o);
    if (!(o->flags & 0x40))
        B24_PARTDRAW(o, 0);
}

/* 0x41f370 Obj_State41f370(o): on ready: kick the spring (random x/z in [-0.1,0.1]: r * k600 - k5fc; y stale) and play 0xa01601ff. */
__attribute__((used)) void __cdecl misc_State41f370(StageObj *o, uint32_t staleKy)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    if (B24_TEST(o)) {
        float v[3];
        ((uint32_t *)v)[1] = staleKy;
        v[0] = (float)((long double)KF(0x4ea200) * KF(0x44d600) - KF(0x44d5fc));
        v[2] = (float)((long double)KF(0x4ea204) * KF(0x44d600) - KF(0x44d5fc));
        B24_SPRSET(w, w + 0x18, v);
        B24_SND(0xa01601ffu);
    }
    b24_spring_tail(o, w);
}
#ifdef VC2_WASM
void __cdecl re_Obj_State41f370(StageObj *o)
{
    misc_State41f370(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_State41f370(StageObj *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _misc_State41f370\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* 0x41f490 Obj_State41f490(o): like 0x41f370 with the kick (r - k5f0) and sound 0xa01602ff. */
__attribute__((used)) void __cdecl misc_State41f490(StageObj *o, uint32_t staleKy)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    if (B24_TEST(o)) {
        float v[3];
        ((uint32_t *)v)[1] = staleKy;
        v[0] = (float)((long double)KF(0x4ea200) - KF(0x44d5f0));
        v[2] = (float)((long double)KF(0x4ea204) - KF(0x44d5f0));
        B24_SPRSET(w, w + 0x18, v);
        B24_SND(0xa01602ffu);
    }
    b24_spring_tail(o, w);
}
#ifdef VC2_WASM
void __cdecl re_Obj_State41f490(StageObj *o)
{
    misc_State41f490(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_State41f490(StageObj *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _misc_State41f490\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* 0x41f440 Obj_Init41f440(o): Spring_Init(o+0x730, k = (0.06, <stale y>, 0.1), 0.985); state 0x41f370, run once.
 * Verbatim naked port: the stale y is the return-address slot of its own Spring_Init call, which the inner state call then
 * reads again at the same frame depth. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Obj_Init41f440(StageObj *o)
{
    uint32_t v[3];
    uint8_t *p = (uint8_t *)o;
    v[0] = 0x3d75c28f; v[1] = 0; v[2] = 0x3dcccccd;
    CALL(void, __cdecl, 0x410820, (void *, void *, uint32_t))(p + 0x730, v, 0x3f7c07f5);
    *(uint32_t *)(p + 0x38) = 0x41f370;
    CALL(void, __cdecl, 0x41f370, (void *))(o);
}
#else
__attribute__((naked)) void __cdecl re_Obj_Init41f440(StageObj *o)
{
    __asm__ volatile("subl $0xc, %esp\n\t"
                     "leal (%esp), %eax\n\t"
                     "pushl %esi\n\t"
                     "movl 0x14(%esp), %esi\n\t"
                     "pushl $0x3f7c07f5\n\t"
                     "movl $0x3d75c28f, 8(%esp)\n\t"
                     "pushl %eax\n\t"
                     "leal 0x730(%esi), %ecx\n\t"
                     "movl $0x3dcccccd, 0x14(%esp)\n\t"
                     "pushl %ecx\n\t"
                     "movl $0x410820, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $0xc, %esp\n\t"
                     "movl $0x41f370, 0x38(%esi)\n\t"
                     "pushl %esi\n\t"
                     "movl $0x41f370, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "addl $0xc, %esp\n\t"
                     "ret");
}
#endif
