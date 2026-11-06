/* Lane MISC batch misc-b37 (coverage-driven): stage-object states 0x42ec60 / 0x4316f0 / 0x446be0, the sound-code dispatcher 0x431ee0,
 * boss tick helpers 0x436f10 / 0x436fa0, the clip test 0x440e20 and the three event effects (ring burst 0x4466d0, puff 0x446890,
 * spark 0x4469f0 / 0x446b60).
 *
 *  - Event nodes come from Event_Alloc(0x3c): node+1 = kind, node+4 = data block (0x3c bytes), node+8 = per-tick callback.
 *    A callback ends itself with data+0 = 0 and node+0 = 2.  Pause flag 0x4dcdae freezes the animation but still draws.
 *  - Floating-point updates keep the original "load float, add float constant from the EXE, store float" order; the constants
 *    are read from the EXE (KF) so they stay bit-exact.
 *  - 0x431ee0 tail-jumps in the original; the callees take no stack arguments, so plain calls are equivalent.
 */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))

#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))

#define SND(x)             C1(0x431ee0, (x))
#define PAUSED             MEM(uint8_t, 0x4dcdae)
#define MAT_PUSH()         C0(0x441a90)
#define MAT_POP()          C0(0x441a70)
#define MAT_DIAG()         C0(0x40e9e0)
#define MAT_TRANS(x, y, z) C3(0x441e70, (x), (y), (z))
#define MAT_SCALE(x, y, z) C3(0x441e00, (x), (y), (z))
#define MAT_ROTX(a)        CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define MAT_ROTY(a)        CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define MAT_ROTZ(a)        CALL(void, __cdecl, 0x441d00, (int16_t))(a)
#define DRAW_OBJ(p)        C1(0x4421c0, (p))

/* 0x42ec60: state 0 waits for a hit (0x41b460) then advances; state 3 clears the active bit (0x80).  Draws the object with its
 * own matrix (pos +0x8c, rot +0x278..+0x27c), parts 1..n-1 through 0x41bab0. */
void __cdecl re_StageObj_State42ec60(uint8_t *o)
{
    uint32_t s = o[8];
    if (s == 0) {
        if (CALL(int, __cdecl, 0x41b460, (uint8_t *))(o) != 0)
            o[8] = (uint8_t)(o[8] + 1);
    } else if (s == 3) {
        U32(o, 0) &= 0xffffff7fu;
    }
    CALL(void, __cdecl, 0x41b2b0, (uint8_t *, uint8_t *))(o, o + 0x730);
    MAT_PUSH();
    MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MAT_ROTZ(S16(o, 0x27c));
    MAT_ROTY(S16(o, 0x27a));
    MAT_ROTX(S16(o, 0x278));
    CALL(void, __cdecl, 0x4417c0, (void *))(o + 0x370);
    if (U32(o, 0x18) & 1)
        DRAW_OBJ(U32(o, 0x3c));
    CALL(void, __cdecl, 0x41bab0, (uint8_t *, uint32_t, uint32_t))(o, 1, (uint8_t)(o[6] - 1));
    MAT_POP();
}

/* 0x42ed40: init = StageObj_InitTrack_B60 then install the state function 0x42ec60. */
void __cdecl re_StageObj_Init42ed40(uint8_t *o)
{
    C1(0x42eb60, o);
    U32(o, 0x38) = 0x42ec60;
}

/* 0x42ed60 StageObj_SpringKick(o, a, b): edge detector on (b < a) kept in the spring block at o+0x730 (+0x54 now, +0x55 previous).
 * On the rising edge the spring (0x410870) is kicked with half the negated vector at +0x24 and sound 0xa0130aff plays. */
uint8_t __cdecl re_StageObj_SpringKick(uint8_t *o, int16_t a, int16_t b)
{
    uint8_t *s = o + 0x730;
    float v[3];
    U8(s, 0x55) = U8(s, 0x54);
    U8(s, 0x54) = 1;
    if (!(b < a))
        U8(s, 0x54) = 0;
    if (!(U8(s, 0x54) && U8(s, 0x55) == 0))
        return 0;
    v[0] = F32(s, 0x24) * KF(0x44d970);
    v[1] = F32(s, 0x28) * KF(0x44d970);
    v[2] = F32(s, 0x2c) * KF(0x44d970);
    CALL(void, __cdecl, 0x410870, (void *, void *, void *))(s, s + 0x18, v);
    SND(0xa0130aff);
    return 1;
}

