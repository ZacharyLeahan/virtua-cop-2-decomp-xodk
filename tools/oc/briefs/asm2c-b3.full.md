## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet named in your task section (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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


## Wave rules (2 agents run in parallel)
- asm2c-b3: vc2-re-3 (root@203.0.113.12), lane /work/lane-act, Xvfb :93. asm-inv-b1: vc2-re-4 (root@203.0.113.11), lane /work/lane-act, Xvfb :93.
  Use ONLY your own droplet+lane (rsync into <lane>/repo/, never into the lane root: that wipes the prefix). Never `wineserver -k` without your own WINEPREFIX.
  Kill a stuck game with `pkill -x PPJ2DD.EXE` (never `pkill -f` inside ssh). First run in a lane after a long idle: do one warm-up run.
- Bar for game code: `tools/act/verify.sh all` (6 standard recordings) AND `verify.sh all proving-ground-f2 proving-ground-f3 menus menu8 padhud rec7-a rec7-b rec7-d`,
  all identical (state + draw), with the `hooks (N)` count unchanged (1340 at HEAD). rm -rf <lane>/base after every rebuild.
- Clean C is the goal (end target: portable C / WASM). Keep any replaced asm under #if 0 with a one-line reason when C fails.
- Leave no background watchers/monitors running when you finish. Time box about 2 h. Do not commit. Report in at most 200 words.

## Task (agent `asm2c-b3`, vc2-re-3 /work/lane-act :93)
You own: misc_b33.c, misc_fix3.c, misc_b51.c, misc_b43.c, math.c, and the Obj_MultiPart_Update / StageObj_State41fa20 code in misc_b25.c / misc_b35.c.
asm-inv-b1 works read-only on the same files for an inventory; it does not edit game code.
Convert these remaining verbatim naked ports to clean C (or a minimal hybrid: a tiny naked stub that only plants a residue value, then calls a C body):
- misc_b33.c: StageObj_SpawnBatch 0x41a910, StageObj_RunAll 0x41ad60, Obj_Init41f550, Obj_State41f5a0
- misc_fix3.c: Result_DrawPlayerStats414160, Result_Update 0x414370, Hud_AllUpdate 0x414590 (these 3 were kept naked only as a precaution:
  try plain C first), Obj_Init41f090 (C diverged freeplay-all t27311)
- fix-b5's Obj_MultiPart_Update and StageObj_State41fa20 (pg-f2 t5290 divergence when in C)
- Math_Atan2 (math.c; C diverged proving-ground t2144), M8_PadPage 0x408ba0 (misc_b51.c), Pg_Start hybrid (misc_b43.c)
Method: read each file's header comment for the bisected reason. The earlier asm2c batches found that several "stack residue" diagnoses were
really plain C mistakes (swapped globals, wrong operand order), so diff the C against the disassembly instruction by instruction first.
For true residue: identify exactly which callee reads which dead slot and what value it gets, and pass it explicitly (e.g. a C body plus a
2-instruction stub, or calling the callee's C version with that value as an argument if the callee is ours). Prefer the most portable form.
Bisect one function at a time (tools/bisect_hooks.sh). Report counts C / hybrid / still-asm and the concrete reason for each remaining asm.
