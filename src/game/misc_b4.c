/* Lane MISC batch misc-b4 (coverage-driven): HUD/sprite-slot helpers at 0x4101a0-0x4107e0, the pause-menu
 * slide and sprite code at 0x410fa0-0x4112b0, and a few task-init stubs at 0x411570-0x411cc0.
 * The HUD helpers all drive the 0x429900 (set slot position: x, y, layer), 0x429a20 (play animation
 * table), 0x429ac0 (draw/hide the slot) sprite-slot API.  Position arguments are 16-bit in the callees,
 * so the stale upper halves of the pushed registers in the originals do not matter.
 * See docs/harness.md section 2. */
#include "sys.h"
#include "act.h"

#define SlotPos(x, y, l)   CALL(void, __cdecl, 0x429900, (uint16_t, uint16_t, uint16_t))((uint16_t)(x), (uint16_t)(y), (l))
#define SlotAnim(t, n)     CALL(void, __cdecl, 0x429a20, (uint32_t, int))((uint32_t)(t), (n))
#define SlotDraw()         CALL(void, __cdecl, 0x429ac0, (void))()
#define TileAt(x, y, p, n) CALL(void, __cdecl, 0x436720, (uint16_t, uint16_t, uint32_t, int))((uint16_t)(x), (uint16_t)(y), (p), (n))
#define TASK_FN(t, fn)     (*(uint32_t *)((uint8_t *)(t) + 0x38) = (fn))
#define CALL_TASK(fn, t)   CALL(void, __cdecl, fn, (void *))(t)

/* 0x4103c0 Light_SetDim50: Gfx_SetLight(0x50, 0, 0). */
void __cdecl re_Light_SetDim50(void)
{
    SYS_COV();
    Gfx_SetLight(0x50, 0, 0);
}

/* 0x4101a0 Hud_DrawBarRows(p): three runs of 0x436720 tiles at x = p[0]*k - k (k = 39, 31, 39) for
 * rows y = 18..19, 20..24, 25..27, with tile sets 0x45fbd4, 0x45fbc4, 0x45fbd4. */
void __cdecl re_Hud_DrawBarRows(char *p)
{
    uint16_t y;
    SYS_COV();
    for (y = 0x12; y < 0x14; y++)
        TileAt((int16_t)(*p * 0x27 - 0x27), y, 0x45fbd4, 1);
    for (; y < 0x19; y++)
        TileAt((int16_t)(*p * 0x1f - 0x1f), y, 0x45fbc4, 1);
    for (; y < 0x1c; y++)
        TileAt((int16_t)(*p * 0x27 - 0x27), y, 0x45fbd4, 1);
}

/* 0x410230 Hud_ClearPanelDirty(who): if the dirty byte at 0x806ae3 + who is set, clear it and blank two
 * sprite slots at x = who*22 - 21, y = 9 and 13. */
void __cdecl re_Hud_ClearPanelDirty(char who)
{
    uint8_t *flag;
    int16_t x;
    SYS_COV();
    flag = (uint8_t *)(0x806ae3 + (int16_t)who);
    if (*flag != 0) {
        *flag = 0;
        x = (int16_t)(who * 0x16 - 0x15);
        SlotPos(x, 9, 1);
        SlotDraw();
        SlotPos(x, 0xd, 1);
        SlotDraw();
    }
}

/* 0x410560 Hud_DrawBonusIcon(p): if p[0x29] (countdown) is non-zero, place a slot at x = p[0]*29 - 27,
 * y = (uint8)(int8(*(0x786aa0)[7]) * 3) + 4 and draw it (animated table 0x4578a0 when bit 1 is set),
 * then decrement p[0x29].  The pointer at 0x786aa0 is read even when the countdown is zero. */
void __cdecl re_Hud_DrawBonusIcon(char *p)
{
    int8_t idx;
    SYS_COV();
    idx = *(int8_t *)(MEM(uint32_t, 0x786aa0) + 7);
    if (p[0x29] != 0) {
        SlotPos((int16_t)(*p * 0x1d - 0x1b), (uint8_t)(idx * 3) + 4, 2);
        if ((p[0x29] & 2) != 0) {
            SlotAnim(0x4578a0, 0);
            p[0x29] = p[0x29] - 1;
            return;
        }
        SlotDraw();
        p[0x29] = p[0x29] - 1;
    }
}

