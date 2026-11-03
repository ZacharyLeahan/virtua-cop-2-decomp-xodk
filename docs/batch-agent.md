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
   arcade-stage1/2/3 **plus freeplay-beginner and freeplay-all** (the five recordings `tools/act/verify.sh all` runs by default),
   with **all** enabled hooks on.
3. Functions no recording executes go into the lane's UNVERIFIED block.
4. Remove your lines from `re/claims.txt`, run `tools/progress.py`, append new names to `re/symbols/names.csv`,
   and add new gotchas (one line each) to the lane doc's handoff section.
5. Report in at most 150 words: done / unverified / failed, plus any new gotcha.

## Rules
Don't commit (the coordinator commits). Do heavy work only on the droplet. Don't create or destroy droplets.
Don't edit the other lane's files.

## Hard-won gotcha: x87 stack depth
A replacement must not use **more x87 stack registers** than the original, even if it computes the same value.
GCC's `Math_CosLut` kept a copy of `table[i]` (`fld st0` ... `faddp`) and used 2 slots where the original used 1.
A caller deep in an x87 expression already held 7 values, so the FPU stack overflowed and the result was the
indefinite NaN. That showed up only on freeplay-beginner (draw t10951). For small float leaf functions, compare the
emitted asm with the original (`i686-w64-mingw32-objdump -d build/vc2re.dll`). If GCC adds `fld %st(N)` or
`fxch` chains the original doesn't have, write the function as naked asm with the original's sequence
(see `src/game/math.c`).

## Bisecting a divergence
`tools/bisect_hooks.sh RECORDING MAXTICKS` finds a minimal failing hook set.
- `MATCH='DRAW TICK: 10951'` counts only the divergence you are chasing.
- `KEEP=file` always enables some hooks. Use it for stack-layout pairs, such as mode handlers whose replaced
  callees depend on their frame. Disabling one half of a pair causes unrelated earlier divergences.

### Stale builds after rsync
`rsync -a` keeps the local mtimes, so ninja can decide that a changed `hooks.inc` or `*.inc` is older than its object and skip the rebuild of src/harness/hooks.c. The result is `FATAL: HOOKS: unknown replacement '<name>'` and exit(3) at tick 0. A newly added `.c` file also needs `cmake -S . -B build`, because the source glob is configure-time. After syncing, run `touch src/harness/hooks.c` (or use `rsync -rlp` without `-t`) and re-run cmake whenever files were added.

### Float literals under the precision pragma
GCC folds `0.00125f` to an exact long double constant (`fld TBYTE`), but the original loads the rounded float (`fld DWORD`). Write inexact float constants as `static const float k = 0.00125f;`, then check the emitted asm. This was found in misc-b10, where Prj_ScreenToWorld diverged.
