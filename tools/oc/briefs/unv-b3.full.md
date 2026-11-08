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


You are batch agent `unv-b3` (UNREACHABLE functions, unverified C). Workspace /work/lane-act on vc2-re-4 (root@203.0.113.11, Xvfb :93).
One other agent (asm2c-b2, vc2-re-3) edits misc_b33.c / misc_fix3.c: use the committed versions of those in your droplet copy.

## Context
These functions are executed by none of the 14 recordings (docs/coverage-gaps.md has the triage: error paths, DirectPlay netplay,
objects that crash the renderer when spawned, PG end card, rarely-taken branches). They cannot be verified by replay, but the end
target (portable C / WASM build) needs every function in C, so they are written now as **UNVERIFIED** C, reviewed extra carefully
against the disassembly. Format: address, size, Ghidra name.
0x0041dcf0 542 FUN_0041dcf0
0x0041fd60 227 FUN_0041fd60
0x0041ff80 165 FUN_0041ff80
0x00420050 249 FUN_00420050
0x00420260 304 FUN_00420260
0x004206d0 255 FUN_004206d0
0x00422430 351 FUN_00422430
0x00422590 207 FUN_00422590
0x00422660 210 FUN_00422660
0x00422bc0 462 FUN_00422bc0
0x004234d0 53 FUN_004234d0
0x00423530 28 FUN_00423530
0x00423610 28 FUN_00423610
0x004237f0 117 FUN_004237f0
0x004244e0 120 FUN_004244e0
0x00424560 467 FUN_00424560
0x00425640 35 FUN_00425640
0x00425a80 90 FUN_00425a80
0x00425d10 66 FUN_00425d10
0x00425db0 66 FUN_00425db0
0x00425e50 76 FUN_00425e50
0x004273e0 248 FUN_004273e0
0x004275d0 32 FUN_004275d0
0x004275f0 32 FUN_004275f0
0x00427770 32 FUN_00427770

## Task (time box ~1.5 h)
1. Append each to re/claims.txt as `0xADDR unv-b3` first.
2. For each: read decompile + disassembly, give it a real name, write clean commented C into new src/game/misc_unv_b3.c. Since there is no replay
   check, be strict: calling convention from the disassembly (ret N, register args), exact store widths and signedness, x87 order,
   every global address checked twice. Skip and list non-entries (splits, case bodies) and anything under 5 bytes.
3. HOOK lines go into src/game/hooks_misc3.inc **commented out**, exactly like:
   `/* HOOK(0xADDR, Name, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (<reason/path>) */`
   so tools/progress.py counts them as unverified (check the summary moves them from todo to unverified; if progress.py does not
   recognise the format, look at how existing UNVERIFIED lines are written and match them).
4. Build on the droplet (rsync, touch, cmake, ninja). It must compile and link. As a regression sanity check, run
   `tools/act/verify.sh all arcade-stage1 menus` (your hooks are off, so it must stay identical; it proves nothing about your
   functions, only that the build is sane).
5. Finish: remove claims, append names to re/symbols/names.csv, tools/progress.py, gotchas as one-liners in docs/decomp-act.md §4.
Report <= 150 words: written / skipped (why), anything you are unsure about. Don't commit. Leave no background watchers running.
