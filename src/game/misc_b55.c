/* Lane MISC batch misc-b55 (rec7-a / rec7-b / rec7-d pokes): 20 functions reached only by the unused stage spawn lists and the
 * Device Select pages.
 *
 *  - 0x421070 kicked-body object (waits for a hit, pushes the RigidBody once, then Body_Update / draw), same family as 0x420ee0.
 *  - 0x422740/0x422770/0x4228e0: a two-model gate (table 0x46be70/0x46be80) that spawns debris 0x413000 and a swinging flap.
 *  - 0x424450: flips the three 6-byte rows at 0x4dd3e4..0x4dd3f6 (+0xc000 / +0x4000 alternately on word 0).
 *  - 0x4274e0..0x427c10: small objects of one stage: timed anim, falling/sliding bars, a sine-wobbling pole (0x4276b0),
 *    the multi-part rig 0x427960/0x4279a0 (9 sub-parts placed relative to a stage object) and the x-limit clamp 0x427c10.
 *  - 0x42ff70/0x42ffb0/0x430070: a model drawn with z,x,y rotation whose state function comes from the table at 0x48ae08.
 *  - 0x434b80: the controller assignment dialog proc (Device Select page: up to 4 combos 0x41e/0x41f/0x425/0x426).
 * Float expressions keep the x87 grouping of the disassembly (long double temporaries, rounded when stored).  All clean C. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o) (*(float *)((uint8_t *)(p) + (o)))

#define STAGE_TIMER   MEM(uint16_t, 0x4db8d8)
#define SOUND(c)      CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define OBJ_NEXT(e)   CALL(void, __cdecl, 0x41aec0, (void *))(e)         /* shared per-object tail */
#define OBJ_UPDATE(e) CALL(void, __cdecl, 0x41b030, (void *))(e)
#define OBJ_READY(e)  CALL(uint8_t, __cdecl, 0x41b770, (void *))(e)
#define OBJ_HIT(e)    CALL(int, __cdecl, 0x41b460, (void *))(e)
#define OBJ_ANIM(e, a, n, t)  CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))((e), (a), (n), (t))
#define OBJ_MOVE(e, f, n, t)  CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))((e), (f), (n), (t))
#define MAT_PUSH()    CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()     CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((x), (y), (z))
#define MAT_ROTX(a)   CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define MAT_ROTY(a)   CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define MAT_ROTZ(a)   CALL(void, __cdecl, 0x441d00, (int16_t))(a)
#define MAT_APPLY(m)  CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define DRAW_OBJECT(p) CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define SET_FN(e, va) (U32(e, 0x38) = (va))

/* ---------------------------------------------------------------- 0x421070 */

/* 0x421070 Obj_KickBodyTick: state 0 waits for a hit (0x41b460); 1 pushes the RigidBody (+0x730) once with a fixed force and
 * point and plays a sound; 2 counts +0x9 (the >300 exit is dead: the counter is a byte); 3 clears the velocity.  Hidden at
 * stage timer 0x9c4.  Then Body_Update, facing, translate + body matrix + draw. */
