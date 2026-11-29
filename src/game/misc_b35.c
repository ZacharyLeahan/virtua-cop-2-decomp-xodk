/* Lane MISC batch misc-b35 (coverage-driven): player hit/penalty helpers 0x414fd0-0x415f50, boss-1 stage props 0x41f640-0x41fa20
 * (spring + rigid body state functions), the tumbling debris step 0x422ef0, the boss part animator 0x428ba0 / 0x428cd0, the reticle
 * hit test 0x429f40 and the lock-on cursor state machine 0x42dab0-0x42de60.
 *
 *  - Float code keeps the original x87 order: float stores are casts of long double expressions, every intermediate the original
 *    keeps on the FPU stack (sums, products, the 1/n in the cursor tween) stays long double.
 *  - Stack residue: 0x41fa20 never writes y of the spring vector it hands to Spring_SetState (stale slot at entry esp-8): naked entry.
 *  - Pushed `ax` / `edi` style arguments carry stale upper halves in the original; the callees read only the low 16 bits, but where
 *    the upper half is a pointer (Mat_RotZ in 0x42de60, Enemy_AttackPlayers in 0x428cd0) it is rebuilt anyway.
 */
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
#define KF(a)      (MEM(float, a))
#define PTR(a)     ((uint8_t *)(uintptr_t)(a))

#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(uintptr_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(uintptr_t)(p), (uint32_t)(uintptr_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(uintptr_t)(p), (uint32_t)(uintptr_t)(q), (uint32_t)(uintptr_t)(r))

#define Mat_PushRaw()        CALL(int, __cdecl, 0x441a90, (void))()
#define Mat_PopRaw()         CALL(int, __cdecl, 0x441a70, (void))()
#define Mat_PushUnitRaw()    CALL(int, __cdecl, 0x441ac0, (void))()
#define Mat_TransRaw(x, y, z) C3(0x441e70, x, y, z)           /* slTranslate, float bit patterns */
#define Mat_RotYRaw(a)       C1(0x441c00, (uint32_t)(a))
#define Mat_RotXRaw(a)       C1(0x441af0, (uint32_t)(a))
#define Mat_RotZRaw(a)       C1(0x441d00, (uint32_t)(a))
#define Mat_MulRaw(m)        C1(0x4418a0, m)
#define Mat_GetRaw(d)        C1(0x4417c0, d)
#define Obj_Draw(m)          C1(0x4421c0, m)                  /* R3d_DrawObject */
#define Trigger(v)           C1(0x431ee0, v)                  /* event / sound trigger */
#define Sin4050c0(a)         CALL(long double, __cdecl, 0x4050c0, (int16_t))((int16_t)(a))
#define Xform404ea0(x, y, z, o) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, o)
#define FloatToInt(f)        CALL(int32_t, __cdecl, 0x40e990, (float))(f)
#define MulFtol(a, b)        CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(a, b)   /* (int)(a * b), float bit patterns */
#define Test41b770(o)        CALL(uint8_t, __cdecl, 0x41b770, (void *))(o)
#define Test41b7a0(o)        CALL(uint8_t, __cdecl, 0x41b7a0, (void *))(o)
#define FacingFlag(o)        CALL(uint8_t, __cdecl, 0x41b030, (void *))(o)
#define Body_Add(b, p, f)    CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(b, p, f)
#define Body_Upd(o, b)       CALL(void, __cdecl, 0x404640, (void *, void *))(o, b)
#define Body_Ini(o, b, t)    CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, b, t)
#define Spr_Init(s, k, d)    CALL(void, __cdecl, 0x410820, (void *, void *, uint32_t))(s, k, d)
#define Spr_Set(s, p, v)     CALL(void, __cdecl, 0x410870, (void *, void *, void *))(s, p, v)
#define Osc_Step(s)          CALL(void, __cdecl, 0x4108b0, (void *))(s)

/* random 0..7 of the tick: (int)(rand0 * K) through __ftol (64-bit truncation), low three bits */
#define RAND8()  (((int32_t)(int64_t)((long double)KF(0x4ea200) * (long double)KF(0x44d5f8))) & 7)

/* 0x414fd0 Player_StartHitReaction(p): if flags +0x4ce has 0xc0 set: state byte 5, flag 4, callback from the state table (0x415e30),
 * +0x4a = animation byte table 0x48ad9c[+0x4d2 (signed)], then the penalty 0x415020. Returns 1, else 0. */
uint32_t __cdecl re_Player_StartHitReaction(uint8_t *p)
{
    if ((U8(p, 0x4ce) & 0xc0) == 0)
        return 0;
    U8(p, 8) = 5;
    U32(p, 0xc) |= 4;
    C1(0x415e30, p);
    U16(p, 0x4a) = MEM(uint8_t, 0x48ad9c + S8(p, 0x4d2));
    C1(0x415020, p);
    return 1;
}

/* 0x415020 Player_ApplyHitPenalty(p): the shooter's player record (bit 0x20 of +0x553: player 2 at 0x4cf204, else player 1 at 0x4cf1c0)
 * loses ammo and takes the penalty; counter 0x4d4598 = 3; +0x4fe = 0x5a. */
void __cdecl re_Player_ApplyHitPenalty(uint8_t *p)
{
    uint32_t pl = (U8(p, 0x553) & 0x20) ? 0x4cf204 : 0x4cf1c0;
    C1(0x4168c0, pl);
    C1(0x4168e0, pl);
    C0(0x42c4c0);
    U16(p, 0x4fe) = 0x5a;
}

/* 0x415da0 Actor_NextScriptStep(p): +0x4da = 0; the command list at +0x4bc is (state, anim, byte, dAngle) shorts, 0xffff ends it.
 * A step remembers its start (+0x4c0), shifts the state (+9 = old +8, +8 = new), takes the state callback, sets +0x4a, +0xd6 and
 * adds dAngle to the angles +0x12 / +0x4ea / +0x502; the cursor ends 4 shorts further. */
