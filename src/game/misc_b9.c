/* Lane MISC batch misc-b9 (coverage-driven): arcade player-record helpers and small state handlers at 0x4250c0-0x425d60.
 * Player records are 0x44 bytes: g_player1 = 0x4cf1c0, player 2 = 0x4cf204. Fields seen here: +0 id (signed), +1 state
 * (1 idle, 2 playing, 4 continue/dying, 8 ...), +0xc pointer to the player's input port, +0x3c pointer to the other player.
 * Every callee is called through its address, so hooked or original versions both work. See docs/harness.md section 2. */
#include "sys.h"

#define M8(a)  MEM(uint8_t, a)
#define S8(a)  MEM(int8_t, a)
#define M16(a) MEM(uint16_t, a)
#define S16m(a) MEM(int16_t, a)
#define M32(a) MEM(uint32_t, a)
#define F8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define F16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define F32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define STAGECTX  ((uint8_t *)M32(0x4cf164))        /* g_stageCtx, reloaded at each use like the original */
#define P1 ((uint8_t *)0x4cf1c0)
#define P2 ((uint8_t *)0x4cf204)
#define COUNTDOWN MEM(int32_t, 0x4cf1b0)             /* arcade continue/result countdown */
#define SUBSTATE  M16(0x4cf120)
#define TIMER_A   M16(0x4dcdba)                      /* continue countdown, 30 ticks per displayed second */

#define CALL1(a, p)       CALL(void, __cdecl, a, (void *))((void *)(p))
#define CALLI(a, n)       CALL(void, __cdecl, a, (int))(n)

/* 0x4250c0 Arc_ContinueSkipCheck(i): if player i is in a state with bits 0x1c and its port byte +0xf has bits 0xc, set the
 * countdown to 1. */
void __cdecl re_Arc_ContinueSkipCheck(uint8_t i)
{
    SYS_COV();
    if (F8(P1, 1 + i * 0x44) & 0x1c) {
        if (M8(0x52b8ff + i * 0x50) & 0x0c)
            COUNTDOWN = 1;
    }
}

/* 0x425270 Arc_PlayersInit: clear both player records and give them ids 1/2, state 1, their input ports and each other. */
void __cdecl re_Arc_PlayersInit(void)
{
    SYS_COV();
    memset(P1, 0, 0x44);
    M8(0x4cf1c0) = 1;
    M8(0x4cf1c1) = 1;
    M32(0x4cf1cc) = 0x52b8f0;
    M32(0x4cf1fc) = 0x4cf204;
    memset(P2, 0, 0x44);
    M8(0x4cf204) = 2;
    M8(0x4cf205) = 1;
    M32(0x4cf210) = 0x52b940;
    M32(0x4cf240) = 0x4cf1c0;
}

/* 0x4252e0 Arc_StageCtxReset: clear the stage context's counters and flags (+0x18/+0x1a/+0x1c/+0x12/+0x1e, bytes 1-3, 6, 7). */
void __cdecl re_Arc_StageCtxReset(void)
{
    SYS_COV();
    F16(STAGECTX, 0x18) = 0;
    F16(STAGECTX, 0x1a) = 0;
    F16(STAGECTX, 0x1c) = 0;
    F8(STAGECTX, 1) = 0;
    F8(STAGECTX, 2) = 0xff;
    F8(STAGECTX, 3) = 0xff;
    F16(STAGECTX, 0x12) = 0;
    F16(STAGECTX, 0x1e) = 0;
    F8(STAGECTX, 6) = 1;
    F8(STAGECTX, 7) = 1;
}

/* 0x425390 Arc_PlayerReset(p): zero a player record's score/credit/lives style fields; +0x28 = 1, +0x36 = 0xff. */
void __cdecl re_Arc_PlayerReset(uint8_t *p)
{
    SYS_COV();
    F32(p, 0x10) = 0;
    F32(p, 0x14) = 0;
    F16(p, 0x24) = 0;
    F32(p, 0x1c) = 0;
    F16(p, 0x32) = 0;
    F8(p, 0x2a) = 0;
    F16(p, 0x38) = 0;
    F8(p, 0x37) = 0;
    F16(p, 0x3a) = 0;
    F32(p, 0x18) = 0;
    F16(p, 0x26) = 0;
    F32(p, 0x20) = 0;
    F8(p, 0x28) = 1;
    F8(p, 0x36) = 0xff;
    F16(p, 0x34) = 0;
}

/* 0x425350 Arc_PlayersResetAll: reset both players (0x425390), then continue-process both (0x425400). */
void __cdecl re_Arc_PlayersResetAll(void)
{
    SYS_COV();
    CALL1(0x425390, P1);
    CALL1(0x425390, P2);
    CALL1(0x425400, P1);
    CALL1(0x425400, P2);
}

/* 0x4253d0 Arc_StageSetPlayerMode: stage ctx +4 = 1, or 2 when both players are in state 2. */
void __cdecl re_Arc_StageSetPlayerMode(void)
{
    SYS_COV();
    F8(STAGECTX, 4) = 1;
    if (M8(0x4cf1c1) == 2 && M8(0x4cf205) == 2)
        F8(STAGECTX, 4) = 2;
}