/* 0x4316f0: once the asset is ready (0x41b770) push a force into the rigid body at o+0x730 (random-ish slot from 0x4ea200 * 65536
 * through __ftol, & 7), either the stored vector at +0x814 or a fixed (0.2, 0, -0.1) which also arms the 0x80000000 timer flag.
 * While that flag is set: byte +9 counts up, bit 0 of it becomes +0x18 after 0x3c, and the flag clears after 0x5a. */
void __cdecl re_StageObj_Step4316f0(uint8_t *o)
{
    uint8_t *b = o + 0x730;
    uint32_t f;
    if ((uint8_t)CALL(uint32_t, __cdecl, 0x41b770, (uint8_t *))(o) != 0) {
        uint32_t v[3];
        int32_t t;
        if (o[9] == 0) {
            v[0] = 0x3e4ccccd;
            v[1] = 0;
            v[2] = 0xbdcccccd;
            U32(o, 0) |= 0x80000000u;
        } else {
            v[0] = U32(b, 0xe4);
            v[1] = U32(b, 0xe8);
            v[2] = U32(b, 0xec);
        }
        t = (int32_t)(int64_t)((long double)KF(0x4ea200) * (long double)KF(0x44da08));   /* __ftol */
        CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(b, v, b + 0x84 + (t & 7) * 12);
        C0(0x41bfa0);
    }
    f = U32(o, 0);
    if (f & 0x80000000u) {
        uint8_t c = o[9];
        if (c > 0x3c)
            U32(o, 0x18) = c & 1;
        o[9] = (uint8_t)(c + 1);
        if (c > 0x5a)
            U32(o, 0) = f & 0xffffff7fu;
    }
}

/* 0x431ee0 Snd_PlayCode(code): 0xa00x00ff codes are global controls (1: reset channels + stop music, 2: stop music, 3: reset
 * channels, 4: 0x438ca0); 0xa07..0.... codes go to the sound command interpreter, everything else starts an effect. */
void __cdecl re_Snd_PlayCode(uint32_t code)
{
    if ((code & 0xfff00000u) == 0xa0000000u) {
        if (code == 0xa00001ffu) {
            C0(0x438bc0);
            C0(0x412a40);
        } else if (code == 0xa00002ffu) {
            C0(0x412a40);
        } else if (code == 0xa00003ffu) {
            C0(0x438bc0);
        } else if (code == 0xa00004ffu) {
            C0(0x438ca0);
        }
        return;
    }
    if ((code & 0xf0f00000u) == 0xa0700000u)
        C1(0x438480, code);
    else
        C1(0x438820, code);
}

/* 0x431f70: copy the per-stage start values from the tables at 0x470f00 (shorts, stride 4) and 0x470f10 (vec3, stride 12, indexed
 * stage*2 + signed byte 0x4d42a0) into the camera block 0x4db8b2.., set both limits to 0x182d, render the intro, reload WVP 0x30. */
void __cdecl re_Stage_InitStartCamera(void)
{
    int16_t st = *(int16_t *)(MEM(uint8_t *, 0x4cf164) + 0x18);
    int32_t sel = (int32_t)MEM(int8_t, 0x4d42a0);
    MEM(uint32_t, 0x4db8b8) = MEM(uint32_t, 0x470f10 + (sel + st * 2) * 12);
    MEM(uint32_t, 0x4db8bc) = MEM(uint32_t, 0x470f14 + (sel + st * 2) * 12);
    MEM(uint32_t, 0x4db8c0) = MEM(uint32_t, 0x470f18 + (sel + st * 2) * 12);
    {
        uint16_t a = MEM(uint16_t, 0x470f00 + st * 4);
        uint16_t b;
        MEM(uint16_t, 0x4db8b2) = a;
        MEM(uint16_t, 0x4db8dc) = a;
        b = MEM(uint16_t, 0x470f02 + st * 4);
        MEM(uint16_t, 0x4db8b4) = b;
        MEM(uint16_t, 0x4db8de) = b;
    }
    MEM(uint16_t, 0x4db8c4) = 0x182d;
    MEM(uint16_t, 0x4db8c6) = 0x182d;
    C0(0x432550);
    C1(0x4383c0, 0x30);
    CALL(int, __cdecl, 0x437ff0, (int))(0x30);
}

