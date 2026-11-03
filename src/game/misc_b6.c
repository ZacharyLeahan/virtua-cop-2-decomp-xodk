/* Lane MISC batch misc-b6 (coverage-driven): stage-object helpers at 0x431030-0x431ec0 -- the stage-1 "knock"
 * stubs that kick a rigid body at fixed stage-timer values, the small bounce/falling-prop state functions, the
 * per-player cooldown tick, the 10-slot effect-sprite table (0x52bbe0, stride 0x5d0), the sprite-animation
 * frame loader/mirror, the shot-vs-sphere hit test and the sound init stub.
 * Position/force vectors are passed as raw bit patterns so no x87 load can alter them.  See docs/harness.md section 2. */
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o) (*(float *)((uint8_t *)(p) + (o)))
#define EvDispatch(code) CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)
#define ObjReady(t)      CALL(uint8_t, __cdecl, 0x41b770, (void *))(t)
#define ObjTrigger()     CALL(void, __cdecl, 0x41bfa0, (void))()
#define Player_TickCooldown(p) CALL(void, __cdecl, 0x4318e0, (void *))(p)
#define Fx_DrawSlot(s)         CALL(void, __cdecl, 0x4319d0, (void *))(s)
#define Anim_Select(a, id)     CALL(void, __cdecl, 0x431a90, (void *, int))((a), (id))
#define Anim_LoadFrame(a, n)   CALL(void, __cdecl, 0x431b20, (void *, int))((a), (n))
#define Anim_Mirror(a)         CALL(void, __cdecl, 0x431b80, (void *))(a)
#define ProjMul(a, b)    CALL(int, __cdecl, 0x40e9a0, (float, float))((a), (b))   /* (int)(a * b) via __ftol */

/* 0x431030 Obj_Init431030(task): clear flag 0x4d42a8; if the stage context (0x4cf164) word +0x18 is 0, set the
 * work-area spring (task+0x730) up with k = {0.074, 0.0200, 0.1} and damping 0.9921875; pick the 2136-byte
 * stage table entry by task[4] (table 0x4dd9b8 when task[7] == 0, else 0x4dc908), install state fn 0x430d30 and run it. */
void __cdecl re_Obj_Init431030(uint8_t *task)
{
    uint32_t k[3];
    uint32_t tbl;
    SYS_COV();
    *(uint8_t *)0x4d42a8 = 0;
    if (*(uint16_t *)(g_stageCtx + 0x18) == 0) {
        k[0] = 0x3d971d5d;
        k[1] = 0x3ca3d70a;
        k[2] = 0x3dcccccd;
        Spring_Init((float *)(task + 0x730), k, 0x3f7e01ff);
    }
    tbl = (task[7] == 0 ? 0x4dd9b8 : 0x4dc908) + task[4] * 0x858;
    U32(task, 0x34) = tbl;
    U32(task, 0x38) = 0x430d30;
    CALL(void, __cdecl, 0x430d30, (void *))(task);
}

/* Timed kick used by the five stubs below: when the u16 stage timer (0x4db8d8) equals `when`, apply force f at
 * point r to the work-area body (task+0x730) and send event 0xa0130aff. */
#define TIMER_KICK(task, when, r0, r1, r2, f0, f1, f2)                                       \
    do {                                                                                     \
        uint32_t r_[3], f_[3];                                                               \
        r_[0] = (r0); r_[1] = (r1); r_[2] = (r2);                                            \
        f_[0] = (f0); f_[1] = (f1); f_[2] = (f2);                                            \
        if (*(uint16_t *)0x4db8d8 == (when)) {                                               \
            Body_AddForce((task) + 0x730, (const float *)f_, (const float *)r_);              \
            EvDispatch(0xa0130aff);                                                          \
        }                                                                                    \
    } while (0)

/* 0x4311e0 Obj_Kick4311e0: at stage timer 0x398 push (-1, 2, 3) at (0.2, 0.1, 0.1). */
void __cdecl re_Obj_Kick4311e0(uint8_t *task)
{
    SYS_COV();
    TIMER_KICK(task, 0x398, 0x3e4ccccd, 0x3dcccccd, 0x3dcccccd, 0xbf800000, 0x40000000, 0x40400000);
}

