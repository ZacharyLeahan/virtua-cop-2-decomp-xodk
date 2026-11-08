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


You are agent `rec-b5` (recordings / coverage). Another agent (`fix-b3`) is decompiling in parallel: it owns src/ and
docs/decomp-act.md and uses /work/lane-act and /work/lane-sys on the droplet. **Do not edit anything under src/**, and
never run `wineserver -k` (or tools that do) without WINEPREFIX set to your own prefix.

## Background
1062 of 1588 functions are done. The ~490 remaining `todo` functions (re/progress.csv) are never executed by any of the
5 verification recordings (re/coverage.csv: one column per recording, first tick each function ran). Until a
recording reaches them, they can't be verified. Read docs/recordings.md (how recordings are made: tools/m1/record.sh
routes incl. `pg`, record2.sh whole-course free-play bot drive2.py) and docs/harness.md "Coverage mode".

## Task (time box about 1.5 h)
1. Set up your own lane on the droplet: `cp -a /work/wine/prefix /work/lane-rec/prefix`, repo copy in /work/lane-rec/repo
   (rsync from pro like the header says, then cmake+ninja), `ln -s /work/recordings /work/lane-rec/recordings`, and use
   `M1_ROOT=/work/lane-rec M1_DISPLAY=:95`. Do one throw-away warm-up replay first (the first run in a new prefix differs,
   see tools/wine/setup-lanes.sh).
2. Triage the todo set: group the todo functions by the game path that would reach them (Proving Ground modes 0xb/0xc,
   options/config menus, 2-player, name entry / ranking, stage clear / boss, sound paths, error paths, dead code).
   Use callers in extract/ghidra/decomp/ppj2dd.c (grep by name, never cat), strings, and the already-decompiled
   menu/mode handlers in src/game/*.c. Write the result to docs/coverage-gaps.md (table: path, #fns, bytes, how to reach).
3. Make 1-2 new recordings that reach the largest reachable group(s) (Proving Ground is the obvious first try: the menu
   mode-4 handler code is probably decompiled now, so the input that selects it can be found in the code). Each new
   recording must replay deterministically: two HOOKS=none replays compared with tools/replay_diff.py must be identical.
   Keep each under about 10000 ticks so verification stays fast. Save them in /work/recordings/<name>/ and copy
   input.vc2i (+ vcop2.ini if used) back to pro under extract/recordings/<name>/.
4. Run coverage mode on the new recording(s) and merge into re/coverage.csv with tools/coverage_csv.py. Report how many
   todo functions (and bytes) became covered.
5. Update docs/recordings.md (new rows, the route). Report in at most 200 words: new recordings, ticks, determinism
   result, newly covered todo count, and the top remaining unreachable groups.
