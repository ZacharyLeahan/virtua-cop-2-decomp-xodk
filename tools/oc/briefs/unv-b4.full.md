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


You are batch agent `unv-b4` (UNREACHABLE functions, unverified C). Workspace /work/lane-act on vc2-re-3 (root@203.0.113.12, Xvfb :93).
One other agent (unv-b3, on vc2-re-4) writes misc_unv_b3.c and appends commented lines to hooks_misc3.inc; exclude its in-progress file if it breaks your build.

## Context
These functions are executed by none of the 14 recordings (docs/coverage-gaps.md has the triage: error paths, DirectPlay netplay,
objects that crash the renderer when spawned, PG end card, rarely-taken branches). They cannot be verified by replay, but the end
target (portable C / WASM build) needs every function in C, so they are written now as **UNVERIFIED** C, reviewed extra carefully
against the disassembly. Format: address, size, Ghidra name.
0x00427790 115 FUN_00427790
0x00427810 85 FUN_00427810
0x00427841 178 FUN_00427841
0x00428ec0 150 FUN_00428ec0
0x004290f0 141 FUN_004290f0
0x00429df0 83 FUN_00429df0
0x0042ab70 78 FUN_0042ab70
0x0042abc0 83 FUN_0042abc0
0x0042ac20 88 FUN_0042ac20
0x0042c5d0 37 FUN_0042c5d0
0x0042cdb0 24 FUN_0042cdb0
0x0042cdd0 21 FUN_0042cdd0
0x0042cdf0 26 FUN_0042cdf0
0x0042cef0 36 FUN_0042cef0
0x0042cf20 36 FUN_0042cf20
0x0042cf50 204 FUN_0042cf50
0x0042d020 135 FUN_0042d020
0x0042d0c0 153 FUN_0042d0c0
0x0042d240 113 FUN_0042d240
0x0042d2c0 113 FUN_0042d2c0
0x00430090 156 FUN_00430090
0x00430130 358 FUN_00430130
0x004302a0 42 FUN_004302a0
0x004302d0 100 FUN_004302d0
0x00431410 80 FUN_00431410

## Task (time box ~1.5 h)
1. Append each to re/claims.txt as `0xADDR unv-b4` first.
2. For each: read decompile + disassembly, give it a real name, write clean commented C into new src/game/misc_unv_b4.c. Since there is no replay
   check, be strict: calling convention from the disassembly (ret N, register args), exact store widths and signedness, x87 order,
   every global address checked twice. Skip and list non-entries (splits, case bodies) and anything under 5 bytes.
3. HOOK lines go into src/game/hooks_misc3.inc **commented out**, exactly like:
   `/* HOOK(0xADDR, Name, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (<reason/path>) */`
   so tools/progress.py counts them as unverified (check the summary moves them from todo to unverified; if progress.py does not
   recognise the format, look at how existing UNVERIFIED lines are written and match them).
4. Build on the droplet (rsync, touch, cmake, ninja). It must compile and link. As a regression sanity check, run
   `tools/act/verify.sh all arcade-stage1 menus` (your hooks are off, so it must stay identical; it proves nothing about your
   functions, only that the build is sane).
5. Finish: remove claims, append names to re/symbols/names.csv, tools/progress.py, gotchas as one-liners in docs/decomp-act.md §4.
Report <= 150 words: written / skipped (why), anything you are unsure about. Don't commit. Leave no background watchers running.