void __cdecl re_Obj_KickBodyTick(uint8_t *e)
{
    uint8_t *body = e + 0x730;
    switch (U8(e, 8)) {
    case 0:
        if (OBJ_HIT(e)) U8(e, 8)++;
        break;
    case 1: {
        static const uint32_t fb[3] = { 0x3f19999a, 0x00000000, 0xbe99999a };   /* force (0.6, 0, -0.3) */
        static const uint32_t pb[3] = { 0x3f800000, 0x00000000, 0x3f800000 };   /* point (1, 0, 1) */
        float force[3], point[3];
        __builtin_memcpy(force, fb, 12);
        __builtin_memcpy(point, pb, 12);
        CALL(void, __cdecl, 0x4041b0, (void *, const float *, const float *))(body, force, point);
        U8(e, 9) = 0;
        SOUND(0xa01701ffu);
        U8(e, 8)++;
        break; }
    case 2: {
        uint8_t n = U8(e, 9);
        U8(e, 9) = (uint8_t)(n + 1);
        if ((uint32_t)n > 300) U8(e, 8)++;
        break; }
    case 3:
        U32(e, 0x184) = 0;
        U32(e, 0x180) = 0;
        U32(e, 0x17c) = 0;
        break;
    default:
        break;
    }
    if (STAGE_TIMER == 0x9c4) U32(e, 0) &= 0xffffff7f;
    CALL(void, __cdecl, 0x404640, (void *, void *))(e, body);        /* Body_Update */
    OBJ_UPDATE(e);
    MAT_PUSH();
    MAT_TRANS(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
    CALL(void, __cdecl, 0x4418a0, (void *))(body);                   /* Mat_Multiply(body matrix) */
    MAT_APPLY(e + 0x370);
    if (!(U32(e, 0) & 0x40) && (U32(e, 0x18) & 1))
        DRAW_OBJECT(U32(e, 0x3c));
    MAT_POP();
}

/* ---------------------------------------------------------------- 0x422740..0x4228e0 */

/* 0x422740 Obj_GateInit: model from table 0x46be70[variant], visible, tick = Obj_GateTick */
void __cdecl re_Obj_GateInit(uint8_t *e)
{
    uint32_t model = MEM(uint32_t, 0x46be70 + (int32_t)S8(e, 7) * 4);
    U32(e, 0x18) = 1;
    SET_FN(e, 0x422770);
    U32(e, 0x3c) = model;
}

/* 0x422770 Obj_GateTick: 0 waits for the ready test; 1 swaps in the broken model (0x46be80), spawns the debris effect
 * 0x413000 at pos + offset[variant] (0x46be90, 12-byte rows) and plays three sounds; 2 slides to +0x24 - y; 3 plays a sound.
 * Afterwards the model flips between the two tables with the global frame bit (0x4cf168 & 1) while flag 0x80000000 is set. */
void __cdecl re_Obj_GateTick(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (OBJ_READY(e)) U8(e, 8)++;
        break;
    case 1: {
        int idx = S8(e, 7);
        U32(e, 0) |= 0x80000000u;
        uint8_t n = (uint8_t)(U8(e, 6) - 1);
        U32(e, 0x3c) = MEM(uint32_t, 0x46be80 + idx * 4);
        U32(e, 0x18) = 0xfffff;
        OBJ_ANIM(e, 0x48affc, 1, n);
        const float *off = (const float *)(uintptr_t)(0x46be90 + idx * 12);
        float z = (float)((long double)F32(e, 0x94) + off[2]);
        float y = (float)((long double)off[1] + F32(e, 0x90));
        float x = (float)((long double)F32(e, 0x8c) + off[0]);
        CALL(void, __cdecl, 0x413000, (float, float, float))(x, y, z);
        SOUND(0xa0160cffu);
        SOUND(0xa0160affu);
        SOUND(0xa01603ffu);
        U8(e, 8)++;
        break; }
    case 2: {
        uint32_t d;
        float f = (float)((long double)F32(e, 0x24) - F32(e, 0x90));
        __builtin_memcpy(&d, &f, 4);
        OBJ_MOVE(e, d, 1, (uint8_t)(U8(e, 6) - 1));
        if (U32(e, 0x18) == 1) U8(e, 8)++;
        break; }
    case 3:
        SOUND(0xa01604ffu);
        U8(e, 8)++;
        break;
    default:
        break;
    }
    if (U32(e, 0) & 0x80000000u) {
        int idx = S8(e, 7);
        if (MEM(uint32_t, 0x4cf168) & 1)
            U32(e, 0x3c) = MEM(uint32_t, 0x46be70 + idx * 4);
        else
            U32(e, 0x3c) = MEM(uint32_t, 0x46be80 + idx * 4);
    }
    OBJ_NEXT(e);
}

/* 0x4228e0 Obj_SpinTick: when ready, kick a random spin (+0x2f4 = ftol(rand * K), negated on odd frames) and play a sound;
 * the spin decays by 0x80 per tick toward 0 and is added to the angle +0x27c. */
