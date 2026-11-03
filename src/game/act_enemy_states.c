/* Lane ACT, batch enm-b2: enemy state functions of tbl_EnemyState (0x46d8a8) and the helpers they share.
 * Shared helpers left as original calls: 0x437bf0 (aim bits), 0x437c10 (motion frame accumulator), 0x415da0, 0x429620, 0x4169e0.
 * Model: docs/decomp-act.md section 1b. */
#include "enm.h"

#define ECALL(va, e) CALL(void, __cdecl, va, (Enemy *))(e)
#define Enemy_AimBits(e) ECALL(0x437bf0, e)
#define Enemy_NextMotion(e) ECALL(0x415da0, e)       /* motion finished: advance / leave the state [G] */
#define Enemy_SetStateFn(e) ECALL(0x415e30, e)
#define Enemy_FrameAcc(e, v) CALL(void, __cdecl, 0x437c10, (Enemy *, uint32_t))(e, v)
#define G_CAMERA_MODE MEM(uint8_t, 0x4db8b0)            /* first byte of g_camera */
#define G_STAGE_H18 (*(int16_t *)(g_stageCtx + 0x18))

/* 0x4150d0: dying fade: blink noDraw every other tick for 0x14 ticks, then free the slot and its spawn entry. */
void __cdecl re_Enemy_DeathFade(Enemy *e)
{
    ACT_COV();
    if (e->motion != 0)
        return;
    int16_t v = e->h4d4;
    if (v >= 0x14) {
        e->active = 0;
        e->entry->live = 0;
        e->entry->slot = -1;
        return;
    }
    if (v == 0 && (e->kind & 7) != 7 && (e->kind & 0xc0) == 0)
        CALL(void, __cdecl, 0x42c4a0, (void))();
    e->noDraw = 0;
    if ((e->h4d4 & 1) == 0)
        e->noDraw = 1;
    e->h4d4 = v + 1;
}

/* 0x414c00 (state 1): idle target. */
void __cdecl re_Enemy_State414c00(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->frame == 1 && e->hasHp == 1) {
        e->targetable = 1;
        ECALL(0x429620, e);
    }
    Enemy_FrameAcc(e, e->hp);
    if ((e->kind & 7) == 7) {
        if (e->motion == 0)
            Enemy_NextMotion(e);
        return;
    }
    if (e->motion != 0)
        return;
    if (e->camTarget != 0 && G_CAMERA_MODE == 2) {
        Enemy_NextMotion(e);
        return;
    }
    if (e->targetable == 0 && G_CAMERA_MODE == 0) {
        if (e->hp == 0)
            Enemy_NextMotion(e);
        return;
    }
    if (G_STAGE_H18 == 7)
        Enemy_NextMotion(e);
}

/* 0x4150d0 caller: 0x42b010 (state 5, after hit). */
void __cdecl re_Enemy_State42b010(Enemy *e)
{
    ACT_COV();
    e->shootable = 0;
    re_Enemy_DeathFade(e);
}

/* 0x415070 (state 4). */
void __cdecl re_Enemy_State415070(Enemy *e)
{
    ACT_COV();
    if (e->attachObj != 0xff)
        ECALL(0x415f50, e);
    if (e->motion == 0) {
        e->state = 5;
        e->flags |= 4;
        Enemy_SetStateFn(e);
    } else if ((int16_t)e->frame > 0x11) {
        e->shootable = 0;
        e->state = 5;
        e->flags |= 4;
        Enemy_SetStateFn(e);
    }
}

/* 0x415150: retire the spawn entry when the script ends (script word 0xffff); else next motion. */
void __cdecl re_Enemy_State415150(Enemy *e)
{
    ACT_COV();
    EnemySpawnEntry *list = ENEMY_SPAWN_LIST;
    if (e->frame == 1) {
        e->targetable = 0;
        list[(int8_t)e->prio].slot = -1;
        list[(int8_t)e->prio].live = 0;
    }
    if (e->motion != 0)
        return;
    if (*(const uint16_t *)e->script != 0xffff) {
        Enemy_NextMotion(e);
        return;
    }
    e->active = 0;
    list[(int8_t)e->prio].slot = -1;
    list[(int8_t)e->prio].live = 0;
    list[(int8_t)e->prio].pad[0]++;
}

