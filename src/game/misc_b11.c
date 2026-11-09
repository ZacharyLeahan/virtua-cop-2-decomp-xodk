/* Lane MISC batch misc-b11 (coverage-driven): enemy attach/knock-back helpers at 0x416070-0x416420, the player
 * "hit by enemy" helpers at 0x416680-0x416a00 and the stage-clear / bonus screen at 0x416dc0-0x4172a6.
 * Enemy fields used: +0x8 state, +0xc flags, +0x10 yaw, +0x18..+0x20 vel pos, +0x58..+0x60 local pos, +0x70..+0x78 pos,
 * +0x4ce flag bits, +0x500 attach stage-object index (0xff = none), +0x502/+0x504..+0x50c attach yaw/offset.
 * Stage objects: 0x4dd160 + idx * 0x858. Player structs: 0x4cf1c0 and 0x4cf204 (0x44 apart). See docs/harness.md section 2. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define PT(p, o)  (*(uint8_t **)((uint8_t *)(p) + (o)))

/* inexact float constants as real floats (a literal would be folded as long double) */
static const float kTenth = 0.1f, kSumX = 1.04f, kSumY = 1.46f, kQ = -0.25f;
static const double kZStep = 0.01;

#define STAGE_OBJ(i)   ((uint8_t *)(uintptr_t)(0x4dd160 + (uint32_t)(i) * 0x858))
#define PLAYER0        ((uint8_t *)0x4cf1c0)
#define PLAYER1        ((uint8_t *)0x4cf204)
#define G_NEARPTR      MEM(uint8_t *, 0x52b460)   /* closest enemy found by Enemy_PickClosest */
#define G_NEARDIST     MEM(float, 0x52b464)
#define G_CLRSTEP      MEM(uint8_t, 0x52b452)     /* stage-clear screen phase */
#define G_CLRACTIVE    MEM(uint8_t, 0x52b453)
#define G_CLRTIMER     MEM(uint16_t, 0x52b450)
#define G_CLRTICK      MEM(int32_t, 0x4cf1b0)     /* tick counter of the clear screen */

#define SFX(v)               CALL(void, __cdecl, 0x431ee0, (uint32_t))(v)
#define ENEMY_SETSTATEFN(e)  CALL(void, __cdecl, 0x415e30, (uint8_t *))(e)
#define ENEMY_ATTACH(e)      CALL(void, __cdecl, 0x415f50, (uint8_t *))(e)
#define ENEMY_LAUNCH(e, a)   CALL(void, __cdecl, 0x416340, (uint8_t *, int16_t))(e, a)
#define ENEMY_LAUNCH2(e, a)  CALL(void, __cdecl, 0x416530, (uint8_t *, int16_t))(e, a)
#define PLAYER_ACTIVEID(p)   CALL(int, __cdecl, 0x416820, (uint8_t *))(p)
#define PLAYER_TAKEHIT(p)    CALL(void, __cdecl, 0x416840, (uint8_t *))(p)
#define PLAYER_DROPAMMO(p)   CALL(void, __cdecl, 0x4168c0, (uint8_t *))(p)
#define PLAYER_PENALTY(p)    CALL(void, __cdecl, 0x4168e0, (uint8_t *))(p)
#define PLAYER_TICKHIT(p)    CALL(void, __cdecl, 0x416950, (uint8_t *))(p)
#define DRAW_SPRITE(pos, a2, s3, s4) CALL(void, __cdecl, 0x4248b0, (float *, uint32_t, int16_t, int16_t))(pos, a2, s3, s4)
#define FTOL_MUL(a, b)       CALL(int16_t, __cdecl, 0x40e9a0, (float, float))(a, b)

/* 0x416070: recompute the enemy's offset (+0x504/+0x50c) on the stage object it rides after its position changed:
 * transform +0x58 through the enemy's yaw/pitch, add the object's anchor, then bring it back through the inverse
 * of the object's rotation/anchor. */
