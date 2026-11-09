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

## Task (agent `port-fix`): tighten the native port's replay proof
1. Windowed default vs replay: port-audio's windowed 640x480 default flips one byte at 0x52b88c, so port replay only matches with VC2_FULLSCREEN=1.
   Make the game-visible state independent of how the window is presented (the game should always see the ini's mode; presentation is plat-only),
   so verify_port.sh matches with default settings.
2. Window-message injection in port replay: menus and rec7-d need <rec>/wmcmd.txt (see src/harness/wmcmd.c) and pokes.txt (src/harness/poke.c);
   support both in the port's replay mode (reuse the harness code), then run all 14 recordings through tools/port/verify_port.sh (recording list in
   docs/PAUSE-STATE.md) and report state/draw per recording.
3. Draw determinism: R3d_NearClipSubdivide reads stale stack (r3d_model.c); in the port the residue comes from the port's own HGL and even differs
   between two port runs. Make the port deterministic run-to-run (two runs of freeplay-all give identical draw.bin), and if possible equal to Wine's
   at the known ticks (arcade-stage1 t432, freeplay-all t902), e.g. by reproducing the value the Wine run sees there. Explain what you find.
4. Shrink port_exclude.txt where possible: for each excluded range, say whether it is truly environment (handles, pointers) or something the port
   could reproduce; reproduce the cheap ones. Document in docs/port.md "Port replay".