void __cdecl re_Actor_NextScriptStep(uint8_t *p)
{
    int16_t *c;
    int16_t d;
    U16(p, 0x4da) = 0;
    c = (int16_t *)(uintptr_t)U32(p, 0x4bc);
    if (c[0] == -1)
        return;
    U32(p, 0x4c0) = (uint32_t)(uintptr_t)c;
    U8(p, 9) = U8(p, 8);
    U8(p, 8) = (uint8_t)c[0];
    U32(p, 0x4bc) = (uint32_t)(uintptr_t)(c + 4);
    U32(p, 4) = MEM(uint32_t, 0x46d8a8 + (int8_t)c[0] * 4);
    U16(p, 0x4a) = (uint16_t)c[1];
    U8(p, 0xd6) = (uint8_t)c[2];
    d = c[3];
    U16(p, 0x12) = (uint16_t)(U16(p, 0x12) + d);
    U16(p, 0x4ea) = (uint16_t)(U16(p, 0x4ea) + d);
    U16(p, 0x502) = (uint16_t)(U16(p, 0x502) + d);
}

/* 0x415e50 Actor_CalcHopVelocity(p): +0x4f8 = (int)((sqrt(vy^2 - (y0 - y) * K1) + vy) * K2) with vy = f[+0x28], y0 = f[+0x4dc], y = f[+0x1c];
 * +0x4fc = -0x8000 / +0x4f8 while y0 + 3.1 <= f[+0x4f4] (and not greater), else the constant 0xfcf2. */
void __cdecl re_Actor_CalcHopVelocity(uint8_t *p)
{
    float v = F32(p, 0x28);
    float sq = (float)((long double)v * v - ((long double)F32(p, 0x4dc) - F32(p, 0x1c)) * KF(0x44d3d0));
    long double r = CALL(long double, __cdecl, 0x4050f0, (float))(sq);          /* Math_Sqrtf */
    U16(p, 0x4f8) = (uint16_t)FloatToInt((float)((r + v) * KF(0x44d3d4)));
    if (!((long double)F32(p, 0x4dc) + KF(0x44d3bc) > (long double)F32(p, 0x4f4)))
        U16(p, 0x4fc) = (uint16_t)((int32_t)-0x8000 / (int32_t)S16(p, 0x4f8));
    else
        U16(p, 0x4fc) = 0xfcf2;
}

/* 0x415ef0 Actor_IntegrateHop(p): velocity += accel (+0x30/+0x34 - K gravity/+0x38) into +0x24/+0x28/+0x2c, position +0x18/+0x1c/+0x20 += velocity,
 * yaw +0x10 += s16 +0x4fc. The gravity term stays unrounded until the sum with +0x28 is stored. */
void __cdecl re_Actor_IntegrateHop(uint8_t *p)
{
    float a = (float)((long double)F32(p, 0x30) + F32(p, 0x24));
    float c = (float)((long double)F32(p, 0x38) + F32(p, 0x2c));
    float b = (float)(((long double)F32(p, 0x34) - KF(0x44d3d8)) + F32(p, 0x28));
    F32(p, 0x24) = a;
    F32(p, 0x2c) = c;
    F32(p, 0x28) = b;
    {
        float x = (float)((long double)F32(p, 0x24) + F32(p, 0x18));
        float y = (float)((long double)F32(p, 0x28) + F32(p, 0x1c));
        float z = (float)((long double)F32(p, 0x2c) + F32(p, 0x20));
        F32(p, 0x18) = x;
        F32(p, 0x1c) = y;
        F32(p, 0x20) = z;
    }
    U16(p, 0x10) = (uint16_t)(U16(p, 0x10) + U16(p, 0x4fc));
}

/* 0x415f50 Player_DrawAttached(p): when +0x500 names a player record (0x4dd160 + n * 0x858): push a unit matrix, translate to its
 * position (+0x8c..), rotate Y by +0x27a (type 0x12: Z by +0x27c and lift 0.5; else X by +0x278 and Z by +0x27c), translate by
 * +0x504.., rotate Y by +0x502, store the matrix at +0x598 and the origin at +0x18/+0x1c/+0x20, pop; +0x12 = +0x27a + +0x502. */
void __cdecl re_Player_DrawAttached(uint8_t *p)
{
    uint8_t *q;
    if (U8(p, 0x500) == 0xff)
        return;
    q = PTR(0x4dd160 + (uint32_t)U8(p, 0x500) * 0x858);
    Mat_PushUnitRaw();
    Mat_TransRaw(U32(q, 0x8c), U32(q, 0x90), U32(q, 0x94));
    if (U8(q, 5) == 0x12) {
        Mat_RotYRaw(U16(q, 0x27a));
        Mat_RotZRaw(U16(q, 0x27c));
        Mat_TransRaw(0, 0x3f000000, 0);
    } else {
        Mat_RotYRaw(U16(q, 0x27a));
        Mat_RotXRaw(U16(q, 0x278));
        Mat_RotZRaw(U16(q, 0x27c));
    }
    Mat_TransRaw(U32(p, 0x504), U32(p, 0x508), U32(p, 0x50c));
    Mat_RotYRaw(U16(p, 0x502));
    Mat_GetRaw(p + 0x598);
    C3(0x40e9b0, p + 0x18, p + 0x1c, p + 0x20);
    Mat_PopRaw();
    U16(p, 0x12) = (uint16_t)(U16(q, 0x27a) + U16(p, 0x502));
}

/* 0x41f640 StageObj_Init41f640(p): spring at +0x730 with stiffness (60, 70, 80) damping 0.8, state function 0x41f5a0, run it once. */
void __cdecl re_StageObj_Init41f640(uint8_t *p)
{
    uint32_t k[3];
    k[0] = 0x42700000;
    k[1] = 0x428c0000;
    k[2] = 0x42a00000;
    Spr_Init(p + 0x730, k, 0x3f4ccccd);
    U32(p, 0x38) = 0x41f5a0;
    C1(0x41f5a0, p);
}

/* 0x41f690 StageObj_State41f690(p): when the asset is ready (0x41b770) a random kick on the body at +0x730 and the trigger 0x41bfa0
 * (flag 0x80000000). Body update; with the flag set a 0x5a-tick timer (+9) toggles +0x18 after tick 0x3c and clears flag 0x80 at the end.
 * Then facing flag and draw. */
