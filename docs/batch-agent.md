# Batch agent brief (bulk decomp)

Each batch is a **fresh, short agent**: about 10–20 functions in about an hour, then it exits.
State lives in the repo, not in agent memory.

## Read only these (don't read whole docs)
1. `docs/harness.md` §2: the recipe for adding a replacement.
2. The handoff section of your lane doc: `docs/decomp-r3d.md` (status/gotchas) or `docs/decomp-sys.md` §7.
3. Your batch: the function list given in your prompt. It is already in `re/claims.txt` under your label.

## Context hygiene (important: cost grows with context size)
- **Never** cat whole files. `extract/ghidra/decomp/ppj2dd.c` is huge. Pull a single function with
  `awk`/`sed` between its address markers, or use Ghidra `DecompOne.java` on the droplet.
- Redirect build, Wine and diff output to files, then `grep`/`tail -5` them.
- Don't re-read files you have already read. Don't explore beyond your batch.

## Per batch
1. Write each function into the lane's `src/game/*.c` files and add a `HOOK` line to the lane's `hooks_*.inc`.
2. Build and verify on the droplet in your lane workspace (`/work/lane-r3d` or `/work/lane-sys`, which have their
   own scripts: `jobs.sh` / `tools/sys/verify.sh`). The bar is state hash plus draw stream identical on
   arcade-stage1/2/3 **plus freeplay-beginner** (the four recordings `tools/act/verify.sh all` runs by default),
   with **all** enabled hooks on.
3. Functions no recording executes go into the lane's UNVERIFIED block.
4. Remove your lines from `re/claims.txt`, run `tools/progress.py`, append new names to `re/symbols/names.csv`,
   and add new gotchas (one line each) to the lane doc's handoff section.
5. Report in at most 150 words: done / unverified / failed, plus any new gotcha.

## Rules
Don't commit (the coordinator commits). Do heavy work only on the droplet. Don't create or destroy droplets.
Don't edit the other lane's files.
