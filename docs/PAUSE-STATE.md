# State (2026-11-09): every function exists in C

- HEAD d37b637: 1430 fns verified (90.0%, 91.0% of bytes), 159 UNVERIFIED (unreachable by any recording, written from disassembly,
  hooks commented out in hooks_misc3.inc / misc_unv_b1..b6.c), 0 todo. Final check: 1340 hooks identical (state + draw) on all
  14 recordings: arcade-stage1/2/3, freeplay-beginner, freeplay-all, proving-ground(-f2/-f3), menus, menu8, padhud, rec7-a/b/d.
- Harness: wmcmd.c (window-message injection), poke.c (deterministic memory pokes); launch scripts pin vcop2.ini + Wine registry per run.
- Remaining naked asm (debt for the WASM port): misc_b33.c / misc_fix3.c (8, bisected reasons in their headers; 3 of them
  precautionary: Result_DrawPlayerStats414160, Result_Update, Hud_AllUpdate), fix-b5's Obj_MultiPart_Update + StageObj_State41fa20,
  Math_Atan2, 0x408ba0 (misc_b51), Pg_Start hybrid (misc_b43).
- Next options: (1) upgrade UNVERIFIED fns with new recordings (closed-loop shooting bot for second-stage object states, PG end
  card), (2) remaining asm -> C, (3) M5+ : SDL/Emscripten port of the C (PLAN.md).
