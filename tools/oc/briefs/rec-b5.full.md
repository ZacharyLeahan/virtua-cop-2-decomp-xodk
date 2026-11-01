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

You are batch agent `rec-b5`. Your workspace on the droplet is /work/rec (Xvfb :92).

Read: docs/recordings.md (especially the freeplay-beginner-full section written by rec-b4), tools/m1/drive2.py and tools/m1/record2.sh.

## Situation
freeplay-beginner-full (100,726 ticks) clears Beginner and Medium and reaches Expert. It then stalls on an unshootable `alwaysOn` actor (state 0x39, kind 0x18, shootable 0).

Boss, stage clear, results, ranking and name entry are reportedly gated on all four course bits (`0x4dcdaf & 0xf`). Verify that claim by reading the code: the game-mode docs are in docs/decomp-sys.md §5, and src/game/mode_arcade.c has the mode-7 handlers. VC2 has 3 courses, so find out what the 4th bit is: perhaps a final/boss course or ending sequence that unlocks after the three.

## Task
1. **Diagnose the Expert stall from memory.** Replay freeplay-beginner-full near its end, or record a shorter Expert-only run if course select allows starting at Expert. The cause could be:
   - a stage object that must be shot (glass, barrels, a door);
   - an enemy hidden behind something;
   - a target outside the bot's |y|<100 filter.
   Use the enemy pool (enm.h; 10 slots × 0x5d0 at 0x52bbe0), stage objects (act.h; 25 × 0x858 at 0x4dd160) and the wave list at 0x52b330.
2. Fix the bot. Record a new run that clears all courses and reaches the ending, results, ranking and name entry: `freeplay-all`. The bot should enter a name.
3. Verify determinism: an original-vs-original replay must be identical for both state and draw. Copy the recording to /work/m1/recordings/freeplay-all/ and document it in docs/recordings.md, including the new modes and sub-states it reaches.

## Constraints
- Files you own: tools/m1/drive2.py, tools/m1/record2.sh, docs/recordings.md.
- Don't touch /work/lane-* or /work/cov.
- Hard time box: 80 minutes. Report what you have at the end of it.

## Report (at most 120 words)