void __cdecl re_Enemy_RebaseAttachOffset(uint8_t *e)
{
    float p[3], q[3];
    uint8_t *o;

    if (U8(e, 0x500) == 0xff)
        return;
    o = STAGE_OBJ(U8(e, 0x500));
    Mat_PushUnit();
    Mat_RotY(S16(o, 0x27a));
    Mat_RotX(S16(o, 0x278));
    Mat_RotZ(S16(o, 0x27c));
    Mat_Translate(FL(e, 0x504), FL(e, 0x508), FL(e, 0x50c));
    Mat_RotY(S16(e, 0x502));
    Mat_RotX(S16(e, 0x10));
    Mat_TransformPoint(FL(e, 0x58), FL(e, 0x5c), FL(e, 0x60), p);
    Mat_Pop();
    p[0] = FL(o, 0x8c) + p[0];
    p[1] = FL(o, 0x90) + p[1];
    p[2] = FL(o, 0x94) + p[2];
    Mat_PushUnit();
    Mat_RotZ((int16_t)-S16(o, 0x27c));
    Mat_RotX((int16_t)-S16(o, 0x278));
    Mat_RotY((int16_t)-S16(o, 0x27a));
    Mat_Translate(-FL(o, 0x8c), -FL(o, 0x90), -FL(o, 0x94));
    Mat_TransformPoint(p[0], p[1], p[2], q);
    Mat_Pop();
    FL(e, 0x504) = q[0];
    FL(e, 0x50c) = q[2];
    ENEMY_ATTACH(e);
}

/* 0x416210: for every kind-3 task whose centre is within 0.5 in y and inside its radius (xz) of the enemy, knock the
 * enemy away from it (Enemy_StartLaunch with the angle from the task centre). */
void __cdecl re_Enemy_CheckHitByBlast(uint8_t *e)
{
    uint8_t *n;
    float px, pz, py;

    if (!MEM(uint8_t, 0x52b468))
        return;
    if (!(U8(e, 0x4ce) & 0x3f))
        return;
    if (U32(e, 0xc) & 0x14)
        return;
    px = FL(e, 0x18);
    pz = FL(e, 0x20);
    py = FL(e, 0x1c);
    for (n = g_taskList; n; n = PT(n, 0xc)) {
        float *c;
        float dx, dz, dy, sum, ady;
        long double a2, b2, r2;
        union { float f; int32_t i; } u;

        if (U8(n, 1) != 3)
            continue;
        c = (float *)PT(n, 4);
        dx = c[1] - px;
        dz = c[3] - pz;
        dy = c[2] - py;
        ady = !(dy > 0.0f) ? -dy : dy;
        u.f = ady;
        if (u.i > 0x3f000000)
            continue;
        a2 = (long double)dx * dx;
        b2 = (long double)dz * dz;
        r2 = (long double)c[4] * c[4];
        sum = (float)(a2 + b2);
        if (r2 < sum)
            continue;
        u.f = sum;
        if (u.i <= 0)
            continue;
        ENEMY_LAUNCH(e, Math_Atan2(FL(e, 0x78) - c[3], FL(e, 0x70) - c[1]));
    }
}

/* 0x416340: launch the enemy away from a hit at direction ang: speed 0.1 along it, state 7 (flung). */
void __cdecl re_Enemy_StartLaunch(uint8_t *e, int16_t ang)
{
    uint32_t flags;
    uint8_t st;

    U32(e, 0x18) = U32(e, 0x70);
    U32(e, 0x1c) = U32(e, 0x74);
    U32(e, 0x20) = U32(e, 0x78);
    S16(e, 0x12) = (int16_t)(ang - 0x8000);
    U32(e, 0x34) = 0xbc67ecb4u;
    FL(e, 0x24) = (float)(Math_SinLut(ang) * kTenth);
    FL(e, 0x2c) = (float)(Math_CosLut(ang) * kTenth);
    S16(e, 0x4a) = 0x51;
    U32(e, 0x28) = 0x3e23d70au;
    CALL(void, __cdecl, 0x41a260, (uint8_t *))(e);
    st = U8(e, 8);
    flags = U32(e, 0xc);
    U8(e, 0x550) = 0;
    U8(e, 0xb) = 0;
    flags |= 0x10;
    U8(e, 0x4e7) = 0;
    U8(e, 9) = st;
    U32(e, 0xc) = flags;
    U8(e, 8) = 7;
    U8(e, 0x4cd) = 3;
    U8(e, 0x500) = 0xff;
    ENEMY_SETSTATEFN(e);
}

/* 0x4163f0: reaction of an enemy riding a stage object (type 0x1c = door/hatch: state 8; type 0x12: launch away
 * from the object; types 8/0xd: launch away from the object's centre). */
