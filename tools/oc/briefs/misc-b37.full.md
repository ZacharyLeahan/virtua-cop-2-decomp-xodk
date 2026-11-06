## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.14 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

- The droplet is new (vc2-re-2) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
  `i686-w64-mingw32-objdump -d -M intel --start-address=0xA --stop-address=0xB /work/game/VCOP2/PROJECT/PPJ2DD.EXE` for disassembly.
- Addresses that are not 16-byte aligned may be mid-function entries or jump-table case bodies (see the 0x437b2c note in misc_b7.c). Check before hooking; skip them if they are not real function entries.

You are batch agent `misc-b37` in lane MISC (coverage-driven batches).

## Task
Decompile these functions into a new file src/game/misc_b37.c and put their hook lines in src/game/hooks_misc.inc. Every one of them runs during at least one recording, per re/coverage.csv: each cell there is the FIRST tick the function ran (0 = during startup), and an empty cell means it never ran.
0x0042ec60 0x0042ed40 0x0042ed60 0x004316f0 0x00431ee0 0x00431f70 0x00436f10 0x00436fa0 0x00440df0 0x00440e20 0x00440fa0 0x004466d0 0x00446750 0x00446890 0x004468f0 0x004469f0 0x00446a60 0x00446b60 0x00446be0 0x00446e40 0x004476a0 

Before starting, append each one to re/claims.txt as `0xADDR misc-b37`.

Steps:
1. For each function:
   - read its decompile and its disassembly (see the header above);
   - give it a real name;
   - write clean C with comments;
   - add a HOOK line.
   Match the original's stack frame depth and its x87 stack usage. Read the gotchas at the end of docs/batch-agent.md and in docs/decomp-act.md §4: stale-stack reads, stack-frame depth, return-address slots, tail jumps, word/byte store widths, float literals. Functions under 5 bytes can't be hooked; skip them.
2. Build on the droplet in your workspace /work/lane-act, then run `M1_ROOT=/work/lane-act M1_DISPLAY=:93 tools/act/verify.sh all`. That runs the 5-recording bar: arcade-stage1/2/3, freeplay-beginner and freeplay-all, about 25 minutes. Run `rm -rf /work/lane-act/base` after every rebuild. HEAD with every hook on is identical on all 5. During iteration, you may pass only the recordings that reach your functions, but the final run must be all 5. After rsync: `touch src/harness/*.c src/game/*.c && cmake -S . -B build` before ninja (stale-build trap).
3. Bisect any divergence with tools/bisect_hooks.sh (KEEP and MATCH). Fix it, or comment out the HOOK line with a one-line `UNVERIFIED:` reason inside a /* */ comment.
4. Finish up:
   - remove your claims;
   - append the names to re/symbols/names.csv;
   - run tools/progress.py;
   - add any new gotchas as one-liners at the end of docs/decomp-act.md §4.

Another batch, `misc-b42`, runs at the same time in /work/lane-sys and edits the other hooks_misc*.inc and its own misc_*.c. Don't touch those files or that workspace, and **never pkill/killall by pattern; kill only PIDs you started**. Time box: 75 minutes.

## Report (at most 150 words)
Verified, parked and failed functions (with reasons), and new gotchas.
- The working tree on pro also holds the other batch's in-progress files. When you rsync, add `--exclude misc_b42.c`, and in the droplet copy strip the other batch's lines from its hooks file (`sed -i '/misc_b42/d'` only if they are tagged; otherwise restore that hooks file from `git show HEAD:src/game/<file>`).
- **Sync target is `$M1_ROOT/repo/`, never `$M1_ROOT/`** (rsync --delete into the lane root wipes the Wine prefix, recordings and baselines).
- Prefer clean C. Use a verbatim naked-asm port only for a function that reads stale stack/return-address slots and diverges as C, and say in your report which ones are asm.
