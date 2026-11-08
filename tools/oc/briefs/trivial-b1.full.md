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


You are agent `trivial-b1`, workspace /work/lane-sys on vc2-re-4 (root@203.0.113.11, Xvfb :94). Agents misc-b52 (vc2-re-4
lane-act), misc-b53 and asm2c-b2 (vc2-re-3) run in parallel; they own misc_b52.c, misc_b53.c, misc_b33.c, misc_fix3.c and their
lines in hooks_misc3.inc. You own tools/progress.py, new re/trivial.csv and new src/game/trivial.c.

## Task (time box ~1 h)
re/progress.csv still has ~70 `todo` rows that ARE executed by recordings (list: extract/tmp/left_todo.txt, `addr size name
recording:firsttick`). Almost all are either (a) 1-4 byte stubs (`ret`, `ret N`, `xor eax,eax; ret`) that cannot be hooked
(a hook needs 5 bytes), or (b) Ghidra split points that are not real entries (e.g. 0x40609f inside Config_LoadIni 0x406090,
0x4080dd inside 0x4080d0, 0x42c86c inside 0x42c860, 0x42ce1c inside 0x42ce10, 0x43bb5b inside 0x43bb50).
1. Check every row in left_todo.txt against the disassembly (objdump on the droplet, see header) and callers. Also scan ALL
   remaining `todo` rows (covered or not) of size <= 4 and every name that looks like a split (`caseD_*`, odd addresses right
   after a known function's prologue).
2. Write re/trivial.csv: `address,kind,parent_or_body,note` with kind = `stub` (body given, e.g. `ret` / `xor eax,eax;ret` /
   `ret 4`) or `split` (parent function address that is hooked and covers it) or `case` (jump-table case body of a hooked parent).
3. Make tools/progress.py read re/trivial.csv and give those rows status `done` with file `trivial.csv` (note in the docstring).
   For `stub` rows add a C equivalent to src/game/trivial.c (not hooked; e.g. `void __cdecl re_Stub_401c70(void) {}` with the
   original calling convention, `__stdcall` + arg count for `ret N`), so the port has every function in C. It must compile.
4. Rows that turn out to be real, hookable functions (>= 5 bytes, real entry) stay todo: list them in your report.
5. Run tools/progress.py and report (<=150 words): counts stub/split/case, real ones left, new summary line. No Wine runs needed
   except to confirm the build compiles (ninja on the droplet). Don't commit.
