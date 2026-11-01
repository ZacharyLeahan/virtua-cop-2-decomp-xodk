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
