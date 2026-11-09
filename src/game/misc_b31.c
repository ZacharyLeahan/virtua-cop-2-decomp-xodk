/* Lane MISC batch misc-b31 (coverage-driven): stage-object states and inits at 0x42f6e0-0x4315b0.
 *
 *  - 0x42f6e0 / 0x42f710: swing prop (variant 0..3 in +7, phase +8, bounce counter +9; rotation +0x27e, velocity +0x2f6/+0x368).
 *  - 0x42fa40: hop-and-fall prop (velocity floats +0x180 / +0x18c, bounces counted in +9).
 *  - 0x42fc10 .. 0x42fca0: "timed drop" props: the init stores a stage-timer value at obj+0x730, the state waits for it, then
 *    nods, falls and finally clears the active flag.
 *  - 0x42fe10 / 0x42fe60: side-spin prop gated by the word pair at 0x4d42ac / 0x52bc24.
 *  - 0x430340: the break-away of a multi-part object (parts 7..10 phases in sub[0x4c+i]), 0x430820: a child fragment drawn
 *    relative to its parent (+0x34 is a StageObj pointer), 0x430d30: stage-timed drop, 0x431110: table-driven body state,
 *    0x431160 / 0x431460 / 0x431510 / 0x4315b0: random-impulse states (Body_AddForce into the sub-struct at +0x730).
 *    (The sub-struct at obj+0x730 is a Spring / RigidBody depending on the state.)
 *
 * Mid-function addresses 0x42fd71 and 0x42ff0e (inside 0x42fca0 / 0x42fe60, live esi and x87 state) are not hookable entries.
 *
 * Stale stack: 0x430340 builds a 3-float vector for Spring_Set but never writes y (entry esp - 8); 0x430d30 writes only the
 * low half of y (entry esp - 8) and never z (entry esp - 4) of its vector.  The naked entries hand those slots to the C bodies.
 * Float code keeps the original x87 order: values stored as float are cast, intermediate sums stay long double, and stored
 * floats the original reloads are read back through volatile. */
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
#define VF(p, o)   (*(volatile float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))   /* float constant in the EXE's .rdata, read like the original's fld dword */

#define OBJ_TEST(o)        CALL(uint8_t, __cdecl, 0x41b770, (void *))(o)            /* asset-ready test */
#define OBJ_FIND(o)        CALL(uint8_t *, __cdecl, 0x41b460, (void *))(o)          /* nearest-hit lookup */
#define OBJ_TRIGGER()      CALL(void, __cdecl, 0x41bfa0, (void))()
#define OBJ_SND(x)         CALL(void, __cdecl, 0x431ee0, (uint32_t))(x)
#define OBJ_DRAW(o)        CALL(void, __cdecl, 0x41aec0, (void *))(o)               /* StageObj_Draw */
#define OBJ_FACING(o)      CALL(void, __cdecl, 0x41b030, (void *))(o)
#define OBJ_HITMARK(a, x, y, z) CALL(void, __cdecl, 0x412060, (uint32_t, uint32_t, uint32_t, uint32_t))(a, x, y, z)
#define OBJ_PARTSET(o, a, b) CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, a, b)
#define OBJ_PARTVEL(o, src, a, b) CALL(void, __cdecl, 0x41b0e0, (void *, const void *, uint32_t, uint32_t))(o, src, a, b)
#define OBJ_PARTFALL(o, fy, a, b) CALL(uint32_t, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, fy, a, b)
#define OBJ_PARTS(o, a, b) CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(o, a, b)
#define OBJ_BODYDRAW(o, w) CALL(void, __cdecl, 0x41bc40, (void *, void *))(o, w)
#define OBJ_BODYDRAW2(o, w, n) CALL(void, __cdecl, 0x41bd40, (void *, void *, uint32_t))(o, w, n)
#define OBJ_BODYUPD(o, w)  CALL(void, __cdecl, 0x404640, (void *, void *))(o, w)
#define OBJ_ADDFORCE(w, p, f) CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(w, p, f)
#define OBJ_AFTER(o)       CALL(void, __cdecl, 0x41d780, (void *))(o)
#define OBJ_SPRSET(sp, pv, v) CALL(void, __cdecl, 0x410870, (void *, void *, void *))(sp, pv, v)
#define OBJ_SPRSTEP(sp)    CALL(void, __cdecl, 0x4108b0, (void *))(sp)
#define OBJ_ANGLE(bits)    ((int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))((bits), 0x4622f983))
#define OBJ_XFORM(x, y, z, o) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, o)
#define OBJ_SHAKE(a, b, c) CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(a, b, c)

#define MX_PUSH()          CALL(int, __cdecl, 0x441a90, (void))()
#define MX_POP()           CALL(int, __cdecl, 0x441a70, (void))()
#define MX_PUSHUNIT()      CALL(int, __cdecl, 0x441ac0, (void))()
#define MX_TRANS(x, y, z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MX_ROTX(a)         CALL(void, __cdecl, 0x441af0, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define MX_ROTY(a)         CALL(void, __cdecl, 0x441c00, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define MX_ROTZ(a)         CALL(void, __cdecl, 0x441d00, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define MX_GETMAT(m)       CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define MX_MULMAT(m)       CALL(void, __cdecl, 0x4418a0, (void *))(m)
#define MX_LOADCAM(m)      CALL(void, __cdecl, 0x441840, (void *))(m)
#define MX_DRAW(m)         CALL(void, __cdecl, 0x4421c0, (const void *))(m)

#define G_STAGE_TIMER  MEM(uint16_t, 0x4db8d8)
#define G_CUR_STAGE    ((uint8_t *)MEM(uint32_t, 0x4cf164))   /* current stage record: +0x18 = stage number (s16), +0xb = byte */
#define G_RAND0        KF(0x4ea200)
#define G_RAND1        KF(0x4ea204)
#define G_RAND2        KF(0x4ea208)