void __cdecl re_Enemy_CheckAttachReact(uint8_t *e)
{
    uint8_t *o;
    uint8_t t;

    if (S16(g_stageCtx, 0x18) != 0)
        return;
    if (U8(e, 0x4ce) & 0xc0)
        return;
    if (U8(e, 0x500) == 0xff)
        return;
    o = STAGE_OBJ(U8(e, 0x500));
    t = U8(o, 5);
    if (t == 0x1c) {
        uint32_t flags;
        if (U8(o, 7) != 3)
            return;
        if (U8(o, 8) != 2)
            return;
        if (U32(e, 0xc) & 0x10)
            return;
        SFX(0xa01124ffu);
        U8(e, 0x4d9) = 0;
        U8(e, 0x550) = 0;
        U8(e, 0x590) = 0;
        flags = U32(e, 0xc);
        flags |= 0x10;
        U8(e, 0x4e7) = 0;
        U8(e, 0x500) = 0xff;
        U8(e, 8) = 8;
        U32(e, 0xc) = flags;
        ENEMY_SETSTATEFN(e);
        return;
    }
    if (t == 0x12) {
        if (U8(o, 8) == 1) {
            if (U8(e, 8) == 0x1c)
                return;
            ENEMY_LAUNCH2(e, S16(e, 0x12));
        }
        if (U32(e, 0xc) & 0x14)
            U32(o, 0x38) = 0x41dcf0u;
    }
    if (U32(e, 0xc) & 0x14)
        return;
    t = U8(o, 5);
    if (t != 8 && t != 0xd)
        return;
    if (U8(o, 8) != 1)
        return;
    ENEMY_LAUNCH2(e, Math_Atan2(FL(e, 0x78) - FL(o, 0x94), FL(e, 0x70) - FL(o, 0x8c)));
}

/* 0x4165b0: keep the enemy closest (sum of |dx|+|dy|+|dz|) to the camera point 0x4db8b8 in 0x52b460/0x52b464. */
void __cdecl re_Enemy_PickClosest(uint8_t *e)
{
    float a, b, c, d;
    long double sum;

    if (!(U8(e, 0x553) & 0xf0))
        return;
    d = (float)(MEM(float, 0x4db8b8) - FL(e, 0x70));
    a = !(d > 0.0f) ? -d : d;
    d = (float)(MEM(float, 0x4db8bc) - FL(e, 0x74));
    b = !(d > 0.0f) ? -d : d;
    d = (float)(MEM(float, 0x4db8c0) - FL(e, 0x78));
    c = !(d > 0.0f) ? -d : d;
    sum = (long double)a + b;
    sum = sum + c;
    if (sum < G_NEARDIST) {
        G_NEARPTR = e;
        G_NEARDIST = (float)sum;
    }
}

/* 0x416680: an enemy shoots at the player(s) it targets (kind = 2 also spawns the muzzle effect at the camera). */
void __cdecl re_Enemy_AttackPlayers(uint8_t *e, uint8_t kind)
{
    int mask = 0;
    uint8_t f = U8(e, 0x4e6);

    if (f == 0) {
        if (U32(e, 0x98) > 0x80000000u) {
            mask = PLAYER_ACTIVEID(PLAYER0);
            if (mask == 0)
                mask = PLAYER_ACTIVEID(PLAYER1);
        } else {
            mask = PLAYER_ACTIVEID(PLAYER1);
            if (mask == 0)
                mask = PLAYER_ACTIVEID(PLAYER0);
        }
    } else {
        if (f & 1) {
            mask = 1;
            if ((uint8_t)PLAYER_ACTIVEID(PLAYER0) == 0)
                mask = PLAYER_ACTIVEID(PLAYER1);
        }
        if (U8(e, 0x4e6) & 2) {
            if ((uint8_t)PLAYER_ACTIVEID(PLAYER1) != 0)
                mask |= 2;
            else
                mask |= PLAYER_ACTIVEID(PLAYER0);
        }
    }
    if (mask == 0)
        return;
    U8(g_stageCtx, 9) = 6;
    if (mask & 1) {
        MEM(uint8_t, 0x4cf1f1) = kind;
        PLAYER_TAKEHIT(PLAYER0);
    }
    if (mask & 2) {
        MEM(uint8_t, 0x4cf235) = kind;
        PLAYER_TAKEHIT(PLAYER1);
    }
    if (kind == 2) {
        float out[3];
        Mat_PushUnit();
        Mat_Translate(MEM(float, 0x4db8b8), MEM(float, 0x4db8bc), MEM(float, 0x4db8c0));
        Mat_RotY(MEM(int16_t, 0x4db8b4));
        Mat_RotX(MEM(int16_t, 0x4db8b2));
        Mat_TransformPoint(0.0f, kQ, 1.0f, out);
        Mat_Pop();
        CALL(void, __cdecl, 0x412f30, (float, float, float))(out[0], out[1], out[2]);
    }
}