/* 0x4105d0 Hud_ShowSlot26(p): slot at x = p[0]*28 - 27, y = 0x1a, layer 1, then draw. */
void __cdecl re_Hud_ShowSlot26(char *p)
{
    SYS_COV();
    SlotPos((int16_t)(*p * 0x1c - 0x1b), 0x1a, 1);
    SlotDraw();
}

/* 0x410600 Hud_BlinkSlot26(p): (tick % 16) in 2..11 (as a byte) -> animate table 0x457964 at the slot,
 * otherwise Hud_ShowSlot26. */
void __cdecl re_Hud_BlinkSlot26(char *p)
{
    uint8_t b;
    SYS_COV();
    b = (uint8_t)(g_tickCounter % 16);
    if (b < 0xc && b > 1) {
        SlotPos((int16_t)(*p * 0x1c - 0x1b), 0x1a, 1);
        SlotAnim(0x457964, 0);
        return;
    }
    CALL_TASK(0x4105d0, p);
}

/* 0x4106b0 Hud_DrawJoinPrompt(player, blink): if the player's state byte (0x4cf1c1 + 68*player) is 2,
 * place the slot at x = 5 (player 0) / 29 (player 1), y = 19; draw it blinking (table 0x457958) on 15 of
 * 16 ticks when blink is set, else plain. */
void __cdecl re_Hud_DrawJoinPrompt(char player, char blink)
{
    SYS_COV();
    if (*(uint8_t *)(0x4cf1c1 + player * 0x44) == 2) {
        if (player == 0)
            SlotPos(5, 0x13, 2);
        if (player == 1)
            SlotPos(0x1d, 0x13, 2);
        if (blink != 0 && (g_tickCounter & 0xf) != 0) {
            SlotAnim(0x457958, 1);
            return;
        }
        SlotDraw();
    }
}

/* 0x410720 Hud_PanelsStart: reset both ports' panels, show both join prompts blinking, clear
 * stageCtx[6] and set byte 0x4cf90f. */
void __cdecl re_Hud_PanelsStart(void)
{
    SYS_COV();
    CALL(void, __cdecl, 0x410280, (void *, int))((void *)0x52b8f0, 0);
    CALL(void, __cdecl, 0x410280, (void *, int))((void *)0x52b940, 0);
    CALL(void, __cdecl, 0x4106b0, (int, int))(0, 1);
    CALL(void, __cdecl, 0x4106b0, (int, int))(1, 1);
    g_stageCtx[6] = 0;
    MEM(uint8_t, 0x4cf90f) = 1;
}

/* 0x410770 Hud_PanelsStop: show both join prompts steady and set stageCtx[6] = 1. */
void __cdecl re_Hud_PanelsStop(void)
{
    SYS_COV();
    CALL(void, __cdecl, 0x4106b0, (int, int))(0, 0);
    CALL(void, __cdecl, 0x4106b0, (int, int))(1, 0);
    g_stageCtx[6] = 1;
}

/* 0x4107a0 Hud_AnimSlot16: slot (16, 4, layer 2), animate table 0x457958 mode 2. */
void __cdecl re_Hud_AnimSlot16(void)
{
    SYS_COV();
    SlotPos(0x10, 4, 2);
    SlotAnim(0x457958, 2);
}

/* 0x4107c0 Hud_ShowSlot16: slot (16, 4, layer 2), draw. */
void __cdecl re_Hud_ShowSlot16(void)
{
    SYS_COV();
    SlotPos(0x10, 4, 2);
    SlotDraw();
}

/* 0x4107e0 Hud_BlinkSlot5C(t): slot (5, 12, layer 2); animate table 0x457950 mode 1 when t is not -1 and
 * (t % 16) < 8, otherwise plain draw. */
void __cdecl re_Hud_BlinkSlot5C(int t)
{
    SYS_COV();
    SlotPos(5, 0xc, 2);
    if (t == -1 || t % 16 >= 8) {
        SlotDraw();
        return;
    }
    SlotAnim(0x457950, 1);
}

/* 0x410fa0 Menu_DrawSlideSprites: while the slide counter 0x4cebcc is non-zero, advance the offset
 * 0x4cebc8 by it, call 0x4110b0 and stop the slide once the offset is 0.  Otherwise draw the two menu
 * sprites (0x46f788, 0x46f7a8) at one of two fixed layouts chosen by byte 0x52b482. */