/* 0x4151d0: ride check: if the stage object under it is of type 1..3, vanish; else 0x414c00. */
void __cdecl re_Enemy_State4151d0(Enemy *e)
{
    ACT_COV();
    uint8_t t = *((uint8_t *)STAGE_OBJS + (uintptr_t)e->attachObj * 0x858 + 8);
    if (t == 2 || t == 1 || t == 3) {
        EnemySpawnEntry *list = ENEMY_SPAWN_LIST;
        e->targetable = 0;
        e->shootable = 0;
        e->active = 0;
        list[(int8_t)e->prio].live = 0;
        list[(int8_t)e->prio].slot = -1;
        return;
    }
    re_Enemy_State414c00(e);
}

/* 0x415300 (state 0x1b). */
void __cdecl re_Enemy_State415300(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->frame == 3)
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01121ffu);
    Enemy_FrameAcc(e, e->hp);
    if (e->motion == 0)
        Enemy_NextMotion(e);
}

/* 0x415370 (state 0xb). */
void __cdecl re_Enemy_State415370(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    re_Enemy_State415150(e);
}

/* 0x415390 (state 0xc): when the motion ends, free the slot; the spawn entry dies after 3 of them. */
void __cdecl re_Enemy_State415390(Enemy *e)
{
    ACT_COV();
    EnemySpawnEntry *list = ENEMY_SPAWN_LIST;
    Enemy_AimBits(e);
    if (e->motion == 0 && e->b518[1] == 0) {
        e->active = 0;
        list[(int8_t)e->prio].slot = -1;
        list[(int8_t)e->prio].pad[0]++;
        if (list[(int8_t)e->prio].pad[0] == 3)
            list[(int8_t)e->prio].live = 0;
    }
    if (e->frame == 0xf) {
        e->b518[1] = 1;
        ECALL(0x419f50, e);
    }
}

/* 0x415460 (state 0xf). */
void __cdecl re_Enemy_State415460(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->frame == 1 && e->hasHp != 0) {
        e->targetable = 1;
        ECALL(0x429620, e);
    }
    if (e->camTarget != 0)
        Enemy_FrameAcc(e, e->hp);
    if (e->motion == 0) {
        Enemy_NextMotion(e);
        e->targetable = 0;
        e->hasHp = 0;
    }
}

/* 0x42af40 (state 0). */
void __cdecl re_Enemy_State42af40(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    Enemy_NextMotion(e);
    ECALL(0x4169e0, e);
}

/* 0x42af70 (state 3). */
void __cdecl re_Enemy_State42af70(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if ((e->kind & 7) == 7) {
        if (MEM(int32_t, 0x4d45b0) != 0) {
            e->b09 = 3;
            e->motReq = e->motCur;
        }
        return;
    }
    if (e->frame == 1) {
        int doit = 1;
        if (G_STAGE_H18 == 7)
            doit = e->camTarget != 0 && G_CAMERA_MODE == 2;
        if (doit)
            CALL(void, __cdecl, 0x416680, (Enemy *, int))(e, 1);
    }
    if (e->motion != 0)
        return;
    if ((e->kind & 6) != 0) {
        Enemy_NextMotion(e);
        return;
    }
    e->b09 = 3;
    e->motReq = e->motCur;
}

/* 0x42b030 (state 0xd). */
void __cdecl re_Enemy_State42b030(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->motion == 0)
        Enemy_NextMotion(e);
}

/* 0x42b050 (states 0x13, shared). */
void __cdecl re_Enemy_State42b050(Enemy *e)
{
    ACT_COV();
    if (e->motion == 0)
        Enemy_NextMotion(e);
}

/* 0x42b070 (state 0x14) and 0x42b090 (state 0x15): identical code. */
void __cdecl re_Enemy_State42b070(Enemy *e)
{
    ACT_COV();
    if (e->frame == 1)
        e->entry->live = 0;
    re_Enemy_State42b050(e);
}

void __cdecl re_Enemy_State42b090(Enemy *e)
{
    ACT_COV();
    if (e->frame == 1)
        e->entry->live = 0;
    re_Enemy_State42b050(e);
}