/* 0x425400 Arc_PlayerContinue(p): for a state-2 player: in game mode 7 count one more continue in the profile stats
 * (halfword per player id at +0x12), reset the record when the profile flag +7 is 1, then revive and hand to 0x43cd10. */
void __cdecl re_Arc_PlayerContinue(uint8_t *p)
{
    SYS_COV();
    if (p[1] == 2) {
        if (M16(0x4cf1b4) == 7) {
            uint8_t *stats = (uint8_t *)M32(0x786a98);
            F16(stats, 0x12 + (int)(int8_t)p[0] * 2)++;
        }
        if (F8(M32(0x786aa0), 7) == 1)
            CALL1(0x425390, p);
        CALL1(0x4254d0, p);
        CALL1(0x43cd10, p);
    }
}

/* 0x425450 Arc_StageResetFlags: clear the stage-ctx flags, set +5 = 1, then fall into Arc_StageSetPlayerMode. */
void __cdecl re_Arc_StageResetFlags(void)
{
    SYS_COV();
    F16(STAGECTX, 0x1a) = 0;
    F16(STAGECTX, 0x1c) = 0;
    F8(STAGECTX, 0xb) = 0;
    F8(STAGECTX, 1) = 0;
    F16(STAGECTX, 0x12) = 0;
    F16(STAGECTX, 0x1e) = 0;
    F16(STAGECTX, 0x16) = 0;
    F8(STAGECTX, 5) = 1;
    F8(STAGECTX, 9) = 0;
    CALL(void, __cdecl, 0x4253d0, (void))();
}

/* 0x4254d0 Arc_PlayerRevive(p): reset the transient flags of a player and tell its port object (0x40c730) and the player
 * (0x40c790). */
void __cdecl re_Arc_PlayerRevive(uint8_t *p)
{
    SYS_COV();
    F8(p, 0x29) = 0;
    F8(p, 0x2b) = 1;
    F32(p, 0x2c) = 0;
    F8(p, 0x30) = 0;
    F8(p, 7) = 1;
    F8(p, 8) = 1;
    F8(p, 5) = 0;
    F8(p, 6) = 0x3c;
    F8(p, 3) = 0;
    F8((uint8_t *)F32(p, 0xc), 0x2d) = 5;
    CALL1(0x40c730, F32(p, 0xc));
    CALL1(0x40c790, p);
}

/* 0x4254b0 Arc_PlayersRevive: Arc_PlayerRevive for both players. */
void __cdecl re_Arc_PlayersRevive(void)
{
    SYS_COV();
    CALL1(0x4254d0, P1);
    CALL1(0x4254d0, P2);
}

/* 0x425610 Arc_MenuCheckAll: in sub-states 0x14 and 9 run the per-player menu check 0x425520. */
void __cdecl re_Arc_MenuCheckAll(void)
{
    uint16_t s = SUBSTATE;
    SYS_COV();
    if (s == 0x14 || s == 9) {
        CALL1(0x425520, P1);
        CALL1(0x425520, P2);
    }
}

/* 0x425670 Arc_ContinueCheckAll: the first player whose state has bits 0x11 gets the continue check 0x4256a0. */
void __cdecl re_Arc_ContinueCheckAll(void)
{
    SYS_COV();
    if (M8(0x4cf1c1) & 0x11) {
        CALL1(0x4256a0, P1);
        return;
    }
    if (M8(0x4cf205) & 0x11)
        CALL1(0x4256a0, P2);
}

/* 0x425890 Arc_TimeoutCheckAll: 0x425810 for both players. */
void __cdecl re_Arc_TimeoutCheckAll(void)
{
    SYS_COV();
    CALL1(0x425810, P1);
    CALL1(0x425810, P2);
}

/* 0x4258b0 Arc_ResumeCheckAll: the first player in state 4 gets 0x4258e0. */
void __cdecl re_Arc_ResumeCheckAll(void)
{
    SYS_COV();
    if (M8(0x4cf1c1) == 4) {
        CALL1(0x4258e0, P1);
        return;
    }
    if (M8(0x4cf205) == 4)
        CALL1(0x4258e0, P2);
}

/* 0x425a10 Arc_CountdownBeep(p): under 240 ticks, for a state-4 player whose port has flag 4 or +0x2c set, round the
 * continue timer down to a whole second; play sound 0xa01103ff on every whole second. */
void __cdecl re_Arc_CountdownBeep(uint8_t *p)
{
    SYS_COV();
    if ((int16_t)TIMER_A < 0xf0 && p[1] == 4) {
        uint8_t *port = (uint8_t *)F32(p, 0xc);
        if ((port[0xf] & 4) || port[0x2c] != 0) {
            int16_t t = (int16_t)TIMER_A;
            TIMER_A -= (uint16_t)(int16_t)(t % 30);
        }
    }
    {
        int16_t t = (int16_t)TIMER_A;
        if (t % 30 == 0 && TIMER_A != 0)
            CALLI(0x431ee0, 0xa01103ff);
    }
}

