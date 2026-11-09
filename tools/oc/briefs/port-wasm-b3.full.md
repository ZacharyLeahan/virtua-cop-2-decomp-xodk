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


## Port context (batch 3)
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

## Wave rules (2 agents run in parallel)
- port-wasm: vc2-re-3 (root@203.0.113.12), work dir /work/port-wasm (new; copy from /work/port-core if handy), Xvfb :98.
- port-audio: vc2-re-4 (root@203.0.113.11), work dir /work/port-plat, Xvfb :97.
- File ownership: port-wasm owns src/port/core*.c|h, src/port/port.h, cmake/port*.cmake, CMakeLists.txt port section, tools/gen_port_*.py,
  src/generated/port_*, src/port/imports_pe.c, and #ifdef edits in src/game. port-audio owns src/port/imports_user.c, imports_dsound.c,
  plat_sdl.c, plat_*.h, new src/port/audio_*.c|h, src/port/third_party/ (vendored single-header libs with their licence text), docs/port-platform.md.
  Both may append their own section to docs/port.md. Need something in the other's files? Stub locally and list it in the report.
- Leave no background watchers running. Time box about 2.5 h. Do not commit. Report in at most 250 words.

## Task (agent `port-wasm`): first Emscripten build (M6 groundwork)
1. Install emsdk on vc2-re-3 (/work/emsdk, a pinned recent version). Add a `-DVC2_WASM=ON` configuration (cmake/port_wasm.cmake, emcmake) that
   compiles the same sources as vc2port with -DVC2_PORT -DVC2_WASM, SDL2 via -sUSE_SDL=2, GL via -sFULL_ES3/-sMIN_WEBGL_VERSION=2 (check what
   src/render/rgl.c needs; note GLSL/GL calls that WebGL2 lacks), -sALLOW_MEMORY_GROWTH or a fixed size, and --global-base / stack placement so
   that linear memory 0x400000..0x830000 is free for the exe data image.
2. Replace the native-only mechanisms under VC2_WASM:
   - data image: copy the PE sections into linear memory at their VAs (no mmap); the game files come from a preloaded/virtual FS dir
     (--preload-file is NOT allowed in the repo build output that gets published; for now mount a local dir via NODEFS for node testing, and plan an
     upload-your-own-files flow for the browser in docs).
   - jmp stubs: exe function-pointer values (VAs) must be translated at every indirect call site: route `CALL()` on runtime pointers and any
     function-pointer table use through port_resolve(va) -> C function pointer (a generated switch/table). List the sites that do indirect calls via
     exe data (vtables in exe data, task/state tables).
   - naked asm: give each naked function a portable C body under VC2_WASM following docs/asm-debt.md (class b: residue as explicit value/constant;
     class c: C with the same op order; class d: the C under #if 0 or closest C). It only has to compile and behave sensibly.
   - PG_STG*.DLL: port GetPGDLLInfo (tiny: it fills a 0x88-byte PgStgInfo; see docs/decomp-sys.md §2.7) to C reading the DLL's data section directly.
3. Goal: the wasm build compiles and links; run it under node (or headless Chrome via a local http server on the droplet if node lacks GL) as far
   as it gets with the game dir mounted; report where it stops. Document the build in docs/port.md ("WASM").