/* 0x42b0b0 (state 0x16). */
void __cdecl re_Enemy_State42b0b0(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    re_Enemy_State42b050(e);
}

/* 0x42b0d0 (state 0x21): knocked down / thrown: motion 0x51 -> rise, then land when pos.y < w4dc (floor). */
void __cdecl re_Enemy_State42b0d0(Enemy *e)
{
    ACT_COV();
    if (e->motCur == 0x51) {
        ECALL(0x415ef0, e);
        if (e->motion == 0) {
            e->motReq = 0x51;
            goto floor;
        }
    } else if (e->motCur == 0x28 && e->motion == 0) {
        const uint32_t *wp = (const uint32_t *)e->worldPos, *wv = (const uint32_t *)e->worldVel;
        uint32_t *dp = (uint32_t *)e->pos;
        dp[0] = wp[0]; dp[1] = wp[1]; dp[2] = wp[2];
        e->w024[0] = wv[0]; e->w024[1] = wv[1]; e->w024[2] = wv[2];
        e->w024[4] = 0xbc324207u;
        e->motReq = 0x51;
        e->rot[1] += 0x800;
        e->rot[0] = (int16_t)0x8000;
    }
floor:
    if (!((long double)e->pos[1] >= (long double)*(float *)&e->w4dc)) {
        long double lim = (long double)*(float *)&e->w4dc + (long double)MEM(float, 0x44d88c);
        e->rot[0] = 0;
        e->motReq = 0x4f;
        e->pos[1] = *(float *)&e->w4dc;
        if (lim >= (long double)*(float *)&e->w4f4)
            e->motReq = 0x50;
        e->state = 5;
        e->flags = 4;
        Enemy_SetStateFn(e);
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
    }
}

/* ---- enm-b3 ----
 * Velocity/accel vector of the "thrown" states lives in w024[] (0x24..0x38, float bits): v = [0x24, 0x28, 0x2c], gravity at [0x34].
 * Comparisons are done on long double because the original compares unrounded x87 sums (fcom after fadd); `!(a >= b)` / `!(a > b)`
 * reproduce the unordered case (C0 set). */
#define EW(e, i) (*(float *)&(e)->w024[i])
/* x87: the original stores each float to memory and reloads it (rounded); GCC would forward the extended value. VF() forces the reload. */
#define VF(x) (*(volatile float *)&(x))
#define COPY3(dst, src) do { ((uint32_t *)(dst))[0] = ((const uint32_t *)(src))[0]; ((uint32_t *)(dst))[1] = ((const uint32_t *)(src))[1]; ((uint32_t *)(dst))[2] = ((const uint32_t *)(src))[2]; } while (0)

/* 0x415560 (stage2): launched backwards along rot[1], then falls with gravity until pos.y reaches the floor (w4dc). */
void __cdecl re_Enemy_State415560(Enemy *e)
{
    ACT_COV();
    if (e->frame == 1) {
        if (e->attachObj != 0xff) {
            e->attachObj = 0xff;
            e->rot[1] = (int16_t)(0x8000 - e->attachRot);
        }
        EW(e, 0) = (float)(Math_SinLut(e->rot[1]) * MEM(float, 0x44d398));
        e->w024[1] = 0x3df5c28fu;
        EW(e, 2) = (float)(Math_CosLut(e->rot[1]) * MEM(float, 0x44d3a0));
        e->w024[4] = 0xbc85cd7cu;
        return;
    }
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    e->pos[0] = VF(EW(e, 0)) + e->pos[0];
    e->pos[1] = VF(EW(e, 1)) + e->pos[1];
    e->pos[2] = VF(EW(e, 2)) + e->pos[2];
    if (!((long double)VF(e->pos[1]) > (long double)*(float *)&e->w4dc)) {
        *(uint32_t *)&e->pos[1] = e->w4dc;
        Enemy_NextMotion(e);
    }
}

