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


## M5 context (batch 2)
Goal of M5 (PLAN.md §5): the game builds and runs without PPJ2DD.EXE's code on Linux via SDL (native i386 first; M6 = WASM).
State: read docs/port.md (port-core batch 1) and docs/port-platform.md (port-plat batch 1) first: `vc2port` builds (cmake -DVC2_PORT=ON, build-port/)
and runs headless: data image mapped at the original VAs from the user's PPJ2DD.EXE, `jmp re_X` stubs at all 1570 original entries, imports bound to
src/port/imports_*.c, WinMain/WM_CREATE in src/port/core_main.c, gameMode 2 -> 6 over 1100+ frames. Pixels, input and sound are NOT verified yet.
Ground rules:
- The hook build (vc2re.dll, mingw) must stay bit-identical: port-only code goes behind `#ifdef VC2_PORT` or in src/port/. If you edit any shared
  src/game or src/harness file, say so in the report (the coordinator re-verifies on 14 recordings); keep such edits minimal.
- Game data is never committed or published (no screenshots/dumps in the repo). The game install on the droplets is /work/game/VCOP2. Screenshots for
  the coordinator go in your droplet work dir only.
- Port builds/runs only on the droplets, never on pro. Headless = Xvfb on your own display; SDL_AUDIODRIVER=dummy unless testing sound to a wav.
- The coordinator is running a 14-recording Wine verification in /work/lane-act, /work/lane-rec (vc2-re-3) and /work/lane-act, /work/lane-sys
  (vc2-re-4) for about the first hour: don't run Wine in those lanes until their v7.log has a RESULT line per recording (you may read the finished
  baselines in <lane>/base/<rec>/ read-only, copy them, never modify them).

## Wave rules (2 agents run in parallel)
- port-replay: vc2-re-3 (root@203.0.113.12), work dir /work/port-core (already has the port build), Xvfb :96.
- port-wnd: vc2-re-4 (root@203.0.113.11), work dir /work/port-plat (set up a port build there), Xvfb :97.
- File ownership: port-replay owns src/port/core_harness.c, new src/port/core_replay.c|h, cmake/port.cmake, tools/gen_port_*.py, src/generated/port_*;
  it may add at most a few call-site lines in src/port/core_main.c (mark them `/* port-replay */`). port-wnd owns src/port/core_main.c (rest),
  src/port/imports_*.c, src/port/plat_*.c|h, docs/port-platform.md. Both may append to docs/port.md (own section each).
- Leave no background watchers running. Time box about 2.5 h. Do not commit. Report in at most 250 words.

## Task (agent `port-replay`): prove the port behaves exactly like the original, by replay
The hook build proves C == original by replaying .vc2i input recordings and comparing per-tick state hashes + draw-call hashes against a no-hooks
Wine baseline (src/harness/input.c, statehash.c, drawhash.c, tools/replay_diff.py; baselines <lane>/base/<rec>/hashes.bin + draw data). Bring that to the port:
1. Add a replay mode to vc2port (env VC2_INPUT=<file.vc2i>, VC2_HASHOUT=<dir>): feed the recorded input exactly where the harness feeds it, step the game
   at the harness's fixed tick (no wall clock), compute the same state hash (and draw hash, if the draw stream is reachable via the HGL slots) per tick,
   and write the same hashes.bin format so tools/replay_diff.py compares port vs Wine baseline directly. Reuse the harness sources where possible
   (compile them into the port under VC2_PORT, or factor the pure parts) rather than duplicating them.
2. Differences you will hit, by design: heap addresses (harness arena vs calloc: consider mapping the arena at the same fixed base the harness uses),
   PG_STG DLL load addresses (Wine placement; docs/decomp-sys.md mentions baselines depend on it), the Wine/registry/ini state, the timer. Make the
   port deterministic and match these where the hash depends on them, or document precisely what the hash covers that cannot match.
3. Goal: arcade-stage1 (recordings are in /work/lane-act/recordings/) replays in vc2port with the state hash identical to the Wine baseline for as many
   ticks as possible; report the first divergent tick and its cause for each recording you try (then arcade-stage2/3, freeplay-beginner, menus).
   Add tools/port/verify_port.sh (build-port + replay + replay_diff for a list of recordings). Document in docs/port.md (section "Port replay").
