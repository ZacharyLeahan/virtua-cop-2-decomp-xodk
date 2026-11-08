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


You are batch agent `misc-b51` (poke coverage batches). Workspace /work/lane-act on root@203.0.113.11 (Xvfb :93). Other agents run in parallel
in other lanes / on the other droplet: use only your lane, never `wineserver -k` without your own WINEPREFIX, edit only your own
files (src/game/misc_b51.c, your lines in src/game/hooks_misc3.inc, append-only re/symbols/names.csv, re/claims.txt, docs/decomp-act.md §4).
If other agents' in-progress files break your build, exclude them in your droplet copy only and say so.

## Task
Decompile these functions into new src/game/misc_b51.c with HOOK lines in src/game/hooks_misc3.inc (format exactly
`HOOK(0xADDR, Name, 0)`, no space before the comma; names unique across src/game/*.c). They are reached only by the new poke-driven recordings
`menu8` (g_gameMode forced to 8 -> the mode 8/9 front-end menu pages, table tbl_ModeDispatch_Menus) and `padhud` (pointer-device style
pokes -> other cursor/HUD styles); the pokes live in /work/recordings/<rec>/pokes.txt and are applied by src/harness/poke.c (read its
header and docs/harness.md). Some Ghidra names are `caseD_N`: check each address is a real function entry (callers / fn-pointer tables),
not a jump-table case body; skip non-entries and say so. Format: address, size, Ghidra name, first tick, recording.
0x00403980 221 caseD_0 1700 menu8
0x00403a60 60 caseD_1 1701 menu8
0x00403b40 409 FUN_00403b40 1701 menu8
0x00403f30 158 FUN_00403f30 1701 menu8
0x00403fd0 164 FUN_00403fd0 1701 menu8
0x00404080 15 FUN_00404080 1700 menu8
0x004040c0 55 FUN_004040c0 1701 menu8
0x00404100 52 FUN_00404100 1701 menu8
0x00404140 99 FUN_00404140 1701 menu8
0x00408b80 31 FUN_00408b80 4501 menu8
0x00408ba0 1460 FUN_00408ba0 4501 menu8
0x00409160 307 FUN_00409160 4515 menu8
0x004092a0 20 FUN_004092a0 4515 menu8
0x004093a0 48 FUN_004093a0 4501 menu8
0x004093d0 48 FUN_004093d0 4504 menu8
0x00409400 241 FUN_00409400 4501 menu8
0x0040cde0 302 FUN_0040cde0 1700 padhud
0x0040cf10 282 FUN_0040cf10 1500 padhud
0x0040d0f0 265 FUN_0040d0f0 1900 padhud
0x0040f870 248 FUN_0040f870 2050 padhud
Append each to re/claims.txt as `0xADDR misc-b51` first.

Notes: Win32 API calls go through the EXE's IAT slots (call dword ptr [0x80xxxx]): call them through those slots (see misc_b47.c midiStream calls)
so the harness/Wine see the same imports. Clean C is the goal (portable C / WASM end target); naked asm only when C demonstrably
diverges, with the C kept under #if 0 and a reason.

Verify: rm -rf /work/lane-act/base after every rebuild; `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all` (6 standard
recordings) plus `... verify.sh all menu8 padhud`. Iterate with the recording that reaches your functions first. Bar: all identical with every hook on; check the `hooks (N)`
count. Bisect divergences (tools/bisect_hooks.sh, KEEP, MATCH). Park what you can't fix with a one-line UNVERIFIED reason.
Finish: remove claims, append names, tools/progress.py, gotchas. Time box ~1.5 h. Don't commit. Report <=150 words: C vs asm counts,
parked + why.