/* 0x416820: player id (signed byte at +0) when the player struct is in state 2 and +6 is 0, else 0. */
int __cdecl re_Player_ActiveId(uint8_t *p)
{
    if (U8(p, 1) == 2 && U8(p, 6) == 0)
        return S8(p, 0);
    return 0;
}

/* 0x416840: the player is hit: lose ammo / take the penalty, flash timers, reset the cursor style. */
void __cdecl re_Player_TakeHit(uint8_t *p)
{
    uint8_t *q;

    if (S16(g_stageCtx, 0x18) == 7) {
        U8(p, 6) = 0x3c;
        q = PT(p, 0xc);
        if (U8(q, 0x3a) != 0) {
            U8(q, 0x3a) = 0;
            CALL(void, __cdecl, 0x40d200, (uint8_t *))(PT(p, 0xc));
        }
        MEM(int32_t, 0x4d4514) = 1;
        return;
    }
    PLAYER_DROPAMMO(p);
    PLAYER_PENALTY(p);
    U8(p, 0x37) = (uint8_t)(U8(p, 0x37) + 1);
    U8(p, 5) = 0x14;
    U8(p, 6) = 0x3c;
    q = PT(p, 0xc);
    if (U8(q, 0x3a) != 0) {
        U8(q, 0x3a) = 0;
        CALL(void, __cdecl, 0x40d200, (uint8_t *))(PT(p, 0xc));
    }
}

/* 0x4168c0: decrement the lives/credit byte +2 (re-storing +3 when equal). */
void __cdecl re_Player_DropAmmo(uint8_t *p)
{
    uint8_t cl = U8(p, 2);
    if (U8(p, 3) == cl)
        U8(p, 3) = cl;
    U8(p, 2) = (uint8_t)(cl - 1);
}

/* 0x4168e0: when the game is in a stage (0x786aa0 state +7 set) reset the player's combo and cut +0x28 by 2 (min 1). */
void __cdecl re_Player_Penalty(uint8_t *p)
{
    uint8_t *s = MEM(uint8_t *, 0x786aa0);
    int8_t cl;

    if (U8(s, 7) == 0)
        return;
    U8(p, 0x2a) = 0;
    U8(p, 7) = 1;
    cl = S8(p, 0x28);
    if (cl != 1)
        U8(p, 0x2b) = 0x14;
    cl = (int8_t)(cl - 2);
    S8(p, 0x28) = cl;
    if (cl < 1)
        S8(p, 0x28) = 1;
}

/* 0x416920: per tick: run Player_TickHit for each player whose flag byte is set. */
void __cdecl re_Player_TickHitBoth(void)
{
    if (MEM(uint8_t, 0x4cf1c5))
        PLAYER_TICKHIT(PLAYER0);
    if (MEM(uint8_t, 0x4cf209))
        PLAYER_TICKHIT(PLAYER1);
}

/* 0x416950: hit-flash countdown (+5) of a player; every third tick one of two hit-reaction calls. */
void __cdecl re_Player_TickHit(uint8_t *p)
{
    int8_t al;
    uint8_t *flag;

    if (U8(p, 5) == 0x14)
        MEM(uint8_t, 0x52b45b + S8(p, 0)) = 0;
    al = (int8_t)(U8(p, 5) - 1);
    U8(p, 5) = (uint8_t)al;
    if (!(U8(p, 0x31) & 0x4f))
        return;
    if (al % 3 == 0) {
        CALL(void, __cdecl, 0x4104e0, (uint8_t *))(p);
        MEM(uint8_t, 0x52b45b + S8(p, 0)) = 0;
        return;
    }
    if (U8(PT(p, 0x3c), 1) & 0xc) {
        MEM(uint8_t, 0x52b45b + S8(p, 0)) = 2;
        CALL(void, __cdecl, 0x4103d0, (uint8_t *))(p);
        return;
    }
    flag = (uint8_t *)(uintptr_t)(0x52b45b + S8(p, 0));
    if (*flag == 0)
        *flag = U8(g_stageCtx, 4);
    CALL(void, __cdecl, 0x4103d0, (uint8_t *))(p);
}

