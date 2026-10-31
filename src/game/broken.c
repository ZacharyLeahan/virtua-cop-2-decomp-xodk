/* Deliberately broken replacements (HOOK_TEST), used to prove the replay diff catches bugs.
 * Never enabled by HOOKS=all; name them explicitly. */
#include "game.h"
#include "../harness/vc2re.h"

/* Two classic decomp bugs: a mistyped "keep current table" constant (index 2 is ignored as well as 6)
 * and an off-by-one copy count (0x273 instead of 0x274, last pointer at 0x5d69ec left stale).
 * In the play.sh recording Mot_SelectTable runs during ticks 0 (indices 0, 3), 239 (5) and 1049 (2),
 * so the off-by-one shows from the first hashed tick, and ignoring index 2 crashes the game in tick
 * 1049 (null motion pointer, read at 0x431b3c): the harness logs the crash and the diff reports the
 * early end. */
void __cdecl re_Mot_SelectTable_BROKEN(uint8_t index)
{
    re_log("Mot_SelectTable_BROKEN(%u) during tick %u", index, g_reTick);
    if (index == 6 || index == 2) return;
    const uint32_t *src = g_motTables[index];
    for (int i = 0; i < 0x273; i++) g_motTable[i] = src[i];
}

/* Bug: for table 2 the copy count is 0x200 instead of 0x274 (a wrong size constant), so
 * g_motTable[0x200..0x273] (0x5d6820..0x5d69f0) keeps table 5's pointers wherever the tables differ.
 * Non-fatal (valid but wrong motions; the first 272 entries are shared by all tables). Table 2 is first selected during tick 1049 of the reference
 * recording, so the first divergent hashed tick must be 1050 (hashes are numbered after the tick). */
void __cdecl re_Mot_SelectTable_LATE(uint8_t index)
{
    if (index == 6) return;
    re_log("Mot_SelectTable_LATE(%u) during tick %u (hash tick %u)", index, g_reTick, g_reTick + 1);
    const uint32_t *src = g_motTables[index];
    for (int i = 0; i < (index == 2 ? 0x200 : 0x274); i++) g_motTable[i] = src[i];
}

/* Bug: forgets the interpolation for angles that are not a multiple of 4. */
long double __cdecl re_Math_SinLut_BROKEN(short angle)
{
    uint32_t i = ((int)angle & 0xfffc) >> 2;
    return g_sinTable[i];
}

/* Draw-only bug (proves the draw-call stream hash): Gfx_SetBackColor (0x445cd0, cdecl, three shorts)
 * passes the colour to HGL slot 13 through a 16-byte stack block and keeps nothing in .data, so a wrong
 * colour changes only what the renderer is told, never the state hash. Here the green channel is
 * off by 8 (a plausible sign/shift mistake). Compare: replay_diff.py reports "state identical" and
 * "draw stream DIVERGENT" at the first stage that sets a back colour. */
void __cdecl re_Gfx_SetBackColor_DRAWONLY(int16_t r, int16_t g, int16_t b)
{
    int32_t c[4] = { r, g + 8, b, 0 };
    typedef uint32_t (__stdcall *HglFn)(void *);
    MEM(HglFn, 0x52b874)(c);   /* g_hgl[13] SetBackColor */
}