/* 0x425ae0 Arc_PostDeathTimer: tick the 0x4dcdda timer down and give both players the per-tick handler 0x425a80. */
void __cdecl re_Arc_PostDeathTimer(void)
{
    int16_t t = (int16_t)M16(0x4dcdda);
    SYS_COV();
    if (t > 0) {
        t--;
        M16(0x4dcdda) = (uint16_t)t;
        CALL1(0x425a80, P1);
        CALL1(0x425a80, P2);
    }
}

/* 0x425b10 Arc_PickBossTarget: snapshot three candidate {ptr, float key} slots (0x4dcdc0: 0x52b460/+4, 0x4ea218/+0x20,
 * 0x4d509c/0x4d48c8), keep only the one with the smallest key (below 2^31), then settle the winner: possess the 0x52b460
 * object, drop flag 0x20 on 0x4ea218's object if it lost, and call 0x42a2b0 for 0x4d509c. Returns early when no slot has a key. */
void __cdecl re_Arc_PickBossTarget(void)
{
    uint32_t *best = 0;
    uint32_t *slot;
    volatile float bestKey = 2147483648.0f;  /* lives in the stack slot [esp+4] like the original (frame depth matters to the stale-stack callees) */
    volatile uint32_t savedEsi; /* stands in for the original's pushed esi slot (never written) */
    int n;
    SYS_COV();
    (void)savedEsi;
    M8(0x4dcdd9) = 0xff;
    M32(0x4dcdc0) = M32(0x52b460);
    if (M32(0x52b460)) M32(0x4dcdc4) = M32(0x52b464);
    M32(0x4dcdc8) = M32(0x4ea218);
    if (M32(0x4ea218)) M32(0x4dcdcc) = F32(M32(0x4ea218), 0x20);
    M32(0x4dcdd0) = M32(0x4d509c);
    if (M32(0x4d509c)) M32(0x4dcdd4) = M32(0x4d48c8);
    slot = (uint32_t *)0x4dcdc0;
    for (n = 3; n != 0; n--, slot += 2) {
        if (slot[0]) {
            float key = *(float *)&slot[1];
            if (!(bestKey <= key)) {   /* fcomp + test ah,1: C0 is also set for NaN, so NaN counts as "less" */
                if (best) best[0] = 0;
                bestKey = *(float *)&slot[1];
                best = slot;
            } else {
                slot[0] = 0;
            }
        }
    }
    if (!best) return;
    if (M32(0x52b460)) {
        if (M32(0x4dcdc0)) {
            CALL1(0x425c50, M32(0x52b460));
        } else {
            uint8_t fl = F8(M32(0x52b460), 0x553);
            if (((fl & 0x10) && M8(0x52b92a) == 5) || ((fl & 0x20) && M8(0x52b97a) == 5))
                CALL1(0x425c50, M32(0x52b460));
            else
                M32(0x52b460) = 0;
        }
    }
    if (M32(0x4ea218)) {
        if (M32(0x4dcdc8) == 0)
            *(uint32_t *)M32(0x4ea218) &= ~0x20u;
    }
    if (M32(0x4dcdd0))   /* the surviving snapshot slot, not 0x4d509c itself */
        CALL1(0x42a2b0, M32(0x4d509c));
}

/* 0x425c50 Arc_Possess(obj): remember obj state in 0x4dcdd9, save mode byte +8 to +9, set mode 9, set flag 1 in +0xc,
 * set the owner's bit (+0x4c8) in the masks at +0x548 (and +0x588 when +0x553 has 0x20), clear the owner's slot byte +0x51e+owner,
 * then call 0x415e30. */
void __cdecl re_Arc_Possess(uint8_t *obj)
{
    uint32_t owner, bit;
    SYS_COV();
    M8(0x4dcdd9) = obj[1];
    F32(obj, 0xc) |= 1;
    obj[9] = obj[8];
    owner = F32(obj, 0x4c8);
    bit = 1u << (owner & 31);
    obj[8] = 9;
    F32(obj, 0x548) |= bit;
    if (obj[0x553] & 0x20)
        F32(obj, 0x588) |= bit;
    obj[owner + 0x51e] = 0;
    CALL1(0x415e30, obj);
}

/* 0x425cc0 Sys_InitPhase1: 0x41a660(1), 0x41a690(3), then register three phase callbacks (0x41a7c0). */
void __cdecl re_Sys_InitPhase1(void)
{
    SYS_COV();
    CALLI(0x41a660, 1);
    CALLI(0x41a690, 3);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x41a6d0, 1);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x40a630, 3);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x41a610, 3);
}

/* 0x425d60 Sys_InitPhase5: same as Sys_InitPhase1 with parameters 5/7/5/10/10. */
void __cdecl re_Sys_InitPhase5(void)
{
    SYS_COV();
    CALLI(0x41a660, 5);
    CALLI(0x41a690, 7);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x41a6d0, 5);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x40a630, 10);
    CALL(void, __cdecl, 0x41a7c0, (int, int))(0x41a610, 10);
}