/* 0x4159a0 (stage2): like 0x42b0d0 but arrives from motion 0x53 (thrown): copy world velocity, face up, then land on the floor. */
void __cdecl re_Enemy_State4159a0(Enemy *e)
{
    ACT_COV();
    if (e->motCur == 0x51) {
        ECALL(0x415ef0, e);
        if (e->motion == 0)
            e->motReq = 0x51;
    }
    if (e->motion == 0 && e->motCur == 0x53) {
        if (e->attachObj != 0xff)
            e->attachObj = 0xff;
        EW(e, 0) = e->worldVel[0] * MEM(float, 0x44d3b8);
        EW(e, 2) = e->worldVel[2] * MEM(float, 0x44d3b8);
        e->motReq = 0x51;
        e->w024[1] = *(const uint32_t *)&e->worldVel[1];
        e->rot[0] = (int16_t)0xc000;
        ECALL(0x415e50, e);
        ECALL(0x415ef0, e);
    }
    if (!((long double)VF(EW(e, 1)) + (long double)e->pos[1] >= (long double)*(float *)&e->w4dc)) {
        e->pos[1] = *(float *)&e->w4dc;
        e->flags |= 4;
        e->state = 5;
        e->rot[0] = 0;
        Enemy_SetStateFn(e);
        ECALL(0x41a260, e);
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
        if ((long double)*(float *)&e->w4dc + (long double)MEM(float, 0x44d3bc) > (long double)*(float *)&e->w4f4)
            e->motReq = 0x50;
        else
            e->motReq = 0x4f;
    }
}

/* 0x415aa0 (stage2): motion 0x33 launches (-> 0x34), 0x34 flies until the floor-ish height (w4dc + K) reaches worldPos.y, then state 5 / motion 0x35. */
void __cdecl re_Enemy_State415aa0(Enemy *e)
{
    ACT_COV();
    int16_t cur = e->motCur;
    if (cur == 0x33) {
        int16_t r = e->rot[1];
        e->w024[3] = 0;
        e->w024[5] = 0;
        e->w024[4] = 0xbc85cd7cu;
        e->w024[1] = 0x3d23d70au;
        e->motReq = 0x34;
        EW(e, 0) = (float)(Math_SinLut(r) * MEM(float, 0x44d3c4));
        EW(e, 2) = (float)(Math_CosLut(e->rot[1]) * MEM(float, 0x44d3c4));
        e->rot[2] = 0;
        e->rot[0] = 0;
        COPY3(e->pos, e->worldPos);
        return;
    }
    if (cur != 0x34)
        return;
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    e->pos[0] = VF(EW(e, 0)) + e->pos[0];
    long double a = (long double)VF(EW(e, 1)) + (long double)e->pos[1];
    long double b = (long double)VF(EW(e, 2)) + (long double)e->pos[2];
    long double c = (long double)*(float *)&e->w4dc + (long double)MEM(float, 0x44d3c8);
    e->pos[1] = (float)a;
    e->pos[2] = (float)b;
    if (!(c < (long double)e->worldPos[1])) {
        COPY3(e->pos, e->worldPos);
        e->flags |= 4;
        e->state = 5;
        e->motReq = 0x35;
        Enemy_SetStateFn(e);
        return;
    }
    if (e->motion == 0) {
        e->motReq = cur;
        COPY3(e->pos, e->worldPos);
    }
}

/* 0x414cd0 (state 9, the "hit" state; ran in all 3 recordings): clears the per-hit transient fields, then by kind:
 * AI classes 8/0x10/0x18/0x20 (jump table 0x414f98 via byte tbl 0x414fac; any other kind with bits in 0x38 returns) run their own
 * hit handler.  Plain enemies (kind & 0x38 == 0) pick the reaction from the previous hit bone (old hitBone) in the table
 * 0x48ad74[b4cd] -> list[b4d3] of 8-byte {bone, motion, state, d6} records ended by 0xffff.
 * 0x414fd0 (dead-kind check; kind & 0xc0 -> state 5 + 0x415020) and 0x415840 are left as original calls. */