/* 0x4169e0: the enemy lets go of the stage object it rides (types 8/0xd, state 1): clear its slot. */
void __cdecl re_Enemy_DetachFromObj(uint8_t *e)
{
    uint8_t *o;
    uint8_t t;

    if (U8(e, 0x500) == 0xff)
        return;
    o = STAGE_OBJ(U8(e, 0x500));
    t = U8(o, 5);
    if (t != 8 && t != 0xd)
        return;
    if (U8(o, 8) != 1)
        return;
    {
        uint8_t *q = PT(e, 0x5c8);
        U8(e, 0) = 0;
        U8(e, 0x500) = 0xff;
        U8(q, 0) = 0;
        q = PT(e, 0x5c8);
        U8(q, 1) = 0xff;
    }
}

/* 0x416dc0: stage-clear screen: when the tick counter hits one of the 4 table ticks (0x46dce0: word tick, word timer)
 * start that phase. */
void __cdecl re_Clear_StartPhase(void)
{
    uint32_t i;
    uint8_t *tbl = (uint8_t *)0x46dce0;

    if (G_CLRACTIVE == 1)
        return;
    for (i = 0; i < 4; i++) {
        if ((int32_t)U16(tbl, i * 4) == G_CLRTICK)
            break;
    }
    if (i == 4)
        return;
    G_CLRTIMER = U16(tbl, i * 4 + 2);
    G_CLRSTEP = (uint8_t)i;
    G_CLRACTIVE = 1;
}

/* 0x416e10: stage-clear screen: count down the phase timer; on expiry end the phase (phase 5 may set the bonus
 * flag and switch the mode); then the common tick and the drawing. */
#ifdef VC2_WASM
void __cdecl re_Clear_TickPhase(void)
{
    uint16_t t = *(uint16_t *)(uintptr_t)0x52b450;
    if (t == 0) {
        uint8_t step = *(uint8_t *)(uintptr_t)0x52b452;
        (*(uint32_t *)(uintptr_t)0x4cf1b0)++;
        *(uint8_t *)(uintptr_t)0x52b453 = 0;
        if (step == 5) {
            if ((*(uint16_t *)(uintptr_t)0x52b8fc & 0x400) && (*(uint16_t *)(uintptr_t)0x52b94c & 0x400)) *(uint8_t *)(uintptr_t)0x52b454 = 1;
            *(uint16_t *)(uintptr_t)0x4cf120 = 2;
        }
    } else *(uint16_t *)(uintptr_t)0x52b450 = t - 1;
    CALL(void, __cdecl, 0x424ea0, (void))();
    CALL(void, __cdecl, 0x40f030, (uint32_t))(0x4cf1c0);
    CALL(void, __cdecl, 0x416f90, (void))();
}
#else
__attribute__((naked)) void __cdecl re_Clear_TickPhase(void)
{
    /* C equivalent: t = G_CLRTIMER; if (t) G_CLRTIMER = t - 1; else { G_CLRTICK++; G_CLRACTIVE = 0;
     * if (G_CLRSTEP == 5) { if ((w52b8fc & 0x400) && (w52b94c & 0x400)) b52b454 = 1; w4cf120 = 2; } }
     * Arc_CommonTick(); 0x40f030(player0); tail jump to Clear_DrawPhase. It is naked because the original tail-jumps
     * (no extra frame): the draw code below reads stale stack slots, so the stack depth must be identical. */
    __asm__ volatile(
        "movw 0x52b450, %ax\n\t"
        "testw %ax, %ax\n\t"
        "jne 1f\n\t"
        "movb 0x52b452, %cl\n\t"
        "incl 0x4cf1b0\n\t"
        "movb $0, 0x52b453\n\t"
        "cmpb $5, %cl\n\t"
        "jne 2f\n\t"
        "movl $0x400, %eax\n\t"
        "testw %ax, 0x52b8fc\n\t"
        "je 3f\n\t"
        "testw %ax, 0x52b94c\n\t"
        "je 3f\n\t"
        "movb $1, 0x52b454\n"
        "3:\n\t"
        "movw $2, 0x4cf120\n\t"
        "jmp 2f\n"
        "1:\n\t"
        "decw %ax\n\t"
        "movw %ax, 0x52b450\n"
        "2:\n\t"
        "movl $0x424ea0, %eax\n\t"
        "call *%eax\n\t"
        "pushl $0x4cf1c0\n\t"
        "movl $0x40f030, %eax\n\t"
        "call *%eax\n\t"
        "addl $4, %esp\n\t"
        "movl $0x416f90, %eax\n\t"
        "jmp *%eax\n\t");
}
#endif