void __cdecl re_Obj_SpinTick(uint8_t *e)
{
    if (OBJ_READY(e)) {
        int32_t v = (int32_t)(int64_t)((double)MEM(float, 0x4ea200) * (double)MEM(float, 0x44d6bc));
        S16(e, 0x2f4) = (int16_t)v;
        if (MEM(uint32_t, 0x4cf168) & 1) S16(e, 0x2f4) = (int16_t)-(int16_t)v;
        SOUND(0xa0160bffu);
    }
    int16_t s = S16(e, 0x2f4);
    if (s != 0) {
        s = (int16_t)(s > 0 ? s - 0x80 : s + 0x80);
        S16(e, 0x2f4) = s;
        U16(e, 0x27c) = (uint16_t)(U16(e, 0x27c) + (uint16_t)s);
    }
    OBJ_NEXT(e);
}

/* ---------------------------------------------------------------- 0x424450 */

/* 0x424450 Table_Flip: rows of 3 words at 0x4dd3e4..0x4dd3f6: word 0 of each += 0xc000, -0xc000, 0xc000, -0xc000 */
void __cdecl re_Table_Flip(void)
{
    uint16_t d = 0xc000;
    for (uint16_t *p = (uint16_t *)0x4dd3e4; p < (uint16_t *)0x4dd3fc; p += 3) {
        *p = (uint16_t)(*p + d);
        d = (uint16_t)-d;
    }
}

/* ---------------------------------------------------------------- 0x4274e0..0x427c10 */

/* 0x4274e0 Obj_Init4274e0: visible (bit 0), tick 0x427500, run the tail once */
void __cdecl re_Obj_Init4274e0(uint8_t *e)
{
    U32(e, 0x18) = 1;
    SET_FN(e, 0x427500);
    OBJ_NEXT(e);
}

/* 0x427500 Obj_Tick427500: waits >0x30 ticks (+9), then plays the animation table 0x48b18c and a sound, runs a move (target 0)
 * until the visibility mask is 0/1, then idles.  +9 counts every tick. */
void __cdecl re_Obj_Tick427500(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (U8(e, 9) > 0x30) U8(e, 8)++;
        break;
    case 1:
        U32(e, 0x3c) = 0x656ce0;
        U32(e, 0x18) = 0x1ffff;
        OBJ_ANIM(e, 0x48b18c, 1, 0xa);
        SOUND(0xa01b0bffu);
        U8(e, 8)++;
        break;
    case 2:
        OBJ_MOVE(e, 0, 1, 0xa);
        if ((U32(e, 0x18) & 0xfffffffeu) == 0) U8(e, 8)++;
        break;
    default:
        break;
    }
    U8(e, 9) = (uint8_t)(U8(e, 9) + 1);
    OBJ_NEXT(e);
}

/* 0x427c10 Obj_Tick427c10: after a per-variant (+4) number of ticks (+9) has passed, snap to the player-side point
 * (0x52be30 / 0x52be38) if we are beyond it in x; hides itself once that x is below 85.0 (bits < 0x42ad0000). */
void __cdecl re_Obj_Tick427c10(uint8_t *e)
{
    uint8_t v = U8(e, 4), lim;
    if (v <= 6)       lim = 0x16;
    else if (v <= 0xb) lim = 0x31;
    else              lim = (uint8_t)((0xd < v ? 0xd : 0) + 0x3d);
    uint8_t n = U8(e, 9);
    if (lim < n) {
        float gx = MEM(float, 0x52be30);
        uint32_t gxb = MEM(uint32_t, 0x52be30), gzb = MEM(uint32_t, 0x52be38);
        if (F32(e, 0x8c) > gx) {
            U32(e, 0x8c) = gxb;
            U32(e, 0x94) = gzb;
            if ((int32_t)gxb < (int32_t)0x42ad0000) U32(e, 0) &= 0xffffff7f;
        }
    }
    U8(e, 9) = (uint8_t)(n + 1);
    OBJ_NEXT(e);
}

/* 0x427590 / 0x4275b0: fixed angles (+0x278, +0x27c), then Obj_Tick427c10 */
void __cdecl re_Obj_Init427590(uint8_t *e)
{
    U16(e, 0x278) = 0x4000;
    U16(e, 0x27c) = 0xd81b;
    CALL(void, __cdecl, 0x427c10, (void *))(e);
}

