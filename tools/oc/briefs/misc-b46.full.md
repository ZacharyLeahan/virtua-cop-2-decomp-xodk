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


You are batch agent `misc-b46` in lane MISC (proving-ground coverage batches). Your droplet is vc2-re-4 (root@203.0.113.11, yours alone); workspace /work/lane-act
(Xvfb :93; prefix and repo copy already exist; rsync the pro working tree into /work/lane-act/repo/). Agent misc-b45 works in parallel on src/game/misc_b45.c and also appends to hooks_misc3.inc: only add your own lines there, never rewrite the file. Exclude misc_b45.c and misc-b45's HOOK lines from your droplet copy if they break your build. If the working tree fails to link because of that agent's
in-progress files, tell the coordinator in your report rather than editing them; you may temporarily comment their lines
out in your droplet copy only.

## Task
Decompile these functions into a new file src/game/misc_b46.c and put their HOOK lines in src/game/hooks_misc3.inc
(already included by hooks.inc). They run only in the new `proving-ground` recording (game modes 0xb/0xc, Proving
Ground; see the route in docs/coverage-gaps.md). Format: address, size, Ghidra name, first tick in proving-ground.
0x0042c480 30 FUN_0042c480 1033
0x0042c4d0 71 FUN_0042c4d0 1033
0x0042c520 166 FUN_0042c520 1033
0x0042ce10 12 FUN_0042ce10 5441
0x0042ce1c 209 FUN_0042ce1c 5441
0x0042d370 385 FUN_0042d370 883
0x0042d500 80 FUN_0042d500 883
0x0042d550 442 FUN_0042d550 883
0x0042d710 350 FUN_0042d710 973
0x0042d870 159 FUN_0042d870 883
0x0042d910 128 FUN_0042d910 883
0x0042d990 78 FUN_0042d990 973
0x0042d9e0 43 FUN_0042d9e0 883
0x0042da10 149 FUN_0042da10 883
0x00436510 353 FUN_00436510 5457
0x0043a3c0 94 FUN_0043a3c0 403
0x0043a420 55 FUN_0043a420 403
0x0043a460 265 FUN_0043a460 403
0x0043a780 50 FUN_0043a780 403
Before starting, append each one to re/claims.txt as `0xADDR misc-b46`.

Steps:
1. For each function: read its decompile and its disassembly, give it a real name, write clean C with comments, add a
   HOOK line. Match the original's stack frame depth and x87 stack usage. Read the gotchas at the end of
   docs/batch-agent.md and docs/decomp-act.md §4 (stale-stack reads, return-address slots, tail jumps, store widths,
   float literals). Functions under 5 bytes or not real entries: skip them.
2. Build in /work/lane-act/repo (after rsync: `touch src/harness/*.c src/game/*.c && cmake -S . -B build` then ninja),
   `rm -rf /work/lane-act/base` after every rebuild, and verify with
   `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all arcade-stage1 arcade-stage2 arcade-stage3 freeplay-beginner freeplay-all proving-ground`.
   The bar is all **6** recordings identical with every hook on. Iterate with `proving-ground` alone first.
   If proving-ground diverges even with your hooks disabled (an older hook only it exercises), bisect it with
   tools/bisect_hooks.sh and report the culprit; do not fix files owned by the other agent.
3. Bisect divergences with tools/bisect_hooks.sh (KEEP and MATCH). Fix, or comment out the HOOK with a one-line
   `UNVERIFIED:` reason inside a /* */ comment.
4. Finish: remove your claims, append names to re/symbols/names.csv, run tools/progress.py, add gotchas as one-liners at
   the end of docs/decomp-act.md §4. Report in at most 150 words. Time box about 1.5 h.

Coordinator notes: Math_Atan2 (src/game/math.c) is now a naked port and proving-ground passes with every hook on (1089 hooks),
so the bar is plain `all` on all 6 recordings. If `all` dies at tick 0 it is a name in a hooks_*.inc that the build does not
define (rename in flight, stale build): fix your build, don't work around it with "all,". Function names must be unique across
all src/game/*.c (grep before naming). Don't touch math.c.
