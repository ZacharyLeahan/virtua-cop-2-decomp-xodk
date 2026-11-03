## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.13 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

Read only what you need:
- docs/harness.md §2: the recipe for adding a replacement.
- docs/batch-agent.md: per-batch steps and context hygiene.
- The gotchas sections of docs/decomp-act.md (§3 and §4), docs/decomp-sys.md (§6) and docs/decomp-r3d.md (§4).
These gotchas are hard-won. The key ones:
- **Calling convention:** check it in the disassembly, not in Ghidra's guess.
- **Floating point:** keep the original x87 operation order. Use the precision pragma, and VF() for values the original stores and then reloads rounded. `__ftol` truncates via a 64-bit fistp.
- **Stale stack:** some originals read uninitialised stack slots. Use the naked-entry pattern to pass those values through.
- **Compiler flags:** -mpreferred-stack-boundary=2 and -fno-optimize-sibling-calls for game-logic files.
- **Baselines:** delete cached baselines after every rebuild.

Decompiled reference code is in extract/ghidra/decomp/ppj2dd.c on pro. It is huge: extract single functions with awk/grep by address, never cat it.
Names: append to re/symbols/names.csv (address,kind,name,comment,module), never rewrite it. Then run tools/progress.py.

## Context hygiene (cost matters)
- Never print whole large files or logs: redirect output to files and grep/tail them.
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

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
