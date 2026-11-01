/* Per-tick frame driver. */
#include "game.h"

/* Load the 48-byte camera matrix into the current matrix-stack entry (SGL slLoadMatrix). Game_Frame
 * does this first every tick, so the stack base holds the view matrix for the whole tick. */
void __cdecl re_Camera_CopyToRender(const uint32_t *src)
{
    uint32_t *dst = (uint32_t *)g_matTop;
    for (int i = 0; i < 12; i++) dst[i] = src[i];
}

/* One logic tick, called from the WinMain loop (and with g_skipDraw = 1 for skipped frames). */
void __cdecl re_Game_Frame(void)
{
    Gfs_PollStatus();          /* Saturn GFS leftovers: completes pending file requests */
    Input_Update();
    Camera_CopyToRender(g_cameraSelect ? g_cameraB : g_cameraA);
    Game_ModeDispatch();
    g_tickCounter++;
    Dbg_PrintNum(5, 2, g_tickCounter);
    Dbg_PrintStr(1, 2, s_TIME);
    Game_FrameEndHook();
}

/* 0x446270 (from Game_Init): FUN_00425270, then g_stageCtx = 0x4cf130 and clear the byte at 0x4929f4. */
void __cdecl re_Game_ResetStageCtx(void)
{
    FUN_00425270();
    g_stageCtx = (uint8_t *)0x4cf130;
    MEM(uint8_t, 0x4929f4) = 0;
}

/* 0x446290: the callback Game_Init registers through 0x418ac0. Three calls, then a tail jump to
 * 0x446330. 0x403660 is called with no arguments (Ghidra's fastcall guess reads no ecx/edx). */
void __cdecl re_Game_FrameCallback(void)
{
    FUN_0040bce0();
    FUN_0040edf0();
    CALL(void, __cdecl, VA_FUN_00403660, (void))();
    FUN_00446330();
}

/* 0x4462b0 (Mode_Arcade path, 0x425714/0x425772): copy 0xf00 bytes from 0x4929f0 to 0x4d1250 through
 * 0x418b10 (src, dst, count; the 4th argument, 10, is pushed but unused). */
void __cdecl re_Game_CopyBlock4929f0(void)
{
    CALL(void, __cdecl, VA_FUN_00418b10, (uint32_t, uint32_t, uint32_t, uint32_t))(0x4929f0, 0x4d1250, 0xf00, 10);
}

/* 0x4462d0 (from Game_Init): clear the word at 0x4cf1b6 and the 16 dwords at 0x4cf170. */
void __cdecl re_Game_ClearTable4cf170(void)
{
    MEM(uint16_t, 0x4cf1b6) = 0;
    for (int i = 0; i < 16; i++)
        MEM(uint32_t, 0x4cf170 + 4 * i) = 0;
}
