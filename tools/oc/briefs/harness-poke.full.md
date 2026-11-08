## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.11 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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

- The droplet is new (vc2-re-4) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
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

You are agent `harness-poke`, workspace /work/lane-act on vc2-re-4 (Xvfb :93).
## Goal
docs/coverage-gaps.md: 64 todo functions are mode 8/9 front-end menu pages (table 0x4b6420, Mode_MenuInit) that nothing in the PC
build enters (no store of g_gameMode=8), and ~20 are HUD/cursor styles for non-mouse devices / 2-player. Both could be reached by
deterministic memory pokes applied identically in the baseline and the hooked replay.
## Task
1. Implement `POKE` in the harness: vc2re.ini `POKES=@pokes.txt` (or a side file `<rec>/pokes.txt`, mirroring how HOOKS=@file
   keeps vc2re.ini byte-identical; read the comment in src/harness/main.c about heap layout), lines `TICK ADDR SIZE VALUE`, applied at
   a fixed point of the tick (same place as the input injection, see src/harness/input.c). Absent = inert. New file
   src/harness/poke.c, minimal call site in main.c. Document in docs/harness.md.
2. Find how mode 8 would be entered (g_gameMode address, the mode dispatch table, what Mode_MenuInit expects) and make a recording
   `menu8` (existing input prefix + pokes) that runs mode 8/9 pages for a while. Then, if time allows, one `padhud` recording that
   pokes the pointer-device type / 2-player flags so the other cursor/HUD styles draw (find the variables from the callers).
3. Each must replay deterministically (2 HOOKS=none replays identical); existing recordings stay identical.
4. Coverage-mode them, merge into re/coverage.csv (tools/coverage_csv.py merges and keeps rows), write newly covered todo list to
   extract/tmp/poke_todo.txt (`0xADDR size name firsttick recording`), update docs/coverage-gaps.md and docs/recordings.md.
Report: mechanism, recordings, determinism, newly covered todo count/bytes. Note: a poke-driven path is synthetic (code the shipped
game may never run); say so in docs, it is still worth verifying for the port.