void __cdecl re_Enemy_State414cd0(Enemy *e)
{
    ACT_COV();
    uint32_t bone;
    e->h4da = 0;
    e->targetable = 0;
    bone = e->hitBone;
    uint8_t dk = e->drawKind;
    e->camTarget = 0;
    e->motSpeed = 0;
    e->aim = 0;
    e->hitBone = 0;
    if (!(dk & 0x20))
        e->drawKind = 0;
    if ((e->kind & 0x38) != 0) {
        uint32_t k = (uint32_t)((int32_t)(int8_t)e->kind - 8);
        if (k > 0x18)
            return;
        switch (k) {
        case 0x00: ECALL(0x43dab0, e); break;
        case 0x08: ECALL(0x43efe0, e); break;
        case 0x10: ECALL(0x426530, e); break;
        case 0x18: ECALL(0x437690, e); break;
        default: break;
        }
        return;
    }
    e->rot[1] = e->h4d0;
    e->b4cd++;
    if (e->b4f3 != 0) {
        CALL(void, __cdecl, 0x412060, (uint32_t, uint32_t, uint32_t, uint32_t))(e->b4f3, *(uint32_t *)&e->worldPos[0], *(uint32_t *)&e->worldPos[1], *(uint32_t *)&e->worldPos[2]);
        e->b4f3 = 0;
    }
    uint8_t hb = e->hitBits & 3;
    if (hb == 3)
        e->b592++;
    else
        ((uint8_t *)e)[0x590 + hb]++;
    if (CALL(int, __cdecl, 0x414fd0, (Enemy *))(e) == 1)
        return;
    if (e->b09 == 0x17 || e->b09 == 0x19 || e->b09 == 0x18)
        e->b4cf = 2;
    if ((e->kind & 7) == 7) {
        uint32_t snd = (((const uint8_t *)e->entry->rec)[4] == 0x35) ? 0xa02903ffu : 0xa02901ffu;
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(snd);
        e->state = 5;
        e->motReq = 0xe1;
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
        Enemy_SetStateFn(e);
        MEM(int32_t, 0x4d4644) = 1;
        return;
    }
    MEM(int32_t, 0x4d45d8)++;
    if (e->b4cf != 0) {
        ECALL(0x415840, e);
        return;
    }
    if (e->b4d2 != 0) {
        e->shootable = 0;
        e->state = 5;
        e->flags |= 4;
        Enemy_SetStateFn(e);
        const uint8_t *t = (const uint8_t *)(uintptr_t)0x48ad88 + (int32_t)(int8_t)e->b4d2 * 2;
        e->motReq = t[0];
        e->noShadow ^= t[1];
        return;
    }
    int8_t n = (int8_t)e->b4cd;
    if (n >= 3) {
        ECALL(0x41a260, e);
        e->state = 5;
        e->flags |= 4;
        e->motReq = 0x4e;
        Enemy_SetStateFn(e);
        return;
    }
    const uint8_t *const *tbl = *(const uint8_t *const *const *)((uintptr_t)0x48ad74 + (int32_t)n * 4);
    const uint8_t *p = tbl[(int8_t)e->pad4d3];
    for (; *(const uint16_t *)p != 0xffff; p += 8) {
        if ((int32_t)*(const int16_t *)p != (int32_t)bone)
            continue;
        e->motReq = *(const int16_t *)(p + 2);
        e->state = (int8_t)p[4];
        e->noShadow = p[6];
        if (p[4] == 4) {
            e->flags |= 2;
        } else if (p[4] == 5) {
            e->flags |= 4;
            ECALL(0x41a260, e);
        }
        Enemy_SetStateFn(e);
        return;
    }
    e->flags |= 2;
    e->state = 4;
    e->motReq = 0x31;
    Enemy_SetStateFn(e);
}

/* 0x415840 (called from state 9 when b4cf != 0; ran in stages 1-3): knock-back variants by b4cf (1..7) -> state 0x1d..0x23 and a motion,
 * then the common tail stores the floor height in w4f4 and goes to state 9's follow-up (b09 = 9, flags |= 8). */
