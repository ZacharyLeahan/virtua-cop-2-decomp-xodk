## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet named in your task section (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

Read only what you need:
- docs/harness.md §2: the recipe for adding a replacement.
- docs/batch-agent.md: per-batch steps and context hygiene.
- The gotchas sections of docs/decomp-act.md (§3 and §4), docs/decomp-sys.md (§6) and docs/decomp-r3d.md (§4).
These gotchas are hard-won. The key ones:
- **Calling convention:** check it in the disassembly, not in Ghidra's guess.
- **Floating point:** keep the original x87 operation order. Use the precision pragma, and VF() for values the original stores and then reloads rounded. `__ftol` truncates via a 64-bit fistp.
- **Stale stack:** some originals read uninitialised stack slots. Use the naked-entry pattern to pass those values through.
- **Compiler flags:** -mpreferred-stack-boundary=2 and -fno-optimize-sibling-calls for game-logic files.
- **Baselines:** delete cached baselines after every rebuild.

Decompiled reference code is in extract/ghidra/decomp/ppj2dd.c on pro. It is huge: extract single functions with awk/grep by address, never cat it.
Names: append to re/symbols/names.csv (address,kind,name,comment,module), never rewrite it. Then run tools/progress.py.

## Context hygiene (cost matters)
- Never print whole large files or logs: redirect output to files and grep/tail them.
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/<your label>/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

- The droplet is new (vc2-re-3) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
  `i686-w64-mingw32-objdump -d -M intel --start-address=0xA --stop-address=0xB /work/game/VCOP2/PROJECT/PPJ2DD.EXE` for disassembly.
- Addresses that are not 16-byte aligned may be mid-function entries or jump-table case bodies (see the 0x437b2c note in misc_b7.c). Check before hooking; skip them if they are not real function entries.


## Wave rules (2 agents run in parallel)
- asm2c-b3: vc2-re-3 (root@203.0.113.12), lane /work/lane-act :93 — owns misc_b33.c, misc_fix3.c, misc_b51.c, misc_b43.c, math.c, misc_b25.c, misc_b35.c.
- asm-inv-b1 (you): vc2-re-4 (root@203.0.113.11), lane /work/lane-act, Xvfb :93, rsync into /work/lane-act/repo/ only (never the lane root).
  Kill a stuck game with `pkill -x PPJ2DD.EXE` (never `pkill -f` inside ssh). Never `wineserver -k` without your own WINEPREFIX.
- Leave no background watchers running when you finish. Time box about 2 h. Do not commit. Report in at most 250 words.

## Task (agent `asm-inv-b1`): inventory the asm debt for the portable (SDL/WASM) build, then fix the easy class
Context: every function is in C now, but src/game/*.c still holds roughly 64 `__attribute__((naked))` functions and ~30 other inline-asm sites
(grep for `naked`, `__asm__`, `asm volatile`; ignore anything under #if 0). The port target (PLAN.md M5+) is portable C with no inline asm.
Part 1 (main deliverable): write docs/asm-debt.md: one row per asm site (file:line, function/address, what the asm does), classified as:
  (a) call thunk to an ORIGINAL exe address (CALLA etc.) that could call our re_ C function directly / via a function pointer table,
  (b) naked-entry stub that reads a dead/stale stack slot or return address and passes it to a C body (name the slot and the consumer),
  (c) x87 precision/order trick (LUT interp, fsqrt, fpatan, fistp, 80-bit intermediates),
  (d) whole verbatim port (asm2c-b3 is working those: just list them),
  (e) other (data blobs, etc.).
  Then propose a portable strategy per class, e.g. a PORT build macro where class (b) becomes an explicit "residue" variable the caller sets
  (a global mirroring the stack slot), class (c) becomes C with the operation order preserved, class (a) becomes direct calls when building
  without the exe. Keep the hook build bit-identical; the port build only has to compile and behave the same.
Part 2 (if time remains): convert class (a) sites in files NOT owned by asm2c-b3 to plain C calls where the hook build stays identical
(bar: `tools/act/verify.sh all` 6 standard recordings + `verify.sh all proving-ground-f2 proving-ground-f3 menus menu8 padhud rec7-a rec7-b rec7-d`,
identical, `hooks (N)` = 1340; rm -rf <lane>/base after every rebuild). Skip any site where C diverges; note it in asm-debt.md.
