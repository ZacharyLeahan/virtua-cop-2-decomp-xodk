/* Lane MISC batch misc-b17 (coverage-driven): the 0x43e010..0x43f410 cluster = a second stage boss (stage-object with a
 * 0x4bc state-record pointer, shares the 0x4cf8e0..0x4cf915 globals with misc-b16's boss) plus a work-area object
 * (+0x730 sub-struct) updater.
 *
 * Boss2 object fields: +1 s8 player/slot, +0xa s8 side, +0xb flag, +0xc flags (bit 2 = dying), +0x10/+0x12 u16 rot,
 * +0x18/+0x1c/+0x20 float3 pos, +0x24/+0x28/+0x2c float3 step, +0x3c busy dword, +0x44 s16 event, +0x4e s16 anim frame,
 * +0x4cd s8 hit counter, +0x4e5 s8 hit limit, +0x4bc state-record pointer (run by 0x415da0), +0x502 u16 wobble phase,
 * +0x504/+0x508/+0x50c float3 move target, +0x514 s32 tick counter, +0x594 s16 move frames left.
 * Globals: 0x4cf900[slot] current move (0..0x11), 0x4cf8f0[slot] previous move, 0x4cf8e0 s8 lives, 0x4cf90a/b/d flags,
 * 0x4cf90e s8 gauge. */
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

#define MOVE_CUR(slot)  MEM(int8_t, 0x4cf900 + (slot))
#define MOVE_PREV(slot) MEM(int8_t, 0x4cf8f0 + (slot))
#define LIVES           MEM(int8_t, 0x4cf8e0)
#define BOSS_PHASE      MEM(int8_t, 0x4cf90d)
#define BOSS_GAUGE      MEM(int8_t, 0x4cf90e)

#define RUN_STATE(o)      CALL(void, __cdecl, 0x415da0, (void *))(o)
#define SET_STATE_FN(o)   CALL(void, __cdecl, 0x415e30, (void *))(o)
#define FOLD_FLAG(o)      CALL(void, __cdecl, 0x437bf0, (void *))(o)
#define PLAY_CUE(c)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define GAUGE_UPDATE(b)   CALL(void, __cdecl, 0x43de50, (uint32_t))(b)
#define SHOW_GAUGE(o)     CALL(void, __cdecl, 0x43dea0, (void *))(o)
#define THROW(o)          CALL(void, __cdecl, 0x419fd0, (void *))(o)
#define ATTACK(o, k)      CALL(void, __cdecl, 0x416680, (void *, int32_t))(o, k)
#define PICK_MOVE(o)      CALL(void, __cdecl, 0x43e9c0, (void *))(o)
#define STEP_POS(o)       CALL(void, __cdecl, 0x43ec30, (void *))(o)
#define SET_TARGET(o, n)  CALL(void, __cdecl, 0x43ebe0, (void *, uint32_t))(o, n)
#define RNG()             CALL(uint32_t, __cdecl, 0x4050b0, (void))()
/* matrix ops with the float arguments as raw bit patterns */
#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_GET(p)        CALL(void, __cdecl, 0x4417c0, (void *))(p)
#define MAT_MUL(p)        CALL(void, __cdecl, 0x4418a0, (const void *))(p)