/* 0x436f10 Boss_InitPhase436f10(b): stage byte +5 = 0, boss byte 0x4e5 = 0x1e, colour/flag globals, heading += 0x8000, target
 * (360, 50, -3512) in +0x504.., wobble phase +0x502 = (|tick| & 15) << 12, then 0x43ebe0(b, 30). */
void __cdecl re_Boss_InitPhase436f10(uint8_t *b)
{
    int32_t tick, s;
    MEM(uint8_t *, 0x4cf164)[5] = 0;
    U8(b, 0x4e5) = 0x1e;
    MEM(uint8_t, 0x4cf90e) = 0x1e;
    MEM(uint8_t, 0x4cf912) = 0xa0;
    MEM(uint8_t, 0x4cf915) = 0xff;
    U16(b, 0x12) = (uint16_t)(U16(b, 0x12) - 0x8000);
    U8(b, 0xb) = 0;
    MEM(uint8_t, 0x4d024d) = 0;
    MEM(uint8_t, 0x4cf8f0) = 0;
    MEM(uint8_t, 0x4cf900) = 4;
    U32(b, 0x504) = 0x43db4000;
    U32(b, 0x508) = 0x42480000;
    U32(b, 0x50c) = 0xc45be000;
    tick = MEM(int32_t, 0x4cf168);
    s = tick >> 31;
    U16(b, 0x502) = (uint16_t)(((uint32_t)((((tick ^ s) - s) & 0xf) ^ s) - (uint32_t)s) << 12);
    C2(0x43ebe0, b, 0x1e);
}

/* 0x436fa0 Boss_TickPhase436fa0(b): +0x514 frame counter, +0x594 countdown, global 0x4cf90d = phase index from the counter
 * (<1500: 0, <3000: 1, <4200: 2, <5400: 3, <6900: 4), then Boss1_Wobble and Boss_ShowGauge. */
void __cdecl re_Boss_TickPhase436fa0(uint8_t *b)
{
    int32_t n = (int32_t)U32(b, 0x514) + 1;
    int16_t c = S16(b, 0x594);
    U32(b, 0x514) = (uint32_t)n;
    if (c > 0)
        S16(b, 0x594) = (int16_t)(c - 1);
    if (n < 0x5dc)
        MEM(uint8_t, 0x4cf90d) = 0;
    else if (n < 0xbb8)
        MEM(uint8_t, 0x4cf90d) = 1;
    else if (n < 0x1068)
        MEM(uint8_t, 0x4cf90d) = 2;
    else if (n < 0x1518)
        MEM(uint8_t, 0x4cf90d) = 3;
    else if (n < 0x1af4)
        MEM(uint8_t, 0x4cf90d) = 4;
    C1(0x437030, b);
    C1(0x43dea0, b);
}

/* 0x440df0: Gfx_SetWindow(0, 0, w, h, 0x7fff, cx, cy) from the screen globals 0x4cf250 / 52 / 66 / 68. */
void __cdecl re_Gfx_SetWindowFull(void)
{
    uint16_t cy = MEM(uint16_t, 0x4cf268);
    uint16_t cx = MEM(uint16_t, 0x4cf266);
    uint16_t h = MEM(uint16_t, 0x4cf252);
    uint16_t w = MEM(uint16_t, 0x4cf250);
    CALL(void, __cdecl, 0x442310, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(0, 0, w, h, 0x7fff, cx, cy);
}

/* 0x440e20 R3d_IsOffscreen(o): 1 when the point (o+4..) projected with the focal length falls outside the screen.  Flags (o+0x10):
 * 0x10 = never clip, 8 / 4 = test top / bottom edge, 0x40 = skip the side test when 8 / 4 is set, 1 = test left / right edge.  A point
 * at or behind the camera (z bits <= 0) counts as off screen.  The scale k = focal / z stays unrounded (x87). */
uint8_t __cdecl re_R3d_IsOffscreen(uint8_t *o)
{
    uint32_t fl = U16(o, 0x10) & 0xff;
    float v[3];
    long double k;
    float px, py;
    if (fl & 0x10)
        return 0;
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, float *))(U32(o, 4), U32(o, 8), U32(o, 0xc), v);
    {
        union { float f; int32_t i; } z;
        z.f = v[2];
        if (z.i < 1)
            return 1;
    }
    k = (long double)KF(0x4cf260) / (long double)v[2];
    px = (float)((long double)v[0] * k);
    py = (float)(k * (long double)v[1]);
    if (fl & 0xc) {
        if (fl & 8) {
            if ((long double)(int32_t)(MEM(uint16_t, 0x4cf268) + 10) < (long double)py)
                return 1;
        }
        if (fl & 4) {
            if ((long double)py < -(long double)(int32_t)(MEM(uint16_t, 0x4cf268) + 10))
                return 1;
        }
        if (fl & 0x40)
            return 0;
    }
    if (fl & 1) {
        float lim = (float)(int32_t)(MEM(uint16_t, 0x4cf266) + 10);
        if ((long double)lim < (long double)px)
            return 1;
        if ((long double)px < -(long double)lim)
            return 1;
    }
    return 0;
}