static inline uint32_t b31_bits(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }
/* MSVC __ftol: truncate through a 64-bit fistp and keep the low dword. */
static inline int32_t b31_ftol(long double x) { return (int32_t)(int64_t)x; }
#define B31_RAND8()  (b31_ftol((long double)G_RAND0 * (long double)KF(0x44da08)) & 7)   /* random 0..7 of the tick */

/* 0x42f6e0 Obj_InitSwing(o): rotation speed 0, variant-independent start (phase 0), then the swing state. */
void __cdecl re_Obj_InitSwing(uint8_t *o)
{
    U16(o, 0x2f6) = 0;
    U8(o, 7) = 0;
    U8(o, 0xc) = 2;
    U8(o, 0xb) = 0x11;
    U32(o, 0x38) = 0x42f710;
    U16(o, 0x368) = 0;
}

/* 0x42f710 Obj_SwingState(o): a swinging prop.  Phase b08: 0 wait for the hit, 1 pick start speed / acceleration from the
 * variant (b07), 2 swing and bounce at the limit L[variant] (each bounce halves and reverses the speed, 4th bounce ends it),
 * 3 reset / count the variant-3 hold.  Rotation +0x27e advances by speed +0x2f6 (+= accel +0x368), then the model is drawn at
 * two anchors. */
void __cdecl re_Obj_SwingState(uint8_t *o)
{
    int16_t L[12] = { 0x4000, 0, 0, 0x2000, 0x800, (int16_t)0xfc00, 0x800, 0, (int16_t)0xffb0, (int16_t)0xffb0, (int16_t)0xff00, 0 };
    int8_t v;

    switch (U8(o, 8)) {
    case 0:
        v = S8(o, 7);
        if (v == 0) {
            if (OBJ_TEST(o)) {
                U8(o, 7) = 2;
                OBJ_SND(0xa0130affu);
                U8(o, 8)++;
            }
            if (OBJ_FIND(o))
                U8(o, 8)++;
        } else if (v == 1) {
            if (OBJ_TEST(o)) {
                OBJ_SND(0xa0130affu);
                U8(o, 8)++;
            }
        }
        break;
    case 1:
        U8(o, 9) = 0;
        v = S8(o, 7);
        U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
        S16(o, 0x2f6) = L[4 + v];
        S16(o, 0x368) = L[8 + v];
        break;
    case 2: {
        uint8_t *hit;
        int8_t cl;
        int16_t *rot = (int16_t *)(o + 0x27e);
        int gotoState1 = 0;     /* LAB_0042f944 */
        int gotoState1b = 0;    /* LAB_0042f948 */

        if (OBJ_TEST(o)) {
            if (U8(o, 7) == 0) {
                gotoState1 = 1;
            } else {
                OBJ_SND(0xa0130affu);
            }
        }
        if (!gotoState1) {
            hit = OBJ_FIND(o);
            if (hit && !(U32(hit, 0xc) & 0x14)) {
                if (U8(o, 7) == 2) {
                    U8(o, 7) = 0;
                    gotoState1b = 1;
                } else if (U8(o, 7) == 1 && *rot <= 0x2000) {
                    U8(o, 7) = 3;
                }
            }
            if (!gotoState1b) {
                cl = S8(o, 7);
                if (cl == 0) {
                    if (*rot <= 0x4000)
                        break;
                } else if (L[cl] <= *rot) {
                    break;
                }
                {
                    uint8_t c = U8(o, 9);
                    U8(o, 9) = (uint8_t)(c + 1);
                    if (c == 3) {
                        S16(o, 0x2f6) = 0;
                        S16(o, 0x368) = 0;
                        U8(o, 8)++;
                    } else {
                        S16(o, 0x2f6) = (int16_t)(-(S16(o, 0x2f6) >> 1));
                        if (cl == 0)
                            S16(o, 0x368) = 0x50;
                    }
                    *rot = L[cl];
                }
                break;
            }
        }
        if (gotoState1)
            U8(o, 7) = 1;
        U8(o, 8) = 1;
        break;
    }
    case 3:
        v = S8(o, 7);
        if (v == 0) {
            U8(o, 8) = 0;
            U8(o, 7) = 1;
        } else if (v != 3) {
            U8(o, 7) = 0;
            U8(o, 8) = 0;
        } else {
            uint8_t c = U8(o, 9);
            U8(o, 9) = (uint8_t)(c + 1);
            if (c == 4) {
                U8(o, 7) = 1;
                U8(o, 8) = 1;
            }
        }
        break;
    default:
        break;
    }
    {
        int16_t a = (int16_t)(S16(o, 0x368) + S16(o, 0x2f6));
        S16(o, 0x2f6) = a;
        S16(o, 0x27e) = (int16_t)(S16(o, 0x27e) + a);
    }
    OBJ_FACING(o);
    MX_PUSH();
    MX_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MX_ROTY(S16(o, 0x27a));
    MX_GETMAT(o + 0x370);
    if (!(U32(o, 0) & 0x40) && (U32(o, 0x18) & 2)) {
        MX_TRANS(U32(o, 0x98), U32(o, 0x9c), U32(o, 0xa0));
        MX_ROTX(S16(o, 0x27e));
        MX_GETMAT(o + 0x3a0);
        MX_DRAW((const void *)U32(o, 0x40));
    }
    MX_POP();
}

