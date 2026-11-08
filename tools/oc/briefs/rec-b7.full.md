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


You are agent `rec-b7` (coverage via pokes / window messages), workspace /work/lane-sys on vc2-re-4 (root@203.0.113.11,
Xvfb :94). Other agents (misc-b52 on vc2-re-4 lane-act, misc-b53 and asm2c-b2 on vc2-re-3) own src/game/*; **don't edit src/game**.
You may extend src/harness/poke.c / wmcmd.c only if needed, keeping them inert when unused.

## Goal
extract/tmp/uncov_todo.txt lists the todo functions no recording reaches (`addr size name`). Current tools: memory pokes
(src/harness/poke.c, `<rec>/pokes.txt`, lines TICK ADDR SIZE VALUE) and window-message injection (src/harness/wmcmd.c,
`<rec>/wmcmd.txt`). docs/coverage-gaps.md has the triage (read it first) and docs/recordings.md the existing recordings
(menus, menu8, padhud show how they were built; tools/m1/vc2i_gen.py, vc2i_trunc.py).
## Task (time box ~1.5 h)
1. Re-triage uncov_todo.txt by group (callers / fn-pointer tables in extract/ghidra/decomp/ppj2dd.c; grep, never cat).
2. For the biggest groups, build 1-3 recordings (each <= ~6000 ticks) that reach them with pokes and/or window messages, e.g.:
   stage-object / enemy state functions reached through fn-pointer tables (poke an object's state/handler so they run),
   the remaining device-select pages (0x434b80 Saturn port page with disabled radio buttons, 0x435510, 0x435c00, 0x436060: poke the
   device type / enable flags or send the dialog messages directly), the PG end card (mode 0xc sub-state 26: poke the set wins),
   cursor/HUD styles padhud missed (0x40e520, 0x40ec60, 0x410bf0).
   Synthetic paths are acceptable (say so in docs); every recording must replay deterministically (two HOOKS=none replays
   identical) and must not crash.
3. Coverage-mode them, merge into re/coverage.csv (tools/coverage_csv.py merges, keeps rows; keep LF line endings), list newly
   covered todo in extract/tmp/rec7_todo.txt (`0xADDR size name firsttick recording`), update docs/coverage-gaps.md + recordings.md.
4. Check the existing hooks on the new recordings: build the pro tree in /work/lane-sys/repo and `verify.sh all <new recs>`;
   bisect + report any culprit (don't fix).
Report <= 200 words: recordings, determinism, newly covered count/bytes, what remains unreachable and why. Don't commit.

## RESUME NOTE (2026-11-09)
A previous agent with this label was stopped mid-task (usage limit). Its partial work is in the working tree and on the droplet lane:
inspect it first (your src files, re/claims.txt, logs in your lane dir / extract/tmp/<label>) and continue from there rather than
starting over. Coordinator state: fix-b5 is committed (pg-f2 identical now, so every recording should be identical with all hooks);
misc-b49/b50/b52 + trivial-b1 are being verified for commit. If a run gets killed with exit 137, re-run it alone (don't run two Wine
replays in one lane at once).
