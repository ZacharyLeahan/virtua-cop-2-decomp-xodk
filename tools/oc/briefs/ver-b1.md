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