void __cdecl re_StageObj_State41f690(uint8_t *p)
{
    uint8_t *b = p + 0x730;
    uint8_t ready = Test41b770(p);
    uint32_t fl;
    if (ready) {
        int r = RAND8();
        Body_Add(b, p + 0x814, b + r * 12 + 0x84);
        C0(0x41bfa0);
        U32(p, 0) |= 0x80000000u;
    }
    Body_Upd(p, b);
    fl = U32(p, 0);
    if (fl & 0x80000000u) {
        uint8_t t = U8(p, 9);
        if (t > 0x3c)
            U32(p, 0x18) = t & 1;
        U8(p, 9) = (uint8_t)(t + 1);
        if (t > 0x5a)
            U32(p, 0) = fl & 0xffffff7fu;
    }
    FacingFlag(p);
    C2(0x41bc40, p, b);
}

/* 0x41f730 StageObj_Init41f730(p): body at +0x730 from parameter block 0x46ae70, state function 0x41f690. */
void __cdecl re_StageObj_Init41f730(uint8_t *p)
{
    Body_Ini(p, p + 0x730, 0x46ae70);
    U32(p, 0x38) = 0x41f690;
}

/* common tail of 0x41f7d0 / 0x41fa20: rec = spring/oscillator record */
/* 0x41f7d0 StageObj_State41f7d0(p): spring record 0x4dd070 + slot * 0x48. Asset ready (0x41b7a0): +0x12 == 0 a random body kick + trigger
 * 0x41bfa0, else the spring is set from the random vector (r * K1 - K2). Oscillator step, six angles +0x284..+0x28e from the record
 * (x 0x18 / y 0x1c / z 0x20 times 10430.38), body update, facing flag, draw (model if +0x18 & 1, parts 2.., shadow). */
void __cdecl re_StageObj_State41f7d0(uint8_t *p)
{
    uint8_t *b = p + 0x730;
    uint8_t *rec = PTR(0x4dd070 + (int)S8(p, 7) * 0x48);
    uint8_t bl;
    if (Test41b7a0(p)) {
        if (U8(p, 0x12) == 0) {
            int r = RAND8();
            Body_Add(b, p + 0x814, b + r * 12 + 0x84);
            C0(0x41bfa0);
        } else {
            float v[3];
            v[0] = (float)((long double)KF(0x4ea200) * KF(0x44d5e0) - KF(0x44d648));
            v[1] = (float)((long double)KF(0x4ea204) * KF(0x44d5e0) - KF(0x44d648));
            v[2] = (float)((long double)KF(0x4ea208) * KF(0x44d5e0) - KF(0x44d648));
            Spr_Set(rec, rec + 0x18, v);
        }
    }
    Osc_Step(rec);
    U16(p, 0x286) = (uint16_t)MulFtol(U32(rec, 0x1c), 0x4622f983);
    U16(p, 0x288) = (uint16_t)MulFtol(U32(rec, 0x20), 0x4622f983);
    U16(p, 0x284) = (uint16_t)MulFtol(U32(rec, 0x18), 0x4622f983);
    U16(p, 0x28c) = (uint16_t)MulFtol(U32(rec, 0x1c), 0x4622f983);
    U16(p, 0x28e) = (uint16_t)MulFtol(U32(rec, 0x20), 0x4622f983);
    U16(p, 0x28a) = (uint16_t)MulFtol(U32(rec, 0x18), 0x4622f983);
    Body_Upd(p, b);
    bl = FacingFlag(p);
    Mat_PushRaw();
    Mat_TransRaw(U32(p, 0x8c), U32(p, 0x90), U32(p, 0x94));
    Mat_MulRaw(b);
    Mat_GetRaw(p + 0x370);
    if (bl == 0) {
        if (U32(p, 0x18) & 1)
            Obj_Draw(U32(p, 0x3c));
        C3(0x41bab0, p, 2, U8(p, 6));
    }
    Mat_PopRaw();
    if (bl == 0)
        C3(0x41bd40, p, b, 1);
}

/* 0x41fa20 StageObj_State41fa20(p): like 0x41f7d0 with the spring record 0x4dcde0 + slot * 0x48: on 0x41b770 the spring is kicked from
 * (r0 - K, stale y, r2 - K), a body kick and the trigger 0xa0112bff. Oscillator, body update, facing flag; the model is drawn when flag
 * 0x40 is clear and +0x18 & 1. Angles from the record: Z (+0x20) -> +0x27c, X (+0x18) -> +0x278. `stale` is the unwritten y slot. */
#ifdef VC2_WASM /* (native: disabled, DIVERGES on proving-ground-f2 t5290 (bisected; body rot[4] low mantissa): the original frame is stack residue seen by the Body_* callees; verbatim naked port below (fix-b5); wasm has no stack residue, so this C version is used there) */
__attribute__((used)) void __cdecl b35_State41fa20(uint8_t *p, uint32_t stale)
{
    uint8_t *b = p + 0x730;
    uint8_t *rec = PTR(0x4dcde0 + (int)S8(p, 7) * 0x48);
    uint8_t bl;
    int32_t a;
    if (Test41b770(p)) {
        float x = (float)((long double)KF(0x4ea200) - KF(0x44d5f0));
        float z = (float)((long double)KF(0x4ea208) - KF(0x44d5f0));
        uint32_t v[3];
        int r;
        memcpy(&v[0], &x, 4);
        v[1] = stale;
        memcpy(&v[2], &z, 4);
        Spr_Set(rec, rec + 0x18, v);
        r = RAND8();
        Body_Add(b, p + 0xe4 + 0x730, b + r * 12 + 0x84);
        Trigger(0xa0112bff);
    }
    Body_Upd(p, b);
    Osc_Step(rec);
    FacingFlag(p);
    bl = (!(U32(p, 0) & 0x40) && (U32(p, 0x18) & 1)) ? 1 : 0;
    Mat_PushRaw();
    Mat_TransRaw(U32(p, 0x8c), U32(p, 0x90), U32(p, 0x94));
    Mat_MulRaw(b);
    Mat_GetRaw(p + 0x370);
    a = MulFtol(U32(rec, 0x20), 0x4622f983);
    U16(p, 0x27c) = (uint16_t)a;
    Mat_RotZRaw(a);
    a = MulFtol(U32(rec, 0x18), 0x4622f983);
    U16(p, 0x278) = (uint16_t)a;
    Mat_RotXRaw(a);
    if (bl)
        Obj_Draw(U32(p, 0x3c));
    Mat_PopRaw();
    if (bl)
        C3(0x41bd40, p, b, 1);
}
#ifdef VC2_WASM
void __cdecl re_StageObj_State41fa20(uint8_t *p)
{
    b35_State41fa20(p, 0);
}
#else
__attribute__((naked)) void __cdecl re_StageObj_State41fa20(uint8_t *p)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _b35_State41fa20\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif
#endif

