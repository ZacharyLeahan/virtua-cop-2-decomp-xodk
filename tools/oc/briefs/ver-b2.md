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