void __cdecl re_Obj_Init4275b0(uint8_t *e)
{
    U16(e, 0x278) = 0x3fff;
    U16(e, 0x27c) = 0xd82d;
    CALL(void, __cdecl, 0x427c10, (void *))(e);
}

/* 0x427610 Obj_Init427610: visibility mask 0x3ffff, tick 0x427630, sound */
void __cdecl re_Obj_Init427610(uint8_t *e)
{
    U32(e, 0x18) = 0x3ffff;
    SET_FN(e, 0x427630);
    SOUND(0xa01b04ffu);
}

/* 0x427630 Obj_Tick427630: once the stage counter 0x4db984 exceeds 0x13f, flip the table 0x4dd3e4 and move x by -2.0 per tick */
void __cdecl re_Obj_Tick427630(uint8_t *e)
{
    if (MEM(int32_t, 0x4db984) > 0x13f) {
        CALL(void, __cdecl, 0x424450, (void))();
        F32(e, 0x8c) = (float)((long double)F32(e, 0x8c) - MEM(float, 0x44d7c0));
    }
    OBJ_NEXT(e);
}

/* 0x427670 Obj_Init427670: remember x in 0x536014 and an initial wobble step in 0x536010, tick 0x4276b0 */
void __cdecl re_Obj_Init427670(uint8_t *e)
{
    U32(e, 0x18) = 0x3fff;
    uint32_t x = U32(e, 0x8c);
    U32(e, 0x184) = 0x3f666666;
    U8(e, 8) = 0;
    MEM(uint16_t, 0x536010) = 0xffa5;
    MEM(uint32_t, 0x536014) = x;
    SET_FN(e, 0x4276b0);
    OBJ_NEXT(e);
}

/* 0x4276b0 Obj_Tick4276b0: the pole wobbles for 0x5b ticks: x = x0 + sin(tick * 0x5b0), z += 0.9, the roll +0x27a steps by
 * +-0x5b (sign flips at some ticks), a sound at some ticks; afterwards it switches to 0x427770. */
void __cdecl re_Obj_Tick4276b0(uint8_t *e)
{
    uint8_t t = U8(e, 8);
    if (t == 2 || t == 0x18 || t == 0x2f || t == 0x45) SOUND(0xa01b01ffu);
    if (t == 0 || t == 0xb || t == 0x21 || t == 0x38 || t == 0x4e)
        MEM(uint16_t, 0x536010) = (uint16_t)-MEM(uint16_t, 0x536010);
    long double s = CALL(long double, __cdecl, 0x4050c0, (int16_t))((int16_t)(uint16_t)(t * 0x5b0));
    long double x = s + MEM(float, 0x536014);
    long double z = (long double)F32(e, 0x94) + MEM(float, 0x44d7c4);
    F32(e, 0x8c) = (float)x;
    F32(e, 0x94) = (float)z;
    U16(e, 0x27a) = (uint16_t)(U16(e, 0x27a) + MEM(uint16_t, 0x536010));
    uint8_t n = (uint8_t)(t + 1);
    U8(e, 8) = n;
    if (n > 0x5a) {
        SET_FN(e, 0x427770);
        U16(e, 0x27a) = 0;
    }
    CALL(void, __cdecl, 0x424450, (void))();
    OBJ_NEXT(e);
}

/* 0x427960 Obj_Init427960: parent = stage object [variant(+4) + (s8)+7] (stride 2136 from 0x4dd160), tick 0x4279a0 */
void __cdecl re_Obj_Init427960(uint8_t *e)
{
    int32_t idx = (int32_t)S8(e, 7);
    U32(e, 0x18) = 0;
    idx += U8(e, 4);
    SET_FN(e, 0x4279a0);
    U32(e, 0x34) = (uint32_t)(0x4dd160 + idx * 2136);
}