void __cdecl re_Enemy_Hit415840(Enemy *e)
{
    ACT_COV();
    static const struct { uint32_t snd; uint8_t state; uint16_t mot; uint8_t flag; } t[7] = {
        { 0xa01124ffu, 0x1d, 0x53, 0 }, { 0xa01123ffu, 0x1e, 0x33, 0 }, { 0xa01123ffu, 0x1f, 0x33, 0 },
        { 0xa01123ffu, 0x20, 0x2b, 0 }, { 0xa01124ffu, 0x21, 0x28, 0 }, { 0xa01124ffu, 0x22, 0x2a, 0 }, { 0xa01124ffu, 0x23, 0x28, 0 } };
    uint32_t i = (uint32_t)((int32_t)(int8_t)e->b4cf - 1);
    if (i <= 6) {
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(t[i].snd);
        e->state = t[i].state;
        switch (i) {
        case 0: e->motReq = 0x53; break; /* the original does NOT set attachObj here */
        case 1: case 2:
            e->motReq = 0x33;
            ECALL(0x41a260, e);
            ECALL(0x415f50, e);
            goto attach;
        case 3: e->motReq = 0x2b; ECALL(0x41a260, e); break;
        case 4: e->attachObj = 0xff; e->motReq = 0x28; ECALL(0x41a260, e); break;
        case 5: e->motReq = 0x2a; break;
        default: e->motReq = 0x28;
        attach:
            e->attachObj = 0xff;
            break;
        }
    }
    uint32_t w = *(uint32_t *)&e->pos[1];
    e->w4f4 = w;
    e->shootable = 0;
    e->targetable = 0;
    e->b09 = 9;
    e->flags |= 8;
    Enemy_SetStateFn(e);
}

/* ---- UNVERIFIED (no recording runs these; hooks are commented out in hooks_act.inc) ---- */

/* 0x4152d0: state 5 with motion 0x65. */
void __cdecl re_Enemy_State4152d0(Enemy *e)
{
    ACT_COV();
    e->motReq = 0x65;
    e->state = 5;
    e->flags |= 4;
    Enemy_SetStateFn(e);
}

/* Shared body of 0x415230 and 0x4157a0 (identical code): tumble forward (rot[0] -= 0x600) until w4dc reaches worldPos.y. */
static void enm_tumble(Enemy *e)
{
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    e->pos[0] = VF(EW(e, 0)) + e->pos[0];
    long double a = (long double)VF(EW(e, 1)) + (long double)e->pos[1];
    long double b = (long double)VF(EW(e, 2)) + (long double)e->pos[2];
    long double f = (long double)*(float *)&e->w4dc;
    e->pos[1] = (float)a;
    e->pos[2] = (float)b;
    e->rot[0] = (int16_t)(e->rot[0] - 0x600);
    if (!(f < (long double)e->worldPos[1])) {
        COPY3(e->pos, e->worldPos);
        e->state = 5;
        e->motReq = 0x4f;
        e->rot[0] = 0;
        e->flags |= 4;
        Enemy_SetStateFn(e);
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
    }
    if (e->motion == 0 && e->motCur == 0x51)
        e->motReq = 0x51;
}
void __cdecl re_Enemy_State415230(Enemy *e) { ACT_COV(); enm_tumble(e); }
void __cdecl re_Enemy_State4157a0(Enemy *e) { ACT_COV(); enm_tumble(e); }

/* 0x415400: like 0x415460 but holds the motion request and advances only while targeted by the camera in mode 2. */
void __cdecl re_Enemy_State415400(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->frame == 1 && e->hasHp != 0) {
        e->targetable = 1;
        ECALL(0x429620, e);
    }
    if (e->motion == 0)
        e->motReq = e->motCur;
    if (e->camTarget != 0 && G_CAMERA_MODE == 2)
        Enemy_NextMotion(e);
}

/* 0x4154d0: at frame 10 fires the weapon (0x416680 with 8 for weapon 1, else 4). */
void __cdecl re_Enemy_State4154d0(Enemy *e)
{
    ACT_COV();
    Enemy_AimBits(e);
    if (e->motion == 0) {
        Enemy_NextMotion(e);
        return;
    }
    if (e->frame == 0xa)
        CALL(void, __cdecl, 0x416680, (Enemy *, int))(e, e->weapon == 1 ? 8 : 4);
}

/* 0x415520 */
void __cdecl re_Enemy_State415520(Enemy *e)
{
    ACT_COV();
    e->motSpeed = 1;
    if (e->motion == 0)
        Enemy_NextMotion(e);
}

/* 0x415540: motSpeed 1, then the 0x415150 behaviour. */
void __cdecl re_Enemy_State415540(Enemy *e)
{
    ACT_COV();
    e->motSpeed = 1;
    ECALL(0x415150, e);
}

