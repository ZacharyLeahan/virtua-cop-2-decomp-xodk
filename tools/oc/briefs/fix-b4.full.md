## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.11 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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

- The droplet is new (vc2-re-4) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
  `i686-w64-mingw32-objdump -d -M intel --start-address=0xA --stop-address=0xB /work/game/VCOP2/PROJECT/PPJ2DD.EXE` for disassembly.
- Addresses that are not 16-byte aligned may be mid-function entries or jump-table case bodies (see the 0x437b2c note in misc_b7.c). Check before hooking; skip them if they are not real function entries.


You are agent `fix-b4` (C rewrites). Your droplet is vc2-re-4 (root@203.0.113.11, yours alone); workspace /work/lane-act
(Xvfb :93; prefix and repo copy exist; rsync the pro working tree into /work/lane-act/repo/). Agent misc-b47 works in
parallel on src/game/misc_b47.c and its lines in hooks_misc3.inc: don't touch those; exclude misc_b47.c and its HOOK lines
from your droplet copy if they break your build.

## Task (time box about 1.5 h)
misc-b45 ported 19 functions in src/game/misc_b45.c as machine-generated verbatim naked-asm (generator extract/tmp/b45/gen.py).
They are verified, but the end target is a portable C/WASM build, so asm is debt. Rewrite each one as clean, commented C
(with the existing `Pk_*` names, improving names where the code makes the purpose clear; keep names unique across src/game/*.c).
- Keep each asm version under `#if 0` beside its C version until the C is verified, then delete the asm (the generator can
  regenerate it). If a C version diverges and you cannot fix it, keep the asm active and the C under `#if 0` with a one-line
  reason (stale stack read / return-address residue / x87 depth, as found by bisect).
- Gotchas: docs/decomp-act.md §4 (stale-stack reads, tail jumps, return-address slots, store widths, float literals) and the
  end of docs/batch-agent.md. Tail jumps can be plain calls if the target's args are the same; check callee prologues.
- Verify: `rm -rf /work/lane-act/base` after each rebuild; `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all`
  (no recording args = all 6 incl. proving-ground; iterate with `proving-ground` alone first). Bar: identical on all 6, plain `all`.
- Finish: update names in re/symbols/names.csv only by appending, run tools/progress.py, gotchas as one-liners at the end of
  docs/decomp-act.md §4. Report in at most 150 words: count C vs still-asm, and why for each asm.

**Step 0 (important):** misc-b45's HOOK lines had spaces before the comma, so `verify.sh all` silently skipped them: the asm
versions were NEVER actually verified. The coordinator fixed the lines and the regex in tools/act/verify.sh and
tools/bisect_hooks.sh. First build and run `verify.sh all proving-ground` with the asm versions as they are now, and bisect
any divergence among the 19 b45 hooks (KEEP = all others) before rewriting. Check the `hooks (N)` count in the verify log
(it should include the b45 names).