/* 0x431250 Obj_Kick431250: at stage timer 0x447. */
void __cdecl re_Obj_Kick431250(uint8_t *task)
{
    SYS_COV();
    TIMER_KICK(task, 0x447, 0xbea8f5c3, 0x3f966666, 0xbe800000, 0xc0e00000, 0x41200000, 0xc0c00000);
}

/* 0x4312c0 Obj_Kick4312c0: at stage timer 0x5cd. */
void __cdecl re_Obj_Kick4312c0(uint8_t *task)
{
    SYS_COV();
    TIMER_KICK(task, 0x5cd, 0xbe4ccccd, 0, 0x3ef3b646, 0xc0e00000, 0x40800000, 0x40e00000);
}

/* 0x431330 Obj_Kick431330: at stage timer 0x5cd. */
void __cdecl re_Obj_Kick431330(uint8_t *task)
{
    SYS_COV();
    TIMER_KICK(task, 0x5cd, 0xbdcccccd, 0x3dcccccd, 0x3ef3b646, 0xc1700000, 0x41000000, 0x40c00000);
}

/* 0x4313a0 Obj_Kick4313a0: at stage timer 0x5d2. */
void __cdecl re_Obj_Kick4313a0(uint8_t *task)
{
    SYS_COV();
    TIMER_KICK(task, 0x5d2, 0x3f99999a, 0x3f4ccccd, 0x3f19999a, 0xc0400000, 0x40800000, 0xc0400000);
}

/* Shared tail of the falling-prop states: while flag 0x80000000 is set, run a frame counter at task[9];
 * after 0x3c frames toggle task+0x18 with the counter's low bit; when the counter passes `limit` clear flag 0x80. */
#define FALL_TAIL(task, limit)                                                \
    do {                                                                      \
        uint32_t fl_ = U32(task, 0);                                          \
        if (fl_ & 0x80000000) {                                               \
            uint8_t c_ = U8(task, 9);                                         \
            if (c_ > 0x3c)                                                    \
                U32(task, 0x18) = c_ & 1;                                     \
            U8(task, 9) = (uint8_t)(c_ + 1);                                  \
            if (c_ > (limit))                                                 \
                U32(task, 0) = fl_ & 0xffffff7f;                              \
        }                                                                     \
    } while (0)

/* 0x431650 Obj_StateKick431650(task): once the asset test passes, shove the work-area body (-0.1 offset)
 * with force (0.5, 0.5, 1.0) at (1.5, 1.5, -0.1), fire the event trigger and set flag 0x80000000; then the
 * frame-counter tail (limit 0x5a). */
void __cdecl re_Obj_StateKick431650(uint8_t *task)
{
    uint32_t f[3], r[3];
    SYS_COV();
    if (ObjReady(task)) {
        f[0] = 0x3f000000; f[1] = 0x3f000000; f[2] = 0x3f800000;
        r[0] = 0x3fc00000; r[1] = 0x3fc00000; r[2] = 0xbdcccccd;
        Body_AddForce(task + 0x730, (const float *)f, (const float *)r);
        ObjTrigger();
        U32(task, 0) |= 0x80000000;
    }
    FALL_TAIL(task, 0x5a);
}

/* 0x4317c0 Obj_BounceDamp4317c0(task, work): when height (task+0x94 as int bits) is above 29.0: halve x/y and
 * scale z by -0.5 at task+0x17c.., clamp height to 28.9, scale work+0x60.. by -2.  Then if height >= 22.5
 * and |task+0x8c| <= 9.0 set task+0x24 = -1.7627, else clear task[0xc], set task+0x24 = -2.46 and flag
 * 0x80000000; frame-counter tail (limit 0x78). */