/* 0x416e80: stage-clear screen: at the 6 table ticks (0x46dcc8: word tick, byte, byte) project a point of the
 * stage matrix to the screen and set up the bonus counter (0x52b904..0x52b91e). */
void __cdecl re_Clear_SetupBonus(void)
{
    int32_t tick = G_CLRTICK;
    uint32_t i;
    uint8_t *tbl = (uint8_t *)0x46dcc8;
    float cx, cy, cz, d;
    int16_t sx, sy;

    MEM(uint8_t, 0x52b8f2) = 0;
    for (i = 0; i < 6; i++) {
        if ((int32_t)U16(tbl, i * 4) == tick)
            break;
    }
    if (i == 6)
        return;
    Mat_Push();
    Mat_Multiply((const float *)(uintptr_t)(0x52bd1c + (U8(tbl, i * 4 + 2) * 31 + U8(tbl, i * 4 + 3)) * 48));
    CALL(void, __cdecl, 0x40e9b0, (float *, float *, float *))(&cx, &cy, &cz);
    d = (float)((long double)MEM(float, 0x4cf260) / cz);
    sx = FTOL_MUL(cx, d);
    sy = FTOL_MUL(cy, d);
    Mat_Pop();
    MEM(uint16_t, 0x52b904) = (uint16_t)sx;
    MEM(uint16_t, 0x52b906) = (uint16_t)sy;
    MEM(uint8_t, 0x52b91d) = 1;
    MEM(uint16_t, 0x52b91e) = 2;
    MEM(uint16_t, 0x52b918) = (uint16_t)(MEM(uint16_t, 0x52b918) - 1);
    if (MEM(uint16_t, 0x52b918) == 0)
        MEM(uint8_t, 0x52b91a) = 1;
    MEM(uint8_t, 0x52b8f2) = 1;
    SFX(0xa01102ffu);
}

