/* Lane MISC batch misc-b28 (coverage-driven): boss knock states, the Saturn loader stubs, the enemy matrix / projection helpers
 * and the "parts object" (a 20-part stage object with a Move sub-struct at +0x730), 0x426500-0x428a70.
 *
 *  - 0x426500 / 0x426530: boss states (gauge hit: state 0x3c or, when the hit counter reaches the limit, state 5).
 *  - 0x426b80 / 0x426cc0: two leftover Saturn loader stubs that return a constant.
 *  - 0x426e50 / 0x426f40 / 0x427040: enemy world matrix + velocity, enemy screen projection (+0x94/+0x98/+0x9c, visible flag
 *    +0xa0) and the aim angles towards the camera (+0x4e8/+0x4ea).
 *  - 0x427ca0 .. 0x4283d0: parts object (init, per-tick state, update, per-part draw, draw, matrix capture).
 *  - 0x428450: spawn an exploding part (position taken from the part matrix, random up-speed, spin).
 *  - 0x4285c0: spawn a smoke puff in front of the object.
 *  - 0x428710 .. 0x428a70: move-script step handlers (the actor sub-struct at obj+0x730 is shared with misc_b5.c).
 * Float code keeps the original x87 order: values the original stores as float are cast, intermediate sums stay long double. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define S32(p, o)  (*(int32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define VF32(p, o) (*(volatile float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))

#define B28_SND(x)  CALL(void, __cdecl, 0x431ee0, (uint32_t))(x)
#define SET_STATE(o) CALL(void, __cdecl, 0x415e30, (void *))(o)

/* matrix-stack primitives (raw args: the original pushes dwords, floats are passed as bit patterns) */
#define B28_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define B28_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define B28_PUSHUNIT()    CALL(int, __cdecl, 0x441ac0, (void))()
#define B28_TRANS(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define B28_ROTX(a)       CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define B28_ROTY(a)       CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define B28_ROTZ(a)       CALL(void, __cdecl, 0x441d00, (int16_t))(a)
#define B28_GETMAT(m)     CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define B28_MULMAT(m)     CALL(void, __cdecl, 0x4418a0, (void *))(m)
#define B28_LOADCAM(m)    CALL(void, __cdecl, 0x441840, (void *))(m)
#define B28_COL2(a, b, c) CALL(void, __cdecl, 0x40e9b0, (void *, void *, void *))(a, b, c)
#define B28_DRAW(obj)     CALL(void, __cdecl, 0x4421c0, (const void *))(obj)

#define G_STAGE_TIMER MEM(uint16_t, 0x4db8d8)
#define G_PARTS_STATE MEM(uint8_t, 0x4db980)   /* parts-object phase: 0 running, 1 dying, 2 dead */
#define G_PARTS_BITS  MEM(uint8_t, 0x48ab7c)

/* sub-struct of the parts object (obj + 0x730) */
#define SUB(o) ((uint8_t *)(o) + 0x730)

/* 0x426500 Boss_StateEnterD8(o): once the animation is done (+0x3c == 0) switch to state 0x3b / anim 0xd8. */
void __cdecl re_Boss_StateEnterD8(uint8_t *o)
{
    if (U32(o, 0x3c) == 0) {
        U8(o, 0xb) = 1;
        U8(o, 8) = 0x3b;
        U16(o, 0x4a) = 0xd8;
        SET_STATE(o);
    }
}

/* 0x426530 Boss_StateGaugeHit(o): one more hit (+2 on tier 1, else +1) lowers the gauge; when the hit counter (+0x4cd) reaches the
 * limit (+0x4e5) the boss goes to state 5 (anim 0xe1, cue 5000), otherwise to state 0x3c (anim 0xd9). */