/* absolute call targets in the EXE (indirect calls keep every register untouched) */
#ifndef VC2_WASM
__asm__(".data\n\t"
    ".align 4\n\ts41_4041b0: .long 0x4041b0\n\t"
    ".align 4\n\ts41_404640: .long 0x404640\n\t"
    ".align 4\n\ts41_40e9a0: .long 0x40e9a0\n\t"
    ".align 4\n\ts41_410870: .long 0x410870\n\t"
    ".align 4\n\ts41_4108b0: .long 0x4108b0\n\t"
    ".align 4\n\ts41_41b030: .long 0x41b030\n\t"
    ".align 4\n\ts41_41b770: .long 0x41b770\n\t"
    ".align 4\n\ts41_41bd40: .long 0x41bd40\n\t"
    ".align 4\n\ts41_431ee0: .long 0x431ee0\n\t"
    ".align 4\n\ts41_4417c0: .long 0x4417c0\n\t"
    ".align 4\n\ts41_4418a0: .long 0x4418a0\n\t"
    ".align 4\n\ts41_441a70: .long 0x441a70\n\t"
    ".align 4\n\ts41_441a90: .long 0x441a90\n\t"
    ".align 4\n\ts41_441af0: .long 0x441af0\n\t"
    ".align 4\n\ts41_441d00: .long 0x441d00\n\t"
    ".align 4\n\ts41_441e70: .long 0x441e70\n\t"
    ".align 4\n\ts41_4421c0: .long 0x4421c0\n\t"
    ".align 4\n\ts41_448808: .long 0x448808\n\t"
    ".text\n\t");
#endif

/* verbatim port of the original at 0x0041fa20 */
#ifndef VC2_WASM
__attribute__((naked)) void re_StageObj_State41fa20(void)
{
    __asm__ volatile(
        "sub    $0xc,%esp\n\t"
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "mov    0x18(%esp),%esi\n\t"
        "push   %edi\n\t"
        "movsbl 0x7(%esi),%eax\n\t"
        "shl    $0x3,%eax\n\t"
        "push   %ebp\n\t"
        "lea    0x730(%esi),%edi\n\t"
        "push   %esi\n\t"
        "lea    0x4dcde0(%eax,%eax,8),%ebp\n\t"
        "call *s41_41b770\n\t"
        "movl $0x41fa45,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "test   %al,%al\n\t"
        "je .L41fabd\n\t"
        "flds   0x4ea200\n\t"
        "fsubs  0x44d5f0\n\t"
        "flds   0x4ea208\n\t"
        "fsubs  0x44d5f0\n\t"
        "fxch   %st(1)\n\t"
        "fstps  0x10(%esp)\n\t"
        "fstps  0x18(%esp)\n\t"
        "lea    0x10(%esp),%eax\n\t"
        "lea    0x18(%ebp),%ecx\n\t"
        "push   %eax\n\t"
        "push   %ecx\n\t"
        "push   %ebp\n\t"
        "call *s41_410870\n\t"
        "movl $0x41fa7d,-4(%esp)\n\t"
        "flds   0x4ea200\n\t"
        "fmuls  0x44d5f8\n\t"
        "add    $0xc,%esp\n\t"
        "call *s41_448808\n\t"
        "movl $0x41fa91,-4(%esp)\n\t"
        "and    $0x7,%eax\n\t"
        "lea    (%eax,%eax,2),%ecx\n\t"
        "lea    (%edi,%ecx,4),%eax\n\t"
        "lea    0xe4(%edi),%ecx\n\t"
        "add    $0x84,%eax\n\t"
        "push   %eax\n\t"
        "push   %ecx\n\t"
        "push   %edi\n\t"
        "call *s41_4041b0\n\t"
        "movl $0x41faad,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0xa0112bff\n\t"
        "call *s41_431ee0\n\t"
        "movl $0x41faba,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L41fabd:\n\tpush   %edi\n\t"
        "push   %esi\n\t"
        "call *s41_404640\n\t"
        "movl $0x41fac4,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %ebp\n\t"
        "call *s41_4108b0\n\t"
        "movl $0x41facd,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   %esi\n\t"
        "call *s41_41b030\n\t"
        "movl $0x41fad6,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    (%esi),%eax\n\t"
        "test   $0x40,%al\n\t"
        "jne .L41fae8\n\t"
        "mov    0x18(%esi),%eax\n\t"
        "mov    $0x1,%bl\n\t"
        "test   $0x1,%al\n\t"
        "jne .L41faea\n\t"
        ".L41fae8:\n\txor    %bl,%bl\n\t"
        ".L41faea:\n\tcall *s41_441a90\n\t"
        "movl $0x41faef,-4(%esp)\n\t"
        "mov    0x94(%esi),%eax\n\t"
        "mov    0x90(%esi),%ecx\n\t"
        "push   %eax\n\t"
        "mov    0x8c(%esi),%edx\n\t"
        "push   %ecx\n\t"
        "push   %edx\n\t"
        "call *s41_441e70\n\t"
        "movl $0x41fb09,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   %edi\n\t"
        "call *s41_4418a0\n\t"
        "movl $0x41fb12,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "lea    0x370(%esi),%ecx\n\t"
        "push   %ecx\n\t"
        "call *s41_4417c0\n\t"
        "movl $0x41fb21,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    0x20(%ebp),%ecx\n\t"
        "push   $0x4622f983\n\t"
        "push   %ecx\n\t"
        "call *s41_40e9a0\n\t"
        "movl $0x41fb32,-4(%esp)\n\t"
        "mov    %ax,0x27c(%esi)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %eax\n\t"
        "call *s41_441d00\n\t"
        "movl $0x41fb42,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    0x18(%ebp),%ecx\n\t"
        "push   $0x4622f983\n\t"
        "push   %ecx\n\t"
        "call *s41_40e9a0\n\t"
        "movl $0x41fb53,-4(%esp)\n\t"
        "mov    %ax,0x278(%esi)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %eax\n\t"
        "call *s41_441af0\n\t"
        "movl $0x41fb63,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "test   %bl,%bl\n\t"
        "je .L41fb76\n\t"
        "mov    0x3c(%esi),%eax\n\t"
        "push   %eax\n\t"
        "call *s41_4421c0\n\t"
        "movl $0x41fb73,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L41fb76:\n\tcall *s41_441a70\n\t"
        "movl $0x41fb7b,-4(%esp)\n\t"
        "test   %bl,%bl\n\t"
        "je .L41fb8b\n\t"
        "push   $0x1\n\t"
        "push   %edi\n\t"
        "push   %esi\n\t"
        "call *s41_41bd40\n\t"
        "movl $0x41fb88,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        ".L41fb8b:\n\tpop    %ebp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "add    $0xc,%esp\n\t"
        "ret\n\t"
    );
}
#endif

