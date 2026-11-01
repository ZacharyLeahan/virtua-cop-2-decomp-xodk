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
