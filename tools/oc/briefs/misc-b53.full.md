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


You are batch agent `misc-b53` (poke coverage batches). Workspace /work/lane-act on root@203.0.113.12 (Xvfb :93). Other agents run in parallel
in other lanes / on the other droplet: use only your lane, never `wineserver -k` without your own WINEPREFIX, edit only your own
files (src/game/misc_b53.c, your lines in src/game/hooks_misc3.inc, append-only re/symbols/names.csv, re/claims.txt, docs/decomp-act.md §4).
If other agents' in-progress files break your build, exclude them in your droplet copy only and say so.

## Task
Decompile these functions into new src/game/misc_b53.c with HOOK lines in src/game/hooks_misc3.inc (format exactly
`HOOK(0xADDR, Name, 0)`, no space before the comma; names unique across src/game/*.c). They are reached only by the new poke-driven recordings
`menu8` (g_gameMode forced to 8 -> the mode 8/9 front-end menu pages, table tbl_ModeDispatch_Menus) and `padhud` (pointer-device style
pokes -> other cursor/HUD styles); the pokes live in /work/recordings/<rec>/pokes.txt and are applied by src/harness/poke.c (read its
header and docs/harness.md). Some Ghidra names are `caseD_N`: check each address is a real function entry (callers / fn-pointer tables),
not a jump-table case body; skip non-entries and say so. Format: address, size, Ghidra name, first tick, recording.
0x0043bc70 417 FUN_0043bc70 3300 menu8
0x0043be20 1 FUN_0043be20 3700 menu8
0x0043be30 178 FUN_0043be30 3700 menu8
0x0043bef0 161 FUN_0043bef0 3745 menu8
0x0043bfa0 186 FUN_0043bfa0 3745 menu8
0x0043c060 142 FUN_0043c060 3746 menu8
0x0043c0f0 169 FUN_0043c0f0 501 menu8
0x0043c1a0 103 FUN_0043c1a0 501 menu8
0x0043c210 131 FUN_0043c210 2500 menu8
0x0043c2a0 215 FUN_0043c2a0 3700 menu8
0x0043c380 234 FUN_0043c380 3746 menu8
0x0043c470 95 FUN_0043c470 4278 menu8
0x0043c4d0 29 FUN_0043c4d0 2100 menu8
0x0043c530 165 FUN_0043c530 2100 menu8
0x0043c5e0 196 FUN_0043c5e0 2100 menu8
0x0043c6f0 52 FUN_0043c6f0 2135 menu8
0x0043c730 264 FUN_0043c730 2500 menu8
0x0043c920 172 FUN_0043c920 2900 menu8
0x0043ca10 103 FUN_0043ca10 2135 menu8
0x0043cb40 20 FUN_0043cb40 3745 menu8
Append each to re/claims.txt as `0xADDR misc-b53` first.

Notes: Win32 API calls go through the EXE's IAT slots (call dword ptr [0x80xxxx]): call them through those slots (see misc_b47.c midiStream calls)
so the harness/Wine see the same imports. Clean C is the goal (portable C / WASM end target); naked asm only when C demonstrably
diverges, with the C kept under #if 0 and a reason.

Verify: rm -rf /work/lane-act/base after every rebuild; `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all` (6 standard
recordings) plus `... verify.sh all menu8 padhud`. Iterate with the recording that reaches your functions first. Bar: all identical with every hook on; check the `hooks (N)`
count. Bisect divergences (tools/bisect_hooks.sh, KEEP, MATCH). Park what you can't fix with a one-line UNVERIFIED reason.
Finish: remove claims, append names, tools/progress.py, gotchas. Time box ~1.5 h. Don't commit. Report <=150 words: C vs asm counts,
parked + why.

Coordinator note: proving-ground currently diverges at t854 because of another agent's in-progress hooks (not yours). Judge your
hooks by: identical with every hook on for the other recordings, and for proving-ground identical with your hooks alone
(`verify.sh <your comma list> proving-ground`). Report it, don't chase it.

## RESUME NOTE (2026-11-09)
A previous agent with this label was stopped mid-task (usage limit). Its partial work is in the working tree and on the droplet lane:
inspect it first (your src files, re/claims.txt, logs in your lane dir / extract/tmp/<label>) and continue from there rather than
starting over. Coordinator state: fix-b5 is committed (pg-f2 identical now, so every recording should be identical with all hooks);
misc-b49/b50/b52 + trivial-b1 are being verified for commit. If a run gets killed with exit 137, re-run it alone (don't run two Wine
replays in one lane at once).
