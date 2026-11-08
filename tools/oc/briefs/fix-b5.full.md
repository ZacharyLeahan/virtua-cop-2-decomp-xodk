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

## Wave rules (4 agents run in parallel)
- Agents: fix-b5 (vc2-re-3 /work/lane-act :93), harness-cmd (vc2-re-3 /work/lane-rec :95), harness-poke (vc2-re-4 /work/lane-act :93),
  asm2c-b1 (vc2-re-4 /work/lane-sys :94). Use ONLY your own lane; never `wineserver -k` without your own WINEPREFIX.
- File ownership (edit only yours; shared append-only files: re/symbols/names.csv, docs/decomp-act.md §4 one-liners, re/claims.txt):
  fix-b5: misc_b25.c and the files holding the functions in its list + their hooks lines; harness-cmd: src/harness/input.c,
  new src/harness/wmcmd.c, tools/m1/*; harness-poke: new src/harness/poke.c, src/harness/vc2re.h; asm2c-b1: misc_b42.c,
  misc_b43.c, misc_b44.c. src/harness/main.c is shared by the two harness agents: add at most a few lines (one call site each).
- When you rsync the pro tree to your lane, other agents' in-progress files come along; if they break your build, exclude them in
  your droplet copy only and say so in your report.
- Bar for game code: `tools/act/verify.sh all` (no recording args = the 6 standard recordings) identical, plus `proving-ground-f2`
  and `proving-ground-f3` (f2 currently diverges at t5290 from Obj_MultiPart_Update until fix-b5 lands; that one is not your concern
  unless you are fix-b5). Check the `hooks (N)` count in your verify log. rm -rf <lane>/base after every rebuild.
- Harness changes must be inert when unused: with the feature off, all recordings replay identical to before (state + draw).
- Clean C is the goal (end target: portable C / WASM); naked asm only when C demonstrably diverges, keep C under #if 0 with reason.
- Time box about 1.5 h. Do not commit. Report in at most 200 words.

You are agent `fix-b5`, workspace /work/lane-act on vc2-re-3 (Xvfb :93).
## Task
1. Obj_MultiPart_Update (0x421c70, src/game/misc_b25.c) diverges on `proving-ground-f2` at tick 5290 (state only, page 0x4e4000,
   g_stageObjs+0x6ea0); bisected, it is the sole culprit. Fix it (C first), verify on proving-ground-f2 + the 6 standard.
2. Retry these UNVERIFIED (written but parked) functions; proving-ground now reaches them (first tick shown). Find each one's
   current code/hook comment with grep, fix, enable, verify:
   0x00429790 79 (pg:1033), 0x004297e0 47 (pg:883), 0x00429810 145 (pg:1003), 0x004422b0 89 R3d_DrawObjectAlt (pg:721),
   0x00444310 72 (pg:721), 0x00445d00 196 (pg:883), 0x00445dd0 986 (pg:721), 0x00446e70 347 File_MapWhole (pg:403),
   0x00446fd0 502 (pg:403), 0x004472d0 92 (pg:853), 0x00429020 82 (freeplay-beginner-full:63075 - skip if not in the bar set).
   Any still diverging stays parked with an updated one-line reason.
Finish: names.csv appends, tools/progress.py, gotchas. Report: fixed / still parked + why.
