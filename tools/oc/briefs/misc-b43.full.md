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


You are batch agent `misc-b43` in lane MISC (proving-ground coverage batches). Your droplet workspace is /work/lane-rec
(Xvfb :95; its own prefix and repo copy already exist; rsync the pro working tree into /work/lane-rec/repo/).
Other agents work in parallel in /work/lane-act and /work/lane-sys: never touch those, and never run `wineserver -k`
without your own WINEPREFIX. Another agent edits src/game/misc_fix3.c, misc_b42.c, hooks_misc2.inc, hooks_misc.inc,
hooks_act.inc, act_obj.c, misc_b25.c: don't edit those. If the working tree fails to link because of that agent's
in-progress files, tell the coordinator in your report rather than editing them; you may temporarily comment their lines
out in your droplet copy only.

## Task
Decompile these functions into a new file src/game/misc_b43.c and put their HOOK lines in src/game/hooks_misc3.inc
(already included by hooks.inc). They run only in the new `proving-ground` recording (game modes 0xb/0xc, Proving
Ground; see the route in docs/coverage-gaps.md). Format: address, size, Ghidra name, first tick in proving-ground.
0x00401000 193 FUN_00401000 883
0x004010d0 367 FUN_004010d0 1033
0x00401240 246 FUN_00401240 883
0x00401340 101 FUN_00401340 1033
0x004013b0 56 FUN_004013b0 1158
0x004013f0 34 FUN_004013f0 1033
0x00401420 195 FUN_00401420 1033
0x004014f0 322 FUN_004014f0 1033
0x00409500 324 FUN_00409500 1158
0x0040a8c0 158 Tex_UploadFromMemory 852
0x004110b0 275 FUN_004110b0 399
0x00411310 33 FUN_00411310 401
0x00416a40 365 FUN_00416a40 853
0x00416bb0 115 FUN_00416bb0 853
0x00417a20 48 FUN_00417a20 1033
0x00417a50 794 FUN_00417a50 1033
0x00417d70 52 FUN_00417d70 1033
0x0041bfd0 11 FUN_0041bfd0 853
0x0041e230 179 FUN_0041e230 403
Before starting, append each one to re/claims.txt as `0xADDR misc-b43`.

Steps:
1. For each function: read its decompile and its disassembly, give it a real name, write clean C with comments, add a
   HOOK line. Match the original's stack frame depth and x87 stack usage. Read the gotchas at the end of
   docs/batch-agent.md and docs/decomp-act.md §4 (stale-stack reads, return-address slots, tail jumps, store widths,
   float literals). Functions under 5 bytes or not real entries: skip them.
2. Build in /work/lane-rec/repo (after rsync: `touch src/harness/*.c src/game/*.c && cmake -S . -B build` then ninja),
   `rm -rf /work/lane-rec/base` after every rebuild, and verify with
   `M1_ROOT=/work/lane-rec M1_DISPLAY=:95 tools/act/verify.sh all arcade-stage1 arcade-stage2 arcade-stage3 freeplay-beginner freeplay-all proving-ground`.
   The bar is all **6** recordings identical with every hook on. Iterate with `proving-ground` alone first.
   If proving-ground diverges even with your hooks disabled (an older hook only it exercises), bisect it with
   tools/bisect_hooks.sh and report the culprit; do not fix files owned by the other agent.
3. Bisect divergences with tools/bisect_hooks.sh (KEEP and MATCH). Fix, or comment out the HOOK with a one-line
   `UNVERIFIED:` reason inside a /* */ comment.
4. Finish: remove your claims, append names to re/symbols/names.csv, run tools/progress.py, add gotchas as one-liners at
   the end of docs/decomp-act.md §4. Report in at most 150 words. Time box about 1.5 h.
