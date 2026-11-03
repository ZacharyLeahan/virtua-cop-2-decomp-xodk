# Known verification issues

## freeplay-beginner: draw-only divergence (RESOLVED 2026-11-04)
**Resolution:** not a missing free-play branch (the C matched the disassembly branch by branch). The C versions of Mode_Demo (frame 0x20 vs the original 0x10), Demo_State1, Arc_Continue and Arc_BgLoadInit (frameless originals) had different stack depths, and their replaced callees read stale stack slots, so the draw stream changed. They are now naked asm with the original frames (mode_dispatch.c, mode_arcade.c). All 4 recordings are identical (state and draw) with all hooks. Original report follows.

With every enabled hook on (322), arcade-stage1/2/3 are identical. freeplay-beginner keeps an identical **game state**
for all 32,522 ticks, but its **draw stream** diverges from tick 10951 (call 272, slot 11: 4 extra calls).

The cause is in the SYS mode handlers, which were only ever verified with arcade settings. freeplay-beginner uses
`[GameSetting] Continue=10`, i.e. FREE PLAY, which changes the attract demo and the continue screen. Bisecting with
`tools/bisect_hooks.sh` (MATCH/KEEP) gives the coupled set **Mode_Demo, Demo_State1, Arc_Continue, Arc_BgLoadInit**.
Subsets of these give 1–4 extra draw calls at t949 (attract demo), t3187 and t10951/10952 (continue screen). They share
stack-frame dependencies with their replaced callees, so parking any one of them alone moves the divergence (parking
Mode_Demo alone breaks arcade-stage1/2 at the demo). Fix them together: look for free-play / credit branches missing
from the C.

(Resolved by ver-b2, both enabled: naked 0x422d90 port, and Enemy_Hit415840 case 0 attachObj.) Parked during this investigation (single-hook culprits): Obj_Init422d90 (state t11076) and Enemy_Hit415840
(state t11352, draw t10951).
Fixed: Math_SinLut/Math_CosLut used 2 x87 stack slots instead of 1 (see docs/batch-agent.md).
