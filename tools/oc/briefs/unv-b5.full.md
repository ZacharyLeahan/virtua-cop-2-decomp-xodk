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


You are batch agent `unv-b5` (UNREACHABLE functions, unverified C). Workspace /work/lane-act on vc2-re-4 (root@203.0.113.11, Xvfb :93).
One other agent (asm2c-b2, vc2-re-3) edits misc_b33.c / misc_fix3.c: use the committed versions of those in your droplet copy.

## Context
These functions are executed by none of the 14 recordings (docs/coverage-gaps.md has the triage: error paths, DirectPlay netplay,
objects that crash the renderer when spawned, PG end card, rarely-taken branches). They cannot be verified by replay, but the end
target (portable C / WASM build) needs every function in C, so they are written now as **UNVERIFIED** C, reviewed extra carefully
against the disassembly. Format: address, size, Ghidra name.
0x00433270 66 DInput_PollKeyboard
0x004332c0 72 DInput_PollMouse
0x004354e0 41 FUN_004354e0
0x00435bd0 41 FUN_00435bd0
0x00436040 31 FUN_00436040
0x004364f0 31 FUN_004364f0
0x00436b20 28 FUN_00436b20
0x00436b40 138 FUN_00436b40
0x00436bd0 268 FUN_00436bd0
0x00436ce0 61 FUN_00436ce0
0x00436d20 124 FUN_00436d20
0x00436da0 63 FUN_00436da0
0x00436e20 11 FUN_00436e20
0x00437b20 12 FUN_00437b20
0x004389f0 365 FUN_004389f0
0x00438b60 87 FUN_00438b60
0x00438c20 56 FUN_00438c20
0x00438c60 63 FUN_00438c60
0x0043a0b0 129 FUN_0043a0b0
0x0043a140 611 FUN_0043a140
0x0043a570 47 FUN_0043a570
0x0043a5a0 196 FUN_0043a5a0
0x0043a670 47 FUN_0043a670
0x0043a6a0 212 FUN_0043a6a0
0x0043a7c0 74 FUN_0043a7c0

## Task (time box ~1.5 h)
1. Append each to re/claims.txt as `0xADDR unv-b5` first.
2. For each: read decompile + disassembly, give it a real name, write clean commented C into new src/game/misc_unv_b5.c. Since there is no replay
   check, be strict: calling convention from the disassembly (ret N, register args), exact store widths and signedness, x87 order,
   every global address checked twice. Skip and list non-entries (splits, case bodies) and anything under 5 bytes.
3. HOOK lines go into src/game/hooks_misc3.inc **commented out**, exactly like:
   `/* HOOK(0xADDR, Name, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (<reason/path>) */`
   so tools/progress.py counts them as unverified (check the summary moves them from todo to unverified; if progress.py does not
   recognise the format, look at how existing UNVERIFIED lines are written and match them).
4. Build on the droplet (rsync, touch, cmake, ninja). It must compile and link. As a regression sanity check, run
   `tools/act/verify.sh all arcade-stage1 menus` (your hooks are off, so it must stay identical; it proves nothing about your
   functions, only that the build is sane).
5. Finish: remove claims, append names to re/symbols/names.csv, tools/progress.py, gotchas as one-liners in docs/decomp-act.md §4.
Report <= 150 words: written / skipped (why), anything you are unsure about. Don't commit. Leave no background watchers running.