/* 0x422ef0 Actor_StepTumble(p, e): run the per-kind callback (table 0x476718[*(e+4)]), add the spin rates +0x368.. into +0x2f0.. and
 * the angles +0x278.., build the rotation matrix and take its Y/Z/-X axes (A, B, C); velocity: y = e.s * A.y (+0x270 = vertical accel),
 * x/z = e.s * A.{x,z} + (e.s + K) * (sin(ang x) * B + sin(ang z) * C). Flag 0x10 zeroes x/z and sets the accel to a constant. Drag by the
 * stage's constant (stage word 0/1: -0.00135, 2: -1.35 * 0.001) on +0x17c / +0x184, then velocity (+0x17c..) and position (+0x8c..)
 * integrate; the x / z accelerations are kept at +0x26c / +0x274. */
void __cdecl re_Actor_StepTumble(uint8_t *p, uint8_t *e)
{
    float A[3], B[3], C[3];
    float fx, fz;
    long double s1, s2;
    int16_t stage;
    float e2c;
    {
        uint32_t k = U32(PTR(U32(e, 4)), 0);
        CALL(void, __cdecl, MEM(uint32_t, 0x476718 + k * 4), (uint8_t *, uint8_t *))(p, e);
    }
    {
        uint16_t ax = (uint16_t)(U16(p, 0x368) + U16(p, 0x2f0));
        uint16_t dx = (uint16_t)(U16(p, 0x36a) + U16(p, 0x2f2));
        uint16_t cx = (uint16_t)(U16(p, 0x36c) + U16(p, 0x2f4));
        U16(p, 0x2f0) = ax;
        U16(p, 0x2f2) = dx;
        U16(p, 0x2f4) = cx;
        U16(p, 0x278) = (uint16_t)(U16(p, 0x278) + ax);
        U16(p, 0x27a) = (uint16_t)(U16(p, 0x27a) + dx);
        U16(p, 0x27c) = (uint16_t)(U16(p, 0x27c) + cx);
    }
    Mat_PushUnitRaw();
    Mat_RotYRaw(U16(p, 0x27a));
    Mat_RotXRaw(U16(p, 0x278));
    Mat_RotZRaw(U16(p, 0x27c));
    Xform404ea0(0, 0x3f800000, 0, A);
    Xform404ea0(0, 0, 0x3f800000, B);
    Xform404ea0(0xbf800000, 0, 0, C);
    Mat_PopRaw();
    e2c = F32(e, 0x2c);
    fx = (float)((long double)e2c * A[0]);
    F32(p, 0x270) = (float)((long double)e2c * A[1]);
    fz = (float)((long double)e2c * A[2]);
    s1 = Sin4050c0(U16(p, 0x278)) * ((long double)F32(e, 0x2c) + KF(0x44d6e4));
    fx = (float)((long double)B[0] * s1 + fx);
    fz = (float)(s1 * B[2] + fz);
    s2 = Sin4050c0(U16(p, 0x27c)) * ((long double)F32(e, 0x2c) + KF(0x44d6e4));
    fx = (float)((long double)C[0] * s2 + fx);
    fz = (float)(s2 * C[2] + fz);
    if (U8(e, 0) & 0x10) {
        fz = 0.0f;
        fx = 0.0f;
        U32(p, 0x270) = 0xbb32674f;
    }
    stage = S16(PTR(MEM(uint32_t, 0x4cf164)), 0x18);
    if (stage == 0 || stage == 1) {
        fx = (float)((long double)F32(p, 0x17c) * KF(0x44d6ec) + fx);
        fz = (float)((long double)F32(p, 0x184) * KF(0x44d6ec) + fz);
    } else if (stage == 2) {
        fx = (float)(((long double)F32(p, 0x17c) * KF(0x44d6f0)) * KF(0x44d6f4) + fx);
        fz = (float)(((long double)F32(p, 0x184) * KF(0x44d6f0)) * KF(0x44d6f4) + fz);
    }
    {
        float vx = (float)((long double)F32(p, 0x17c) + fx);
        float vy = (float)((long double)F32(p, 0x180) + F32(p, 0x270));
        float vz = (float)((long double)F32(p, 0x184) + fz);
        F32(p, 0x17c) = vx;
        F32(p, 0x180) = vy;
        F32(p, 0x184) = vz;
    }
    {
        float px = (float)((long double)F32(p, 0x17c) + F32(p, 0x8c));
        float py = (float)((long double)F32(p, 0x180) + F32(p, 0x90));
        float pz = (float)((long double)F32(p, 0x184) + F32(p, 0x94));
        F32(p, 0x8c) = px;
        F32(p, 0x90) = py;
        F32(p, 0x94) = pz;
    }
    memcpy((uint8_t *)p + 0x26c, &fx, 4);
    memcpy((uint8_t *)p + 0x274, &fz, 4);
}