/* 0x415620: fall with gravity (w4 = -0.011) either in world pos.y or, when riding an object, attachOfs.y, until w4dc. */
void __cdecl re_Enemy_State415620(Enemy *e)
{
    ACT_COV();
    if (e->frame == 1) {
        e->w024[1] = 0;
        e->w024[4] = 0xbc32674fu;
        return;
    }
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    if (e->attachObj == 0xff) {
        e->pos[1] = VF(EW(e, 1)) + e->pos[1];
        if (!((long double)VF(e->pos[1]) > (long double)*(float *)&e->w4dc)) {
            *(uint32_t *)&e->pos[1] = e->w4dc;
            Enemy_NextMotion(e);
        }
    } else {
        e->attachOfs[1] = VF(EW(e, 1)) + e->attachOfs[1];
        if (!((long double)VF(e->attachOfs[1]) > (long double)*(float *)&e->w4dc)) {
            *(uint32_t *)&e->attachOfs[1] = e->w4dc;
            Enemy_NextMotion(e);
        }
    }
}

/* 0x4156b0: hop away along -rot[1]; lands at w4dc (b4e4 = reached the top), then returns to the saved start height (w4e0). */
void __cdecl re_Enemy_State4156b0(Enemy *e)
{
    ACT_COV();
    if (e->frame == 1) {
        e->w4e0 = *(uint32_t *)&e->pos[1];
        EW(e, 0) = (float)(-(Math_SinLut(e->rot[1]) * MEM(float, 0x44d3b0)));
        e->w024[1] = 0x3e820c4au;
        EW(e, 2) = (float)(-(Math_CosLut(e->rot[1]) * MEM(float, 0x44d3b0)));
        e->w024[4] = 0xbc85cd7cu;
    }
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    e->pos[0] = VF(EW(e, 0)) + e->pos[0];
    e->pos[1] = VF(EW(e, 1)) + e->pos[1];
    e->pos[2] = VF(EW(e, 2)) + e->pos[2];
    long double y = (long double)VF(e->pos[1]);
    long double f = (long double)*(float *)&e->w4dc;
    if (e->w024[1] > 0x80000000u) {
        if (!(y > f)) {
            if (e->b4e4 == 1) {
                *(uint32_t *)&e->pos[1] = e->w4dc;
                e->w4dc = e->w4e0;
                Enemy_NextMotion(e);
                return;
            }
        }
        if (!((long double)VF(e->pos[1]) > (long double)*(float *)&e->w4e0)) {
            *(uint32_t *)&e->pos[1] = e->w4e0;
            Enemy_NextMotion(e);
        }
        return;
    }
    if (!(y < f))
        e->b4e4 = 1;
}

/* 0x415bc0: variant of 0x415aa0 that starts from the world velocity (motion 0x33 -> 0x34 -> state 5 / 0x35). */
void __cdecl re_Enemy_State415bc0(Enemy *e)
{
    ACT_COV();
    int16_t cur;
    if (e->motion == 0) {
        cur = e->motCur;
        if (cur == 0x33) {
            e->w024[3] = 0;
            e->w024[5] = 0;
            EW(e, 0) = e->worldVel[0] * MEM(float, 0x44d3cc);
            EW(e, 2) = e->worldVel[2] * MEM(float, 0x44d3cc);
            e->motReq = 0x34;
            COPY3(e->pos, e->worldPos);
            e->rot[2] = 0;
            e->rot[0] = 0;
            e->w024[4] = 0xbc85cd7cu;
            e->w024[1] = 0x3d23d70au;
            return;
        }
        if (cur == 0x34) {
            e->motReq = cur;
            COPY3(e->pos, e->worldPos);
        }
        return;
    }
    if (e->motCur != 0x34)
        return;
    EW(e, 1) = EW(e, 4) + EW(e, 1);
    e->pos[0] = VF(EW(e, 0)) + e->pos[0];
    long double a = (long double)VF(EW(e, 1)) + (long double)e->pos[1];
    long double b = (long double)VF(EW(e, 2)) + (long double)e->pos[2];
    long double c = (long double)*(float *)&e->w4dc + (long double)MEM(float, 0x44d3c8);
    e->pos[1] = (float)a;
    e->pos[2] = (float)b;
    if (!(c < (long double)e->worldPos[1])) {
        COPY3(e->pos, e->worldPos);
        e->flags |= 4;
        e->state = 5;
        e->motReq = 0x35;
        Enemy_SetStateFn(e);
    }
}

