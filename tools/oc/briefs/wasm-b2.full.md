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


## Port context (batch 4)
PLAN.md §5: M5 = native Linux SDL build (now working), M6 = Emscripten/WASM build playable in a browser with the mouse as gun.
Read docs/port.md and docs/port-platform.md first. State: `vc2port` (cmake -DVC2_PORT=ON, gcc -m32) boots and plays title -> arcade stage 1
(scripted input: VC2_AUTOPLAY, screenshots VC2_SHOT_DIR), and its replay mode matches the Wine original's per-tick state hash on 11 recordings
(tools/port/verify_port.sh; port_exclude.txt). Native mechanisms that cannot exist in WASM: the PE data image is mmap'ed MAP_FIXED at 0x400000,
`jmp re_X` machine-code stubs are planted at the 1570 original entries (so exe function-pointer tables and the naked asm's `call 0x4xxxxx` reach our C),
~60 naked-asm functions (docs/asm-debt.md), a mini PE loader that runs PG_STG*.DLL's GetPGDLLInfo natively.
Ground rules:
- The hook build (vc2re.dll, mingw) must stay bit-identical: port-only code behind `#ifdef VC2_PORT` (or a new VC2_WASM) or in src/port/. List every
  shared src/game / src/harness file you edit in the report (coordinator re-verifies). The native port must keep working: re-run
  `tools/port/verify_port.sh arcade-stage1` (state identical) after your changes if you touched anything it compiles.
- Game data is never committed or published (no data, screenshots, audio, soundfonts in the repo). Install on droplets: /work/game/VCOP2.
- Builds/runs only on the droplets, never on pro. The coordinator is running Wine verification in /work/lane-* on both droplets for about the
  next hour and a port check in /work/snapchk on vc2-re-3 (Xvfb :96): don't touch those dirs or that display.

Since batch 3: port-audio added music (TinySoundFont / ripped CD tracks), PAUSE/WAIT bitmaps, FPS overlay, windowed 640x480 default; port-wasm made
an Emscripten build (cmake/port_wasm.cmake, src/port/core_wasm.c, tools/port/run_wasm_chrome.sh) that runs in headless Chrome up to the SEGA logo; 21
naked-asm functions are still stubs returning 0 under VC2_WASM (list in docs/port.md "WASM").

## Wave rules (2 agents run in parallel)
- wasm-b2: vc2-re-3 (root@203.0.113.12), work dir /work/port-wasm, Xvfb :98.
- port-fix: vc2-re-4 (root@203.0.113.11), work dir /work/port-plat, Xvfb :97 (Wine baselines for port replay: make your own with
  tools/port/wine_baseline.sh using a PRIVATE prefix/M1_ROOT under /work/port-plat, never /work/lane-*).
- The coordinator is running Wine verification in /work/lane-* on both droplets and a port check in /work/snapchk (:96) for about the next hour.
  Don't touch those dirs or displays, and never kill PPJ2DD.EXE processes you didn't start.
- File ownership: wasm-b2 owns src/port/core_wasm*.c|inc, wasm_*.js|html|h, cmake/port_wasm.cmake, tools/port/*wasm*, and VC2_WASM #ifdef
  edits in src/game. port-fix owns src/port/core_replay.c, core_extra.c, plat_*.c|h, imports_*.c, audio_*.c, tools/port/verify_port.sh,
  wine_baseline.sh, port_exclude.txt. Shared (small edits only, mark them with your label): src/port/core.c, core_main.c, port.h. Both may append to
  docs/port.md (own section). Need more from the other's files? Stub locally and list it in the report.
- Leave no background watchers running. Time box about 2.5 h. Do not commit. Report in at most 250 words.

## Task (agent `wasm-b2`): make the WASM build playable
1. Replace the 21 remaining VC2_WASM naked-asm stubs with real C (docs/asm-debt.md classes; old C under #if 0 in the same files often exists).
   For each, sanity-check the C against the native build: the native port (gcc -m32) can compile the same C under a temporary define and replay
   arcade-stage1 via tools/port/verify_port.sh (state identical is the bar for code that also runs natively; stale-stack residue may differ and is
   excluded by port_exclude.txt).
2. In headless Chrome (tools/port/run_wasm_chrome.sh) drive title -> mode select -> arcade stage 1 with the existing VC2_AUTOPLAY script mechanism
   (plat_autoplay.c; make it reachable in the browser build, e.g. a URL param or a file in the uploaded folder), take canvas screenshots into
   /work/port-wasm/shots (droplet only), and report what renders/plays.
3. Performance: measure ms per tick for game logic and render in Chrome. `long double` is a 128-bit soft float in wasm: under VC2_WASM consider
   mapping the long-double paths to double (a typedef/macro), and check the cost of -sEMULATE_FUNCTION_POINTER_CASTS; target 30 ticks/s with headroom.
4. Ideally: a wasm replay mode (same as native VC2_INPUT/VC2_HASHOUT) so tools/replay_diff.py can compare the browser build to the Wine baseline;
   report the first divergent tick. Document in docs/port.md "WASM".