/* 0x428ba0 Boss_StepParts(p): run the state function at +0x784, 0x429020, 0x429080, then both part animators (0x428cd0) for parts 0 and 1;
 * +0x77e (word, = work +0x4e) counts up. */
void __cdecl re_Boss_StepParts(uint8_t *p)
{
    C1(U32(p, 0x784), p);
    C1(0x429020, p);
    C1(0x429080, p);
    C2(0x428cd0, p, 0);
    C2(0x428cd0, p, 1);
    U16(p, 0x77e) = (uint16_t)(U16(p, 0x77e) + 1);
}

/* 0x428cd0 Boss_StepPartAnim(p, part): animator for hit-reaction `part` (0/1). Tables: 0x486838[part] = three actor-angle indices (bytes),
 * 0x48683c[part] = three mask words tested against p+0x788. Work block w = p + 0x730: w[0x44+part] = frame counter, w[0x46+part] = kind
 * (1: delta table 0x4867e0 by counter band 0x20/0x40/0x60; 2: table 0x4867f8, bands 0x20/0x28/0x38, a shot at counter 0x28; 3: unwind
 * the deltas 16 frames). Bands >= 3 end the animation (clear, mask bit 0x48ab7c, trigger 0xa01909ff). A band < 3 adds the three
 * deltas to the unmasked angles at p + 0x278 + idx * 6 and, once, starts the 0xa01908ff trigger. */
void __cdecl re_Boss_StepPartAnim(uint8_t *p, uint32_t partArg)
{
    int idx = (int8_t)partArg;
    uint8_t *w = p + 0x730;
    uint8_t *angIdx;
    uint32_t *masks;
    uint8_t kind, cnt;
    int32_t v;
    int sel;
    int16_t *tbl;
    masks = (uint32_t *)(uintptr_t)MEM(uint32_t, 0x48683c + idx * 8);
    if (*masks & U32(p, 0x788))
        return;
    kind = w[idx + 0x46];
    if (kind == 0)
        return;
    cnt = w[idx + 0x44];
    v = (int8_t)cnt;
    angIdx = PTR(MEM(uint32_t, 0x486838 + idx * 8));
    if (kind == 1) {
        sel = v < 0x20 ? 0 : (v < 0x40 ? 1 : 2 + (v >= 0x60));
        tbl = (int16_t *)(uintptr_t)(0x4867e0 + sel * 6);
    } else if (kind == 2) {
        sel = v < 0x20 ? 0 : (v < 0x28 ? 1 : 2 + (v >= 0x38));
        if (v == 0x28) {
            MEM(uint8_t, 0x52c0c6) = 3;
            C2(0x416680, 0x52bbe0, ((uint32_t)(uintptr_t)masks & 0xffffff00u) | MEM(uint8_t, 0x486848 + idx));
            Trigger(0xa0112cff);
        }
        tbl = (int16_t *)(uintptr_t)(0x4867f8 + sel * 6);
    } else if (kind == 3) {
        int n;
        w[idx + 0x44] = (uint8_t)(cnt + 1);
        for (n = 0; n < 3; n++) {
            int c = (int8_t)angIdx[n];
            U16(p, 0x278 + c * 6) = (uint16_t)(U16(p, 0x278 + c * 6) - U16(p, 0x2f0 + c * 6));
        }
        if (w[idx + 0x44] == 0x10) {
            w[idx + 0x46] = 0;
            w[idx + 0x44] = 0;
            MEM(uint8_t, 0x48ab7c) &= (uint8_t)~(uint8_t)(1u << (partArg & 31));
        }
        return;
    } else {
        return;     /* kind > 3 reads an unwritten stack slot in the original; never seen */
    }
    if (sel < 3) {
        int n;
        w[idx + 0x44]++;
        for (n = 0; n < 3; n++) {
            if ((masks[n] & U32(p, 0x788)) == 0) {
                int c = (int8_t)angIdx[n];
                U16(p, 0x278 + c * 6) = (uint16_t)(U16(p, 0x278 + c * 6) + tbl[n]);
            }
        }
        if (!(U8(p, 0x77b) & 2)) {
            U8(p, 0x77b) |= 2;
            Trigger(0xa01908ff);
        }
    } else {
        w[idx + 0x44] = 0;
        w[idx + 0x46] = 0;
        MEM(uint8_t, 0x48ab7c) &= (uint8_t)~(uint8_t)(1u << (partArg & 31));
        Trigger(0xa01909ff);
        U8(p, 0x77b) &= 0xfd;
    }
}

/* 0x429f40 Reticle_HitTest(rec, w, h): 0 when rec+2 is zero. Otherwise the four corners (+-w/2, +-h/2) are transformed by the current
 * matrix and projected (screen scale 0x4cf260 / z, then x/y * 0x4622f983 via 0x40e9a0); with the point (rec+0x14, rec+0x16) the
 * edge classifier 0x429e60 must report the point on the inner side of both opposite edge pairs (bits 3 and 0xc). */