/* 0x440fa0: if the short at +0x3c.. dword is 0, copy the word at +0x4c into +0x4a. */
void __cdecl re_Obj_CopyWord4c(uint8_t *o)
{
    if (U32(o, 0x3c) == 0)
        U16(o, 0x4a) = U16(o, 0x4c);
}

/* ---- event effects ---- */

/* 0x4466d0 Fx_SpawnRingBurst(x, y, z): event kind 3, callback 0x446750; sets global 0x52b468 (burst active). */
void __cdecl re_Fx_SpawnRingBurst(uint32_t x, uint32_t y, uint32_t z)
{
    uint8_t *e;
    MEM(uint8_t, 0x52b468) = 1;
    e = Event_Alloc(0x3c);
    if (e != NULL) {
        uint8_t *d = *(uint8_t **)(e + 4);
        U32(e, 8) = 0x446750;
        e[1] = 3;
        U16(d, 0) = 1;
        U16(d, 2) = 1;
        U32(d, 4) = x;
        U32(d, 8) = y;
        U32(d, 0xc) = z;
        U32(d, 0x10) = 0x3f000000;
        U32(d, 0x14) = 0x3f000000;
        U32(d, 0x18) = 0x3f000000;
        U32(d, 0x38) = 0x6074d0;
        U16(d, 0x1c) = 0;
        U16(d, 0x1e) = 0;
        U16(d, 0x20) = 0;
        U16(d, 0x22) = 0;
        U16(d, 0x24) = 0;
        U16(d, 0x26) = 0;
    }
}

/* 0x446750 Fx_RingBurstStep(e): scale (+0x10,+0x14,+0x18) grows: state 1 adds 1.0 to x and z until z >= 6.0, state 2 adds 0.1 to
 * x / y / z until y >= 1.0, state 3 shrinks y by 0.04 until it is negative and ends the effect.  Two counter-rotating copies
 * (angles +0x1e / +0x24, +-0x200 per tick) of the model at +0x38 are drawn. */
void __cdecl re_Fx_RingBurstStep(uint8_t *e)
{
    uint8_t *d = *(uint8_t **)(e + 4);
    if (!PAUSED) {
        if (U16(d, 2) == 1) {
            F32(d, 0x10) = F32(d, 0x10) + KF(0x44de9c);
            F32(d, 0x18) = F32(d, 0x18) + KF(0x44de9c);
            if ((int32_t)U32(d, 0x18) >= 0x40c00000)
                U16(d, 2) = 2;
        } else {
            F32(d, 0x10) = F32(d, 0x10) + KF(0x44dea4);
            if (U16(d, 2) == 2) {
                F32(d, 0x14) = F32(d, 0x14) + KF(0x44dea4);
                F32(d, 0x18) = F32(d, 0x18) + KF(0x44dea4);
                if ((int32_t)U32(d, 0x14) >= 0x3f800000)
                    U16(d, 2) = 3;
            } else {
                F32(d, 0x14) = F32(d, 0x14) - KF(0x44dea8);
                F32(d, 0x18) = F32(d, 0x18) + KF(0x44dea4);
                if (U32(d, 0x14) > 0x80000000u) {
                    MEM(uint8_t, 0x52b468) = 0;
                    U16(d, 0) = 0;
                    e[0] = 2;
                }
            }
        }
        U16(d, 0x1e) = (uint16_t)(U16(d, 0x1e) + 0x200);
        U16(d, 0x24) = (uint16_t)(U16(d, 0x24) - 0x200);
    }
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    MAT_SCALE(U32(d, 0x10), U32(d, 0x14), U32(d, 0x18));
    MAT_PUSH();
    MAT_ROTY(S16(d, 0x1e));
    DRAW_OBJ(U32(d, 0x38));
    MAT_POP();
    MAT_ROTY(S16(d, 0x24));
    DRAW_OBJ(U32(d, 0x38));
    MAT_POP();
}