/* 0x42fa40 Obj_HopFallState(o): phase 0 wait for the asset, 1 launch (velocity +0x180 / +0x18c, spin speeds, optional hit
 * marker above the object, sound), 2 fall under gravity 0.0108889, bounce at the rest height +0x24 (halving +0x180); the
 * second bounce ends the hop.  Always ends by drawing the object. */
void __cdecl re_Obj_HopFallState(uint8_t *o)
{
    uint8_t ph = U8(o, 8);

    if (ph == 0) {
        if (OBJ_TEST(o))
            U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
    } else if (ph == 1) {
        uint8_t m;
        U32(o, 0x180) = 0x3df5c28f;
        U32(o, 0x18c) = 0x3e3851ec;
        U8(o, 9) = 0;
        S16(o, 0x2f2) = 0x400;
        S16(o, 0x2f6) = 0xc00;
        m = U8(o, 0xa);
        if (m) {
            OBJ_HITMARK(m, U32(o, 0x8c), b31_bits((float)((long double)F32(o, 0x90) + (long double)KF(0x44d9b0))), U32(o, 0x94));
            U8(o, 0xa) = 0;
        }
        OBJ_SND(0xa0130affu);
        U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
    } else if (ph == 2) {
        int16_t ax = S16(o, 0x2f2);
        int16_t cx;
        long double s, a, b;

        F32(o, 0x180) = (float)((long double)F32(o, 0x180) - (long double)KF(0x44d9bc));
        s = (long double)VF(o, 0x180) + (long double)F32(o, 0x90);
        a = F32(o, 0x24);
        b = (long double)F32(o, 0x18c) - (long double)KF(0x44d9bc);
        F32(o, 0x90) = (float)s;
        {
            long double c8 = a - (long double)VF(o, 0x90);
            F32(o, 0x18c) = (float)b;
            F32(o, 0xa8) = (float)c8;
        }
        F32(o, 0x9c) = (float)((long double)VF(o, 0x18c) + (long double)F32(o, 0x9c));
        cx = S16(o, 0x2f6);
        S16(o, 0x27a) = (int16_t)(S16(o, 0x27a) + ax);
        S16(o, 0x27e) = (int16_t)(S16(o, 0x27e) + cx);
        if ((int32_t)U32(o, 0x9c) < 0x3f0ccccd) {
            U32(o, 0x9c) = 0x3f0ccccd;
            S16(o, 0x27e) = 0;
        }
        if (U8(o, 9) == 2) {
            U8(o, 8) = 0;
            U32(o, 0x9c) = 0x3f0ccccd;
            S16(o, 0x27e) = 0;
            OBJ_DRAW(o);
            return;
        }
        if (!((long double)VF(o, 0x90) >= (long double)F32(o, 0x24))) {   /* fcomp: unordered counts as below */
            uint8_t c9 = U8(o, 9);
            long double h = (long double)F32(o, 0x180) * (long double)KF(0x44d9cc);
            U32(o, 0x90) = U32(o, 0x24);
            U8(o, 9) = (uint8_t)(c9 + 1);
            F32(o, 0x180) = (float)(-h);
        }
    }
    OBJ_DRAW(o);
}

/* 0x42fc70 Obj_InitTimedDrop(o, t): arm the timed-drop prop: wait for stage timer t (stored at obj+0x730). */
void __cdecl re_Obj_InitTimedDrop(uint8_t *o, uint32_t t)
{
    U16(o, 0x730) = (uint16_t)t;
    U8(o, 0x733) = 0;
    U8(o, 0x732) = 0;
    U32(o, 0x38) = 0x42fca0;
}
void __cdecl re_Obj_InitTimedDropA(uint8_t *o) { re_Obj_InitTimedDrop(o, 0xa1e); }   /* 0x42fc10 */
void __cdecl re_Obj_InitTimedDropB(uint8_t *o) { re_Obj_InitTimedDrop(o, 0xa1f); }   /* 0x42fc30 */
void __cdecl re_Obj_InitTimedDropC(uint8_t *o) { re_Obj_InitTimedDrop(o, 0xa8c); }   /* 0x42fc50 */

/* 0x42fca0 Obj_TimedDropState(o): phase +0x732: 0 wait for the stage timer (then run the nod sequence in +0x733: wait for the
 * asset, tilt 0x5000, tilt 0x3000 / 0x4000), 1 arm the fall (8 ticks, speed 0.2), 2 fall, 3 deactivate.  Draws model part 0. */