void __cdecl re_Boss_StateGaugeHit(uint8_t *o)
{
    uint8_t cnt = U8(o, 0x4cd);
    uint8_t gauge;

    if (U8(MEM(uint8_t *, 0x4cf164), 4) == 1) {
        cnt = (uint8_t)(cnt + 2);
        U8(o, 0x4cd) = cnt;
        gauge = (uint8_t)(MEM(uint8_t, 0x4cf90e) - 2);
    } else {
        cnt = (uint8_t)(cnt + 1);
        U8(o, 0x4cd) = cnt;
        gauge = (uint8_t)(MEM(uint8_t, 0x4cf90e) - 1);
    }
    MEM(uint8_t, 0x4cf90e) = gauge;
    CALL(void, __cdecl, 0x43de50, (uint32_t))(0x42000000);     /* Boss_GaugeUpdate(32.0f) */
    MEM(uint8_t, 0x4cf915) = 1;
    if (S8(o, 0x4e5) > (int8_t)U8(o, 0x4cd)) {
        U8(o, 8) = 0x3c;
        U16(o, 0x4a) = 0xd9;
        B28_SND(0xa01130ff);
        SET_STATE(o);
        return;
    }
    U8(o, 8) = 5;
    U16(o, 0x4a) = 0xe1;
    CALL(void, __cdecl, 0x414650, (uint32_t))(5000);
    B28_SND(0xa01131ff);
    SET_STATE(o);
}

/* 0x426b80: stub that returns 1. */
int __cdecl re_Stub_ReturnOne(void)
{
    return 1;
}

/* 0x426cc0: stub that returns 0x100 (async load done). */
int __cdecl re_Saturn_GfsStatusStub(void)
{
    return 0x100;
}

/* 0x426e50 Enemy_BuildMatrix(e): build the enemy's world matrix (from the matrix at +0x598, or from translation + three rotations
 * when +0x500 == 0xff), capture it at +0xa4 and derive the per-tick velocity (+0x64..+0x6c) from the position at +0xc8..+0xd0. */
void __cdecl re_Enemy_BuildMatrix(uint8_t *e)
{
    if (U8(e, 0x500) == 0xff) {
        B28_PUSHUNIT();
        B28_TRANS(U32(e, 0x18), U32(e, 0x1c), U32(e, 0x20));
        B28_ROTY(S16(e, 0x12));
        B28_ROTX(S16(e, 0x10));
        B28_ROTZ(S16(e, 0x14));
    } else {
        B28_PUSH();
        B28_LOADCAM(e + 0x598);
    }
    if (U8(e, 0xd7) != 0)
        B28_TRANS(0, U32(e, 0x5c), 0);
    else
        B28_TRANS(U32(e, 0x58), U32(e, 0x5c), U32(e, 0x60));
    B28_GETMAT(e + 0xa4);
    {
        float vx = (float)((long double)F32(e, 0xc8) - (long double)F32(e, 0x70));
        float vy = (float)((long double)F32(e, 0xcc) - (long double)F32(e, 0x74));
        float vz = (float)((long double)F32(e, 0xd0) - (long double)F32(e, 0x78));
        F32(e, 0x64) = vx;
        F32(e, 0x68) = vy;
        F32(e, 0x6c) = vz;
    }
    U32(e, 0x70) = U32(e, 0xc8);
    U32(e, 0x74) = U32(e, 0xcc);
    U32(e, 0x78) = U32(e, 0xd0);
    B28_POP();
}

/* 0x426f40 Enemy_Project(e): multiply the camera matrix, take the world position column (+0x88/+0x8c/+0x90), project it with the
 * focal length (+0x94 = focal/z kept as a rounded float, +0x98/+0x9c = x/y on screen) and set the visible flag (+0xa0) and the
 * depth-sort byte (+0xa1).  The screen coordinates are range-tested on their raw bits. */
void __cdecl re_Enemy_Project(uint8_t *e)
{
    long double q;
    float sx;

    B28_PUSH();
    B28_MULMAT(e + 0xa4);
    B28_COL2(e + 0x88, e + 0x8c, e + 0x90);
    q = (long double)KF(0x4cf260) / (long double)F32(e, 0x90);
    F32(e, 0x94) = (float)q;
    sx = (float)(q * (long double)F32(e, 0x88));
    F32(e, 0x98) = sx;
    F32(e, 0x9c) = (float)((long double)VF32(e, 0x94) * (long double)F32(e, 0x8c));
    B28_POP();

    if (U32(e, 0x98) <= 0xc33a0000u && S32(e, 0x98) <= 0x433a0000 &&
        U32(e, 0x9c) <= 0xc3020000u && S32(e, 0x9c) <= 0x43020000) {
        U8(e, 0xa0) = 1;
        if (MEM(uint8_t, 0x4db8b0) != 1) {
            U8(e, 0xa1) = U8(e, 0x4d7);
            return;
        }
        if ((int32_t)MEM(int16_t, 0x4db8cc) - (int32_t)MEM(int16_t, 0x4db8ce) > (int32_t)U8(e, 0xa1))
            U8(e, 0xa1) = (uint8_t)(MEM(uint8_t, 0x4db8cc) - MEM(uint8_t, 0x4db8ce));
        return;
    }
    U8(e, 0xa0) = 0;
    if (U8(e, 0xa2) & 0x80)
        U8(e, 0xa0) = 1;
}