void __cdecl re_Obj_BounceDamp4317c0(uint8_t *task, uint8_t *work)
{
    uint32_t absv;
    int bad;
    SYS_COV();
    if ((int32_t)U32(task, 0x94) > 0x41e80000) {
        F32(task, 0x17c) = F32(task, 0x17c) * 0.5f;
        F32(task, 0x180) = F32(task, 0x180) * 0.5f;
        F32(task, 0x184) = F32(task, 0x184) * -0.5f;
        U32(task, 0x94) = 0x41e73333;
        F32(work, 0x60) = F32(work, 0x60) * -2.0f;
        F32(work, 0x64) = F32(work, 0x64) * -2.0f;
        F32(work, 0x68) = F32(work, 0x68) * -2.0f;
    }
    bad = (int32_t)U32(task, 0x94) < 0x41b40000;
    if (!bad) {
        if ((int32_t)U32(task, 0x8c) > 0)
            absv = U32(task, 0x8c);
        else
            F32(&absv, 0) = -F32(task, 0x8c);
        bad = (int32_t)absv > 0x41100000;
    }
    if (bad) {
        U8(task, 0xc) = 0;
        U32(task, 0x24) = 0xc01d70a4;
        U32(task, 0) |= 0x80000000;
    } else {
        U32(task, 0x24) = 0xbfe1a9fc;
    }
    FALL_TAIL(task, 0x78);
}

/* 0x4318e0 Player_TickCooldown(p): for a player record in state 2, run 0x40f030 unless the stage context word
 * +0x18 is 7, then count the signed byte p[6] down to 0. */
void __cdecl re_Player_TickCooldown(uint8_t *p)
{
    int8_t c;
    SYS_COV();
    if (p[1] != 2)
        return;
    if (*(uint16_t *)(g_stageCtx + 0x18) != 7)
        CALL(void, __cdecl, 0x40f030, (void *))(p);
    c = (int8_t)p[6];
    if (c > 0)
        p[6] = (uint8_t)(c - 1);
    else
        p[6] = 0;
}

/* 0x431920 Fx_TickAll: cooldown for both players (0x4cf1c0, 0x4cf204), then for each of the 10 effect slots
 * (0x52bbe0 + i*0x5d0): active byte [0] and non-zero life u16 [+0x4fe] -> life--, and if [+0xa0] is set draw it. */
void __cdecl re_Fx_TickAll(void)
{
    uint8_t *s;
    SYS_COV();
    Player_TickCooldown((uint8_t *)0x4cf1c0);
    Player_TickCooldown((uint8_t *)0x4cf204);
    for (s = (uint8_t *)0x52bbe0; s < (uint8_t *)0x52f600; s += 0x5d0) {
        if (s[0] != 0 && U16(s, 0x4fe) != 0) {
            U16(s, 0x4fe) = U16(s, 0x4fe) - 1;
            if (s[0xa0] != 0)
                Fx_DrawSlot(s);
        }
    }
}

/* 0x431990 Fx_DrawAll: draw every active effect slot with life left and its draw flag [+0xa0] set. */
void __cdecl re_Fx_DrawAll(void)
{
    uint8_t *s;
    SYS_COV();
    for (s = (uint8_t *)0x52bbe0; s < (uint8_t *)0x52f600; s += 0x5d0) {
        if (s[0] != 0 && U16(s, 0x4fe) != 0 && s[0xa0] != 0)
            Fx_DrawSlot(s);
    }
}

/* 0x4319d0 Fx_DrawSlot(s): unless the float at s+0x90 is above 0x80000000 (as an unsigned bit pattern), draw
 * the sprite 0x461700 at (s+0x98, s+0x9c, focal + 1.0) with scale 1 and no rotation. */
void __cdecl re_Fx_DrawSlot(uint8_t *s)
{
    float pos[4];
    SYS_COV();
    if (U32(s, 0x90) <= 0x80000000u) {
        pos[0] = F32(s, 0x98);
        pos[1] = F32(s, 0x9c);
        pos[2] = g_focal + 1.0f;
        pos[3] = 1.0f;
        Gfx_DrawSpriteRot(pos, (const void *)0x461700, 0);
    }
}

/* 0x431a30 Anim_Start(a, frame): unless a[0xd5] is set or a[9] == 3, store a[0x18] = a[0x70] + a[0x64] and
 * a[0x20] = a[0x6c] + a[0x78] (floats), call 0x416070 and clear the +0x58/+0x60 floats; then Anim_Select. */
void __cdecl re_Anim_Start(uint8_t *a, int frame)
{
    SYS_COV();
    if (a[0xd5] == 0 && a[9] != 3) {
        float x = F32(a, 0x70) + F32(a, 0x64);
        float y = F32(a, 0x6c) + F32(a, 0x78);
        F32(a, 0x18) = x;
        F32(a, 0x20) = y;
        CALL(void, __cdecl, 0x416070, (void *))(a);
        U32(a, 0x58) = 0;
        U32(a, 0x60) = 0;
    }
    Anim_Select(a, frame);
}