/* 0x415cd0: countdown state (5 ticks per hp): when it runs out, or 0x4d42a8 is set, finish the scene. */
void __cdecl re_Enemy_State415cd0(Enemy *e)
{
    ACT_COV();
    int done = 0;
    e->w514++;
    CALL(void, __cdecl, 0x4107e0, (int))((int)e->w514);
    if (MEM(uint8_t, 0x4d42a8) != 0) {
        done = 1;
    } else if ((int32_t)e->hp * 5 < (int32_t)e->w514) {
        uint8_t *g = MEM(uint8_t *, 0x4cf164);
        done = 1;
        g[0xb] = 0;
        MEM(uint8_t, 0x4d42a8) = 1;
    }
    if (!done)
        return;
    if (MEM(uint8_t *, 0x4cf164)[0xb] != 0) {
        CALL(void, __cdecl, 0x417590, (void))();
        CALL(void, __cdecl, 0x41a8f0, (void))();
    }
    CALL(void, __cdecl, 0x42a1a0, (void))();
    CALL(void, __cdecl, 0x4107e0, (int))(-1);
    e->state = 5;
    Enemy_SetStateFn(e);
    MEM(uint16_t, 0x4cf120) = 0x16;
}

/* 0x42b1b0: rise (motion 0x51) with rot[0] easing to 0x4000; 0x2a starts the throw; lands at w4dc. */
void __cdecl re_Enemy_State42b1b0(Enemy *e)
{
    ACT_COV();
    int skip = 0;
    if (e->motCur == 0x51) {
        ECALL(0x415ef0, e);
        if (e->rot[0] > 0x4000)
            e->rot[0] = (int16_t)(e->rot[0] - 0x400);
        if (e->motion == 0) {
            e->motReq = 0x51;
            skip = 1;
        }
    }
    if (!skip && e->motCur == 0x2a) {
        COPY3(e->pos, e->worldPos);
        EW(e, 0) = e->worldVel[0] * MEM(float, 0x44d894);
        e->motReq = 0x51;
        EW(e, 2) = e->worldVel[2] * MEM(float, 0x44d894);
        e->rot[0] = (int16_t)0xa000;
        e->w024[4] = 0x3d326bf8u;
        e->rot[1] = (int16_t)(0x4000 - e->rot[1]);
    }
    if (!((long double)e->pos[1] >= (long double)*(float *)&e->w4dc)) {
        e->rot[0] = 0;
        *(uint32_t *)&e->pos[1] = e->w4dc;
        ECALL(0x41a260, e);
        e->state = 5;
        e->flags = 4;
        e->motReq = 0x4f;
        Enemy_SetStateFn(e);
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
    }
}

/* 0x42b290: like 0x42b0d0 but the throw starts at motion 0x28 from the world velocity; lands with motion 0x29. */
void __cdecl re_Enemy_State42b290(Enemy *e)
{
    ACT_COV();
    int skip = 0;
    if (e->motCur == 0x51) {
        ECALL(0x415ef0, e);
        if (e->motion == 0) {
            e->motReq = 0x51;
            skip = 1;
        }
    }
    if (!skip && e->motCur == 0x28 && e->motion == 0) {
        COPY3(e->pos, e->worldPos);
        COPY3(&e->w024[0], e->worldVel);
        e->w024[4] = 0x3c324207u;
        e->motReq = 0x51;
        e->rot[1] = (int16_t)(e->rot[1] + 0x800);
        e->rot[0] = (int16_t)0x8000;
    }
    if (!((long double)e->pos[1] >= (long double)*(float *)&e->w4dc)) {
        *(uint32_t *)&e->pos[1] = e->w4dc;
        e->flags |= 4;
        e->state = 5;
        e->rot[0] = 0;
        e->motReq = 0x29;
        Enemy_SetStateFn(e);
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa0112affu);
    }
}