/* 0x446890 Fx_SpawnPuff(x, y, z): event kind 1, callback 0x4468f0, scale 0, frame counter +0x34 and sprite index +0x38 = 0. */
void __cdecl re_Fx_SpawnPuff(uint32_t x, uint32_t y, uint32_t z)
{
    uint8_t *e = Event_Alloc(0x3c);
    if (e != NULL) {
        uint8_t *d = *(uint8_t **)(e + 4);
        U32(e, 8) = 0x4468f0;
        e[1] = 1;
        U16(d, 0) = 3;
        U16(d, 2) = 1;
        U32(d, 4) = x;
        U32(d, 8) = y;
        U32(d, 0xc) = z;
        U32(d, 0x10) = 0;
        U32(d, 0x14) = 0;
        U32(d, 0x18) = 0;
        U32(d, 0x34) = 0;
        U32(d, 0x38) = 0;
        U16(d, 0x1c) = 0;
        U16(d, 0x1e) = 0;
        U16(d, 0x20) = 0;
    }
}

/* 0x4468f0 Fx_PuffStep(e): state 1 (10 ticks) grows y (+8) and the scale, state 2 (4 more ticks) sinks y by a bit, state 3 ends.
 * Draws the frame table 0x46c4f8[idx] where idx (+0x38) advances 0..15 each unpaused tick. */
void __cdecl re_Fx_PuffStep(uint8_t *e)
{
    uint8_t *d = *(uint8_t **)(e + 4);
    if (!PAUSED) {
        if (U16(d, 2) == 1) {
            F32(d, 8) = F32(d, 8) + KF(0x44deb0);
            F32(d, 0x10) = F32(d, 0x10) + KF(0x44deb0);
            F32(d, 0x14) = F32(d, 0x14) + KF(0x44deb4);
            F32(d, 0x18) = F32(d, 0x18) + KF(0x44deb0);
            if (U32(d, 0x34) >= 10)
                U16(d, 2) = 2;
            U32(d, 0x34) = U32(d, 0x34) + 1;
        } else if (U16(d, 2) == 2) {
            F32(d, 8) = F32(d, 8) - KF(0x44deb8);
            if (U32(d, 0x34) >= 0xe)
                U16(d, 2) = 3;
            U32(d, 0x34) = U32(d, 0x34) + 1;
        } else {
            U16(d, 0) = 0;
            e[0] = 2;
        }
        U16(d, 0x1e) = (uint16_t)(U16(d, 0x1e) + 0x200);
        U16(d, 0x24) = (uint16_t)(U16(d, 0x24) - 0x200);
    }
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    MAT_DIAG();
    MAT_SCALE(U32(d, 0x10), U32(d, 0x14), U32(d, 0x18));
    {
        uint32_t idx = U32(d, 0x38);
        if (!PAUSED)
            idx = (idx + 1) & 0xf;
        U32(d, 0x38) = idx;
        DRAW_OBJ(MEM(uint32_t, 0x46c4f8 + idx * 4));
    }
    MAT_POP();
}

/* 0x4469f0 Fx_SpawnSpark(x, y, z, owner, scale): event kind 1, callback 0x446a60; owner byte at *(owner) keeps it alive; model 0. */
void __cdecl re_Fx_SpawnSpark(uint32_t x, uint32_t y, uint32_t z, uint32_t owner, uint32_t scale)
{
    uint8_t *e = Event_Alloc(0x3c);
    if (e != NULL) {
        uint8_t *d = *(uint8_t **)(e + 4);
        U32(e, 8) = 0x446a60;
        e[1] = 1;
        U16(d, 0) = 3;
        U16(d, 2) = 1;
        U32(d, 4) = x;
        U32(d, 8) = y;
        U32(d, 0xc) = z;
        U32(d, 0x10) = scale;
        U32(d, 0x14) = scale;
        U32(d, 0x18) = scale;
        U32(d, 0x30) = owner;
        U32(d, 0x34) = 0;
        U32(d, 0x38) = 0;
        U16(d, 0x1c) = 0;
        U16(d, 0x1e) = 0;
        U16(d, 0x20) = 0;
    }
}