/* 0x4279a0 Obj_Tick4279a0: multi-part rig.  State 0 publishes bit (1 << +0xf) << 14 into 0x4dd178 (ORed over the low 13 bits);
 * at part 5 it moves on with mask 0x7ffe.  State 1 places 9 sub-parts (rows of 0x14 bytes at 0x48affc: float[3] offset and
 * u16[3] angle): pos[+0x98..] += parent pos + our pos, target[+0x188..] = parent[+0x17c..] + offset, angles[+0x2f6..] = row
 * angles; sound; then state 2: move (0x41b160, target +0x24, mask 0xe) and draw sub-parts 1..13 whose bit is set in +0x18. */
void __cdecl re_Obj_Tick4279a0(uint8_t *e)
{
    uint8_t *parent = (uint8_t *)(uintptr_t)U32(e, 0x34);
    uint8_t st = U8(e, 8);
    if (st == 0) {
        MEM(uint32_t, 0x4dd178) = (1u << (U8(e, 0xf) & 31)) << 14 | (MEM(uint32_t, 0x4dd178) & 0x1fff);
        if (U8(e, 0xf) == 5) {
            U8(e, 8)++;
            U32(e, 0x18) = 0x7ffe;
        }
        return;
    }
    if (st == 1) {
        for (int r = 0; r < 9; r++) {
            const uint8_t *row = (const uint8_t *)(uintptr_t)(0x48affc + r * 0x14);
            for (int k = 0; k < 3; k++) {
                float *pos = (float *)(e + 0x98 + r * 12 + k * 4);
                *pos = (float)(((long double)F32(parent, 0x8c + k * 4) + F32(e, 0x8c + k * 4)) + *pos);
                F32(e, 0x188 + r * 12 + k * 4) = (float)((long double)F32(parent, 0x17c + k * 4) + ((const float *)row)[k]);
                U16(e, 0x2f6 + r * 6 + k * 2) = ((const uint16_t *)(row + 0xc))[k];
            }
        }
        SOUND(0xa01b0bffu);
        U8(e, 8)++;
    } else if (st != 2) {
        return;
    }
    OBJ_MOVE(e, U32(e, 0x24), 1, 0xe);
    for (int j = 1; j < 14; j++) {
        if (U32(e, 0x18) & (1u << j)) {
            MAT_PUSH();
            MAT_TRANS(U32(e, 0x98 + (j - 1) * 12), U32(e, 0x9c + (j - 1) * 12), U32(e, 0xa0 + (j - 1) * 12));
            MAT_ROTX(S16(e, 0x27e + (j - 1) * 6));
            MAT_ROTY(S16(e, 0x27e + (j - 1) * 6 + 2));
            MAT_ROTZ(S16(e, 0x27e + (j - 1) * 6 + 4));
            CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(0x3f000000, 0x3f000000, 0x3f000000);
            DRAW_OBJECT(U32(e, 0x40 + (j - 1) * 4));
            MAT_POP();
        }
    }
    if ((U32(e, 0x18) & 0xfffffffeu) == 0) U8(e, 8)++;
}

/* ---------------------------------------------------------------- 0x42ff70..0x430070 */

/* 0x42ff70 Obj_Init42ff70: angles x 0x2aaa, z 0x4000, parent = 0x4e3580, tick 0x42ffb0, run once */
void __cdecl re_Obj_Init42ff70(uint8_t *e)
{
    U16(e, 0x278) = 0x2aaa;
    U32(e, 0x34) = 0x4e3580;
    U32(e, 0x18) = 1;
    SET_FN(e, 0x42ffb0);
    U16(e, 0x27c) = 0x4000;
    CALL(void, __cdecl, 0x42ffb0, (void *))(e);
}

/* 0x42ffb0 Obj_Tick42ffb0: run the state function table[0x48ae08 + state*4](e), update, then draw translated and rotated
 * z, x, y; finally the ready follow-up 0x41bab0 unless hidden (its third argument keeps the flag word's high bytes). */