uint8_t __cdecl re_Reticle_HitTest(uint8_t *rec, float w, float h)
{
    float hw, hh, nx, ny;
    float out[3];
    int32_t P[4][2];       /* P0 (-,-), P1 (+,-), P2 (-,+), P3 (+,+) */
    int32_t px, py;
    uint8_t b1, b2;
    int i;
    static const int sx[4] = {-1, 1, -1, 1};
    static const int sy[4] = {-1, -1, 1, 1};
    if (U8(rec, 2) == 0)
        return 0;
    hw = (float)((long double)w * KF(0x44d840));
    hh = (float)((long double)h * KF(0x44d840));
    ny = -hh;
    nx = -hw;
    for (i = 0; i < 4; i++) {
        float q;
        uint32_t xb, yb;
        float xv = sx[i] < 0 ? nx : hw;
        float yv = sy[i] < 0 ? ny : hh;
        memcpy(&xb, &xv, 4);
        memcpy(&yb, &yv, 4);
        Xform404ea0(xb, yb, 0, out);
        q = (float)((long double)KF(0x4cf260) / (long double)out[2]);
        {
            uint32_t ob, qb;
            memcpy(&ob, &out[0], 4);
            memcpy(&qb, &q, 4);
            P[i][0] = MulFtol(ob, qb);
            memcpy(&ob, &out[1], 4);
            P[i][1] = MulFtol(ob, qb);
        }
    }
    px = S16(rec, 0x14);
    py = S16(rec, 0x16);
#define EDGE(a, b) CALL(uint8_t, __cdecl, 0x429e60, (int32_t *, int32_t *, int32_t, int32_t))(a, b, px, py)
    b1 = EDGE(P[0], P[2]);
    b2 = EDGE(P[1], P[3]);
    if (((b1 | b2) & 3) != 3)
        return 0;
    b1 = EDGE(P[0], P[1]);
    b2 = EDGE(P[2], P[3]);
    if (((b1 | b2) & 0xc) != 0xc)
        return 0;
#undef EDGE
    return 1;
}

/* 0x42dab0 Cursors_InitAll(): run 0x42dac0, return 0. */
uint32_t __cdecl re_Cursors_InitAll(void)
{
    C0(0x42dac0);
    return 0;
}

/* 0x42dac0 Cursors_Init(): two players x two cursor records of 0x38 bytes at 0x4d42d0 (+0x70 per player): +0 = player, +1 = state 3,
 * +0x2c = -100, +0x30 = link to the player's previous record (0 for the first). */
void __cdecl re_Cursors_Init(void)
{
    int pl, k;
    for (pl = 0; pl < 2; pl++) {
        uint8_t *r = PTR(0x4d42d0 + pl * 0x70);
        uint32_t prev = 0;
        for (k = 0; k < 2; k++) {
            r[0] = (uint8_t)pl;
            r[1] = 3;
            U32(r, 0x2c) = 0xffffff9c;
            U32(r, 0x30) = prev;
            prev = (uint32_t)(uintptr_t)r;
            r += 0x38;
        }
    }
}

/* 0x42db10 Cursors_UpdateAll(): not while the stage record (0x4cf164) has +0xe set or stage word +0x18 == 7; with +5 clear
 * the cursors just step (0x42e330), else cursor update for both players (0x42db60). */
uint32_t __cdecl re_Cursors_UpdateAll(void)
{
    uint8_t *g = PTR(MEM(uint32_t, 0x4cf164));
    int i;
    if (g[0xe] != 0)
        return 0;
    g = PTR(MEM(uint32_t, 0x4cf164));
    if (S16(g, 0x18) == 7)
        return 0;
    g = PTR(MEM(uint32_t, 0x4cf164));
    if (g[5] == 0) {
        C0(0x42e330);
        return 0;
    }
    for (i = 0; i < 2; i++)
        C1(0x42db60, i);
    return 0;
}

/* Lock-on cursor state machine, per player (rec = 0x4d42d0 + idx * 0x70, two records of 0x38; state at +1: 3 idle, 4 tween to the target, 5 locked).
 * `act` is the linked actor (0x4cf132[idx], -1 = none); `flag` = the actor differs from the record's remembered one. */
void __cdecl re_Cursor_UpdatePlayer(uint32_t idxArg)
{
    int iVar6 = (int16_t)idxArg;
    uint8_t *rec = PTR(0x4d42d0 + iVar6 * 0x70);
    uint8_t *act = 0;
    uint8_t *r;
    int flag = 0;
    int8_t link = (int8_t)MEM(uint8_t, 0x4cf132 + iVar6);
    int n;
    if (link != -1) {
        act = PTR(0x52bbe0 + (int)link * 0x5d0);
        if ((U8(act, 0x4ce) & 7) == 7)
            return;
        if (S8(rec, 3) != -1 && link != S8(rec, 3))
            flag = 1;
    }
    r = rec;
    for (n = 2; n != 0; n--, r += 0x38) {
        U8(r, 3) = (uint8_t)link;
        if (link == -1) {
            U8(r, 1) = 3;
            continue;
        }
        switch ((int8_t)U8(r, 1)) {
        case 3:
            if (U32(r, 0x30) == 0) {
                if (MEM(uint8_t, 0x4db8b0) == 1 && (int)(int8_t)MEM(uint8_t, 0x4cf131) - 1 >= iVar6 && U8(act, 0x550) == 1) {
                    C1(0x42e140, r);
                    C1(0x42e0f0, r);
                    C2(0x42e170, r, act);
                    U16(r, 4) = 0;
                    U8(r, 1) = 4;
                    U32(r, 0x2c) = MEM(uint32_t, 0x4dcdb4);
                }
            } else if ((int32_t)(U32(PTR(U32(r, 0x30)), 0x2c) - MEM(uint32_t, 0x4dcdb4)) == -3) {
                C1(0x42e140, r);
                C1(0x42e0f0, r);
                C2(0x42e170, r, act);
                U16(r, 4) = 0;
                U8(r, 1) = 4;
                U32(r, 0x2c) = MEM(uint32_t, 0x4dcdb4);
            }
            break;
        case 4:
            if (MEM(uint8_t, 0x4db8b0) == 8) {
                U8(r, 1) = 3;
            } else if (flag) {
                C1(0x42e140, r);
                C2(0x42e170, r, act);
                U16(r, 4) = 0;
                if (U32(r, 0x30) != 0)
                    C1(0x42e0f0, r);
            } else {
                int16_t pos, len;
                C1(0x42e120, r);
                pos = S16(r, 4);
                len = S16(r, 6);
                if (pos >= len) {
                    U8(r, 1) = 5;
                    U16(r, 4) = 0;
                } else {
                    long double f = (long double)KF(0x44d91c) / (long double)(int32_t)(len - pos);
                    F32(r, 8) = (float)(((long double)F32(r, 0x14) - F32(r, 8)) * f + F32(r, 8));
                    F32(r, 0xc) = (float)(((long double)F32(r, 0x18) - F32(r, 0xc)) * f + F32(r, 0xc));
                    F32(r, 0x10) = (float)(((long double)F32(r, 0x1c) - F32(r, 0x10)) * f + F32(r, 0x10));
                    U16(r, 4) = (uint16_t)(U16(r, 4) + 1);
                }
            }
            break;
        case 5:
            if (U32(r, 0x30) != 0) {
                U8(r, 1) = 3;
            } else if (!flag) {
                int16_t t;
                C1(0x42e120, r);
                U32(r, 8) = U32(r, 0x14);
                U32(r, 0xc) = U32(r, 0x18);
                U32(r, 0x10) = U32(r, 0x1c);
                if (U32(act, 0xc) & 0x1e) {
                    t = (int16_t)(S16(r, 4) + 1);
                    U16(r, 4) = (uint16_t)t;
                    if (t >= 10)
                        U8(r, 1) = 3;
                }
            } else {
                C1(0x42e140, r);
                C2(0x42e170, r, act);
                U8(r, 1) = 4;
                U32(r, 0x2c) = MEM(uint32_t, 0x4dcdb4);
                U16(r, 4) = 0;
            }
            break;
        default:
            break;
        }
        C1(0x42de60, r);
    }
    if (link != -1 && (U8(act, 0x4ce) & 0xc0) == 0 && MEM(uint8_t, 0x4db8b0) == 1 &&
        (int)(int8_t)MEM(uint8_t, 0x4cf131) - 1 >= iVar6 && U8(rec, 1) != 0 && (U32(act, 0xc) & 0xf) == 0)
        C1(0x42e190, rec);
}