static inline uint32_t FBITS(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* random 0..15 with the original's sign-preserving mask (the argument is always >= 0) */
static int32_t rnd16(void)
{
    uint32_t r = RNG();
    uint32_t s = (uint32_t)((int32_t)r >> 31);
    return (int32_t)((((((r ^ s) - s) & 0xf)) ^ s) - s);
}

/* 0x43e010: if the state record at (*(o+0x5cc))+4 has a zero +2 field, set it to 1. */
void __cdecl re_Boss2_ArmRecord(uint8_t *o)
{
    uint8_t *rec = (uint8_t *)U32((uint8_t *)U32(o, 0x5cc), 4);
    if (S16(rec, 2) == 0)
        S16(rec, 2) = 1;
}

/* 0x43e3b0: walk a 0x14-stride shot table (terminated by 0xff) and test each against port 1 or port 2's hit sphere;
 * returns 1 (port 1 hit), 2 (port 2 hit) or 0. */
uint8_t __cdecl re_Boss2_ShotHitsAny(uint8_t *e)
{
    if (e[0] == 0xff) return 0;
    do {
        if (MEM(uint8_t, 0x52b8f2) == 1) {
            if (CALL(uint8_t, __cdecl, 0x431df0, (void *, void *))((void *)0x52b8f0, e))
                return 1;
        } else if (MEM(uint8_t, 0x52b942) == 1) {
            if (CALL(uint8_t, __cdecl, 0x431df0, (void *, void *))((void *)0x52b940, e))
                return 2;
        }
        e += 0x14;
    } while (e[0] != 0xff);
    return 0;
}

/* 0x43e340: easing ratio of the burst: (c*k1*n - (c^2)*k1) / (a*k1*n - a^2*k1) * k3 with n = frames (s+0x5a), a = n*k2,
 * c = elapsed (s+0), all in extended precision (returned in st0). Second stack arg is unused. */
long double __cdecl re_Boss2_EaseRatio(uint8_t *o)
{
    uint8_t *s = (uint8_t *)U32(o, 4);
    long double k1 = MF(0x44dcac);
    long double n = (long double)(int32_t)S16(s, 0x5a);
    long double k1n = k1 * n;
    long double a = n * (long double)MF(0x44dcb0);
    long double d2 = a * k1n - (a * a) * k1;
    long double c = (long double)(int32_t)S16(s, 0);
    long double nn = c * k1n - (c * c) * k1;
    return (nn / d2) * (long double)MF(0x44dcb4);
}

/* 0x43e030: boss2 burst-projectile state function (state record s = *(o+4), s+2 = phase 0..5): 0 setup matrix, 1 aim at
 * the screen point and compute the per-tick step, 2 fly + draw, 3 hit (attack players), 4 spawn effect, 5 wait.
 * s+0 s16 tick, s+4 model, s+8 owner object, s+0xc/+0x10/+0x14 pos, +0x18.. step, +0x24 s16 spin, +0x28 matrix(48),
 * +0x4c/+0x50/+0x54 target offset, +0x58 hit count, +0x5a s16 flight ticks, +0x5c s8 kind, +0x60 shot table. */
void __cdecl re_Boss2_BurstState(uint8_t *o)
{
    uint8_t *s = (uint8_t *)U32(o, 4);
    float loc[12];                       /* local matrix copy (the original's 48-byte local) */
    int16_t ph = S16(s, 2);

    switch (ph) {
    case 0:
        MAT_PUSH();
        CALL(void, __cdecl, 0x441840, (const void *))((uint8_t *)U32(s, 8) + 0x22c);
        if (MEM(uint8_t, 0x4db981) != 0)
            CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(0x3f124925, 0x3f124925, 0x3f124925);
        MAT_TRANS(0, 0x3f0ccccd, MEM(uint32_t, 0x4b7448 + (int8_t)S8(s, 0x5c) * 4));
        CALL(void, __cdecl, 0x441c00, (int16_t))((int16_t)0x8000);
        if (S8(s, 0x5c) == 2)
            CALL(void, __cdecl, 0x441af0, (int16_t))(0x4000);
        MAT_GET(loc);
        MAT_GET(s + 0x28);
        MAT_POP();
        break;
    case 1:
    case 2:
        if (ph == 1) {
            float ox, oy, oz;
            U8(o, 0) = (U8(o, 0) & 0xf) | 0x20;
            S16(s, 2) = (int16_t)(S16(s, 2) + 1);
            S16(s, 0) = 0;
            U32(s, 0xc) = U32(s, 0x4c);
            U32(s, 0x10) = U32(s, 0x50);
            U32(s, 0x14) = U32(s, 0x54);
            S16(s, 0x24) = 0;
            CALL(void, __cdecl, 0x419c80, (float, float, float *, float *, float *))(176.0f, 187.5f, &ox, &oy, &oz);
            float dx = ox - FL(s, 0xc);
            float dy = oy - FL(s, 0x10);
            float dz = oz - FL(s, 0x14);
            long double r = (long double)MF(0x44dca4) / (long double)(int32_t)S16(s, 0x5a);
            FL(s, 0x18) = (float)((long double)dx * r);
            FL(s, 0x1c) = (float)((long double)dy * r);
            FL(s, 0x20) = (float)(r * (long double)dz);
            U32(s, 0x4c) = 0;
            U32(s, 0x50) = 0;
            U32(s, 0x54) = 0;
        }
        if (MEM(uint8_t, 0x4dcdae) == 0) {
            FL(s, 0xc) = FL(s, 0x18) + FL(s, 0xc);
            FL(s, 0x10) = FL(s, 0x1c) + FL(s, 0x10);
            FL(s, 0x14) = FL(s, 0x20) + FL(s, 0x14);
            S16(s, 0x24) = (int16_t)(S16(s, 0x24) - 0x200);
            int16_t t = S16(s, 0);
            S16(s, 0) = (int16_t)(t + 1);
            if (t > 0x28) S16(s, 2) = 3;
        }
        CALL(int, __cdecl, 0x441ac0, (void))();
        {
            long double e = CALL(long double, __cdecl, 0x43e340, (void *, uint32_t))(o, U32(s, 0x14));
            float y = (float)(e + (long double)FL(s, 0x10));
            MAT_TRANS(U32(s, 0xc), FBITS(y), U32(s, 0x14));
        }
        MAT_MUL(s + 0x28);
        CALL(void, __cdecl, 0x441d00, (int16_t))(S16(s, 0x24));
        MAT_GET(loc);
        MAT_POP();
        break;
    case 3:
        if (MEM(uint8_t, 0x4dcdae) != 0) break;
        ATTACK((void *)U32(s, 8), 2);
        S16(s, 2) = (int16_t)(S16(s, 2) + 1);
        /* fall through */
    case 4:
        if (S16(s, 0x58) == 0) {
            CALL(void, __cdecl, 0x43e430, (void *))(o);
            CALL(void, __cdecl, 0x412de0, (uint32_t, uint32_t, uint32_t, uint32_t))(U32(s, 0xc), U32(s, 0x10), U32(s, 0x14), 0x3f800000);
        }
        if (S8(s, 0x5c) == 2) {
            S16(s, 2) = (int16_t)(S16(s, 2) + 1);
            S16(s, 0) = 0x19;
            break;
        }
        U8(o, 0) = 2;
        break;
    case 5:
        S16(s, 0) = (int16_t)(S16(s, 0) - 1);
        if (S16(s, 0) == 0) {
            U8(o, 0) = 2;
            U8((uint8_t *)U32(s, 8), 0x519) = 1;
        }
        return;
    default:
        break;
    }

    if (S16(s, 2) <= 2) {
        MAT_PUSH();
        MAT_MUL(loc);
        CALL(void, __cdecl, 0x4421c0, (const void *))((void *)U32(s, 4));
        if (S16(s, 2) == 2) {
            MAT_TRANS(0, 0xbf0ccccd, 0);
            if (re_Boss2_ShotHitsAny((uint8_t *)U32(s, 0x60))) {
                PLAY_CUE(0xa0112dff);
                int16_t h = S16(s, 0x58);
                S16(s, 0x58) = (int16_t)(h - 1);
                if ((int16_t)(h - 1) == 0) S16(s, 2) = 4;
            }
        }
        MAT_POP();
    }
}

/* 0x43e6d0: boss2 init: sets move target from tables, picks the first move, arms the gauge on the first life. */
void __cdecl re_Boss2_Init(uint8_t *o)
{
    U8(o, 0xb) = 0;
    U8(o, 0x4e5) = 0xe;
    U32(o, 0x450) = 0x6079b0;
    U16(o, 0x10) = 0xf000;
    U8(o, 0xd7) = 1;
    MEM(uint8_t, 0x4cf90b) = 0;
    MEM(uint8_t, 0x4cf90a) = 0;
    uint8_t *g = (uint8_t *)MEM(uint32_t, 0x4cf164);
    MEM(uint8_t, 0x4eb145) = 0;
    MEM(uint8_t, 0x4cf90c) = 1;
    MEM(uint8_t, 0x4cf90d) = 0;
    MOVE_CUR((int8_t)S8(o, 1)) = 4;
    int32_t e = (int32_t)(int8_t)S8(g, 0xb) << 3;
    int32_t l = LIVES;
    uint32_t keep = U32(o, 0x1c);
    long double a = (long double)MF(0x4b7474 + e) + (long double)MF(0x4db8c0);
    long double b = ((long double)MF(0x4b7470 + e) + (long double)MF(0x4db8b8)) + (long double)MF(0x4b7458 + l * 4);
    FL(o, 0x50c) = (float)a;
    FL(o, 0x504) = (float)b;
    U32(o, 0x508) = keep;
    int32_t sd = MEM(int32_t, 0x4cf168);
    int32_t sg = sd >> 31;
    int32_t m = ((((((uint32_t)sd ^ (uint32_t)sg) - (uint32_t)sg) & 0xf) ^ (uint32_t)sg) - (uint32_t)sg);
    U16(o, 0x502) = (uint16_t)((uint32_t)m << 12);
    SET_TARGET(o, 0x1e);
    if (LIVES == 0) {
        BOSS_GAUGE = 0x46;
        MEM(uint8_t, 0x4cf912) = 0xa0;
        MEM(uint8_t, 0x4cf915) = 0xff;
        PLAY_CUE(0xa47040ff);
    }
    MEM(uint8_t, 0x4cf8e0) = (uint8_t)(MEM(uint8_t, 0x4cf8e0) + 1);
}

/* 0x43e7e0: boss2 per-tick update: bump the tick counter, count down the move timer, gauge, death cleanup, and set the
 * phase (1..5) from the tick count thresholds before running the wobble. */
void __cdecl re_Boss2_Update(uint8_t *o)
{
    int32_t c = S32(o, 0x514) + 1;
    int16_t mt = S16(o, 0x594);
    S32(o, 0x514) = c;
    if (mt > 0) S16(o, 0x594) = (int16_t)(mt - 1);
    if (U8(o, 0xa) == 0) {
        if (c == 0x2c) MEM(uint8_t, 0x4cf915) = 1;
        SHOW_GAUGE(o);
    }
    if (LIVES == 0 && U8(o, 0x4cd) == 0xff) {
        MEM(uint8_t, 0x52b330 + (int8_t)S8(o, 0xa) * 8) = 0;
        MEM(uint8_t, 0x52b331 + (int8_t)S8(o, 0xa) * 8) = 0xff;
        if (U8(o, 0xa) == 0) {
            if (MEM(uint32_t, 0x4cfc4c) != 0) PLAY_CUE(0xa47000ff);
            if (BOSS_GAUGE != 0) {
                BOSS_GAUGE = 0;
                GAUGE_UPDATE(0x40124925);
            }
        }
    }
    c = S32(o, 0x514);
    if (c < 0x5dc)      BOSS_PHASE = 1;
    else if (c < 3000)  BOSS_PHASE = 2;
    else if (c < 0x1194) BOSS_PHASE = 3;
    else if (c < 6000)  BOSS_PHASE = 4;
    else if (c < 0x1d4c) BOSS_PHASE = 5;
    CALL(void, __cdecl, 0x43ec60, (void *))(o);
}

/* 0x43e910: boss2 intro state, keyed on the tick counter (< 0x2c lean in, 0x2c flash, < 0x45 fade, 0x45 start). */
void __cdecl re_Boss2_IntroState(uint8_t *o)
{
    int32_t c = S32(o, 0x514);
    if (c < 0x2c) {
        CALL(void, __cdecl, 0x410720, (void))();
        if (S32(o, 0x514) < 0x1f) {
            STEP_POS(o);
            U16(o, 0x10) = (uint16_t)(U16(o, 0x10) + 0x110);
            return;
        }
        U16(o, 0x12) = (uint16_t)(U16(o, 0x12) + 0xa3c);
        return;
    }
    if (c == 0x2c) {
        CALL(void, __cdecl, 0x410720, (void))();
        CALL(void, __cdecl, 0x403940, (int32_t, int32_t))(1, 0);
        PLAY_CUE(0xa01607ff);
        return;
    }
    if (c < 0x45) {
        MEM(uint16_t, 0x4db8c4) = (uint16_t)(MEM(uint16_t, 0x4db8c4) - 2);
        MEM(uint16_t, 0x4db8c6) = (uint16_t)(MEM(uint16_t, 0x4db8c6) - 2);
        return;
    }
    if (c == 0x45) {
        U16(o, 0x10) = 0;
        CALL(void, __cdecl, 0x410770, (void))();
        CALL(void, __cdecl, 0x403950, (void))();
        U8(o, 0xb) = 1;
        if (((int8_t)S8(o, 0xa) % 2) == 0) PICK_MOVE(o);
        RUN_STATE(o);
    }
}

/* 0x43e9c0: pick the boss2's next move (0..0x11) for slot o[1], pick the state record + move target for it. */
void __cdecl re_Boss2_PickMove(uint8_t *o)
{
    uint32_t rec = 0;
    uint32_t cnt = (uint32_t)(uintptr_t)o;       /* the original leaves ecx = the pushed arg on the random paths */
    int32_t pick;
    int32_t slot = (int8_t)S8(o, 1);

    MOVE_PREV(slot) = MOVE_CUR(slot);
    int8_t cur = MOVE_CUR((int8_t)S8(o, 1));
    if (cur >= 0x10) {
        rec = 0x4b9670;
        pick = (int32_t)RNG() % 12;
        cnt = 0x28;
    } else if (cur >= 0xc) {
        pick = (int32_t)RNG() % 12;
    } else if (MEM(uint8_t, 0x4cf90a) == 1) {
        pick = rnd16();
    } else if (LIVES >= 3) {
        pick = rnd16();
    } else if (BOSS_PHASE < 2) {
        pick = rnd16();
    } else if (S8(o, 0x4cd) < 8) {
        pick = rnd16();
    } else {
        pick = (U32(o, 0x514) & 1) ? 0x11 : 0x10;
    }
    int8_t *cp = &MOVE_CUR((int8_t)S8(o, 1));
    if ((int32_t)*cp == pick) {
        pick++;
        if (pick > 0x11) pick = 0;
    }
    *cp = (int8_t)pick;
    if (rec == 0) {
        int8_t now = MOVE_CUR((int8_t)S8(o, 1));
        if (now < 0x10) {
            int32_t d = (int32_t)now - (int32_t)MOVE_PREV((int8_t)S8(o, 1));
            if (d == 4)       { cnt = 0x28; rec = 0x4b9598; }
            else if (d == -4) { cnt = 0x28; rec = 0x4b95b8; }
            else if (d < 0)   { cnt = 0x28; rec = 0x4b95d8; }
            else if (d > 0)   { cnt = 0x28; rec = 0x4b95f8; }
        } else {
            cnt = 0x24;
            rec = 0x4b9618;
            MEM(uint8_t, 0x4cf90a) = 1;
        }
        U8(o, 0xb) = 1;
    }
    U32(o, 0x4bc) = rec;
    uint8_t *g = (uint8_t *)MEM(uint32_t, 0x4cf164);
    int32_t idx = MOVE_CUR((int8_t)S8(o, 1));
    if (U8(g, 0xb) == 0) {
        U32(o, 0x504) = MEM(uint32_t, 0x4b7480 + MOVE_CUR((int8_t)S8(o, 1)) * 12);
        U32(o, 0x508) = MEM(uint32_t, 0x4b7484 + MOVE_CUR((int8_t)S8(o, 1)) * 12);
        U32(o, 0x50c) = MEM(uint32_t, 0x4b7488 + MOVE_CUR((int8_t)S8(o, 1)) * 12);
    } else {
        U32(o, 0x504) = MEM(uint32_t, 0x4b7558 + MOVE_CUR((int8_t)S8(o, 1)) * 12);
        U32(o, 0x508) = MEM(uint32_t, 0x4b755c + MOVE_CUR((int8_t)S8(o, 1)) * 12);
        U32(o, 0x50c) = MEM(uint32_t, 0x4b7560 + MOVE_CUR((int8_t)S8(o, 1)) * 12);
    }
    (void)idx;
    SET_TARGET(o, cnt);
}

/* 0x43ebe0: set the boss2 move: frames left (+0x594) = (s8)n, step (+0x24..) = (target - pos) / n in extended precision. */
void __cdecl re_Boss2_SetMoveTarget(uint8_t *o, int32_t n)
{
    long double d = (long double)n;
    long double dx = (long double)FL(o, 0x504) - (long double)FL(o, 0x18);
    long double dy = (long double)FL(o, 0x508) - (long double)FL(o, 0x1c);
    S16(o, 0x594) = (int16_t)(int8_t)n;
    long double dz = (long double)FL(o, 0x50c) - (long double)FL(o, 0x20);
    FL(o, 0x24) = (float)(dx / d);
    FL(o, 0x28) = (float)(dy / d);
    FL(o, 0x2c) = (float)(dz / d);
}

/* 0x43ec30: pos += step (float3). */
void __cdecl re_Boss2_StepPos(uint8_t *o)
{
    float x = FL(o, 0x24) + FL(o, 0x18);
    float y = FL(o, 0x28) + FL(o, 0x1c);
    float z = FL(o, 0x2c) + FL(o, 0x20);
    FL(o, 0x18) = x;
    FL(o, 0x1c) = y;
    FL(o, 0x20) = z;
}

/* 0x43ec60: boss2 bob: y += sin(phase) * k, phase += 0x888; unless dying (flag 4) or hidden (+0xd5), transform two probe
 * points by the object's matrix and spawn the effect (0x4469f0) at one of them, alternating by tick parity. */
void __cdecl re_Boss2_Wobble(uint8_t *o)
{
    uint32_t out1[3], out2[3];
    if (U32(o, 0xc) & 4) return;
    long double sn = CALL(long double, __cdecl, 0x4050c0, (int16_t))((int16_t)U16(o, 0x502));
    U16(o, 0x502) = (uint16_t)(U16(o, 0x502) + 0x888);
    float ny = (float)(sn * (long double)MF(0x44dcc4) + (long double)FL(o, 0x1c));
    FL(o, 0x1c) = ny;
    if (U8(o, 0xd5) != 0) return;
    MAT_PUSH();
    CALL(void, __cdecl, 0x441840, (const void *))(o + 0x16c);
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(0xbe9cbfb1, 0x3e9f4880, 0xbeba0f91, out1);
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(0xbe9cbfb1, 0x3e9f4880, 0x3eba0f91, out2);
    MAT_POP();
    uint32_t *v = (U32(o, 0x514) & 1) ? out1 : out2;
    CALL(void, __cdecl, 0x4469f0, (uint32_t, uint32_t, uint32_t, void *, uint32_t))(v[0], v[1], v[2], o, 0x3e4ccccd);
}

/* 0x43ed40: boss2 state: step toward the target while moves remain; when done pick a new move (or fall back to idle). */
void __cdecl re_Boss2_State_ED40(uint8_t *o)
{
    FOLD_FLAG(o);
    if (S16(o, 0x594) <= 0) {
        int8_t m = MOVE_CUR((int8_t)S8(o, 1));
        if (m >= 0xc && m <= 0xf) {
            PICK_MOVE(o);
            RUN_STATE(o);
            return;
        }
        U32(o, 0x4bc) = 0x4b9568;
        RUN_STATE(o);
    } else {
        STEP_POS(o);
        if (U32(o, 0x3c) == 0)
            RUN_STATE(o);
    }
}

/* 0x43edb0: boss2 throw state: count thrown objects from the event (+0x44) and phase tables, throw them, then pick the next move. */
void __cdecl re_Boss2_State_EDB0(uint8_t *o)
{
    int32_t n = 0;
    if (MEM(int8_t, 0x4eb145) < 2) {
        int16_t ev = S16(o, 0x44);
        if (ev == 1) {
            uint8_t *g = (uint8_t *)MEM(uint32_t, 0x4cf164);
            if (U8(g, 4) == 1) n = MEM(int8_t, 0x4b7637 + BOSS_PHASE);
            else               n = MEM(int8_t, 0x4b763f + BOSS_PHASE);
        } else if (ev == 10) {
            uint8_t t = MEM(uint8_t, 0x4b7630 + LIVES);
            if (t == 2 || t == 3) n = 1;
        } else if (ev == 0x15) {
            if (MEM(uint8_t, 0x4b7630 + LIVES) == 3) n = 1;
        }
    }
    if (n != 0) {
        int32_t k = n;
        do {
            n = k;
            k--;
            THROW(o);
            if (k == 0) PLAY_CUE(0xa01132ff);
        } while (n != 1);
    }
    if (U32(o, 0x3c) == 0) {
        U8(o, 0xb) = 1;
        PICK_MOVE(o);
        RUN_STATE(o);
    }
}

/* 0x43ee80: boss2 state: when idle pick a new move if the current or previous move was 0x10/0x11, else go idle. */
void __cdecl re_Boss2_State_EE80(uint8_t *o)
{
    FOLD_FLAG(o);
    if (U32(o, 0x3c) == 0) {
        int8_t slot = (int8_t)S8(o, 1);
        if (MOVE_CUR(slot) != 0x10 && MOVE_CUR(slot) != 0x11 && MOVE_PREV(slot) != 0x10 && MOVE_PREV(slot) != 0x11) {
            U32(o, 0x4bc) = 0x4b9568;
            RUN_STATE(o);
            return;
        }
        PICK_MOVE(o);
        RUN_STATE(o);
    }
}

/* 0x43eee0: boss2 attack state: step, fire the attack on the anim event (frame 0xb3 / event 5), swap model at 0xb1/9,
 * and chain to the next move when the record ends. */
void __cdecl re_Boss2_State_EEE0(uint8_t *o)
{
    FOLD_FLAG(o);
    if (S16(o, 0x594) > 0) STEP_POS(o);
    if (S16(o, 0x4e) == (int16_t)0xb3 && S16(o, 0x44) == 5) {
        int8_t *m = &MOVE_CUR((int8_t)S8(o, 1));
        if (*m == 0x10) U8(o, 0x4e6) = 1;
        if (*m == 0x11) U8(o, 0x4e6) = 2;
        ATTACK(o, 8);
    }
    if (S16(o, 0x4e) == (int16_t)0xb1 && S16(o, 0x44) == 9)
        U32(o, 0x450) = 0x6079b0;
    if (U32(o, 0x3c) == 0) {
        if (S16((uint8_t *)U32(o, 0x4bc), 0) == -1) {
            MEM(uint8_t, 0x4cf90a) = 0;
            PICK_MOVE(o);
        }
        RUN_STATE(o);
    }
}

/* 0x43efa0: boss2 falling state: if y <= floor (+0x4dc) (or unordered) mark dead (+0x4cd = 0xff), else keep falling. */
void __cdecl re_Boss2_State_EFA0(uint8_t *o)
{
    if (!(FL(o, 0x1c) > FL(o, 0x4dc))) {
        U8(o, 0x4cd) = 0xff;
        return;
    }
    CALL(void, __cdecl, 0x415ef0, (void *))(o);
    if (U32(o, 0x3c) == 0)
        S16(o, 0x4a) = 0xba;
}

/* 0x43efe0: boss2 hit: add 1 (2 for non-mode-2) to the hit counter and drop the gauge; on reaching the limit it dies
 * (state 0x37, loses a life, kills thrown objects when none left), else flinches (state 0x34). */
void __cdecl re_Boss2_Hit(uint8_t *o)
{
    uint8_t *g = (uint8_t *)MEM(uint32_t, 0x4cf164);
    uint8_t hc = U8(o, 0x4cd);
    int8_t gg;
    if (U8(g, 4) == 2) {
        U8(o, 0x4cd) = (uint8_t)(hc + 1);
        gg = (int8_t)(BOSS_GAUGE - 1);
    } else {
        U8(o, 0x4cd) = (uint8_t)(hc + 2);
        gg = (int8_t)(BOSS_GAUGE - 2);
    }
    BOSS_GAUGE = gg;
    GAUGE_UPDATE(0x40124925);
    U8(o, 0xb) = 0;
    if (S8(o, 0x4e5) > S8(o, 0x4cd)) {
        U8(o, 8) = 0x34;
        S16(o, 0x4a) = 0xb8;
        SET_STATE_FN(o);
        PLAY_CUE(0xa01130ff);
    } else {
        uint32_t fl = U32(o, 0xc);
        U8(o, 8) = 0x37;
        S16(o, 0x4a) = 0xb9;
        U32(o, 0xc) = fl | 4;
        SET_STATE_FN(o);
        PLAY_CUE(0xa01131ff);
        uint8_t b = MEM(uint8_t, 0x4cf90b);
        uint8_t l = MEM(uint8_t, 0x4cf8e0);
        MEM(uint8_t, 0x4cf90b) = (uint8_t)(b + 1);
        MEM(uint8_t, 0x4cf8e0) = (uint8_t)(l - 1);
        CALL(void, __cdecl, 0x414650, (int32_t))(1000);
        if (MEM(uint8_t, 0x4cf8e0) == 0)
            CALL(void, __cdecl, 0x419ae0, (void))();
    }
}

/* 0x43f110: init of the second work-area variant (+0x730 sub-struct, flag 1; script 0x46f2a8, or 0x46f4d8 when o[5]==5). */
void __cdecl re_StageObj_Init43f110(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    U8(w, 0x4f) = 1;
    U32(w, 0) = 0x46f2a8;
    if (U8(o, 5) == 5) U32(w, 0) = 0x46f4d8;
    U32(w, 0x48) = MEM(uint32_t, 0x471ef0 + (int8_t)S8(o, 7) * 4);
    U8(o, 0xb) = MEM(uint8_t, 0x46f748 + (int8_t)S8(o, 7));
    CALL(void, __cdecl, 0x43f1a0, (void *, void *))(o, w);
}

/* 0x43f410: step one work-area object: run its state fn (table 0x4b8690), then integrate +0x20/+0x28 velocity into the
 * owner's +0x8c/+0x94 and derive the heading (+0x27a) from the last non-zero velocity. */
void __cdecl re_StageObj_StepWork43f410(uint8_t *o, uint8_t *p)
{
    uint32_t fnidx = MEM(uint32_t, U32(p, 0));
    CALL(void, __cdecl, MEM(uint32_t, 0x4b8690 + fnidx * 4), (void *, void *))(o, p);
    if (U8(p, 0x4e) & 0x10) {
        U8(p, 0x4e) &= 0xef;
        return;
    }
    FL(p, 0x20) = FL(p, 0x14) + FL(p, 0x20);
    FL(p, 0x28) = FL(p, 0x1c) + FL(p, 0x28);
    FL(o, 0x8c) = (float)((long double)FL(p, 0x20) * (long double)MF(0x44dd00) + (long double)FL(o, 0x8c));
    FL(o, 0x94) = (float)((long double)FL(p, 0x28) * (long double)MF(0x44dd00) + (long double)FL(o, 0x94));
    if ((U32(p, 0x20) & 0x7fffffff) != 0 || (U32(p, 0x28) & 0x7fffffff) != 0) {
        U32(p, 8) = U32(p, 0x20);
        U32(p, 0x10) = U32(p, 0x28);
    }
    S16(o, 0x27a) = CALL(int16_t, __cdecl, 0x404e60, (uint32_t, uint32_t))(U32(p, 0x10), U32(p, 8));
}

/* 0x43f390: work-area object update: (variant 1 & kind 4: spin half a turn), step twice, update facing flag, copy flag
 * 0x40 from the sub-struct, then run 0x43f6a0 / 0x43f4c0 / 0x43f4e0. */
void __cdecl re_StageObj_Update43f390(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    int32_t k = (int32_t)U8(o, 0x77f) * 5 + (int32_t)(int8_t)S8(o, 7);
    if (k == 9) S16(o, 0x27a) = (int16_t)(S16(o, 0x27a) - 0x8000);
    CALL(void, __cdecl, 0x43f410, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x43f410, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x41b030, (void *))(o);
    U32(o, 0) = U32(o, 0) | (uint32_t)(U8(w, 0x4e) & 0x40);
    CALL(void, __cdecl, 0x43f6a0, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x43f4c0, (void *))(o);
    CALL(void, __cdecl, 0x43f4e0, (void *, void *))(o, w);
}
