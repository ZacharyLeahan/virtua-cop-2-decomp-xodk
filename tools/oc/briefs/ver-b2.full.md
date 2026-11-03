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

You are batch agent `ver-b2`. Workspace: /work/lane-sys on the droplet (Xvfb :94), with a built repo copy at /work/lane-sys/repo. Sync it to local git HEAD first; HEAD includes the fix-b2 commit.

## Background
fix-b2 just resolved the freeplay-beginner draw divergence (docs/KNOWN-ISSUES.md). Four SYS handlers had different stack-frame depths, so the callees read stale stack slots. They are now naked asm with the original frames. Several hooks were parked as UNVERIFIED while that divergence muddied bisection, or because of stale-stack effects of the same kind. Re-check them.

## Task
1. Candidates: every `//`-commented HOOK line in src/game/hooks_act.inc and src/game/hooks_sys.inc, for example:
   - Obj_Init422d90, Enemy_Hit415840;
   - the pair Obj_State41c2a0 + Obj_State422e90;
   - Obj_Init41c070;
   - Arc_NameEntryTick, Arc_RankInit, Arc_RankTick;
   - Input_PortAttract;
   - the Obj_Init*/Enemy_State* in act_obj.c and act_enemy_states.c.

   Skip the loaders (Mids_*, File_MapWhole, Snd_LoadWvp) and Hud_Box1. Check re/coverage.csv to see which recording reaches each one.
2. Enable them and run `M1_ROOT=/work/lane-sys M1_DISPLAY=:94 tools/act/verify.sh all` on the 4 standard recordings. Then, for functions only freeplay-all reaches (ranking and name entry), also run freeplay-all (76,267 ticks, /work/m1/recordings/freeplay-all, with its own vcop2.ini per docs/recordings.md). First confirm that freeplay-all is identical with the HEAD hook set and no new enables. Delete the cached baselines (`rm -rf /work/lane-sys/base`) after each rebuild.
3. Bisect divergences with tools/bisect_hooks.sh (KEEP and MATCH; see the script header and docs/batch-agent.md).
   - If the cause is a stack-frame mismatch, fix it the same way fix-b2 did: compare the original prologue with the compiled one (`objdump -d` on build output).
   - Prefer a C fix where it works. Use naked asm only when the stale-slot dependency needs it, and leave a comment saying why.
   - Otherwise keep the line parked with a one-line note (tick, region, suspected cause).
4. Report whether freeplay-all should join the standard bar. It should if it's identical with the full set and runs in reasonable time.

Files you own: src/game/hooks_act.inc, src/game/hooks_sys.inc, src/game/act_*.c, src/game/mode_arcade.c, src/game/input_decode.c, and one-liners in docs/decomp-act.md §4 and docs/decomp-sys.md §6. Batch misc-b3 is running in /work/lane-act and owns src/game/misc_b3.c and hooks_misc.inc; don't touch those or that workspace. Never pkill by broad patterns (`pkill -f verify.sh` would kill the other batch); kill only PIDs you started. Time box: 75 minutes.

## Report (at most 150 words)
Which hooks are now verified, which are still parked (with reasons), and the freeplay-all result.