/* 0x42de60 Cursor_Draw(r): draw one cursor record (not when idle, or its actor is dead). The model index 0..10 comes from the ratio of the
 * words 0x4db8ce / 0x4db8cc (a float-bit ladder, as in 0x42e4a0), or 0 while the actor is mid-animation, or 6 / 10 by tick parity in camera
 * mode 2. Two draws (scaled), then the two halves counter-rotated by ratio * 16384 around Z, or the single model 0x48ab50[idx] when the
 * object at 0x786aa0 has +7 set. */
void __cdecl re_Cursor_Draw(uint8_t *r)
{
    float ratio = 1.0f;
    uint8_t *act;
    int idx;
    if (U8(r, 1) == 3)
        return;
    act = PTR(0x52bbe0 + (int)S8(r, 3) * 0x5d0);
    if (U8(act, 0x4ce) & 0xc0)
        return;
#ifdef VC2_PORT
    { extern int r_quad_tag; r_quad_tag = 3 + (int)((((uintptr_t)r - 0x4d42d0) / 0x38) & 3); }   /* port: lock-on ring quads carry tag 3 + record
                                                       * (render.h): the web Modern HUD hides them and draws its own ring there; VC2_DUMP_NOHUD */
#endif
    Mat_PushRaw();
    Mat_TransRaw(U32(r, 8), U32(r, 0xc), U32(r, 0x10));
    C3(0x40ea40, 0xc3200000, 0xc3200000, 0x43200000);
    if (!(U8(act, 0x4ce) & 0x38) && (U32(act, 0xc) & 0x1f)) {
        idx = 0;
        ratio = (float)((long double)(int32_t)MEM(int16_t, 0x4db8ce) / (long double)(int32_t)MEM(int16_t, 0x4db8cc));
    } else if (MEM(uint8_t, 0x4db8b0) == 2) {
        idx = (MEM(uint32_t, 0x4dcdb4) & 1) == 0 ? 6 : 10;
    } else {
        long double q = (long double)(int32_t)MEM(int16_t, 0x4db8ce) / (long double)(int32_t)MEM(int16_t, 0x4db8cc);
        int32_t bits;
        ratio = (float)q;
        memcpy(&bits, &ratio, 4);
        if (!(q >= (long double)KF(0x44d928))) idx = 0;
        else if (bits < 0x3e19999a) idx = 1;
        else if (bits < 0x3e800000) idx = 2;
        else if (bits < 0x3eb33333) idx = 3;
        else if (bits < 0x3ee66666) idx = 4;
        else if (bits < 0x3f0ccccd) idx = 5;
        else if (bits < 0x3f266666) idx = 6;
        else if (bits < 0x3f400000) idx = 7;
        else if (bits < 0x3f59999a) idx = 8;
        else idx = bits < 0x3f733333 ? 9 : 10;
    }
#ifdef VC2_PORT
    { extern float r_ring_t[4]; r_ring_t[(((uintptr_t)r - 0x4d42d0) / 0x38) & 3] = ratio; }
#endif
    if (U8(PTR(MEM(uint32_t, 0x786aa0)), 7) == 0) {
        uint32_t *tb = (uint32_t *)(uintptr_t)(0x48aaa0 + idx * 16);
        uint32_t e, e2;
        Obj_Draw(tb[0]);
        Obj_Draw(tb[1]);
        C3(0x40ea40, 0xc3300000, 0xc3200000, 0x43200000);
        e = ((uint32_t)(uintptr_t)act & 0xffff0000u) | (uint16_t)FloatToInt((float)((long double)ratio * KF(0x44d954)));
        Mat_RotZRaw(e);
        Obj_Draw(tb[2]);
        e2 = e * 2;
        e2 = (e2 & 0xffff0000u) | (uint16_t)(-(int16_t)e2);
        Mat_RotZRaw(e2);
        Obj_Draw(tb[3]);
        Mat_PopRaw();
    } else {
        C3(0x40ea40, 0xc3300000, 0xc3200000, 0x43200000);
        Obj_Draw(MEM(uint32_t, 0x48ab50 + idx * 4));
        Mat_PopRaw();
    }
#ifdef VC2_PORT
    { extern int r_quad_tag; r_quad_tag = 0; }
#endif
}
