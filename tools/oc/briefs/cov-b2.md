You are batch agent `cov-b2` in the Virtua Cop 2 PC decompilation project. The repo is /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light). Heavy work runs on the DigitalOcean droplet root@203.0.113.13 over ssh.

Context-hygiene rules (they matter for cost):
- Never cat whole large files.
- Redirect build, Wine and log output to files, then grep or tail them.
- Stay in scope.

Read first: docs/harness.md (architecture, vc2re.ini options, how a replay runs; tools/m1/launch.sh and env.sh), and tools/progress.py.

## Goal
Finish the function-level coverage map of the ORIGINAL game. Decomp batches will use it to pick functions that the recordings execute.

## State
A previous agent started this and was stopped before testing it. Its uncommitted code is in the working tree:
- src/harness/coverage.c (new);
- changes in src/harness/main.c, src/harness/vc2re.h and CMakeLists.txt.

Design:
- Opt-in COVERAGE mode. At startup, read a list of function entry addresses and write int3 (0xCC) at each.
- A vectored exception handler logs address, first tick and the game mode, restores the byte, backs EIP up by 1 and continues. Each breakpoint is one-shot.
- Flush the hit list at exit.
- Nothing writes game memory, so the state hash must equal a normal original-only replay.

Review and finish that code.

## Tasks
1. Build it on the droplet. Use workspace /work/cov: it may already exist with a Wine prefix; otherwise copy /work/m1/prefix. Use Xvfb display :91.
2. Generate the address list from re/progress.csv: every function whose status is not done.
3. Prove it is harmless. On arcade-stage1, a normal original replay and a COVERAGE replay must give an identical state hash and draw stream; compare them with tools/replay_diff.py.
4. Run coverage on every recording in /work/m1/recordings/ that has an input file: arcade-stage1/2/3 and freeplay-beginner, at least.
5. Write re/coverage.csv: address, name, then one column per recording holding the first tick, or empty.
6. Extend tools/progress.py:
   - add a `covered` column (1 if any recording hits the function);
   - make `next` prefer covered functions;
   - add a `--covered-only` flag.
7. Add a short section "Coverage mode" to docs/harness.md.

## Rules
- Don't touch /work/lane-* or /work/rec. Another agent is recording in /work/rec on display :92.
- Don't run Wine or builds on pro; editing files on pro and rsyncing to the droplet is fine.
- Don't git commit or push.
- Don't create or destroy droplets.
- Time box: 60 minutes.

## Report (at most 150 words)
- Harmlessness result.
- Per-recording hit counts.
- How many not-done functions are covered by any recording, and how many bytes they total.
- Problems.
