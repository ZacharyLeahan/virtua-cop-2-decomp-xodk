You are batch agent `misc-b5` in lane MISC (coverage-driven batches).

## Task
Decompile these 20 functions into a new file src/game/misc_b5.c and put their hook lines in src/game/hooks_misc2.inc. Every one of them runs during at least one recording, per re/coverage.csv: each cell there is the FIRST tick the function ran, and an empty cell means it never ran.
0x00429a00 0x00429900 0x00428fd0 0x00428650 0x004298b0 0x00429b20 0x00429b70 0x00429080 0x00429930 0x00428870 0x00429ac0 0x00428f60 0x00429bc0 0x00429e60 0x00428bf0 0x00428a40 0x004286a0 0x00429a20 0x004288b0 0x00429c30

Before starting, append each one to re/claims.txt as `0xADDR misc-b5`.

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

Another batch, `misc-b4`, runs at the same time in /work/lane-act and edits src/game/hooks_misc.inc and its own misc_*.c. Don't touch those files or that workspace, and never pkill by pattern; kill only PIDs you started. Time box: 75 minutes.

## Report (at most 150 words)
Verified, parked and failed functions (with reasons), and new gotchas.
