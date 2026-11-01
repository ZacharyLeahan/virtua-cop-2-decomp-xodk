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
