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


You are agent `rec-b6` (recordings / coverage). Your workspace is /work/lane-rec on vc2-re-3 (root@203.0.113.12, Xvfb :95,
its own prefix; it was set up by rec-b5). Nobody else uses vc2-re-3 right now, but never `wineserver -k` without your own
WINEPREFIX. Another agent (fix-b4, on a different droplet) edits src/game/misc_b45.c and hooks_misc3.inc: **do not edit
anything under src/**.

## Background
1164/1588 functions are done. rec-b5 made the `proving-ground` recording (scripted with tools/m1/vc2i_gen.py; route in
docs/coverage-gaps.md and docs/recordings.md) which plays Proving Ground **field 1 only** and loses every set.
docs/coverage-gaps.md lists ~75 stage-object/enemy state functions (fn-pointer entries) that are probably reached only in
fields 2/3, plus the end card (mode 0xc sub-state 26, reached by winning a match).

## Task (time box about 1.5 h)
1. Find how the field-select screen (mode 0xc sub 3) picks a field: read its handler (decompiled C is now in src/game/,
   grep for the Pk_* / mode 0xc names, or ppj2dd.c by address). Derive the mouse input that selects field 2 and field 3.
2. Make recordings `proving-ground-f2` and `proving-ground-f3` (same generator approach, under ~10000 ticks each). If a
   simple aimed-shooting pattern can win a round or the match, do it (end card = sub 26); otherwise don't spend long on it.
3. Each must replay deterministically: two HOOKS=none replays identical via tools/replay_diff.py. Save to
   /work/recordings/<name>/ and copy input.vc2i back to pro under extract/recordings/<name>/ (generator scripts too).
4. Run coverage mode on them and add columns to re/coverage.csv **without dropping existing columns** (rec-b5 noted that
   tools/coverage_csv.py drops old ones: fix that tool so it merges, and say so in the report).
5. Count the newly covered todo functions (status todo in re/progress.csv, empty in every other column), write their list to
   extract/tmp/pgf_todo.txt as `0xADDR size name firsttick recording`, update docs/coverage-gaps.md and docs/recordings.md.
6. Also check: do the existing 1164 hooks replay identical on the new recordings? Build /work/lane-rec/repo from the pro tree
   (rsync; exclude src/game/misc_b45.c changes are fine either way) and run `tools/act/verify.sh all <new recordings>`.
   If one diverges, bisect with tools/bisect_hooks.sh and report the culprit (don't fix it).
Report in at most 200 words: recordings + ticks, determinism, newly covered todo count/bytes, verify result.