/* 0x427040 Enemy_AimAtCamera(e): when +0x4e7 is set, store the yaw (+0x4ea) and pitch (+0x4e8) from the enemy to the camera
 * position (0x4db8b8..c0), each minus the base angle at +0x4ee / +0x4ec (yaw also turned by half a revolution). */
void __cdecl re_Enemy_AimAtCamera(uint8_t *e)
{
    if (U8(e, 0x4e7) != 0) {
        float dx = (float)((long double)KF(0x4db8b8) - (long double)F32(e, 0x70));
        float dy = (float)((long double)KF(0x4db8bc) - (long double)F32(e, 0x74));
        float dz = (float)((long double)KF(0x4db8c0) - (long double)F32(e, 0x78));
        int16_t yaw = Math_Atan2(dz, dx);
        int16_t pitch = Math_Atan2((float)((long double)dx / Math_SinLut(yaw)), dy);
        U16(e, 0x4ea) = (uint16_t)(yaw - S16(e, 0x4ee) - 0x8000);
        U16(e, 0x4e8) = (uint16_t)(pitch - S16(e, 0x4ec));
    }
}

/* 0x427ca0 PartsObj_Init(o): flags 0xff93f, kind 0x27, hit points (+0xf) 100, state fn 0x427d40, per-part hit counters
 * (sub+0x13+i from 0x486850[i]) and the sub-struct fields; ends with the first move step. */
void __cdecl re_PartsObj_Init(uint8_t *o)
{
    uint8_t *s = SUB(o);
    uint32_t flags = U32(o, 0);
    uint8_t i;

    U32(o, 0x18) = 0xff93f;
    U8(o, 0xb) = 0x27;
    U32(o, 0x1c) = 0;
    U8(o, 0xf) = 100;
    U8(o, 8) = 10;
    U32(o, 0x38) = 0x427d40;
    U32(o, 0) = flags | 2;
    U32(s, 0x5c) = (uint32_t)(uintptr_t)o;
    if (U8(o, 6) != 0) {
        i = 0;
        do {
            U8(s, 0x13 + i) = MEM(uint8_t, 0x486850 + i);
            U8(s, i) = 0;
            i++;
        } while (U8(o, 6) > i);
    }
    U32(s, 0x28) = 0x46d9d8;
    U16(s, 0x4e) = 0;
    U32(s, 0x58) = 0;
    U8(s, 0x40) = 0;
    U8(s, 0x41) = 0xff;
    U8(s, 0x43) = 0;
    U8(s, 0x42) = 0;
    U8(s, 0x45) = 0;
    U8(s, 0x44) = 0;
    U8(s, 0x47) = 0;
    U8(s, 0x46) = 0;
    U8(s, 0x4b) = 0;
    U8(s, 0x4c) = 0;
    G_PARTS_STATE = 0;
    CALL(void, __cdecl, 0x428650, (void *))(s);           /* Move_NextStep */
}

/* 0x427d40 PartsObj_Tick(o): after stage tick 0x1b55 run the per-tick pipeline. */
void __cdecl re_PartsObj_Tick(uint8_t *o)
{
    if (G_STAGE_TIMER >= 0x1b56) {
        uint32_t r;
        CALL(void, __cdecl, 0x428ba0, (void *))(o);
        r = CALL(uint32_t, __cdecl, 0x41b770, (void *))(o);        /* Obj_Test41b770 */
        CALL(void, __cdecl, 0x427d90, (void *, uint32_t))(o, r);   /* PartsObj_Update */
        CALL(void, __cdecl, 0x41b030, (void *))(o);
        CALL(void, __cdecl, 0x4281d0, (void *))(o);                /* PartsObj_Draw */
        CALL(void, __cdecl, 0x4283d0, (void *))(o);                /* PartsObj_CaptureMatrices */
    }
}