void __cdecl re_Menu_DrawSlideSprites(void)
{
    uint32_t r[4];
    SYS_COV();
    if (MEM(int32_t, 0x4cebcc) != 0) {
        MEM(int32_t, 0x4cebc8) += MEM(int32_t, 0x4cebcc);
        CALL(void, __cdecl, 0x4110b0, (void))();
        if (MEM(int32_t, 0x4cebc8) == 0)
            MEM(int32_t, 0x4cebcc) = 0;
        return;
    }
#define SPR(a, b, c, d, spr) \
    r[0] = a; r[1] = b; r[2] = c; r[3] = d; \
    CALL(void, __cdecl, 0x4459d0, (void *, void *, int))(r, (void *)(spr), 0)
    if (MEM(uint8_t, 0x52b482) == 0) {
        SPR(0x43490000, 0x43b00000, 0x43e18000, 0x43c90000, 0x46f788);
        SPR(0x43710000, 0x43c70000, 0x43cd8000, 0x43d60000, 0x46f7a8);
        return;
    }
    SPR(0x43710000, 0x43b50000, 0x43cd8000, 0x43c40000, 0x46f788);
    SPR(0x43490000, 0x43c20000, 0x43e18000, 0x43db0000, 0x46f7a8);
#undef SPR
}

/* 0x4111d0 Menu_SlideSelect(p): when no slide is running, p[1] < 0 with the selection byte 0x52b482 == 1
 * slides left (flag 0, counter -1, offset 4); p[1] > 0 with it == 0 slides right (flag 1, counter 1,
 * offset -4).  Both play sound 0xa01103ff. */
void __cdecl re_Menu_SlideSelect(char *p)
{
    int8_t dir;
    SYS_COV();
    if (MEM(int32_t, 0x4cebcc) != 0)
        return;
    dir = (int8_t)p[1];
    if (dir < 0) {
        if (MEM(uint8_t, 0x52b482) == 1) {
            MEM(uint8_t, 0x52b482) = 0;
            CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01103ffu);
            MEM(int32_t, 0x4cebcc) = -1;
            MEM(int32_t, 0x4cebc8) = 4;
            return;
        }
    }
    if (dir > 0 && MEM(uint8_t, 0x52b482) == 0) {
        MEM(uint8_t, 0x52b482) = 1;
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01103ffu);
        MEM(int32_t, 0x4cebcc) = 1;
        MEM(int32_t, 0x4cebc8) = -4;
    }
}

/* 0x4112b0 Menu_ExitToMode7(p): frame-end hook + 0x418b50, clear byte 0x52b481; the player whose id is
 * *p (1 or 2) goes from state 1 to 2; then game mode (16-bit at 0x4cf1b4) = 7, word 0x4cf120 = 0. */
void __cdecl re_Menu_ExitToMode7(char *p)
{
    SYS_COV();
    Game_FrameEndHook();
    CALL(void, __cdecl, 0x418b50, (void))();
    MEM(uint8_t, 0x52b481) = 0;
    if (*p == 1) {
        if (MEM(uint8_t, 0x4cf1c1) == 1)
            MEM(uint8_t, 0x4cf1c1) = 2;
    } else if (*p == 2) {
        if (MEM(uint8_t, 0x4cf205) == 1)
            MEM(uint8_t, 0x4cf205) = 2;
    }
    MEM(uint16_t, 0x4cf1b4) = 7;
    MEM(uint16_t, 0x4cf120) = 0;
}

/* 0x411570 Hud_TaskStep(t): per-tick state machine of an intro prop task (state byte t+8, variant byte
 * t+7 in 0..2).  State 0 waits for the stage timer (word 0x4db8d8) to pass 0x1964/0x1a18/0x1a1d and
 * sets flag 0x40; state 1 plays sound 0xa01908ff; state 2 slides the prop (floats at +0x90 or +0x8c) by
 * 0.05/0.1 until a threshold, playing 0xa01909ff.  Always ends in 0x41aec0(t).  Float compares use the
 * original's integer compare of the raw bits (unsigned for +0x90 > 0xc0a00000, signed for +0x8c). */
