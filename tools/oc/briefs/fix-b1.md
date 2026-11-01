You are batch agent `fix-b1`. Your workspace on the droplet is /work/lane-sys (Xvfb :94).

## Situation
git HEAD on `main` fails the full verification. Every hook of every lane is enabled; this is the harness's own `VC2RE_HOOKS=all`, which includes hooks_misc.inc via the #include in hooks.inc.
Reproduce with `SKIP_BROKEN=1 tools/m1/m1.sh <rundir> <recording>` from a clean `git archive HEAD` copy on the droplet. Logs of the failing runs: /work/m1/runs/h2-<recording>.log.

1. **arcade-stage2:** the replay with all hooks STOPS EARLY at tick 2142 (crash or exit). The draw stream and state are identical up to then.
2. **freeplay-beginner:** first divergence at tick 11076, in page .data 0x4e0000 (`g_stageObjs+0x2ea0`, i.e. stage-object slot data). Everything diverges from tick 11352.

arcade-stage1 and arcade-stage3 are identical.

Likely cause: `tools/act/verify.sh all` builds its hook list with awk and **does not follow `#include`**. Hooks in src/game/hooks_misc.inc (misc-b1's 16 functions in src/game/misc_410.c) were never verified together with the rest, in particular the 11 hooks ver-b1 just enabled.

## Task
1. Fix tools/act/verify.sh (and tools/sys/verify.sh if it shares the bug) so that `all` is exactly what the harness's HOOKS=all enables: every HOOK line in hooks.inc and every hooks_*.inc, skipping `//` lines, `#if 0` blocks and HOOK_TEST.
2. Bisect each failure down to the culprit hook(s). Halve the hook list each time, using `VC2RE_MAXTICKS` to stop just past the failing tick and save time. Check whether it's a single hook or an interacting pair (as with the earlier pair 0x41c2a0 + 0x422e90, now parked).
3. For each culprit, either:
   - fix it, if the cause is clear within about 15 minutes (read the disassembly vs the C; typical causes are listed in the gotchas); or
   - park it by turning the HOOK line into a `//` comment plus `UNVERIFIED: <recording> t<tick> <region>, <suspected cause>`.
4. Re-run the full set on all 4 recordings (arcade-stage1/2/3, freeplay-beginner). Done means all 4 identical. Then run tools/progress.py.

## Constraints
- Files you may edit: tools/act/verify.sh, tools/sys/verify.sh, any hooks_*.inc (park lines only), and the C files of the culprits (fixes only).
- Concurrent batches:
  - `misc-b2` is adding src/game/misc_418.c (or misc_b2.c) and new lines at the end of hooks_misc.inc, in /work/lane-r3d. Don't touch its file or lines. If its in-progress lines get in your way, test from `git archive HEAD`.
  - `rec-b5` works in /work/rec.
- Time box: 70 minutes.

## Report (at most 150 words)
- The culprits and what you did with each.
- Final 4-recording results.
- The verify.sh fix.
