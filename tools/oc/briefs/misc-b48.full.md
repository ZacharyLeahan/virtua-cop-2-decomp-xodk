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


You are batch agent `misc-b48` (menus coverage batches). Workspace /work/lane-rec on root@203.0.113.12 (Xvfb :95). Other agents run in parallel
in other lanes / on the other droplet: use only your lane, never `wineserver -k` without your own WINEPREFIX, edit only your own
files (src/game/misc_b48.c, your lines in src/game/hooks_misc3.inc, append-only re/symbols/names.csv, re/claims.txt, docs/decomp-act.md §4).
If other agents' in-progress files break your build, exclude them in your droplet copy only and say so.

## Task
Decompile these functions into new src/game/misc_b48.c with HOOK lines in src/game/hooks_misc3.inc (format exactly
`HOOK(0xADDR, Name, 0)`, no space before the comma; names unique across src/game/*.c). They are Win32 dialog procs / menu
command handlers reached only by the new `menus` recording, which injects WM_COMMANDs and drives modal dialogs through
src/harness/wmcmd.c (read its header comment and docs/harness.md "window-message injection"). Format: address, size, Ghidra name,
first tick in menus.
0x405130 53 FUN_00405130 100
0x405170 219 FUN_00405170 100
0x405250 1554 FUN_00405250 100
0x4059f0 87 FUN_004059f0 100
0x405bc0 217 FUN_00405bc0 100
0x405ca0 66 FUN_00405ca0 100
0x405cf0 167 FUN_00405cf0 100
0x405e30 111 FUN_00405e30 100
0x405f50 111 FUN_00405f50 100
0x406eb0 2861 Config_SaveIni 990
0x4079e0 120 FUN_004079e0 990
0x407b30 283 FUN_00407b30 900
Append each to re/claims.txt as `0xADDR misc-b48` first.

Notes: dialog procs are __stdcall (hWnd, msg, wParam, lParam) returning BOOL/INT_PTR: check `ret 0x10` in the disassembly. Win32
API calls go through the EXE's IAT slots (call dword ptr [0x80xxxx]): call them through those slots (see misc_b47.c midiStream calls)
so the harness/Wine see the same imports. Clean C is the goal (portable C / WASM end target); naked asm only when C demonstrably
diverges, with the C kept under #if 0 and a reason.

Verify: rm -rf /work/lane-rec/base after every rebuild; `M1_ROOT=/work/lane-rec M1_DISPLAY=:95 tools/act/verify.sh all` (6 standard
recordings) plus `... verify.sh all menus`. Iterate with `menus` first. Bar: all identical with every hook on; check the `hooks (N)`
count. Bisect divergences (tools/bisect_hooks.sh, KEEP, MATCH). Park what you can't fix with a one-line UNVERIFIED reason.
Finish: remove claims, append names, tools/progress.py, gotchas. Time box ~1.5 h. Don't commit. Report <=150 words: C vs asm counts,
parked + why.