/* 0x446a60 Fx_SparkStep(e): ends at once when the byte *owner (+0x30) is 0.  Otherwise state 1 waits one tick, then the scale grows by
 * a constant per tick (state 2 for 2 ticks, state 3 for 3 more), spinning +0x555 around Z; draws model table 0x4ccd08[+0x38]. */
void __cdecl re_Fx_SparkStep(uint8_t *e)
{
    uint8_t *d = *(uint8_t **)(e + 4);
    if (*(uint8_t *)U32(d, 0x30) == 0) {
        U16(d, 2) = 3;
        U16(d, 0) = 0;
        e[0] = 2;
        return;
    }
    if (!PAUSED) {
        uint16_t st = U16(d, 2);
        if (st == 1) {
            if (U32(d, 0x34) != 0)
                U16(d, 2) = 2;
        } else {
            F32(d, 0x10) = F32(d, 0x10) + KF(0x44debc);
            F32(d, 0x14) = F32(d, 0x14) + KF(0x44debc);
            F32(d, 0x18) = F32(d, 0x18) + KF(0x44debc);
            if (st == 2) {
                if (U32(d, 0x34) > 1)
                    U16(d, 2) = 3;
            } else if (U32(d, 0x34) > 2) {
                U16(d, 0) = 0;
                e[0] = 2;
            }
        }
        U32(d, 0x34) = U32(d, 0x34) + 1;
        U16(d, 0x20) = (uint16_t)(U16(d, 0x20) + 0x555);
    }
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    MAT_PUSH();
    MAT_DIAG();
    MAT_SCALE(U32(d, 0x10), U32(d, 0x14), U32(d, 0x18));
    MAT_ROTZ(S16(d, 0x20));
    DRAW_OBJ(MEM(uint32_t, 0x4ccd08 + U32(d, 0x38) * 4));
    MAT_POP();
    MAT_POP();
}

/* 0x446b60 Fx_SpawnSparkAt(x, y, z, target, scale): like Fx_SpawnSpark (callback 0x446a60) with the model index taken from
 * (target->word82 & 3), 3 mapped to 1, and the target pointer as owner. */
void __cdecl re_Fx_SpawnSparkAt(uint32_t x, uint32_t y, uint32_t z, uint8_t *target, uint32_t scale)
{
    uint8_t *e = Event_Alloc(0x3c);
    if (e != NULL) {
        uint8_t *d = *(uint8_t **)(e + 4);
        uint32_t m;
        U32(e, 8) = 0x446a60;
        e[1] = 1;
        U16(d, 0) = 3;
        U16(d, 2) = 1;
        U32(d, 4) = x;
        U32(d, 8) = y;
        U32(d, 0xc) = z;
        U32(d, 0x10) = scale;
        U32(d, 0x14) = scale;
        U32(d, 0x18) = scale;
        m = U16(target, 0x82) & 3;
        if (m == 3)
            m = 1;
        U32(d, 0x30) = (uint32_t)target;
        U32(d, 0x34) = 0;
        U32(d, 0x38) = m;
        U16(d, 0x1c) = 0;
        U16(d, 0x1e) = 0;
        U16(d, 0x20) = 0;
    }
}

/* 0x446be0: scripted fall-over of a stage object (timer word at +0x730; velocity +0x17c.., accel +0x26c.., angular +0x2f0..):
 * 0 wait for stage timer 0xaa, set a pull and sound; 1 (0x78 ticks) cancel it; 2 (0xb4 ticks) switch to the wreck (parts + velocity
 * table 0x48affc, model 0x657f10, sounds, spin); 3 (0x1fe ticks) fall with debris physics 0x41b160; 4 (0x1a4 ticks) stop; 5 retire. */
