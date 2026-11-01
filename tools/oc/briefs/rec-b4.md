You are batch agent `rec-b4` in the Virtua Cop 2 PC decompilation project. The repo is /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light). Heavy work runs on the DigitalOcean droplet root@203.0.113.13 over ssh. Your workspace there is /work/rec: Wine prefix, scripts, Xvfb display :92 (start it if it isn't running).

Context-hygiene rules (they matter for cost):
- Never cat whole large files.
- Redirect logs to files, then grep or tail them.
- Stay in scope.

Read first: the freeplay-beginner sections of docs/recordings.md, which describe both stalls and the diagnoses so far. Then tools/m1/drive2.py (the memory-reading bot) and tools/m1/record2.sh.

## Goal
A deterministic recording that clears the whole Beginner course, including:
- the boss;
- stage clear;
- the results screen;
- ideally ranking and name entry.

Free play comes from the per-recording vcop2.ini (Continue=10, 1PLife=9).

## State
1. The first stall (aiming at non-shootable enemies) is fixed: the bot uses Enemy.shootable at +0xb.
2. The second stall is around tick 20000–21000. The X pointer ends up in the bottom-left corner and the game cursor (at 4,4) stops following. Most likely the pointer is pinned at a screen edge, so DirectInput sees no relative motion.

A previous agent added uncommitted pointer re-centring in tools/m1/drive2.py and was stopped before testing it. Review it. The bot should:
- keep the X pointer away from window edges;
- re-centre it when the game cursor hasn't moved for about 60 ticks;
- aim relative to the current cursor.

## Tasks
1. Record Beginner from scratch to the very end. Name it `freeplay-beginner-full`. Have the bot enter a name at name entry.
   - If it stalls, diagnose from game memory, fix the bot, and retry. Useful locations:
     - the enemy pool: 10 slots of 0x5d0 bytes at 0x52bbe0 (src/game/enm.h has the struct);
     - the game mode and sub-state names: docs/decomp-sys.md.
2. Verify that an original-vs-original replay is identical, for both the state hash and the draw stream.
3. List the game modes and sub-states it reaches that the older recordings did not.
4. Copy the recording to /work/m1/recordings/freeplay-beginner-full/ and update docs/recordings.md.
5. If there's time left, do Medium the same way.

## Rules
- Don't touch /work/lane-* or /work/cov. Another agent uses /work/cov on display :91.
- Keep your changes to tools/m1/ and docs/recordings.md.
- Don't git commit or push.
- Don't create or destroy droplets.
- Hard time box: 75 minutes. Report whatever you have when it runs out.

## Report (at most 120 words)
- Recording name and ticks.
- Furthest point reached.
- New modes and sub-states.
- Determinism result.
- Bot changes.