/* 0x431a90 Anim_Select(a, id): pick animation `id` (int16): the pair table 0x5d6018[id] -> a+0x50/+0x54, the
 * script pointer 0x4cab74[id] -> a+0x3c; a[0x4d9] = 0, u16 a[0x44] = 1, u16 a[0x46] = script[0], a[0x4d3] = script[1],
 * a+0x40 = script + 2. */
void __cdecl re_Anim_Select(uint8_t *a, int id)
{
    int16_t i = (int16_t)id;
    uint8_t *script;
    SYS_COV();
    U32(a, 0x50) = *(uint32_t *)(0x5d6018 + i * 8);
    U32(a, 0x54) = *(uint32_t *)(0x5d601c + i * 8);
    script = (uint8_t *)*(uint32_t *)(0x4cab74 + i * 4);
    U8(a, 0x4d9) = 0;
    U16(a, 0x44) = 1;
    U32(a, 0x3c) = (uint32_t)script;
    U16(a, 0x46) = script[0];
    U8(a, 0x4d3) = script[1];
    U32(a, 0x40) = (uint32_t)(script + 2);
}

/* 0x431af0 Anim_Step(a): while the u16 counter a[0x44] is positive: if a[0x46] is not above it, reset the script
 * pointer a+0x3c and the counter to a[0x46]; then load frame `counter` (Anim_LoadFrame). */
void __cdecl re_Anim_Step(uint8_t *a)
{
    int16_t n = (int16_t)U16(a, 0x44);
    SYS_COV();
    if (n > 0) {
        int16_t lim = (int16_t)U16(a, 0x46);
        if (!(lim > n)) {
            U32(a, 0x3c) = 0;
            n = lim;
            U16(a, 0x44) = (uint16_t)lim;
        }
        Anim_LoadFrame(a, n);
    }
}

/* 0x431b20 Anim_LoadFrame(a, n): frame i = n - 1: copy the 3 floats at a[0x50] + 12*i to a+0x58, copy the 0x50-byte
 * record a[0x54] + 80*i to a+0xdc, and mirror the record (Anim_Mirror) when a[0xd6] == 1. */
void __cdecl re_Anim_LoadFrame(uint8_t *a, int n)
{
    int16_t i;
    uint8_t *src3;
    SYS_COV();
    i = (int16_t)((uint16_t)n - 1);
    src3 = (uint8_t *)U32(a, 0x50) + i * 12;
    U32(a, 0x58) = U32(src3, 0);
    U32(a, 0x5c) = U32(src3, 4);
    U32(a, 0x60) = U32(src3, 8);
    CALL(void, __cdecl, 0x418af0, (const void *, void *, int))((const uint8_t *)U32(a, 0x54) + i * 0x50, a + 0xdc, 0x50);
    if (a[0xd6] == 1)
        Anim_Mirror(a);
}

/* 0x431b80 Anim_Mirror(a): flip an animation frame horizontally: negate the float a[0x58] and negate / reflect
 * (0x8000 - v) / swap the 16-bit angle fields of the 0x50-byte record at a+0xdc..0x12a (transcribed in the
 * original's order; the 16-bit values wrap). */
