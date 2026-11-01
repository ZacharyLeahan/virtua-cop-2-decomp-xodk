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

You are batch agent `ver-b1`.

## Task
The coverage map (re/coverage.csv; the `covered` column in re/progress.csv) shows that 13 functions currently parked as UNVERIFIED (hook lines disabled in hooks_*.inc) are executed by some recording, mostly the long freeplay-beginner recording. Verify them.

1. Add the recording freeplay-beginner (32,522 ticks, /work/m1/recordings/freeplay-beginner; it carries its own vcop2.ini, see docs/recordings.md) to the standard verification set. Make `tools/act/verify.sh` default to arcade-stage1 arcade-stage2 arcade-stage3 freeplay-beginner, then check that a baseline-vs-baseline (original vs original) run on it is identical.
2. Enable the hooks for these covered-but-unverified functions:
   0x40c7d0 0x40c830 (hooks_sys.inc); 0x415230 0x4154d0 0x415620 0x4156b0 0x415cd0 0x42b290 0x42fa30 (hooks_act.inc); 0x445680 0x445ab0 (hooks_r3d.inc).
   Skip 0x41c070, which is known to diverge from stack residue (see decomp-act.md), and Snd_LoadWvp, which needs DirectSound.
3. Run `tools/act/verify.sh all` on all 4 recordings. For any function that diverges:
   - bisect;
   - try to fix it if the cause is clear in under 10 minutes;
   - otherwise put it back in UNVERIFIED with a one-line note on the tick, region and suspected cause.
4. Update docs/batch-agent.md and docs/harness.md so the verification bar is the 4 recordings.

Workspace: /work/lane-sys on the droplet (Xvfb :94); copy tools/act/verify.sh into place there. Files you own: hooks_sys.inc, hooks_act.inc, hooks_r3d.inc (only the lines for these functions), tools/act/verify.sh, docs/batch-agent.md, docs/harness.md. Another batch, `misc-b1`, is concurrently writing src/game/misc_*.c and src/game/hooks_misc.inc and uses /work/lane-act; don't touch those. Time box: 60 minutes.

## Report (at most 120 words)
Which functions are now verified, which were re-parked (and why), and the freeplay-beginner baseline determinism result.