void __cdecl re_Obj_Tick42ffb0(uint8_t *e)
{
    uint32_t fn = MEM(uint32_t, 0x48ae08 + (uint32_t)U8(e, 8) * 4);
    CALL(void, __cdecl, fn, (void *))(e);
    OBJ_UPDATE(e);
    MAT_PUSH();
    MAT_TRANS(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
    MAT_ROTZ(S16(e, 0x27c));
    MAT_ROTX(S16(e, 0x278));
    MAT_ROTY(S16(e, 0x27a));
    MAT_APPLY(e + 0x370);
    if (!(U32(e, 0) & 0x40) && (U32(e, 0x18) & 1))
        DRAW_OBJECT(U32(e, 0x3c));
    MAT_POP();
    uint32_t fl = U32(e, 0);
    if (!(fl & 0x40))
        CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(e, 1, (fl & 0xffffff00u) | (uint8_t)(U8(e, 6) - 1));
}

/* 0x430070 Obj_Tick430070: advance the state once the stage timer reaches table[0x48adb8 + (s8)+7 * 2] */
void __cdecl re_Obj_Tick430070(uint8_t *e)
{
    if (MEM(uint16_t, 0x48adb8 + (int32_t)S8(e, 7) * 2) <= STAGE_TIMER) U8(e, 8)++;
}

/* ---------------------------------------------------------------- 0x434b80 */

typedef int  (__cdecl   *dd_wsprintf_t)(char *, const char *, ...);
typedef int  (__stdcall *dd_settext_t)(void *, int, const char *);
typedef int  (__stdcall *dd_enddlg_t)(void *, int);
typedef int  (__stdcall *dd_sendmsg_t)(void *, uint32_t, uint32_t, uint32_t);
typedef void *(__stdcall *dd_getitem_t)(void *, int);
#define DD_IAT(a, T)  ((T)(uintptr_t)MEM(uint32_t, a))
#define DD_SEND(h, m, w, l)  DD_IAT(0x807424, dd_sendmsg_t)((h), (m), (w), (l))
#define DD_ITEM(h, id)       DD_IAT(0x807428, dd_getitem_t)((h), (id))

#define DD_SEL(i)    MEM(uint8_t, 0x4ced90 + (i))     /* chosen device per combo 0..3 */
#define DD_NDEV      MEM(int32_t, 0x4cee08)           /* number of devices in the combos (2, 3 or 4+) */
#define DD_PLAYER    MEM(int32_t, 0x4cee58)

/* control id of combo i */
static int dd_combo_id(uint32_t i)
{
    switch (i) {
    case 1:  return 0x41f;
    case 2:  return 0x425;
    case 3:  return 0x426;
    default: return 0x41e;
    }
}

/* the combo `which` changed to `sel`: bump any other combo holding the same device to the next free one (0x4354e0 tests it) */
static void dd_resolve(void *dlg, uint32_t which, uint8_t sel, int ncombos, int fixedArg)
{
    DD_SEL(which) = sel;
    for (int i = 0; i < ncombos; i++) {
        if (DD_SEL(i) == sel && which != (uint32_t)i) {
            uint8_t b = sel;
            do {
                b = (uint8_t)(b + 1);
                if ((int32_t)b >= DD_NDEV) b = 0;
            } while (CALL(int, __cdecl, 0x4354e0, (uint32_t, int))(b, fixedArg ? fixedArg : DD_NDEV) != 0);
            DD_SEL(i) = b;
            DD_SEND(DD_ITEM(dlg, dd_combo_id((uint32_t)i)), 0x14e, b, 0);
        }
    }
}

/* 0x434b80 Dlg_DeviceAssignProc (stdcall 4): WM_INITDIALOG titles the page "Player n" and fills the combos; the buttons store
 * the choice for the current player into the table at 0x4d4278 (4 bytes per player); the combos keep the chosen devices
 * distinct (3-device page: 3 combos, 4+: 4 combos, 2: two on/off combos) */
int __stdcall re_Dlg_DeviceAssignProc(void *dlg, uint32_t msg, uint32_t wp, uint32_t lp)
{
    char buf[256];
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        DD_IAT(0x807458, dd_wsprintf_t)(buf, (const char *)(uintptr_t)MEM(uint32_t, 0x48f820 + MEM(int32_t, 0x52b8dc) * 4),
                                        DD_PLAYER + 1);
        DD_IAT(0x807454, dd_settext_t)(dlg, 0x473, buf);
        CALL(void, __cdecl, 0x435160, (void))();
        CALL(void, __cdecl, 0x4351a0, (void *))(dlg);
        if (DD_PLAYER != 0 && MEM(int32_t, 0x48f8bc) == 6)
            DD_NDEV = MEM(int32_t, 0x4ced8c);
        else
            DD_NDEV = MEM(int32_t, 0x4ced88);
        return 1;
    case 0x111: {
        uint32_t which = 0;
        uint32_t id = wp & 0xffff;
        if (id == 0x417) {
            int n = DD_NDEV;
            if (n == 2) {
                MEM(uint8_t, 0x4ced91) = 1;
                MEM(uint8_t, 0x4ced90) = 0;
                MEM(uint8_t, 0x4ced92) = 0;
                MEM(uint8_t, 0x4ced93) = 0;
            } else if (n == 3) {
                MEM(uint8_t, 0x4ced91) = 2;
                MEM(uint8_t, 0x4ced92) = 1;
                MEM(uint8_t, 0x4ced90) = 0;
                MEM(uint8_t, 0x4ced93) = 0;
            } else {
                MEM(uint8_t, 0x4ced93) = (uint8_t)(n - 1);
                MEM(uint8_t, 0x4ced90) = 0;
                MEM(uint8_t, 0x4ced91) = 2;
                MEM(uint8_t, 0x4ced92) = 1;
                CALL(void, __cdecl, 0x4351a0, (void *))(dlg);
            }
        } else if (id == 1) {
            int n = DD_NDEV;
            uint8_t *row = (uint8_t *)(uintptr_t)(0x4d4278 + DD_PLAYER * 4);
            if (n == 2) {
                uint8_t a = MEM(uint8_t, 0x4ced90), b = MEM(uint8_t, 0x4ced91);
                row[0] = a; row[1] = b; row[2] = b; row[3] = 0xff;
            } else {
                uint8_t b = MEM(uint8_t, 0x4ced91), c = MEM(uint8_t, 0x4ced92);
                row[0] = MEM(uint8_t, 0x4ced90); row[1] = b; row[2] = c;
                row[3] = (n == 3) ? 0xff : MEM(uint8_t, 0x4ced93);
            }
            DD_IAT(0x807420, dd_enddlg_t)(dlg, 1);
        } else if (id == 2) {
            DD_IAT(0x807420, dd_enddlg_t)(dlg, 0);
        } else if (id == 0x41e || id == 0x41f || id == 0x425 || id == 0x426) {
            which = (id == 0x41e) ? 0 : (id == 0x41f) ? 1 : (id == 0x425) ? 2 : 3;
            uint32_t note = wp >> 16;
            if (note == 8 || note == 10) {
                uint16_t sel = (uint16_t)DD_SEND((void *)(uintptr_t)lp, 0x147, 0, 0);   /* CB_GETCURSEL */
                if (DD_NDEV >= 4) {
                    dd_resolve(dlg, which, (uint8_t)sel, 4, 0);
                    DD_SEND((void *)(uintptr_t)lp, 0x14e, sel, 0);
                } else if (DD_NDEV == 3) {
                    if (which <= 2) {
                        dd_resolve(dlg, which, (uint8_t)sel, 3, 3);
                        DD_SEND((void *)(uintptr_t)lp, 0x14e, sel, 0);
                    }
                } else if (which <= 1) {
                    if (which == 0) {
                        MEM(uint8_t, 0x4ced91) = (uint8_t)(sel ^ 1);
                        DD_SEND(DD_ITEM(dlg, 0x41f), 0x14e, MEM(uint8_t, 0x4ced91), 0);
                    } else {
                        MEM(uint8_t, 0x4ced90) = (uint8_t)(sel ^ 1);
                        DD_SEND(DD_ITEM(dlg, 0x41e), 0x14e, MEM(uint8_t, 0x4ced90), 0);
                    }
                    DD_SEL(which) = (uint8_t)sel;
                    DD_SEND((void *)(uintptr_t)lp, 0x14e, sel, 0);
                }
            }
        }
        return 1; }
    case 0x112:
        return 1;
    default:
        return 0;
    }
}
