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


You are batch agent `misc-b54` (rec7 coverage batches). Workspace /work/lane-act on root@203.0.113.11 (Xvfb :93). Other agents run in parallel
in other lanes / on the other droplet: use only your lane, never `wineserver -k` without your own WINEPREFIX, edit only your own
files (src/game/misc_b54.c, your lines in src/game/hooks_misc3.inc, append-only re/symbols/names.csv, re/claims.txt, docs/decomp-act.md §4).
If other agents' in-progress files break your build, exclude them in your droplet copy only and say so.

## Task
Decompile these functions into new src/game/misc_b54.c with HOOK lines in src/game/hooks_misc3.inc (format exactly
`HOOK(0xADDR, Name, 0)`, no space before the comma; names unique across src/game/*.c). They are reached only by the rec-b7 poke recordings: `rec7-a` / `rec7-b` (unused stage spawn lists fired by
pointing g_stageObjScript at them) and `rec7-d` (Device Select pages for Saturn/GamePad/Joystick via device-type pokes + wmcmd.txt).
Pokes: /work/recordings/<rec>/pokes.txt, applied by src/harness/poke.c (now supports `@SRC+ADD` values and `*PTR+OFF` addresses;
read its header + docs/harness.md). Format: address, size, Ghidra name, first tick, recording.
0x00418e30 14 FUN_00418e30 1840 rec7-b
0x00418e40 25 FUN_00418e40 1840 rec7-b
0x004190a0 132 FUN_004190a0 1880 rec7-b
0x00419130 55 FUN_00419130 1880 rec7-b
0x0041fba0 197 FUN_0041fba0 3400 rec7-a
0x0041fc90 165 FUN_0041fc90 3400 rec7-a
0x0041fe60 257 FUN_0041fe60 3400 rec7-a
0x00420170 202 FUN_00420170 3425 rec7-a
0x004203b0 225 FUN_004203b0 3425 rec7-a
0x004204b0 304 FUN_004204b0 3450 rec7-a
0x00420600 165 FUN_00420600 3450 rec7-a
0x004207f0 249 FUN_004207f0 3450 rec7-a
0x00420910 252 FUN_00420910 3450 rec7-a
0x00420a30 197 FUN_00420a30 3425 rec7-a
0x00420c90 196 FUN_00420c90 3475 rec7-a
0x00420df0 12 FUN_00420df0 3475 rec7-a
0x00420e00 14 FUN_00420e00 3476 rec7-a
0x00420eb0 35 FUN_00420eb0 3500 rec7-a
0x00420ee0 333 FUN_00420ee0 3501 rec7-a
0x00421040 35 FUN_00421040 3500 rec7-a
Append each to re/claims.txt as `0xADDR misc-b54` first.

Notes: Win32 API calls go through the EXE's IAT slots (call dword ptr [0x80xxxx]): call them through those slots (see misc_b47.c midiStream calls)
so the harness/Wine see the same imports. Clean C is the goal (portable C / WASM end target); naked asm only when C demonstrably
diverges, with the C kept under #if 0 and a reason.

Verify: rm -rf /work/lane-act/base after every rebuild; `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all` (6 standard
recordings) plus `... verify.sh all proving-ground-f2 proving-ground-f3 menus menu8 padhud rec7-a rec7-b rec7-d`. Iterate with the recording that reaches your functions first. Bar: all identical with every hook on; check the `hooks (N)`
count. Bisect divergences (tools/bisect_hooks.sh, KEEP, MATCH). Park what you can't fix with a one-line UNVERIFIED reason.
Finish: remove claims, append names, tools/progress.py, gotchas. Time box ~1.5 h. Don't commit. Report <=150 words: C vs asm counts,
parked + why.

Coordinator notes (2026-11-09): only 2 agents run at a time now. Known issue: rec7-b diverges at t2263 with every hook on because of
the existing hook StageObj_RunAll (0x41ad60); fix-b6 owns that. Judge rec7-b with `all,-StageObj_RunAll` if it is not fixed in your
copy yet. All other recordings must be identical with plain `all`. Recordings menus and rec7-d exit through Config_SaveIni and
rewrite vcop2.ini: tools/m1/deploy.sh now restores from the pin, so always deploy (verify.sh does) before runs.
When your report is written, stop; leave no background watchers running.
