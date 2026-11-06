/* Lane MISC batch misc-b19 (coverage-driven): the 0x437030..0x437640 boss-1 cluster (stage-object with a 0x4bc state-record
 * pointer, same 0x4cf8e0..0x4cf915 globals as misc-b16/b17) plus the 0x437770..0x437940 render-parameter setters that store
 * their arguments into the 0x4d01xx area.
 *
 * Boss fields (see misc_b17.c): +8 s8 state, +0xb flag, +0xc flags (bit 2 = dying), +0x1c float pos.y, +0x24/+0x28/+0x2c step,
 * +0x3c busy dword, +0x44 s16 event, +0x4a s16 anim, +0x4cd s8 hit counter, +0x4e5 s8 hit limit, +0x4bc state-record
 * pointer, +0x4dc float limit, +0x502 u16 wobble phase, +0x514 s32 tick counter, +0x550 flag, +0x594 s16 move frames left.
 * 0x4371f0 = Enemy_PickReaction (misc-b7); 0x4371fe is the middle of it (not hookable). */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define S32(p, o) (*(int32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define MF(a)     MEM(float, a)

#define RUN_STATE(o)      CALL(void, __cdecl, 0x415da0, (void *))(o)
#define SET_STATE_FN(o)   CALL(void, __cdecl, 0x415e30, (void *))(o)
#define FOLD_FLAG(o)      CALL(void, __cdecl, 0x437bf0, (void *))(o)
#define PICK_REACTION(o)  CALL(void, __cdecl, 0x4371f0, (void *))(o)
#define PLAY_CUE(c)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define GAUGE_UPDATE(b)   CALL(void, __cdecl, 0x43de50, (uint32_t))(b)
#define THROW(o)          CALL(void, __cdecl, 0x419fd0, (void *))(o)
#define ATTACK(o, k)      CALL(void, __cdecl, 0x416680, (void *, int32_t))(o, k)
#define STEP_POS(o)       CALL(void, __cdecl, 0x43ec30, (void *))(o)
#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_SCALE(x,y,z)  CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_MUL(p)        CALL(void, __cdecl, 0x4418a0, (const void *))(p)
#define MAT_ROTX(a)       CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define CAM_COPY(p)       CALL(void, __cdecl, 0x441840, (void *))(p)
#define XFORM_PT(x,y,z,o) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, o)
#define DRAW_OBJECT(p)    CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define SPAWN_FX(x,y,z,o,r) CALL(void, __cdecl, 0x4469f0, (uint32_t, uint32_t, uint32_t, void *, uint32_t))(x, y, z, o, r)

static inline uint32_t FBITS(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* 0x437030 Boss1_Update: bob the boss in y with a sine of its phase; unless dying or hidden, transform two muzzle points
 * (-0.1625,0.4423,-0.525) and (-0.1625,0.4423,0.525) by the object matrix and spawn an effect (radius 0.2) at each. */
void __cdecl re_Boss1_Wobble(uint8_t *o)
{
    if (U32(o, 0xc) & 4) return;
    long double d = Math_SinLut((short)U16(o, 0x502));
    d *= (long double)MF(0x44daec);
    U16(o, 0x502) += 0x888;
    d += (long double)FL(o, 0x1c);
    FL(o, 0x1c) = (float)d;
    if (U8(o, 0xd5) != 0) return;
    if (U8(o, 0xa0) == 0) return;
    float p1[3], p2[3];
    MAT_PUSH();
    CAM_COPY(o + 0x16c);
    XFORM_PT(0xbe266666, 0x3ee29c78, 0xbf066666, p1);
    XFORM_PT(0xbe266666, 0x3ee29c78, 0x3f066666, p2);
    MAT_POP();
    SPAWN_FX(FBITS(p1[0]), FBITS(p1[1]), FBITS(p1[2]), o, 0x3e4ccccd);
    SPAWN_FX(FBITS(p2[0]), FBITS(p2[1]), FBITS(p2[2]), o, 0x3e4ccccd);
}

/* 0x437120 Boss1_State_7120: timeline on the tick counter +0x514 (moves via 0x43ec30 before frame 0x1e). */
void __cdecl re_Boss1_State_7120(uint8_t *o)
{
    FOLD_FLAG(o);
    CALL(void, __cdecl, 0x410720, (void))();              /* Hud_PanelsStart */
    int32_t t = S32(o, 0x514);
    if (t < 0x1e) { STEP_POS(o); return; }
    if (t == 0x1e) { S16(o, 0x4a) = 0xef; return; }
    if (t == 0x5f) { S16(o, 0x4a) = 0xf0; return; }
    if (t == 0x28) {
        U8(o, 0x550) = 1;
        CALL(void, __cdecl, 0x403940, (int32_t, int32_t))(3, 0);
        PLAY_CUE(0xa01c00ff);
        return;
    }
    if (t == 0x78) {
        CALL(void, __cdecl, 0x403940, (int32_t, int32_t))(3, 1);
        PLAY_CUE(0xa01c01ff);
        return;
    }
    if (t == 0xcd) {
        U8(o, 0x550) = 0;
        MEM(uint8_t, 0x4cf915) = 1;
        MEM(uint16_t, 0x4db8c6) += 0x7d2;
        CALL(void, __cdecl, 0x410770, (void))();          /* Hud_PanelsStop */
        CALL(void, __cdecl, 0x403950, (void))();
        PICK_REACTION(o);
        RUN_STATE(o);
    }
}

/* 0x437390 Boss1_ThrowVolley: on throw frames 0xf / 0x14 / 0x19 of the move, throw N objects (count from the byte tables at
 * 0x4afd80/0x4afd90 (pairs, +1 more when the player record's +4 is 2) and 0x4afda0, indexed by the boss phase); the cue plays
 * after the last throw. Not run while the previous move is 6 or 7. */
void __cdecl re_Boss1_ThrowVolley(uint8_t *o)
{
    int32_t n = 0;
    uint8_t prev = MEM(uint8_t, 0x4cf8f0);
    if (prev == 6 || prev == 7) return;
    if (MEM(uint8_t, 0x4d024c) == 0xf) {
        int32_t ph = MEM(int8_t, 0x4cf90d);
        n = MEM(int8_t, 0x4afd80 + ph * 2);
        if (U8(MEM(uint8_t *, 0x4cf164), 4) == 2) n += MEM(int8_t, 0x4afd80 + ph * 2 + 1);
    }
    if (MEM(uint8_t, 0x4d024c) == 0x14) {
        int32_t ph = MEM(int8_t, 0x4cf90d);
        n = MEM(int8_t, 0x4afd90 + ph * 2);
        if (U8(MEM(uint8_t *, 0x4cf164), 4) == 2) n += MEM(int8_t, 0x4afd90 + ph * 2 + 1);
    }
    if (MEM(uint8_t, 0x4d024c) == 0x19) {
        int32_t ph = MEM(int8_t, 0x4cf90d);
        n = MEM(int8_t, 0x4afda0 + ph);
    }
    int32_t k = n--;
    if (k == 0) return;
    do {
        THROW(o);
        if (n == 0) PLAY_CUE(0xa01132ff);
        k = n--;
    } while (k != 0);
}

/* 0x437320 Boss1_Update: while the move has frames left (+0x594 > 0) step, throw, count the frame (byte 0x4d024c) and run the
 * state record; otherwise fall back to the idle record (0x4b9690) unless the move is 6/7 and run it. */
void __cdecl re_Boss1_Update(uint8_t *o)
{
    FOLD_FLAG(o);
    if (S16(o, 0x594) > 0) {
        STEP_POS(o);
        re_Boss1_ThrowVolley(o);
        MEM(uint8_t, 0x4d024c)++;
        if (U32(o, 0x3c) == 0) RUN_STATE(o);
        return;
    }
    uint8_t mv = MEM(uint8_t, 0x4cf900);
    if (mv != 6 && mv != 7) U32(o, 0x4bc) = 0x4b9690;
    RUN_STATE(o);
}

/* 0x437460 Boss1_State_7460: draws the spinning sparkle (0x4374d0), and on anim frame 0xe6 of event 0xb throws once with the
 * 0x4d024d flag set. When idle and the record ends (0xffff) pick the next reaction. */
void __cdecl re_Boss1_State_7460(uint8_t *o)
{
    CALL(void, __cdecl, 0x4374d0, (void *))(o);
    FOLD_FLAG(o);
    if (S16(o, 0x4e) == 0xe6 && S16(o, 0x44) == 0xb) {
        MEM(uint8_t, 0x4d024d) = 1;
        THROW(o);
        MEM(uint8_t, 0x4d024d) = 0;
    }
    if (U32(o, 0x3c) == 0) {
        if (*(uint16_t *)U32(o, 0x4bc) == 0xffff) PICK_REACTION(o);
        RUN_STATE(o);
    }
}

/* 0x4374d0 Boss1_DrawGlow: two draws of model 0x607750 (a flickering scale from the low 4 bits of the stage timer 0x4dcdb4). */
void __cdecl re_Boss1_DrawGlow(uint8_t *o)
{
    uint32_t n = MEM(uint32_t, 0x4dcdb4) & 0xf;
    float f;
    long double t = (long double)(int32_t)n * (long double)MF(0x44db04);
    t *= (long double)MF(0x44db08);
    f = (float)t;
    MAT_PUSH();
    MAT_MUL(o + 0x22c);
    MAT_TRANS(0x3eb3eab3, 0x3e7c9eed, 0);
    MAT_PUSH();
    MAT_SCALE(0x402ccccd, 0x402ccccd, 0x402ccccd);
    MAT_ROTX((uint16_t)(n << 12));
    uint16_t a = (uint16_t)(n * 0x333);
    DRAW_OBJECT(0x607750);
    MAT_POP();
    MAT_ROTX(a);
    MAT_SCALE(FBITS(f), FBITS(f), FBITS(f));
    DRAW_OBJECT(0x607750);
    MAT_POP();
}

/* 0x4375a0 Boss1_State_75A0: attack frame (event 5): the record's side byte +0x4e6 = 1/2 for moves 6/7, then attack mode 4. */
void __cdecl re_Boss1_State_75A0(uint8_t *o)
{
    FOLD_FLAG(o);
    U8(o, 0xb) = 1;
    if (S16(o, 0x44) == 5) {
        if (MEM(uint8_t, 0x4cf900) == 6) U8(o, 0x4e6) = 1;
        if (MEM(uint8_t, 0x4cf900) == 7) U8(o, 0x4e6) = 2;
        ATTACK(o, 4);
    }
    if (U32(o, 0x3c) == 0) {
        PICK_REACTION(o);
        RUN_STATE(o);
    }
}

/* 0x437610 Boss1_State_7610: when idle play a cue, pick the next reaction and run it. */
void __cdecl re_Boss1_State_7610(uint8_t *o)
{
    FOLD_FLAG(o);
    if (U32(o, 0x3c) == 0) {
        PLAY_CUE(0xa77000ff);
        PICK_REACTION(o);
        RUN_STATE(o);
    }
}

/* 0x437650 Boss1_State_7650: while pos.y (+0x1c) is above the limit (+0x4dc) step; else state 5. */
void __cdecl re_Boss1_State_7650(uint8_t *o)
{
    if (FL(o, 0x1c) > FL(o, 0x4dc)) {
        CALL(void, __cdecl, 0x415ef0, (void *))(o);
        if (U32(o, 0x3c) == 0) S16(o, 0x4a) = 0xba;
        return;
    }
    U8(o, 8) = 5;
    SET_STATE_FN(o);
}

/* 0x437690 Boss1_Hit: a hit adds 2 (when player record +4 == 1) or 1 to the hit counter and takes 2 / 1 off the gauge (0x4cf90e) and
 * stops the object; then either dies (hit limit reached: state 0x43, anim 0xb9, dying flag, 0x1388 points) or flinches. */
void __cdecl re_Boss1_Hit(uint8_t *o)
{
    uint8_t cnt = U8(o, 0x4cd);
    uint8_t g;
    if (U8(MEM(uint8_t *, 0x4cf164), 4) == 1) {
        cnt += 2;
        U8(o, 0x4cd) = cnt;
        g = MEM(uint8_t, 0x4cf90e);
        g -= 2;
    } else {
        cnt++;
        U8(o, 0x4cd) = cnt;
        g = MEM(uint8_t, 0x4cf90e);
        g--;
    }
    MEM(uint8_t, 0x4cf90e) = g;
    GAUGE_UPDATE(0x40aaaaab);
    U32(o, 0x24) = 0;
    U32(o, 0x28) = 0;
    U32(o, 0x2c) = 0;
    U8(o, 0xb) = 0;
    PLAY_CUE(0xa77000ff);
    if (S8(o, 0x4e5) > S8(o, 0x4cd)) {
        U8(o, 8) = 0x3f;
        S16(o, 0x4a) = 0xb8;
        PLAY_CUE(0xa01130ff);
        SET_STATE_FN(o);
        return;
    }
    uint32_t fl = U32(o, 0xc);
    U8(o, 8) = 0x43;
    S16(o, 0x4a) = 0xb9;
    U32(o, 0xc) = fl | 4;
    CALL(void, __cdecl, 0x414650, (uint16_t))(0x1388);
    PLAY_CUE(0xa01131ff);
    CALL(void, __cdecl, 0x419ae0, (void))();              /* Prj_KillAllThrown */
    SET_STATE_FN(o);
}

/* ---- render-parameter setters: arguments stored into the 0x4d01xx area ---- */
#define W(a) MEM(uint16_t, a)
#define D(a) MEM(uint32_t, a)

/* 0x437770: W[4d01d2] = packed 5-5-5 colour of the second argument with its red and blue fields swapped (and the top
 * 6 bits of the first field forced to ones before the shift). The first argument is unused. */
void __cdecl re_Gfx_SetSwapRB(uint32_t unused, uint16_t a)
{
    (void)unused;
    uint16_t hi = (uint16_t)((uint16_t)(a | 0xffe0) << 10);
    W(0x4d01d2) = hi | (uint16_t)((a & 0x7c00) >> 10) | (a & 0x3e0);
}

void __cdecl re_Gfx_Set437820(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { D(0x4d0220) = a; D(0x4d0224) = b; D(0x4d0228) = c; D(0x4d022c) = d; }
void __cdecl re_Gfx_Set437850(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { D(0x4d01e0) = a; D(0x4d01e4) = b; D(0x4d01e8) = c; D(0x4d01ec) = d; }
void __cdecl re_Gfx_Set437880(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { D(0x4d01b0) = a; D(0x4d01b4) = b; D(0x4d01b8) = c; D(0x4d01bc) = d; }
void __cdecl re_Gfx_Set4378b0(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { D(0x4d0170) = a; D(0x4d0174) = b; D(0x4d0178) = c; D(0x4d017c) = d; }
void __cdecl re_Gfx_Set4378e0(uint32_t a, uint32_t b, uint16_t c) { W(0x4d0184) = c; D(0x4d0160) = a; D(0x4d0204) = b; }
void __cdecl re_Gfx_Set437900(uint32_t a, uint32_t b, uint16_t c) { W(0x4d01d0) = c; D(0x4d0200) = a; D(0x4d01c0) = b; }
void __cdecl re_Gfx_Set437920(uint32_t a, uint32_t b, uint16_t c) { W(0x4d021a) = c; D(0x4d01c4) = a; D(0x4d01f8) = b; }
void __cdecl re_Gfx_Set437940(uint32_t a, uint32_t b, uint16_t c) { W(0x4d0182) = c; D(0x4d0230) = a; D(0x4d023c) = b; }