void __cdecl re_Anim_Mirror(uint8_t *a)
{
#define H(o) U16(a, o)
    uint16_t ax, bx, dx, si, di, bp;
    SYS_COV();
    F32(a, 0x58) = -F32(a, 0x58);
    ax = H(0xe0);
    ax = -ax;
    H(0xe0) = ax;
    ax = 0x8000;
    ax = ax - H(0xde);
    H(0xde) = ax;
    ax = H(0xdc);
    ax = -ax;
    H(0xdc) = ax;
    ax = H(0xe6);
    ax = -ax;
    H(0xe6) = ax;
    ax = H(0xe4);
    ax = -ax;
    H(0xe4) = ax;
    ax = 0x8000;
    si = H(0x100);
    ax = ax - H(0xec);
    si = -si;
    di = H(0xfe);
    di = -di;
    dx = H(0xfc);
    H(0xec) = ax;
    ax = H(0xea);
    ax = -ax;
    H(0xea) = ax;
    ax = H(0xf2);
    ax = -ax;
    bx = H(0xee);
    H(0x100) = ax;
    ax = H(0xf0);
    ax = -ax;
    H(0xfe) = ax;
    bp = H(0x102);
    H(0xfc) = bx;
    H(0xf2) = si;
    si = H(0x108);
    si = -si;
    H(0xf0) = di;
    di = H(0x106);
    di = -di;
    ax = H(0xfa);
    ax = -ax;
    H(0xee) = dx;
    dx = H(0xf4);
    H(0x102) = dx;
    dx = H(0x104);
    H(0xf4) = bp;
    H(0x108) = ax;
    ax = H(0xf8);
    ax = -ax;
    H(0x106) = ax;
    bx = H(0xf6);
    ax = H(0x10c);
    ax = -ax;
    H(0x104) = bx;
    H(0xfa) = si;
    si = H(0x122);
    si = -si;
    H(0xf8) = di;
    di = H(0x120);
    di = -di;
    H(0xf6) = dx;
    dx = H(0x11e);
    H(0x10c) = ax;
    ax = H(0x10e);
    ax = -ax;
    H(0x10e) = ax;
    ax = H(0x114);
    ax = -ax;
    bx = H(0x110);
    H(0x122) = ax;
    ax = H(0x112);
    ax = -ax;
    H(0x120) = ax;
    bp = H(0x116);
    H(0x11e) = bx;
    bx = H(0x12a);
    H(0x114) = si;
    si = H(0x128);
    si = -si;
    H(0x112) = di;
    di = H(0x126);
    di = -di;
    ax = H(0x11c);
    H(0x110) = dx;
    dx = H(0x124);
    H(0x116) = dx;
    H(0x124) = bp;
    H(0x12a) = ax;
    ax = H(0x11a);
    ax = -ax;
    H(0x128) = ax;
    ax = H(0x118);
    ax = -ax;
    H(0x126) = ax;
    H(0x11c) = bx;
    H(0x11a) = si;
    H(0x118) = di;
#undef H
}

/* 0x431df0 Shot_HitSphere(port, part): screen-space hit test of the gun aim point (int16 port+0x14/+0x16) against the
 * projected sphere centre part[1..3] with radius part[4]: s = focal / z (kept at x87 precision for the radius),
 * r = s * part[4] + port[0x30]; hit when dx^2 + dy^2 <= (int)(r * r), where (dx, dy) = aim - (int)(proj * s). */
uint8_t __cdecl re_Shot_HitSphere(const uint8_t *port, const uint8_t *part)
{
    float loc[4];        /* [0] = s as stored, [1..3] = transformed centre */
    long double s;
    float r;
    int r2, px, py, dx, dy;
    SYS_COV();
    Mat_TransformPoint(F32(part, 4), F32(part, 8), F32(part, 12), &loc[1]);
    s = g_focal / (long double)loc[3];
    loc[0] = (float)s;
    r = (float)(s * F32(part, 0x10) + F32(port, 0x30));
    r2 = ProjMul(r, r);
    px = ProjMul(loc[1], loc[0]);
    py = ProjMul(loc[2], loc[0]);
    dx = (int16_t)U16(port, 0x14) - px;
    dy = (int16_t)U16(port, 0x16) - py;
    return dy * dy + dx * dx <= r2;
}

/* 0x431e90 Shot_HitSphereWide(port, part): Shot_HitSphere with the tolerance (port+0x30) temporarily 4.0. */
uint8_t __cdecl re_Shot_HitSphereWide(uint8_t *port, uint8_t *part)
{
    uint32_t save = U32(port, 0x30);
    uint8_t hit;
    SYS_COV();
    U32(port, 0x30) = 0x40800000;
    hit = CALL(uint8_t, __cdecl, 0x431df0, (void *, void *))(port, part);
    U32(port, 0x30) = save;
    return hit;
}

/* 0x431ec0 Snd_Start: Snd_Init(handle at 0x52b87c), load sound set 0, clear flag 0x4d42a7. */
void __cdecl re_Snd_Start(void)
{
    SYS_COV();
    CALL(uint32_t, __cdecl, 0x437c60, (uint32_t))(*(uint32_t *)0x52b87c);
    Asset_LoadSoundSet(0);
    *(uint8_t *)0x4d42a7 = 0;
}
