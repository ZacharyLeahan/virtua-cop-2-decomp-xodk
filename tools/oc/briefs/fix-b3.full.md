## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.12 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/<your label>/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

- The droplet is new (vc2-re-3) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
  `i686-w64-mingw32-objdump -d -M intel --start-address=0xA --stop-address=0xB /work/game/VCOP2/PROJECT/PPJ2DD.EXE` for disassembly.
- Addresses that are not 16-byte aligned may be mid-function entries or jump-table case bodies (see the 0x437b2c note in misc_b7.c). Check before hooking; skip them if they are not real function entries.


You are batch agent `fix-b3` in lane MISC (re-porting parked functions). Your droplet workspace is /work/lane-act (Xvfb :93).
Another agent (`rec-b5`) works in parallel on recordings: it owns tools/m1/*, docs/recordings.md and re/coverage.csv and
uses /work/lane-rec on the droplet. Don't touch those. Never run `wineserver -k` without your own WINEPREFIX set.

## Task
misc-b42 parked five functions because GCC frames change stack residue that the stale-stack number printer 0x429c30
(SprCache_PrintNumber, reads an uninitialised leading-zero byte at [esp+0x10] of its frame) later reads back on
freeplay-all tick 72458. Read the misc-b42 gotcha at the end of docs/decomp-act.md §4 and the misc-b33 one just before it.
1. Re-port these as **verbatim naked-asm ports** that reproduce the original frame size and stack writes exactly
   (including the dead return-address slots, `movl $<orig retaddr>,-4(%esp)` after each call), using the misc-b33
   generator approach: extract/tmp/b33/gen.py (objdump -M att, labels per address, absolute callees through
   `call *vc_ADDR` pointer slots in .data). The existing C versions are in src/game/misc_b42.c; their HOOK lines are
   commented out in src/game/hooks_misc2.inc:
   0x00406090 Config_LoadIni, 0x00406e40 Config_ReadBookKeep, 0x00414160 Result_DrawPlayerStats,
   0x00414370 Result_Update, 0x00414590 Hud_AllUpdate.
   Keep the C version next to each port under `#if 0` as documentation. Put the ports in a new file src/game/misc_fix3.c.
2. If time allows (time box: about 1.5 h total), do the same for 0x00421a10 Obj_ClampPos_A (parked in hooks_misc.inc,
   freeplay-all t38356) and 0x0041f090 / 0x0041f1e0 Obj_Init41f090/41f1e0 (hooks_act.inc, freeplay-all t27311).
3. Verify: build in /work/lane-act/repo, `rm -rf /work/lane-act/base`, then
   `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all` (all 5 recordings identical, every enabled hook on).
   Iterate with just `freeplay-all` first (it is the one that diverged), but the final run must be all 5.
   Anything still diverging stays commented out with a one-line `UNVERIFIED:` reason.
4. Finish: append names to re/symbols/names.csv only for functions that have none yet, run tools/progress.py, add gotchas
   as one-liners at the end of docs/decomp-act.md §4. Report in at most 150 words: which hooks are now enabled and
   verified on all 5, which stay parked and why.