/* 0x416f90: stage-clear screen: draw the phase's sprites (table 0x46dcf0, 12 bytes each, and the 0x46ddd0 pair). */
void __cdecl re_Clear_DrawPhase(void)
{
    uint8_t cl, bl;
    float s4 = 0.0f, s8 = 0.0f;
    float pos[4];
    uint32_t k;
    uint8_t *s;

    if (G_CLRSTEP == 3 && G_CLRTICK >= 0x1a4 && G_CLRTIMER > 0x131)
        return;
    cl = G_CLRSTEP;
    bl = MEM(uint8_t, 0x52b449);
    MEM(uint16_t, 0x4c8e48) = 0x1002;
    MEM(uint16_t, 0x4c8e58) = 0x1002;
    if (bl == 0) {
        s = MEM(uint8_t *, 0x786aa0);
        if (U8(s, 1) == 0) {
            if (cl == 4)
                cl = 6;
        } else if (G_CLRSTEP >= 4) {
            cl = 6;
        }
    }
    s = MEM(uint8_t *, 0x786aa0);
    if (U8(s, 1) != 0)
        cl = (uint8_t)(cl + 7);
    if (G_CLRSTEP < 2) {
        s = MEM(uint8_t *, 0x786aa0);
        if (U8(s, 3) == 1) {
            MEM(uint16_t, 0x4c8e48) = 0x1012;
            MEM(uint16_t, 0x4c8e58) = 0x1012;
            if (G_CLRSTEP == 0) {
                *(uint32_t *)&s4 = 0x42500000u;
                *(uint32_t *)&s8 = 0x430a0000u;
            } else {
                *(uint32_t *)&s4 = 0xc0e00000u;
                *(uint32_t *)&s8 = 0x42f00000u;
            }
        }
    }
    k = cl;
    pos[0] = (float)(MEM(float, 0x46dcf4 + k * 12) + s4);
    *(uint32_t *)&pos[1] = MEM(uint32_t, 0x46dcf8 + k * 12);
    pos[3] = 1.0f;
    DRAW_SPRITE(pos, MEM(uint32_t, 0x46dcf0 + k * 12), (int16_t)MEM(uint16_t, 0x46dd98 + k * 4),
                (int16_t)MEM(uint16_t, 0x46dd9a + k * 4));
    cl = G_CLRSTEP;
    if (cl >= 3)
        return;
    pos[0] = (float)(MEM(float, 0x46ddd0 + cl * 8) + s8);
    pos[1] = (float)(MEM(float, 0x46ddd4 + cl * 8) - 5.0f);
    DRAW_SPRITE(pos, 0x4c8e48, 0x56, 0x2b);
    {
        uint32_t sb;
        float x = pos[0], y = pos[1];
        memcpy(&sb, &s4, 4);
        if (sb & 0x7fffffffu)
            pos[0] = (float)(x - 43.0f);
        else
            pos[0] = (float)(x + 43.0f);
        pos[1] = (float)(y - 7.0f);
    }
    DRAW_SPRITE(pos, 0x4c8e58, 0x48, 0x2b);
}

/* 0x417150: stage-clear screen: from tick 0x1a4 handle the counter flag +0x52b91a and fall back to phase 4 / 5 when the timer is low. */
void __cdecl re_Clear_TickBonus(void)
{
    uint16_t ax;

    if (G_CLRTICK < 0x1a4)
        return;
    if (MEM(uint8_t, 0x52b91a) != 0) {
        uint8_t al = (uint8_t)(MEM(uint8_t, 0x52b91a) + 1);
        MEM(uint8_t, 0x52b91a) = al;
        if (G_CLRTIMER > 0x131)
            CALL(void, __cdecl, 0x410280, (uint8_t *, int))((uint8_t *)0x52b8f0, 1);
        else
            CALL(void, __cdecl, 0x410230, (uint8_t))(MEM(uint8_t, 0x52b8f0));
        ax = G_CLRTIMER;
        if (MEM(uint8_t, 0x52b91a) == 0)
            MEM(uint8_t, 0x52b91a) = 1;
    } else {
        ax = G_CLRTIMER;
    }
    if (ax < 0xe1)
        G_CLRSTEP = 4;
    if (ax < 0x64)
        G_CLRSTEP = 5;
}

/* 0x4171d0: stage-clear screen, from phase 3: at timer 0x3b play the cue; between 0x65 and 0x95 drift the
 * camera point (0x52b440/444/44c) and the scale; draw the result sprite. */
void __cdecl re_Clear_DrawResult(void)
{
    uint16_t ax;
    float pos[4];
    int16_t sc;

    if (G_CLRSTEP < 3)
        return;
    ax = G_CLRTIMER;
    if (ax == 0x3b) {
        MEM(uint8_t, 0x52b448) = 1;
        SFX(0xa01103ffu);
        ax = G_CLRTIMER;
    }
    if (ax < 0x96 && ax > 0x64) {
        float x, y, z;
        CALL(void, __cdecl, 0x40f740, (uint8_t *))(PLAYER0);
        x = MEM(float, 0x52b440) + kSumX;
        y = MEM(float, 0x52b444) - kSumY;
        z = (float)((long double)MEM(float, 0x52b44c) + (long double)kZStep);
        MEM(float, 0x52b440) = x;
        MEM(float, 0x52b444) = y;
        MEM(float, 0x52b44c) = z;
    }
    pos[0] = MEM(float, 0x52b440);
    pos[1] = MEM(float, 0x52b444);
    pos[3] = MEM(float, 0x52b44c);
    sc = FTOL_MUL(80.0f, MEM(float, 0x52b44c));
    DRAW_SPRITE(pos, MEM(uint32_t, 0x46de30 + (int8_t)MEM(uint8_t, 0x52b448) * 4), sc, sc);
}
