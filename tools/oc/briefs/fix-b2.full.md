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

You are batch agent `fix-b2`. Your workspace on the droplet is /work/lane-sys (Xvfb :94). It already holds a built copy of the repo at /work/lane-sys/repo and the recordings.

## Problem
Read docs/KNOWN-ISSUES.md first; it describes the problem exactly. In short:
- With all 322 hooks enabled, arcade-stage1/2/3 are identical.
- freeplay-beginner keeps an identical game state, but its draw stream diverges at tick 10951 (4 extra draw calls).
- freeplay-beginner runs with FREE PLAY settings (its own vcop2.ini: `[GameSetting] Continue=10`, `1PLife=9`).
- The coupled culprits are the SYS mode handlers **Mode_Demo, Demo_State1, Arc_Continue and Arc_BgLoadInit** (src/game/mode_dispatch.c and src/game/mode_arcade.c; hooks in hooks_sys.inc). Subsets of them give extra draw calls at t949 (attract demo), t3187 and t10951 (continue screen).

The C versions are probably missing branches that only matter with free play or credit settings, e.g. drawing "FREE PLAY" instead of credits, skipping the credit countdown, or a continue-screen variant. These handlers were only ever verified with arcade settings.

## Task
1. For each of the 4 functions, compare the C with the original disassembly branch by branch. Pay particular attention to reads of config or credit globals: g_cfg*, credits, free-play and continue settings (the [GameSetting] keys loaded by Config_LoadIni). Fix the missing or wrong branches.
2. Check with `tools/bisect_hooks.sh`:
   - `KEEP=/work/lane-sys/keep_modes.txt MATCH=...` targets one divergence;
   - giving it a hooklist file runs one specific subset;
   - read the comments in the script.
   The goal is the full set identical on all 4 recordings: `M1_ROOT=/work/lane-sys M1_DISPLAY=:94 tools/act/verify.sh all`, after `rm -rf /work/lane-sys/base` whenever you rebuild.
3. If some function can't be fixed in the time box, say exactly which branch is wrong.
4. When fixed, update docs/KNOWN-ISSUES.md: mark the issue resolved and say what the bug was. Add a one-line gotcha to docs/decomp-sys.md §6.

## Constraints
- Files you may edit: src/game/mode_dispatch.c, src/game/mode_arcade.c, src/game/hooks_sys.inc, docs/KNOWN-ISSUES.md, docs/decomp-sys.md.
- Another batch, `misc-b3`, adds src/game/misc_b3.c and lines to hooks_misc.inc and uses /work/lane-act. Don't touch those.
- Build: `cd /work/lane-sys/repo && ninja -C build && M1_ROOT=/work/lane-sys tools/m1/deploy.sh` after rsyncing your edited files.
- Time box: 75 minutes.

## Report (at most 150 words)
- The bugs found and fixed.
- Final 4-recording results.
