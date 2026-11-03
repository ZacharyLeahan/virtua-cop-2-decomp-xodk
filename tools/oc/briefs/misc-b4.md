You are batch agent `misc-b4` in lane MISC (coverage-driven batches).

## Task
Decompile these 20 functions into a new file src/game/misc_b4.c and put their hook lines in src/game/hooks_misc.inc. Every one of them runs during at least one recording, per re/coverage.csv: each cell there is the FIRST tick the function ran, and an empty cell means it never ran.
0x004103c0 0x00410770 0x00411930 0x00411710 0x00411cc0 0x004111d0 0x004101a0 0x004107c0 0x004107a0 0x004105d0 0x004118c0 0x00410230 0x00410720 0x004112b0 0x00410fa0 0x00411570 0x004107e0 0x00410600 0x00410560 0x004106b0

Before starting, append each one to re/claims.txt as `0xADDR misc-b4`.

Steps:
1. For each function:
   - read its decompile and its disassembly (Ghidra headless; see docs/decomp-r3d.md §4 and re/ghidra_scripts/DecompOne.java and Dis.java);
   - give it a real name;
   - write clean C with comments;
   - add a HOOK line.
   Match the original's stack frame depth and its x87 stack usage. Read the gotchas at the end of docs/batch-agent.md and in docs/decomp-sys.md §6: stale-stack reads, stack-frame depth, word/byte store widths. Functions under 5 bytes can't be hooked; skip them.
2. Build on the droplet in your workspace /work/lane-act, then run `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all`. That runs the 5-recording bar: arcade-stage1/2/3, freeplay-beginner and freeplay-all, about 25 minutes. Run `rm -rf /work/lane-act/base` after every rebuild. HEAD with every hook on is identical on all 5. During iteration, you may pass only the recordings that reach your functions, but the final run must be all 5.
3. Bisect any divergence with tools/bisect_hooks.sh (KEEP and MATCH). Fix it, or comment out the HOOK line with a one-line `UNVERIFIED:` reason inside a /* */ comment.
4. Finish up:
   - remove your claims;
   - append the names to re/symbols/names.csv;
   - run tools/progress.py;
   - add any new gotchas as one-liners at the end of docs/decomp-act.md §4.

Another batch, `misc-b5`, runs at the same time in /work/lane-sys and edits src/game/hooks_misc2.inc and its own misc_*.c. Don't touch those files or that workspace, and never pkill by pattern; kill only PIDs you started. Time box: 75 minutes.

## Report (at most 150 words)
Verified, parked and failed functions (with reasons), and new gotchas.
