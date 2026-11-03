## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.13 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

You are batch agent `misc-b15` in lane MISC (coverage-driven batches).

## Task
Decompile these 20 functions into a new file src/game/misc_b15.c and put their hook lines in src/game/hooks_misc2.inc. Every one of them runs during at least one recording, per re/coverage.csv: each cell there is the FIRST tick the function ran, and an empty cell means it never ran.
0x00440010 0x00440060 0x00440080 0x00440090 0x00440100 0x004401d0 0x004401f0 0x00440240 0x00440320 0x00440420 0x00440430 0x004409c0 0x004409e0 0x00440a20 0x00440a40 0x00440bd0 0x00440c40 0x00440c90 0x00440cd0 0x00440d50 

Before starting, append each one to re/claims.txt as `0xADDR misc-b15`.

Steps:
1. For each function:
   - read its decompile and its disassembly (Ghidra headless; see docs/decomp-r3d.md §4 and re/ghidra_scripts/DecompOne.java and Dis.java);
   - give it a real name;
   - write clean C with comments;
   - add a HOOK line.
   Match the original's stack frame depth and its x87 stack usage. Read the gotchas at the end of docs/batch-agent.md and in docs/decomp-sys.md §6: stale-stack reads, stack-frame depth, word/byte store widths. Functions under 5 bytes can't be hooked; skip them.
2. Build on the droplet in your workspace /work/lane-sys, then run `M1_ROOT=/work/lane-sys M1_DISPLAY=:94 tools/act/verify.sh all`. That runs the 5-recording bar: arcade-stage1/2/3, freeplay-beginner and freeplay-all, about 25 minutes. Run `rm -rf /work/lane-sys/base` after every rebuild. HEAD with every hook on is identical on all 5. During iteration, you may pass only the recordings that reach your functions, but the final run must be all 5.
3. Bisect any divergence with tools/bisect_hooks.sh (KEEP and MATCH). Fix it, or comment out the HOOK line with a one-line `UNVERIFIED:` reason inside a /* */ comment.
4. Finish up:
   - remove your claims;
   - append the names to re/symbols/names.csv;
   - run tools/progress.py;
   - add any new gotchas as one-liners at the end of docs/decomp-act.md §4.

Another batch, `misc-b14`, runs at the same time in /work/lane-act and edits src/game/hooks_misc.inc and its own misc_*.c. Don't touch those files or that workspace, and never pkill by pattern; kill only PIDs you started. Time box: 75 minutes.

## Report (at most 150 words)
Verified, parked and failed functions (with reasons), and new gotchas.
