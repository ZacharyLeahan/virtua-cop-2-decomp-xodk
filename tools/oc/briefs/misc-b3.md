You are batch agent `misc-b3`, in a new lane MISC for coverage-driven batches.

## Task
Decompile these 16 functions, all executed by the recordings per re/coverage.csv, into new file(s) src/game/misc_*.c (for example misc_b3.c), with hook lines in src/game/hooks_misc.inc (it is already included from hooks.inc):
0x0040e9b0 0x0040c790 0x0040ed30 0x0040ed70 0x0040edb0 0x0040ece0 0x0040e9e0 0x0040ea40 0x0040d3e0 0x0040e870 0x0040e8d0 0x0040edf0 0x0040f410 0x0040f740 0x0040efc0 0x0040e4b0 

Before starting, append each one to re/claims.txt as `0xADDR misc-b3`.

Steps:
1. For each function:
   - read its decompile and the disassembly (the Ghidra project tarball is on the droplet; see docs/decomp-r3d.md §4, or ask Ghidra headless with re/ghidra_scripts/DecompOne.java and Dis.java);
   - work out what it does and give it a real name;
   - write clean C with comments;
   - add the HOOK line.
   Functions that turn out to be Win32/MCI wrappers (CdAudio_*) should still be replaced, but keep the same Win32 calls in the same order.
2. Build and verify with every enabled hook of all lanes on: run `tools/act/verify.sh all` in your workspace /work/lane-act (Xvfb :93) on arcade-stage1 arcade-stage2 arcade-stage3 freeplay-beginner. The 4th recording carries its own vcop2.ini; see docs/recordings.md.
3. Bisect any divergence. Fix it, or move the function to an UNVERIFIED block (a `//`-commented HOOK line) with a one-line reason.
4. Remove your claims, append the names to re/symbols/names.csv, run tools/progress.py, and add any new gotchas as one-liners at the end of docs/decomp-act.md §4.

Other batches run concurrently: `fix-b2` (editing mode_dispatch.c, mode_arcade.c, hooks_sys.inc; workspace /work/lane-sys). Don't edit those files. If their in-progress edits break your build, use them at git HEAD (`git show HEAD:path`) in your droplet copy and say so. Time box: 70 minutes.

## Report (at most 150 words)
Functions verified, re-parked and failed (with reasons), and new gotchas.

Notes:
- `tools/act/verify.sh all` now includes hooks_misc.inc.
- Known issue (docs/KNOWN-ISSUES.md): the full set has a draw-only divergence on freeplay-beginner from t10951, caused by SYS mode handlers that `fix-b2` is fixing concurrently. The bar for this batch:
  - the full set must be identical on arcade-stage1/2/3;
  - on freeplay-beginner the game state must be identical, and the first draw divergence must be no earlier than t10951. Your hooks must not introduce a new one.
- Read the "x87 stack depth" and "Bisecting a divergence" sections at the end of docs/batch-agent.md.
