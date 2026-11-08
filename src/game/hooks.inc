/* Replacement functions: one line per function, keep sorted by address.
 *   HOOK(original_va, Name, flags)  -> the replacement is `re_Name` (any signature; the cast in
 *                                      hooks.c only takes its address). flags: 0, or HOOK_TEST for
 *                                      deliberately broken / experimental variants that "all"
 *                                      must not pick up.
 * See docs/harness.md "Adding a replacement function". */
HOOK(0x00404f20, Math_CosLut, 0)                    /* math.c */
HOOK(0x004050c0, Math_SinLut, 0)                    /* math.c */
HOOK(0x0041bfe0, Task_RunPhase10, 0)                /* task.c */
HOOK(0x0041c010, Task_RunPhase20, 0)                /* task.c */
HOOK(0x00441150, Model_RelocatePack, 0)             /* loaders.c */
HOOK(0x00441180, Scene_Relocate, 0)                 /* loaders.c */
HOOK(0x004411e0, Mot_SelectTable, 0)                /* loaders.c */
HOOK(0x00446210, Game_Frame, 0)                     /* frame.c */
/* ---- per-lane hook lists (bulk decomp; each lane owns its file) ---- */
#include "hooks_r3d.inc"
#include "hooks_sys.inc"
#include "hooks_act.inc"
#include "hooks_misc.inc"
/* ---- test-only ---- */
HOOK(0x004411e0, Mot_SelectTable_BROKEN, HOOK_TEST) /* broken.c: off-by-one + ignores index 2 */
HOOK(0x004411e0, Mot_SelectTable_LATE, HOOK_TEST)   /* broken.c: wrong copy count for table 2 */
HOOK(0x004050c0, Math_SinLut_BROKEN, HOOK_TEST)     /* broken.c: skips the interpolation for one angle */
HOOK(0x00445cd0, Gfx_SetBackColor_DRAWONLY, HOOK_TEST) /* broken.c: wrong colour sent to the renderer only (draw-stream hash proof) */
#include "hooks_misc2.inc"
#include "hooks_misc3.inc"