void __cdecl re_Obj_TimedDropState(uint8_t *o)
{
    uint8_t *sub = o + 0x730;
    uint8_t *p733 = o + 0x733;
    uint8_t *p732 = o + 0x732;

    switch (*p732) {
    case 0:
        if (U16(sub, 0) == G_STAGE_TIMER)
            (*p732)++;
        switch (*p733) {
        case 0:
            if (OBJ_TEST(o))
                (*p733)++;
            break;
        case 1:
            sub[5] = 0;
            U16(o, 0x27a) = 0x5000;
            (*p733)++;
            break;
        case 2: {
            uint8_t c = sub[5];
            sub[5] = (uint8_t)(c + 1);
            if (c == 0) {
                U16(o, 0x27a) = 0x3000;
            } else {
                U16(o, 0x27a) = 0x4000;
                *p733 = 0;
            }
            break;
        }
        default:
            break;
        }
        break;
    case 1:
        sub[4] = 8;
        U32(o, 0x180) = 0x3e4ccccd;
        (*p732)++;
        break;
    case 2: {
        uint8_t c = sub[4];
        sub[4] = (uint8_t)(c - 1);
        if (c == 0)
            (*p732)++;
        else
            F32(o, 0x90) = (float)((long double)F32(o, 0x180) + (long double)F32(o, 0x90));
        break;
    }
    case 3:
        U32(o, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }
    OBJ_FACING(o);
    MX_PUSH();
    MX_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MX_ROTY(S16(o, 0x27a));
    MX_GETMAT(o + 0x370);
    if (!(U32(o, 0) & 0x40) && (U32(o, 0x18) & 1))
        MX_DRAW((const void *)U32(o, 0x3c));
    MX_POP();
}

/* 0x42fe10 Obj_InitSideSpin(o): side (variant 0 / 1) picks the global slot (0x4d42ac / 0x4d42ae) that holds the trigger timer
 * value and the spin direction (+0x2f2 = +0x100 / -0x200). */
void __cdecl re_Obj_InitSideSpin(uint8_t *o)
{
    int8_t v = S8(o, 7);

    if (v == 0) {
        MEM(uint16_t, 0x4d42ac) = 0x19;
        U32(o, 0x38) = 0x42fe60;
        S16(o, 0x2f2) = 0x100;
    } else if (v == 1) {
        MEM(uint16_t, 0x4d42ae) = 0x1a;
        U32(o, 0x38) = 0x42fe60;
        S16(o, 0x2f2) = (int16_t)0xfe00;
    } else {
        U32(o, 0x38) = 0x42fe60;
    }
}

/* 0x42fe60 Obj_SideSpinState(o): phase 0 wait until mode word 0x52bc2c is 0x53 and the slot value equals 0x52bc24, 1 play the
 * sound and arm the rise (speed +0x180 += -0.0108889 per tick), 2 rise / spin until pos.y passes the rest height +0x24, 3
 * deactivate.  Always draws the object. */
void __cdecl re_Obj_SideSpinState(uint8_t *o)
{
    uint8_t ph = U8(o, 8);

    switch (ph) {
    case 0:
        if (MEM(uint16_t, 0x52bc2c) == 0x53 && MEM(uint16_t, 0x4d42ac + S8(o, 7) * 2) == MEM(uint16_t, 0x52bc24))
            U8(o, 8) = (uint8_t)(ph + 1);
        break;
    case 1:
        OBJ_SND(0xa01304ffu);
        U32(o, 0x270) = 0xbc326bf8;
        S16(o, 0x2f4) = 0x400;
        U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
        break;
    case 2: {
        int16_t ax = S16(o, 0x2f4);
        int16_t dx = S16(o, 0x2f2);
        long double s, v24;

        F32(o, 0x180) = (float)((long double)F32(o, 0x270) + (long double)F32(o, 0x180));
        s = (long double)VF(o, 0x180) + (long double)F32(o, 0x90);
        v24 = F32(o, 0x24);
        F32(o, 0x90) = (float)s;
        S16(o, 0x27c) = (int16_t)(S16(o, 0x27c) + ax);
        S16(o, 0x27a) = (int16_t)(S16(o, 0x27a) + dx);
        if (v24 > (long double)VF(o, 0x90))      /* fcomp, test ah,0x41: only ordered "greater" advances */
            U8(o, 8) = (uint8_t)(ph + 1);
        break;
    }
    case 3:
        U32(o, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }
    OBJ_DRAW(o);
}

/* ---------------------------------------------------------------------------------------------------------------------
 * 0x430340 Obj_FragBreakState(o): break-away of a multi-part object (like 0x41c7a0).  Parts 7..10 each run a phase in
 * sub[0x4c+i] (sub = o+0x730): 0 count down sub[0x57+i] (once the asset is ready and o.b13 == 0), 1 spawn the part's debris
 * (half the object's velocity added), 2 let it fall until its bit in o+0x18 is set.  Then o.b08: 0 the part selected by b11
 * counts down (then the state advances) or re-kicks its spring, 1 start the fall (shake the screen, sound, finish parts),
 * 2 sink with accumulated speed, 3 wait 250 ticks then switch to 0x41b450.  Finally the spring is stepped, angles are
 * derived from it and the part anchors rotated.  staleKy is the unwritten y float of the local spring vectors. */
__attribute__((used)) void __cdecl misc_Obj_FragBreakState(uint8_t *o, uint32_t staleKy)
{
    uint8_t *sub = o + 0x730;
    uint8_t ran = OBJ_TEST(o);
    uint8_t i;

    if (ran)
        OBJ_TRIGGER();
    for (i = 7; i <= 10; i++) {
        uint8_t ph = sub[i + 0x4c];
        if (ph == 0) {
            if (ran && U8(o, 0x13) == 0) {
                uint8_t c = (uint8_t)(sub[i + 0x57] - 1);
                sub[i + 0x57] = c;
                if (c == 0)
                    sub[i + 0x4c]++;
            }
        } else if (ph == 1) {
            uint32_t k = (uint32_t)i * 12;
            OBJ_PARTSET(o, i, i);
            OBJ_PARTVEL(o, (const void *)(uintptr_t)(0x48afe8 + (uint32_t)i * 0x14), i, i);
            F32(o, k + 0x17c) = (float)((long double)F32(o, 0x17c) * (long double)KF(0x44d9cc) + (long double)F32(o, k + 0x17c));
            F32(o, k + 0x180) = (float)((long double)F32(o, 0x180) * (long double)KF(0x44d9cc) + (long double)F32(o, k + 0x180));
            F32(o, k + 0x184) = (float)((long double)F32(o, 0x184) * (long double)KF(0x44d9cc) + (long double)F32(o, k + 0x184));
            U32(o, 0x1c) &= ~(1u << i);
            sub[i + 0x4c]++;
        } else if (ph == 2) {
            OBJ_PARTFALL(o, U32(o, 0x24), i, i);
            if (!(U32(o, 0x18) & (1u << i)))
                sub[i + 0x4c]++;
        }
    }

    switch (U8(o, 8)) {
    case 0:
        if (ran && U8(o, 0x12) != 0xff) {
            uint8_t b;
            for (b = 3; b <= 6; b++) {
                if (S8(o, 0x11) == (int)b) {
                    uint8_t c = (uint8_t)(sub[b + 0x57] - 1);
                    sub[b + 0x57] = c;
                    if (c == 0) {
                        U8(o, 8)++;
                    } else if (sub[b + 0x4c] == 0) {
                        int16_t m = *(int16_t *)(G_CUR_STAGE + 0x18);
                        uint32_t v[3];
                        if (m == 0)
                            U32(o, 0x3c + S8(o, 0x11) * 4) = 0x656ab0;
                        else if (m == 2)
                            U32(o, 0x3c + S8(o, 0x11) * 4) = 0x676a60;
                        v[0] = 0x3c23d70a; v[1] = staleKy; v[2] = 0x3c23d70a;
                        OBJ_SPRSET(sub, sub + 0x18, v);
                    }
                }
            }
        }
        break;
    case 1: {
        uint32_t v[3];
        uint8_t b;
        v[0] = 0x3cf5c28f; v[1] = staleKy; v[2] = 0x3cf5c28f;
        U32(o, 0x270) = 0xbc32674f;
        U32(o, 0x180) = 0;
        OBJ_SPRSET(sub, sub + 0x18, v);
        OBJ_SHAKE(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        OBJ_SND(0xa01107ffu);
        for (b = 7; b <= 10; b++)
            if (U32(o, 0x1c) & (1u << b))
                sub[b + 0x4c]++;
        U8(o, 8)++;
        break;
    }
    case 2: {
        long double s, t, u, tt;
        int neg;
        float w;

        F32(o, 0x180) = (float)((long double)F32(o, 0x270) + (long double)F32(o, 0x180));
        s = (long double)VF(o, 0x180) + (long double)F32(o, 0x90);
        F32(o, 0x90) = (float)s;
        t = (long double)VF(o, 0x180) + (long double)F32(o, 0x778);
        neg = !(t > (long double)KF(0x44d9f8));      /* fcom: <=, or unordered, negates */
        F32(o, 0x778) = (float)t;
        u = (long double)VF(o, 0x180) + (long double)VF(o, 0x778);
        F32(o, 0x778) = (float)u;
        tt = neg ? -u : u;
        w = (float)tt;
        if ((int32_t)b31_bits(w) >= 0x3e4ccccd) {
            U8(o, 9) = 0;
            U8(o, 8)++;
        }
        break;
    }
    case 3: {
        uint8_t c = U8(o, 9);
        U8(o, 9) = (uint8_t)(c + 1);
        if (c > 0xfa)
            U32(o, 0x38) = 0x41b450;
        break;
    }
    default:
        break;
    }

    OBJ_SPRSTEP(sub);
    S16(o, 0x27c) = OBJ_ANGLE(U32(sub, 0x20));
    S16(o, 0x278) = OBJ_ANGLE(U32(sub, 0x18));
    S16(o, 0x282) = (int16_t)-S16(o, 0x27c);
    S16(o, 0x27e) = (int16_t)-S16(o, 0x278);
    {
        uint8_t *q = (uint8_t *)U32((uint8_t *)U32(o, 0x14), 4);
        uint32_t *p;
        uint8_t b;
        F32(o, 0x9c) = (float)((long double)F32(q, 4) - (long double)F32(o, 0x778));
        MX_PUSHUNIT();
        MX_ROTX((int16_t)-S16(o, 0x278));
        MX_ROTZ((int16_t)-S16(o, 0x27c));
        p = (uint32_t *)(uintptr_t)(U32((uint8_t *)U32(o, 0x14), 4) + 0x18);
        for (b = 3; b <= 6; b++, p += 3) {
            uint32_t yb = b31_bits((float)((long double)*(float *)(p + 1) - (long double)F32(o, 0x778)));
            OBJ_XFORM(p[0], yb, p[2], o + 0x8c + (uint32_t)b * 12);
            S16(o, 0x27c + (uint32_t)b * 6) = (int16_t)-S16(o, 0x27c);
        }
    }
    MX_POP();
    MEM(uint8_t, 0x52b468) = 0;
    OBJ_FACING(o);
    OBJ_AFTER(o);
}
#ifdef VC2_WASM
void __cdecl re_Obj_FragBreakState(uint8_t *o)
{
    misc_Obj_FragBreakState(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_FragBreakState(uint8_t *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _misc_Obj_FragBreakState\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* ---------------------------------------------------------------------------------------------------------------------
 * 0x430820 Obj_ChildFragState(o): a fragment bound to a parent object t = *(o+0x34).  Phase b08: 0 count down b0f (then pick
 * the model by stage / type, flag word 0xfffff, sound) and scatter the part angles; when the parent is in phase 1 mark the
 * fragment active and advance; 1 spawn the parts at the parent's pose (parent velocity halved added); 2 wait until the parts
 * have landed (0x41b160 clears the low bit of +0x18). Then copy the parent's 0x80 / 0x40 flags and draw. */
void __cdecl re_Obj_ChildFragState(uint8_t *o)
{
    uint8_t *t = (uint8_t *)U32(o, 0x34);
    uint8_t st = U8(o, 8);

    if (st == 0) {
        if (OBJ_TEST(o)) {
            uint8_t c = (uint8_t)(U8(o, 0xf) - 1);
            U8(o, 0xf) = c;
            if (c == 0) {
                U8(o, 8)++;
            } else {
                uint16_t r = (uint16_t)b31_ftol((long double)G_RAND0 * (long double)KF(0x44da08));
                uint16_t si = r & 0xfff, di = r & 0x7ff, ax = r & 0x1fff;
                uint8_t bl = 1;
                int16_t stage;
                if ((int)U8(o, 6) - 1 >= 1) {
                    uint16_t *p = (uint16_t *)(o + 0x27e);
                    do {
                        bl++;
                        p[0] = (uint16_t)(p[0] + (si & 0xfff)); si = (uint16_t)(si + 0x1fc);
                        p[1] = (uint16_t)(p[1] + (di & 0xfff)); di = (uint16_t)(di + 0x193);
                        p[2] = (uint16_t)(p[2] + (ax & 0xfff)); ax = (uint16_t)(ax + 0x1ca);
                        p += 3;
                    } while ((int)U8(o, 6) - 1 >= (int)bl);
                }
                stage = *(int16_t *)(G_CUR_STAGE + 0x18);
                if (stage == 0) {
                    switch (U8(o, 5)) {
                    case 0x22: U32(o, 0x3c) = 0x656cb0; break;
                    case 0x23: U32(o, 0x3c) = 0x656d10; break;
                    case 0x24: U32(o, 0x3c) = 0x656cd0; break;
                    case 0x25: U32(o, 0x3c) = 0x656b10; break;
                    case 0x26: U32(o, 0x3c) = 0x656a20; break;
                    default: break;
                    }
                } else if (stage == 2) {
                    switch (U8(o, 5)) {
                    case 0x23: U32(o, 0x3c) = 0x676b40; break;
                    case 0x24: U32(o, 0x3c) = 0x676ba0; break;
                    case 0x25: U32(o, 0x3c) = 0x676b60; break;
                    case 0x26: U32(o, 0x3c) = 0x676ac0; break;
                    default: break;
                    }
                } else if (stage == 7) {
                    U32(o, 0x3c) = 0x656e50;
                }
                U32(o, 0x18) = 0xfffff;
                OBJ_SND(0xa01310ffu);
            }
        }
        if (U8(t, 8) == 1) {
            U32(o, 0x18) = 0xffffe;
            U8(o, 0xf) = 0;
            U8(o, 8)++;
        }
    } else if (st == 1) {
        float vA = (float)((long double)F32(t, 0x17c) * (long double)KF(0x44d9cc));
        float vB = (float)((long double)F32(t, 0x180) * (long double)KF(0x44d9cc));
        float vC = (float)((long double)F32(t, 0x184) * (long double)KF(0x44d9cc));
        uint8_t n = 1;
        MX_PUSH();
        MX_LOADCAM((void *)0x4db940);
        MX_MULMAT(t + 0x370);
        MX_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
        MX_ROTY(S16(o, 0x27a));
        if ((int)U8(o, 6) - 1 >= 1) {
            uint32_t *esi = (uint32_t *)(o + 0x98);
            uint8_t *edi = o + 0x188;
            const uint8_t *tab = (const uint8_t *)(uintptr_t)0x48affc;
            uint16_t *w = (uint16_t *)(o + 0x2f6);
            do {
                uint32_t x = esi[0], y = esi[1], z = esi[2];
                OBJ_XFORM(x, y, z, esi);
                esi += 3;
                edi += 12;
                tab += 0x14;
                *(float *)(edi - 12) = (float)((long double)*(const float *)(tab - 0x14) + (long double)vA);
                *(float *)(edi - 8) = (float)((long double)*(const float *)(tab - 0x10) + (long double)vB);
                *(float *)(edi - 4) = (float)((long double)*(const float *)(tab - 0xc) + (long double)vC);
                w[0] = *(const uint16_t *)(tab - 8);
                w[1] = *(const uint16_t *)(tab - 6);
                w[2] = *(const uint16_t *)(tab - 4);
                w += 3;
                n++;
            } while ((int)U8(o, 6) - 1 >= (int)n);
        }
        MX_POP();
        OBJ_SND(0xa01503ffu);
        U8(o, 8)++;
    } else if (st == 2) {
        OBJ_PARTFALL(o, U32(o, 0x24), 1, (uint8_t)(U8(o, 6) - 1));
        if ((U32(o, 0x18) & 0xfffffffeu) == 0)
            U8(o, 8)++;
    }

    if (!(U32(t, 0) & 0x80))
        U32(o, 0) &= 0xffffff7fu;
    {
        uint32_t f = U32(o, 0);
        if (U32(t, 0) & 0x40)
            f |= 0x40;
        else
            f &= 0xffffffbfu;
        U32(o, 0) = f;
    }
    MX_PUSH();
    MX_LOADCAM(t + 0x370);
    MX_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MX_ROTY(S16(o, 0x27a));
    MX_GETMAT(o + 0x370);
    if (!(U32(o, 0) & 0x40)) {
        if (U32(o, 0x18) & 1)
            MX_DRAW((const void *)U32(o, 0x3c));
        if (U8(o, 8) == 0)
            OBJ_PARTS(o, 1, (uint8_t)(U8(o, 6) - 1));
    }
    MX_POP();
    if (!(U32(o, 0) & 0x40) && U8(o, 8) != 0)
        OBJ_PARTS(o, 1, (uint8_t)(U8(o, 6) - 1));
}

/* ---------------------------------------------------------------------------------------------------------------------
 * 0x430d30 Obj_StageDropState(o): a prop that drops at a per-stage stage-timer value T[stage] = {0xaf0, 0x575, 0xf96}.
 * Phase 0 waits (the first prop of its kind, flag 0x4d42a8, claims the drop and stores its variant in the stage record +0xb;
 * otherwise stage 0 kicks its spring with a random x), 1 sets the spin speeds per stage, 2 falls (rotation / sliding per
 * stage), 3 deactivates.  The draw order of the two rotations depends on the stage.  staleY / staleZ are the y / z floats of the
 * spring vector at entry esp - 8 / esp - 4: only the low half of y (0xf96) is written by the original. */
__attribute__((used)) void __cdecl misc_Obj_StageDropState(uint8_t *o, uint32_t staleY, uint32_t staleZ)
{
    static const uint16_t T[3] = { 0xaf0, 0x575, 0xf96 };
    uint8_t *sub = o + 0x730;
    uint8_t *cur = G_CUR_STAGE;
    uint8_t ph = U8(o, 8);
    int16_t stage;

    switch (ph) {
    case 0:
        if (OBJ_TEST(o)) {
            uint8_t *par = (uint8_t *)U32(o, 0x34);
            int trigger = 1;
            stage = *(int16_t *)(cur + 0x18);
            if (U8(par, 8) == 0 && MEM(uint8_t, 0x4d42a8) == 0 && stage >= 0 && stage <= 2 && T[stage] == G_STAGE_TIMER) {
                U8(o, 8) = (uint8_t)(ph + 1);
                MEM(uint8_t, 0x4d42a8) = 1;
                U8(G_CUR_STAGE, 0xb) = U8(o, 7);
            } else {
                stage = *(int16_t *)(G_CUR_STAGE + 0x18);
                if (stage == 0) {
                    uint32_t v[3];
                    v[0] = b31_bits((float)((long double)KF(0x44da0c) - (long double)G_RAND0 * (long double)KF(0x44d984)));
                    v[1] = (staleY & 0xffff0000u) | 0xf96;
                    v[2] = staleZ;
                    OBJ_SPRSET(sub, o + 0x748, v);
                } else if (stage < 1 || stage > 2) {
                    trigger = 0;
                }
            }
            if (trigger)
                OBJ_TRIGGER();
        }
        if (*(int16_t *)(G_CUR_STAGE + 0x18) == 0) {
            OBJ_SPRSTEP(sub);
            S16(o, 0x27c) = OBJ_ANGLE(U32(sub, 0x18));
        }
        break;
    case 1:
        stage = *(int16_t *)(G_CUR_STAGE + 0x18);
        if (stage == 0) {
            S16(o, 0x2f2) = (int16_t)0xfd00;
            S16(o, 0x2f0) = 0x200;
        } else if (stage == 1 || stage == 2) {
            S16(o, 0x2f0) = 0x400;
        }
        U32(o, 0x180) = 0;
        S16(o, 0x27c) = 0;
        U8(o, 8) = (uint8_t)(ph + 1);
        break;
    case 2: {
        int16_t ax = S16(o, 0x2f0);
        long double s, v24;

        F32(o, 0x180) = (float)((long double)F32(o, 0x180) - (long double)KF(0x44d9bc));
        S16(o, 0x278) = (int16_t)(S16(o, 0x278) + ax);
        stage = *(int16_t *)(G_CUR_STAGE + 0x18);
        if (stage == 0) {
            S16(o, 0x27a) = (int16_t)(S16(o, 0x27a) + S16(o, 0x2f2));
        } else if (stage == 1) {
            F32(o, 0x8c) = (float)((long double)F32(o, 0x8c) - (long double)KF(0x44da10));
        } else if (stage == 2) {
            F32(o, 0x8c) = (float)((long double)F32(o, 0x8c) + (long double)KF(0x44da10));
        }
        s = (long double)VF(o, 0x180) + (long double)F32(o, 0x90);
        v24 = F32(o, 0x24);
        F32(o, 0x90) = (float)s;
        if (v24 > (long double)VF(o, 0x90))
            U8(o, 8) = (uint8_t)(ph + 1);
        break;
    }
    case 3:
        if (*(int16_t *)(G_CUR_STAGE + 0x18) == 0)
            OBJ_SND(0xa0130affu);
        U32(o, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }

    OBJ_FACING(o);
    MX_PUSH();
    MX_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MX_ROTZ(S16(o, 0x27c));
    stage = *(int16_t *)(G_CUR_STAGE + 0x18);
    if (stage == 0) {
        MX_ROTX(S16(o, 0x27a));
        MX_ROTY(S16(o, 0x278));
    } else if (stage >= 1 && stage <= 2) {
        MX_ROTY(S16(o, 0x27a));
        MX_ROTX(S16(o, 0x278));
    }
    MX_GETMAT(o + 0x370);
    if (!(U32(o, 0) & 0x40) && (U32(o, 0x18) & 1))
        MX_DRAW((const void *)U32(o, 0x3c));
    MX_POP();
}
#ifdef VC2_WASM
void __cdecl re_Obj_StageDropState(uint8_t *o)
{
    misc_Obj_StageDropState(o, 0, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_StageDropState(uint8_t *o)
{
    __asm__ volatile("movl -4(%esp), %eax\n\t"
                     "movl -8(%esp), %ecx\n\t"
                     "pushl %eax\n\t"
                     "pushl %ecx\n\t"
                     "pushl 12(%esp)\n\t"
                     "call _misc_Obj_StageDropState\n\t"
                     "addl $12, %esp\n\t"
                     "ret");
}
#endif

/* 0x431110 Obj_TableBodyState(o): run the per-variant callback from the table at 0x48ae1c (stride 8), step the rigid body in
 * the sub-struct (+0x730), update the facing flag and draw the body (and its second layer unless hidden). */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Obj_TableBodyState(uint8_t *o)
{
    uint8_t *b = o + 0x730;
    CALL(void, __cdecl, MEM(uint32_t, 0x48ae1c + (int32_t)(int8_t)o[7] * 8), (void *))(o);
    CALL(void, __cdecl, 0x404640, (void *, void *))(o, b);
    CALL(void, __cdecl, 0x41b030, (void *))(o);
    CALL(void, __cdecl, 0x41bc40, (void *, void *))(o, b);
    if (!(U32(o, 0) & 0x40))
        CALL(void, __cdecl, 0x41bd40, (void *, void *, uint32_t))(o, b, 1);
}
#else
__attribute__((naked)) void __cdecl re_Obj_TableBodyState(uint8_t *o)
{
    /* Verbatim naked port: the callbacks in the 0x48ae1c table and the body helpers read stale stack, so the frame
     * (push esi / push edi, then each call) must sit at the original depth. */
    __asm__ volatile("pushl %esi\n\t"
                     "pushl %edi\n\t"
                     "movl 12(%esp), %esi\n\t"
                     "movsbl 7(%esi), %eax\n\t"
                     "leal 0x730(%esi), %edi\n\t"
                     "pushl %esi\n\t"
                     "call *0x48ae1c(,%eax,8)\n\t"
                     "addl $4, %esp\n\t"
                     "pushl %edi\n\t"
                     "pushl %esi\n\t"
                     "movl $0x404640, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $8, %esp\n\t"
                     "pushl %esi\n\t"
                     "movl $0x41b030, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $4, %esp\n\t"
                     "pushl %edi\n\t"
                     "pushl %esi\n\t"
                     "movl $0x41bc40, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $8, %esp\n\t"
                     "movl (%esi), %eax\n\t"
                     "testb $0x40, %al\n\t"
                     "jne 1f\n\t"
                     "pushl $1\n\t"
                     "pushl %edi\n\t"
                     "pushl %esi\n\t"
                     "movl $0x41bd40, %eax\n\t"
                     "call *%eax\n\t"
                     "addl $12, %esp\n"
                     "1:\n\t"
                     "popl %edi\n\t"
                     "popl %esi\n\t"
                     "ret");
}
#endif

/* 0x431160 Obj_RandomKickState(o): once the asset is ready, push the body (sub = o+0x730) with a force built from the
 * object's +0x814 / +0x81c words and y = rand * 2 + 0.5 at one of the 8 attachment points (sub+0x84+12*n), then fire the
 * trigger. */
void __cdecl re_Obj_RandomKickState(uint8_t *o)
{
    uint8_t *sub = o + 0x730;

    if (OBJ_TEST(o)) {
        uint32_t f[3];
        long double a = (long double)G_RAND0 * (long double)KF(0x44d9e8);
        f[0] = U32(o, 0x814);
        f[1] = b31_bits((float)(a + (long double)KF(0x44d9cc)));
        f[2] = U32(sub, 0xec);
        OBJ_ADDFORCE(sub, f, sub + 0x84 + B31_RAND8() * 12);
        OBJ_TRIGGER();
    }
}

/* 0x431460 Obj_RandomBurstState(o): when ready, kick with a random force in [-2.5, 2.5) per axis at a random attachment
 * point, then run the body step 0x4317c0. */
void __cdecl re_Obj_RandomBurstState(uint8_t *o)
{
    uint8_t *sub = o + 0x730;

    if (OBJ_TEST(o)) {
        uint32_t f[3];
        f[0] = b31_bits((float)((long double)G_RAND0 * (long double)KF(0x44da58) - (long double)KF(0x44da5c)));
        f[1] = b31_bits((float)((long double)G_RAND1 * (long double)KF(0x44da58) - (long double)KF(0x44da5c)));
        f[2] = b31_bits((float)((long double)G_RAND2 * (long double)KF(0x44da58) - (long double)KF(0x44da5c)));
        OBJ_ADDFORCE(sub, f, sub + 0x84 + B31_RAND8() * 12);
        CALL(void, __cdecl, 0x4317c0, (void *, void *))(o, sub);
    }
}

/* 0x431510 Obj_RandomJitterState(o): when ready, kick with force (r0-0.5, r1+0.5, r2-0.5) at a random attachment point and
 * fire the trigger; always runs the body step 0x4317c0. */
void __cdecl re_Obj_RandomJitterState(uint8_t *o)
{
    uint8_t *sub = o + 0x730;

    if (OBJ_TEST(o)) {
        uint32_t f[3];
        f[0] = b31_bits((float)((long double)G_RAND0 - (long double)KF(0x44d9cc)));
        f[1] = b31_bits((float)((long double)G_RAND1 + (long double)KF(0x44d9cc)));
        f[2] = b31_bits((float)((long double)G_RAND2 - (long double)KF(0x44d9cc)));
        OBJ_ADDFORCE(sub, f, sub + 0x84 + B31_RAND8() * 12);
        OBJ_TRIGGER();
    }
    CALL(void, __cdecl, 0x4317c0, (void *, void *))(o, sub);
}

/* 0x4315b0 Obj_RandomUpKickState(o): when ready, kick with force (2*r0-1, 2*r1+1.5, 2*r2-1) at a random attachment point and
 * fire the trigger. */
void __cdecl re_Obj_RandomUpKickState(uint8_t *o)
{
    uint8_t *sub = o + 0x730;

    if (OBJ_TEST(o)) {
        uint32_t f[3];
        f[0] = b31_bits((float)((long double)G_RAND0 * (long double)KF(0x44d9e8) - (long double)KF(0x44d9b8)));
        f[1] = b31_bits((float)((long double)G_RAND1 * (long double)KF(0x44d9e8) + (long double)KF(0x44da60)));
        f[2] = b31_bits((float)((long double)G_RAND2 * (long double)KF(0x44d9e8) - (long double)KF(0x44d9b8)));
        OBJ_ADDFORCE(sub, f, sub + 0x84 + B31_RAND8() * 12);
        OBJ_TRIGGER();
    }
}