void __cdecl re_StageObj_State446be0(uint8_t *o)
{
    uint16_t *t = (uint16_t *)(o + 0x730);
    switch (o[8]) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0xaa) {
            U32(o, 0x180) = 0xbf19999a;
            U32(o, 0x270) = 0x3b83126f;
            SND(0xa0110aff);
            o[8] = (uint8_t)(o[8] + 1);
        }
        break;
    case 1: {
        uint16_t c = *t;
        *t = (uint16_t)(c + 1);
        if (c >= 0x78) {
            U32(o, 0x270) = 0;
            *t = 0;
            o[8]++;
        }
        break;
    }
    case 2: {
        uint16_t c = *t;
        *t = (uint16_t)(c + 1);
        if (c >= 0xb4) {
            C3(0x41aba0, o, 1, 0x13);
            CALL(void, __cdecl, 0x41b0e0, (uint8_t *, uint32_t, uint32_t, uint32_t))(o, 0x48affc, 1, 0x13);
            U32(o, 0x1c) = 1;
            U32(o, 0x18) = 0xfffff;
            U32(o, 0x3c) = 0x657f10;
            SND(0xa01107ff);
            SND(0xa01108ff);
            SND(0xa0110aff);
            U16(o, 0x2f2) = 0xffff;
            U16(o, 0x2f4) = 0xfff0;
            *t = 0;
            o[8]++;
        }
        break;
    }
    case 3: {
        uint16_t c = *t;
        *t = (uint16_t)(c + 1);
        if (c >= 0x1fe) {
            U16(o, 0x2f2) = 1;
            U16(o, 0x2f4) = 0x10;
            *t = 0;
            o[8]++;
        }
        CALL(void, __cdecl, 0x41b160, (uint8_t *, uint32_t, uint32_t, uint32_t))(o, U32(o, 0x24), 1, 0x13);
        break;
    }
    case 4: {
        uint16_t c = *t;
        *t = (uint16_t)(c + 1);
        if (c >= 0x1a4) {
            U16(o, 0x2f4) = 0;
            U16(o, 0x2f2) = 0;
            U32(o, 0x180) = 0;
            U32(o, 0x270) = 0;
            o[8]++;
        }
        break;
    }
    case 5:
        U32(o, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }
    {
        uint16_t ax = U16(o, 0x2f0);
        float t1 = F32(o, 0x26c) + F32(o, 0x17c);
        float t2 = F32(o, 0x270) + F32(o, 0x180);
        F32(o, 0x17c) = t1;
        F32(o, 0x180) = t2;
        {
            float t3 = F32(o, 0x274) + F32(o, 0x184);
            float t4 = F32(o, 0x17c) + F32(o, 0x8c);
            F32(o, 0x184) = t3;
            F32(o, 0x8c) = t4;
        }
        {
            float t5 = F32(o, 0x180) + F32(o, 0x90);
            float t6 = F32(o, 0x184) + F32(o, 0x94);
            F32(o, 0x90) = t5;
            F32(o, 0x94) = t6;
        }
        {
            uint16_t cx = U16(o, 0x2f2);
            uint16_t dx = U16(o, 0x2f4);
            U16(o, 0x278) = (uint16_t)(U16(o, 0x278) + ax);
            U16(o, 0x27a) = (uint16_t)(U16(o, 0x27a) + cx);
            U16(o, 0x27c) = (uint16_t)(U16(o, 0x27c) + dx);
        }
    }
    C1(0x41b030, o);
    C1(0x41d780, o);
}

/* 0x446e40: init - clear the timer word, remember +0x18 in +0x1c, set +0x18 = 1, install state 0x446be0 and run it once. */
void __cdecl re_StageObj_Init446e40(uint8_t *o)
{
    uint32_t old;
    U16(o, 0x730) = 0;
    old = U32(o, 0x18);
    U32(o, 0x18) = 1;
    U32(o, 0x38) = 0x446be0;
    U32(o, 0x1c) = old;
    C1(0x446be0, o);
}

/* 0x4476a0 Midi_CloseCurrent: close the stream of the current song object (*0x4ccd34), free it, flag 0x4ccd30 = 1, clear the pointer. */
void __cdecl re_Midi_CloseCurrent(void)
{
    uint32_t *song = MEM(uint32_t *, 0x4ccd34);
    if (song != NULL) {
        C1(0x4474c0, *song);
        C1(0x4472d0, *MEM(uint32_t *, 0x4ccd34));
        MEM(uint32_t, 0x4ccd30) = 1;
        MEM(uint32_t *, 0x4ccd34) = NULL;
    }
}
