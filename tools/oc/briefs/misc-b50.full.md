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


You are batch agent `misc-b50` (menus coverage batches). Workspace /work/lane-sys on root@203.0.113.11 (Xvfb :94). Other agents run in parallel
in other lanes / on the other droplet: use only your lane, never `wineserver -k` without your own WINEPREFIX, edit only your own
files (src/game/misc_b50.c, your lines in src/game/hooks_misc3.inc, append-only re/symbols/names.csv, re/claims.txt, docs/decomp-act.md §4).
If other agents' in-progress files break your build, exclude them in your droplet copy only and say so.

## Task
Decompile these functions into new src/game/misc_b50.c with HOOK lines in src/game/hooks_misc3.inc (format exactly
`HOOK(0xADDR, Name, 0)`, no space before the comma; names unique across src/game/*.c). They are Win32 dialog procs / menu
command handlers reached only by the new `menus` recording, which injects WM_COMMANDs and drives modal dialogs through
src/harness/wmcmd.c (read its header comment and docs/harness.md "window-message injection"). Format: address, size, Ghidra name,
first tick in menus.
0x4336e0 829 FUN_004336e0 800
0x433a70 935 FUN_00433a70 800
0x433fa0 269 FUN_00433fa0 800
0x4340b0 170 FUN_004340b0 800
0x4341b0 53 FUN_004341b0 800
0x4341f0 232 FUN_004341f0 800
0x434310 59 FUN_00434310 800
0x434350 519 FUN_00434350 800
0x434640 37 FUN_00434640 800
0x434670 32 FUN_00434670 800
0x434690 32 FUN_00434690 800
0x4346b0 14 FUN_004346b0 800
0x4346c0 72 FUN_004346c0 800
0x434710 72 FUN_00434710 800
0x434760 31 FUN_00434760 950
0x434780 546 FUN_00434780 800
0x434a90 23 FUN_00434a90 800
0x434ab0 131 FUN_00434ab0 800
0x434b40 59 FUN_00434b40 800
0x437d70 102 Snd_Shutdown 990
0x438ca0 272 FUN_00438ca0 100
Append each to re/claims.txt as `0xADDR misc-b50` first.

Notes: dialog procs are __stdcall (hWnd, msg, wParam, lParam) returning BOOL/INT_PTR: check `ret 0x10` in the disassembly. Win32
API calls go through the EXE's IAT slots (call dword ptr [0x80xxxx]): call them through those slots (see misc_b47.c midiStream calls)
so the harness/Wine see the same imports. Clean C is the goal (portable C / WASM end target); naked asm only when C demonstrably
diverges, with the C kept under #if 0 and a reason.

Verify: rm -rf /work/lane-sys/base after every rebuild; `M1_ROOT=/work/lane-sys M1_DISPLAY=:94 tools/act/verify.sh all` (6 standard
recordings) plus `... verify.sh all menus`. Iterate with `menus` first. Bar: all identical with every hook on; check the `hooks (N)`
count. Bisect divergences (tools/bisect_hooks.sh, KEEP, MATCH). Park what you can't fix with a one-line UNVERIFIED reason.
Finish: remove claims, append names, tools/progress.py, gotchas. Time box ~1.5 h. Don't commit. Report <=150 words: C vs asm counts,
parked + why.

Coordinator note: proving-ground currently diverges at t854 because of another agent's in-progress hooks (not yours). Judge your
hooks by: identical with every hook on for the other recordings, and for proving-ground identical with your hooks alone
(`verify.sh <your comma list> proving-ground`). Report it, don't chase it.