/* 0x427d90 PartsObj_Update(o, hit): the phase machine (+0x730[0] states 1..4: countdown with smoke, wait for parts to clear,
 * release) and the per-part state: for each live part i (bit in +0x18) state 0 counts hits on the targeted part (+0x11), at 0 the
 * part is destroyed (the case labels below are the part ids and fall through on purpose), state 1 starts it exploding, other
 * states let it fall until it lands. */
void __cdecl re_PartsObj_Update(uint8_t *o, uint8_t hit)
{
    uint8_t *s = SUB(o);
    uint32_t last = 0xffffffffu;     /* last part whose counter reached 0 (persists across iterations) */
    uint8_t i;

    if (U8(o, 8) >= 10)
        return;
    U8(o, 8) = 0;
    if (hit != 0 || G_PARTS_STATE == 1) {
        U8(o, 8) = 1;
        U8(o, 0xf) = (uint8_t)(U8(o, 0xf) - 1);
        CALL(void, __cdecl, 0x41bfa0, (void))();
        U8(s, 0x4a) = (uint8_t)(U8(s, 0x4a) + 1);
        if (U8(o, 0xf) == 0 || G_PARTS_STATE == 1) {
            U8(o, 0xf) = 0;
            G_PARTS_STATE = 2;
            CALL(void, __cdecl, 0x419ae0, (void))();
            B28_SND(0xa01905ff);
            B28_SND(0xa01909ff);
            U8(s, 0x4b) = 3;
            G_PARTS_BITS = 0;
            U8(s, 0) = 1;
        }
    }
    switch (U8(s, 0)) {
    case 1:
        U8(o, 9) = 0x78;
        U8(s, 0) = 2;
        /* fall through */
    case 2: {
        uint8_t t;
        if ((U8(o, 9) & 3) == 0)
            CALL(void, __cdecl, 0x4285c0, (void *))(o);
        t = U8(o, 9);
        U8(o, 9) = (uint8_t)(t - 1);
        if (t == 0)
            U8(s, 0) = 3;
        break;
    }
    case 3:
        if ((U32(o, 0x18) & 0xffffe) == 0)
            U8(s, 0) = 4;
        break;
    case 4:
        U32(o, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }

    if (U8(o, 6) > 1) {
        i = 1;
        do {
            uint32_t bit = 1u << (i & 31);
            if (U32(o, 0x18) & bit) {
                if (U8(o, 0xf) == 0 && U8(s, i) == 0)
                    U8(s, i) = 1;
                if (U8(s, i) == 0) {
                    if (hit != 0 && S8(o, 0x11) == (int32_t)i) {
                        uint8_t c;
                        if ((bit & 0xf000) && S8(s, 0x48) > 1)
                            U8(s, 0x42) = (uint8_t)(U8(s, 0x42) + 1);
                        if ((bit & 0xf0000) && S8(s, 0x49) > 1)
                            U8(s, 0x43) = (uint8_t)(U8(s, 0x43) + 1);
                        c = (uint8_t)(U8(s, 0x13 + i) - 1);
                        U8(s, 0x13 + i) = c;
                        if (MEM(uint8_t, 0x486868 + i) == c)
                            U32(o, 0x3c + i * 4) = MEM(uint32_t, 0x452b50 + i * 4);
                        if (U8(s, 0x13 + i) == 0)
                            last = i;
                        if (last != 0xffffffffu) {
                            switch (last) {
                            case 5:
                                U32(o, 0x50) = 0x656a90;
                                U32(o, 0x18) |= 0xc0;
                                U32(s, 0x58) |= bit;
                                U8(s, 6) = 1;
                                U8(s, 7) = 1;
                                CALL(void, __cdecl, 0x4290f0, (void *))(o);
                                break;
                            case 8:
                                U32(o, 0x5c) = 0x656a80;
                                U32(o, 0x18) |= 0x600;
                                U32(s, 0x58) |= bit;
                                U8(s, 9) = 1;
                                U8(s, 0xa) = 1;
                                CALL(void, __cdecl, 0x4290f0, (void *))(o);
                                break;
                            case 0xb:
                                U8(s, 0xb)++;
                                /* fall through */
                            case 0xc:
                                G_PARTS_BITS &= 0xfe;
                                U8(s, 0x48) = 0;
                                U8(s, 0xc)++;
                                U8(s, 0xd)++;
                                /* fall through */
                            case 0xe:
                                U8(s, 0xe)++;
                                /* fall through */
                            case 0xf:
                                U8(s, 0xf)++;
                                if (last == 0xb)
                                    goto part10;
                                break;
                            case 0x10:
                            part10:
                                G_PARTS_BITS &= 0xfd;
                                U8(s, 0x49) = 0;
                                U8(s, 0x10)++;
                                U8(s, 0x11)++;
                                /* fall through */
                            case 0x12:
                                U8(s, 0x12)++;
                                /* fall through */
                            case 0x13:
                                U8(s, 0x13)++;
                                break;
                            default:
                                U8(s, last)++;
                                break;
                            }
                        }
                    }
                } else if (U8(s, i) == 1) {
                    CALL(void, __cdecl, 0x428450, (void *, uint32_t))(o, i);    /* PartsObj_Explode */
                    U32(o, 0x1c) |= bit;
                    U32(s, 0x58) |= bit;
                    U8(s, i)++;
                } else {
                    CALL(uint32_t, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, U32(o, 0x24), i, i);
                    {
                        float py = F32(o, 0x90 + i * 12);
                        float fy = F32(o, 0x24);
                        if (!(py < fy) && !(py > fy)) {       /* x87 fcomp + test ah,0x40: equal or unordered */
                            CALL(void, __cdecl, 0x412de0, (uint32_t, uint32_t, uint32_t, uint32_t))
                                (U32(o, 0x8c + i * 12), U32(o, 0x90 + i * 12), U32(o, 0x94 + i * 12), 0x40200000);
                            U32(o, 0x18) &= ~bit;
                            U32(o, 0x1c) &= ~bit;
                        }
                    }
                }
            }
            i++;
        } while (U8(o, 6) > i);
    }
    if (G_PARTS_STATE == 0 && (U32(s, 0x58) & 0x800) && (U32(s, 0x58) & 0x120))
        G_PARTS_STATE = 1;
}

/* 0x428130 PartsObj_DrawPart(o, i): for a part not hidden (+0x1c bit clear): translate to its position, rotate by its three
 * angles, capture its matrix at +0x370+0x30*i and draw its model when the +0x18 bit is set. */
void __cdecl re_PartsObj_DrawPart(uint8_t *o, uint8_t i)
{
    uint32_t bit = 1u << (i & 31);

    if (!(bit & U32(o, 0x1c))) {
        int32_t k = (int8_t)i;
        uint8_t *pos = o + 0x8c + k * 12;
        uint8_t *rot = o + 0x278 + k * 6;
        B28_TRANS(U32(pos, 0), U32(pos, 4), U32(pos, 8));
        B28_ROTZ(S16(rot, 4));
        B28_ROTY(S16(rot, 2));
        B28_ROTX(S16(rot, 0));
        B28_GETMAT(o + 0x370 + k * 0x30);
        if (bit & U32(o, 0x18))
            B28_DRAW((void *)(uintptr_t)U32(o, 0x3c + k * 4));
    }
}

/* 0x4281d0 PartsObj_Draw(o): draw the body (part 0 with a stretched shadow model 0x608550), then parts 1..0x13 in three matrix
 * scopes, then the extra parts 1..count-1 (their own pose from +0x1c bits). */
void __cdecl re_PartsObj_Draw(uint8_t *o)
{
    int32_t i = 0;
    int32_t k;

    if (G_STAGE_TIMER < 0x1b56)
        return;
    B28_PUSH();
    B28_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    B28_ROTY(S16(o, 0x27a));
    B28_PUSH();
    CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(0x3f99999a, 0x3f800000, 0x3f800000);   /* Mat_Scale */
    if (U32(o, 0x18) & 1)
        B28_DRAW((void *)0x608550);
    B28_POP();
    B28_ROTZ(S16(o, 0x27c));
    B28_ROTX(S16(o, 0x278));
    B28_GETMAT(o + 0x370);
    if (U32(o, 0x18) & 1) {
        i = 1;
        B28_DRAW((void *)(uintptr_t)U32(o, 0x3c));
    }
    if (i < 0xb) {
        do {
            B28_PUSH();
            CALL(void, __cdecl, 0x428130, (void *, uint32_t))(o, i);
            i++;
            B28_POP();
        } while (i < 0xb);
    }
    CALL(void, __cdecl, 0x428130, (void *, uint32_t))(o, i);
    i++;
    B28_PUSH();
    while (i <= 0xf) {
        CALL(void, __cdecl, 0x428130, (void *, uint32_t))(o, i);
        i++;
    }
    B28_POP();
    while (i <= 0x13) {
        CALL(void, __cdecl, 0x428130, (void *, uint32_t))(o, i);
        i++;
    }
    B28_POP();
    if (U8(o, 6) > 1) {
        for (k = 1; k < (int32_t)U8(o, 6); k++) {
            if (U32(o, 0x1c) & (1u << (k & 31))) {
                B28_PUSH();
                B28_TRANS(U32(o, 0x8c + k * 12), U32(o, 0x90 + k * 12), U32(o, 0x94 + k * 12));
                B28_MULMAT(o + 0x370 + k * 0x30);
                B28_ROTZ(S16(o, 0x278 + k * 6 + 4));
                B28_ROTY(S16(o, 0x278 + k * 6 + 2));
                B28_ROTX(S16(o, 0x278 + k * 6));
                B28_DRAW((void *)(uintptr_t)U32(o, 0x3c + k * 4));
                B28_POP();
            }
        }
    }
}

/* 0x4283d0 PartsObj_CaptureMatrices(o): from the camera matrix times the two stored matrices (+0x5b0, +0x670) capture the
 * third column (sub+0x60..0x68, sub+0x6c..0x74). */
void __cdecl re_PartsObj_CaptureMatrices(uint8_t *o)
{
    uint8_t *s = SUB(o);

    B28_PUSH();
    B28_LOADCAM((void *)0x4db940);
    B28_PUSH();
    B28_MULMAT(o + 0x5b0);
    B28_COL2(s + 0x60, s + 0x64, s + 0x68);
    B28_POP();
    B28_MULMAT(o + 0x670);
    B28_COL2(s + 0x6c, s + 0x70, s + 0x74);
    B28_POP();
}

/* 0x428450 PartsObj_Explode(o, i): detach part i: its world position (translation of its matrix times the camera) becomes the
 * part position, with a random up-speed (table 0x48aefc, 0x14 per entry, times 0.5) and a sideways speed towards the part
 * from the object (1/64 of the offset times the sine / cosine of the heading); spin rates 0x45 / 0x30 / 0x222. */
void __cdecl re_PartsObj_Explode(uint8_t *o, int8_t i)
{
    int32_t k = i;
    uint8_t *pos = o + 0x8c + k * 12;
    uint8_t *vel = o + k * 12;
    uint8_t *mat = o + k * 0x30;
    uint32_t r;
    float dx, dz;
    int16_t head;
    int32_t arg;
    long double s, c;
    uint8_t *av;

    B28_PUSHUNIT();
    B28_LOADCAM((void *)0x4db940);
    B28_MULMAT(mat + 0x370);
    B28_GETMAT(mat + 0x370);
    B28_POP();
    U32(pos, 0) = U32(mat, 0x394);
    U32(pos, 4) = U32(mat, 0x398);
    U32(pos, 8) = U32(mat, 0x39c);
    U32(mat, 0x394) = 0;
    U32(mat, 0x398) = 0;
    U32(mat, 0x39c) = 0;
    r = Rng_Next16() & 7;
    dx = (float)((long double)F32(pos, 0) - (long double)F32(o, 0x8c));
    dz = (float)((long double)F32(pos, 8) - (long double)F32(o, 0x94));
    av = o + k * 6;
    head = Math_Atan2(dz, dx);
    F32(vel, 0x180) = (float)((long double)MEM(float, 0x48aefc + r * 0x14) * (long double)KF(0x44d800));
    arg = head - 0x8000;
    s = Math_SinLut((int16_t)arg);
    F32(vel, 0x17c) = (float)((long double)dx * (long double)KF(0x44d804) * s);
    c = Math_CosLut((int16_t)arg);
    F32(vel, 0x184) = (float)((long double)dz * (long double)KF(0x44d804) * c);
    U16(av, 0x2f0) = 0x45;
    U16(av, 0x2f2) = 0x30;
    U16(av, 0x2f4) = 0x222;
    U16(av, 0x27c) = 0;
    U16(av, 0x27a) = 0;
    U16(av, 0x278) = 0;
}

/* 0x4285c0 PartsObj_SpawnSmoke(o): spawn a puff at 1.36 units around a random heading (0x4ea200 * 65536) of the object
 * position, 4 left and half the 0x4ea200 value up. */
void __cdecl re_PartsObj_SpawnSmoke(uint8_t *o)
{
    int16_t ang = (int16_t)(int64_t)((long double)KF(0x4ea200) * (long double)KF(0x44d808));
    float L = (float)(Math_SinLut(ang) * (long double)KF(0x44d80c));
    long double cz = Math_CosLut(ang) * (long double)KF(0x44d80c);
    float x = (float)((long double)F32(o, 0x8c) - (long double)KF(0x44d810) + (long double)L);
    float y = (float)((long double)KF(0x4ea200) * (long double)KF(0x44d800) + (long double)F32(o, 0x90));
    float z = (float)(cz + (long double)F32(o, 0x94));
    CALL(void, __cdecl, 0x446890, (float, float, float))(x, y, z);
}

/* 0x428710 Move_StepHeadingPhase(a): until the counter (+0x77e) reaches 0x1e keep heading + phase; play the cue once. */
void __cdecl re_Move_StepHeadingPhase(uint8_t *a)
{
    uint8_t *s = SUB(a);

    if (S16(s, 0x4e) == 0x1e) {
        CALL(void, __cdecl, 0x428650, (void *))(s);
        return;
    }
    CALL(void, __cdecl, 0x4286a0, (void *))(a);
    CALL(void, __cdecl, 0x428fd0, (void *))(a);
    if (!(U8(s, 0x4b) & 1)) {
        U8(s, 0x4b) |= 1;
        B28_SND(0xa01904ff);
    }
}

/* 0x428760 Move_Arc(a): swing on a circle: at counter 0 record the heading and the circle centre (centre = pos + (cos, -sin) *
 * radius at +0x780, a negative radius flips the swing direction); then pos = centre + (cos, -sin)(heading + swing) * radius
 * until the counter reaches 0x2d or the object is hit. */
void __cdecl re_Move_Arc(uint8_t *a)
{
    uint8_t *s = SUB(a);

    if (S16(s, 0x4e) == 0) {
        float L;
        U16(s, 0x2e) = U16(a, 0x27a);
        L = (float)(Math_CosLut(S16(a, 0x27a)) * (long double)F32(s, 0x50));
        {
            long double sn = Math_SinLut(S16(a, 0x27a)) * (long double)F32(s, 0x50);
            F32(s, 0x34) = (float)((long double)F32(a, 0x8c) + (long double)L);
            F32(s, 0x3c) = (float)((long double)F32(a, 0x94) - sn);
        }
        if (U32(s, 0x50) <= 0x80000000u) {
            U16(s, 0x2c) = 0x8000;
            U16(s, 0x30) = 0x16c;
        } else {
            U16(s, 0x2c) = 0;
            U16(s, 0x30) = 0xfe94;
            F32(s, 0x50) = -F32(s, 0x50);
        }
    }
    if (!(U32(s, 0x58) & 0x120) && S16(s, 0x4e) < 0x2d) {
        int16_t ang = (int16_t)(S16(s, 0x2e) + S16(s, 0x2c));
        float L = (float)(Math_CosLut(ang) * (long double)F32(s, 0x50));
        long double sn = Math_SinLut(ang) * (long double)F32(s, 0x50);
        F32(a, 0x8c) = (float)((long double)F32(s, 0x34) + (long double)L);
        F32(a, 0x94) = (float)((long double)F32(s, 0x3c) - sn);
        U16(s, 0x2c) = (uint16_t)(U16(s, 0x2c) - U16(s, 0x30));
        U16(a, 0x27a) = (uint16_t)(U16(a, 0x27a) - U16(s, 0x30));
        CALL(void, __cdecl, 0x428fd0, (void *))(a);
        return;
    }
    CALL(void, __cdecl, 0x428650, (void *))(s);
}

/* 0x428970 Move_Spawn(a): keep the phase going unless hit (flag 0x800) or the counter is 10; at counter 1 with a zero speed spawn
 * a number of thrown objects from table 0x4867b8[tier] (1 when the speed is non-zero), then the cue. */
void __cdecl re_Move_Spawn(uint8_t *a)
{
    uint8_t *s = SUB(a);
    int32_t n = 0;

    if (!(U32(a, 0x788) & 0x800) && S16(s, 0x4e) != 10) {
        if (S16(s, 0x4e) == 1) {
            n = 1;
            if ((U32(s, 0x50) & 0x7fffffffu) == 0)
                n = (int8_t)MEM(uint8_t, 0x4867b8 + (int8_t)MEM(uint8_t, 0x4cf90d));
        }
        CALL(void, __cdecl, 0x428fd0, (void *))(a);
    } else {
        CALL(void, __cdecl, 0x428650, (void *))(s);
    }
    if (n != 0) {
        do {
            n--;
            CALL(void, __cdecl, 0x41a020, (void *))(a);
            if (n == 0)
                B28_SND(0xa01132ff);
        } while (n != 0);
    }
}

/* 0x428a00 Move_HeadingFade(a): until the counter reaches 0x20 apply the heading and the fade, then the next step. */
void __cdecl re_Move_HeadingFade(uint8_t *a)
{
    uint8_t *s = SUB(a);

    if (S16(s, 0x4e) < 0x20) {
        CALL(void, __cdecl, 0x4286a0, (void *))(a);
        CALL(void, __cdecl, 0x428bf0, (void *))(a);
        return;
    }
    CALL(void, __cdecl, 0x428650, (void *))(s);
}

/* 0x428a70 Move_PassBy(a): drive across to x ~ 0x43d00000 (raw bits compared as signed ints); when both exit flags (0x11000)
 * are set walk out, hit a player (0x52c0c6 = 3, attack with kind 0xc) and leave; otherwise arm the two slot phases
 * (+0x40: 0x10 | 1 / 2, slots +0x48 / +0x49 unless the 0x4000 / 0x40000 flags are set) and run them. */
void __cdecl re_Move_PassBy(uint8_t *a)
{
    uint8_t *s = SUB(a);

    if (S16(s, 0x4e) == 0)
        U8(s, 0x4a) = 0;
    if (U32(s, 0x58) & 0x120) {
        CALL(void, __cdecl, 0x428650, (void *))(s);
        return;
    }
    if (U8(s, 0x40) == 0) {
        if (S32(a, 0x8c) > 0x43d00000) {
            CALL(void, __cdecl, 0x4286a0, (void *))(a);
            if (S32(a, 0x8c) > 0x43d48000)
                U8(s, 0x4a) = 0;
            return;
        }
        if ((U32(s, 0x58) & 0x11000) == 0x11000) {
            CALL(void, __cdecl, 0x4286a0, (void *))(a);
            if (S32(a, 0x8c) <= 0x43cc0000) {
                MEM(uint8_t, 0x52c0c6) = 3;
                CALL(void, __cdecl, 0x416680, (void *, uint32_t))((void *)0x52bbe0, 0xc);
                CALL(void, __cdecl, 0x428650, (void *))(s);
                return;
            }
            if (S8(s, 0x4a) > 2)
                CALL(void, __cdecl, 0x428650, (void *))(s);
            return;
        }
        U8(s, 0x40) = 0x10;
        if (!(U32(s, 0x58) & 0x4000)) {
            U8(s, 0x48) = 1;
            U8(s, 0x40) |= 1;
        }
        if (!(U32(s, 0x58) & 0x40000)) {
            U8(s, 0x49) = 1;
            U8(s, 0x40) |= 2;
        }
        return;
    }
    if (U8(s, 0x48) == 0 && U8(s, 0x49) == 0) {
        U8(s, 0x40) = 0;
        CALL(void, __cdecl, 0x428650, (void *))(s);
    }
    if (U8(s, 0x48) != 0) {
        CALL(void, __cdecl, 0x428f60, (void *, uint32_t))(a, 0);
        return;
    }
    if (U8(s, 0x49) != 0)
        CALL(void, __cdecl, 0x428f60, (void *, uint32_t))(a, 1);
}