void __cdecl re_Hud_TaskStep(uint8_t *t)
{
    uint8_t st;
    SYS_COV();
    st = t[8];
    if (st == 0) {
        int8_t v = (int8_t)t[7];
        if (v == 0) {
            if (MEM(uint16_t, 0x4db8d8) > 0x1964)
                t[8] = st + 1;
            *(uint32_t *)t |= 0x40;
        } else if (v == 1) {
            if (MEM(uint16_t, 0x4db8d8) > 0x1a18)
                t[8] = st + 1;
            *(uint32_t *)t |= 0x40;
        } else if (v == 2) {
            if (MEM(uint16_t, 0x4db8d8) > 0x1a1d)
                t[8] = st + 1;
            *(uint32_t *)t |= 0x40;
        }
        CALL_TASK(0x41aec0, t);
        return;
    }
    if (st == 1) {
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01908ffu);
        t[8] = t[8] + 1;
        CALL_TASK(0x41aec0, t);
        return;
    }
    if (st == 2) {
        int8_t v = (int8_t)t[7];
        if (v == 0) {
            if (*(uint32_t *)(t + 0x90) > 0xc0a00000u) {
                CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01909ffu);
                t[8] = t[8] + 1;
            }
            *(float *)(t + 0x90) = *(float *)(t + 0x90) - MEM(float, 0x44d2f0);
        } else if (v == 1) {
            if (*(int32_t *)(t + 0x8c) < 0x43910000)
                t[8] = st + 1;
            *(float *)(t + 0x8c) = *(float *)(t + 0x8c) - MEM(float, 0x44d2f8);
        } else if (v == 2) {
            if (*(int32_t *)(t + 0x8c) > 0x43a50000) {
                CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01909ffu);
                t[8] = t[8] + 1;
            }
            *(float *)(t + 0x8c) = *(float *)(t + 0x8c) + MEM(float, 0x44d2f8);
        }
    }
    CALL_TASK(0x41aec0, t);
}

/* 0x411710 Hud_TaskInit(t): pick t[0xb] from {0x24,0x25,0x26}[t[7]], set the task function (t+0x38) to
 * Hud_TaskStep and run it once. */
void __cdecl re_Hud_TaskInit(uint8_t *t)
{
    uint8_t tbl[4];
    SYS_COV();
    tbl[0] = 0x24;
    tbl[1] = 0x25;
    tbl[2] = 0x26;
    TASK_FN(t, 0x411570);
    t[0xb] = tbl[(int8_t)t[7]];
    CALL_TASK(0x411570, t);
}

/* 0x4118c0 Task_InitBank(t): t+0x34 = 0x4dd160 + (int8)t[7] * 2136, call 0x42eab0(t), set the task
 * function to 0x411750 and run it. */
void __cdecl re_Task_InitBank(uint8_t *t)
{
    SYS_COV();
    *(uint32_t *)(t + 0x34) = 0x4dd160 + (int8_t)t[7] * 2136;
    CALL_TASK(0x42eab0, t);
    TASK_FN(t, 0x411750);
    CALL_TASK(0x411750, t);
}

/* 0x411930 Task_InitBoss(t): word t+0x27c = 0xe5c8, 0x404560(t, t+0x730, 0x4527b8), task function =
 * 0x411960. */
void __cdecl re_Task_InitBoss(uint8_t *t)
{
    SYS_COV();
    *(uint16_t *)(t + 0x27c) = 0xe5c8;
    CALL(void, __cdecl, 0x404560, (void *, void *, void *))(t, t + 0x730, (void *)0x4527b8);
    TASK_FN(t, 0x411960);
}

/* 0x411cc0 Task_InitPtrs(t): if stageCtx[0xb] is set, point t+0x3c at 0x676c40 and t+0x44/t+0x40 at
 * 0x676e30; then task function = 0x411c00 and run it. */
void __cdecl re_Task_InitPtrs(uint8_t *t)
{
    SYS_COV();
    if (g_stageCtx[0xb] != 0) {
        *(uint32_t *)(t + 0x3c) = 0x676c40;
        *(uint32_t *)(t + 0x44) = 0x676e30;
        *(uint32_t *)(t + 0x40) = 0x676e30;
    }
    TASK_FN(t, 0x411c00);
    CALL_TASK(0x411c00, t);
}
