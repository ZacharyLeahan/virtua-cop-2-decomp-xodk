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

You are agent `harness-cmd`, workspace /work/lane-rec on vc2-re-3 (Xvfb :95).
## Goal
~81 todo functions are Win32 dialog procs and MainWndProc WM_COMMAND menu cases (docs/coverage-gaps.md, first table row). A replay
cannot reach them: input.vc2i stores only DInput keyboard/mouse state plus two WndProc flags. Read src/harness/input.c (recording
format, per-tick hook) and docs/harness.md first.
## Task
1. Design + implement deterministic window-message injection for replays: e.g. an optional side file `<rec>/wmcmd.txt` with lines
   `TICK WM_COMMAND wparam` (and if needed keystrokes to drive a modal dialog: dialogs run their own modal loop, so think about how
   ticks/time advance while one is open, and how to close it deterministically, e.g. inject IDOK/IDCANCEL via PostMessage to the
   dialog after N pumps). Absent file = inert. Document it in docs/harness.md.
2. Find the menu command IDs from MainWndProc (0x40d950, decompile in extract/ghidra/decomp/ppj2dd.c; resource IDs via the EXE's
   menu resource if useful: `i686-w64-mingw32-objdump`/`wrestool` or python pefile on the droplet).
3. Make a recording `menus` (start from an existing input.vc2i prefix, e.g. arcade-stage1 first ~800 ticks, plus wmcmd.txt) that opens
   and closes as many dialogs/menu commands as you can (settings, device, help, ...). It must replay deterministically (2 HOOKS=none
   replays identical) and existing recordings must stay identical with the harness change.
4. Coverage-mode it, merge into re/coverage.csv (tools/coverage_csv.py now merges and keeps rows), write the newly covered todo list
   to extract/tmp/menus_todo.txt (`0xADDR size name firsttick`), update docs/coverage-gaps.md and docs/recordings.md.
Report: mechanism, recording ticks, determinism, newly covered todo count/bytes.
