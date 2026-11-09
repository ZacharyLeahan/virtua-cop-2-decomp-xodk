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


## M5 context
Goal of M5 (PLAN.md §5): the game builds and runs WITHOUT PPJ2DD.EXE's code on Linux via SDL (native 32-bit first; M6 = Emscripten/WASM).
Every function of PPJ2DD.EXE exists in C now (src/game/*.c, entry points `re_<Name>`; names in re/symbols/names.csv). But the C still:
- calls exe code by absolute address: `CALL(R, CC, 0x4xxxxx, ARGS)` (src/generated/symbols.h), 1466 sites / 506 targets;
- reads/writes exe globals by absolute address: MEM()/GF()/M32() (data must live at its original VA);
- uses ~60 naked-asm functions (docs/asm-debt.md has the full inventory and the proposed VC2_PORT strategy: read it first);
- reaches the outside world through the exe's import table (Win32, DirectDraw/D3D, DirectSound, DirectInput, winmm MIDI) and the HGL renderer
  DLL interface (src/render/hgl_abi.h). A backend-agnostic HGL renderer already exists: src/render/render.c + rgl.c (GL), used by src/hgl_gl/hgl_gl.c (Win32/WGL shell).
Ground rules for the port:
- The hook build (vc2re.dll) must stay bit-identical: port-only code goes behind `#ifdef VC2_PORT` or in new files under src/port/. Any edit to a
  shared src/game file must be re-verified with the hook build: `tools/act/verify.sh all` (6 standard) + `verify.sh all proving-ground-f2 proving-ground-f3
  menus menu8 padhud rec7-a rec7-b rec7-d`, identical, `hooks (1340)`; rm -rf <lane>/base after every rebuild.
- Game data is never committed or published. The port reads the user's own game files (and, if needed, the initial .data/.rdata image from the user's
  own PPJ2DD.EXE at runtime) from a directory given on the command line / env. The game install on the droplets is /work/game/VCOP2.
- Native target: Linux i386 (`gcc -m32`, so pointers are 32-bit like the exe and wasm32); install packages you need on YOUR droplet (apt, i386 multiarch).
- Port builds and runs happen on the droplets, never on pro. Headless runs use Xvfb on your own display number.

## Wave rules (2 agents run in parallel)
- port-core: vc2-re-3 (root@203.0.113.12); hook-build re-verification in /work/lane-act (Xvfb :93), port work in /work/port-core/, display :96.
- port-plat: vc2-re-4 (root@203.0.113.11); port work in /work/port-plat/, display :97; lanes /work/lane-act and /work/lane-sys there are free if you
  need a hook-build run (lane-act :93).
- Never rsync into a lane root (rsync into <lane>/repo/ only; the lane root holds the Wine prefix). Kill a stuck game with `pkill -x PPJ2DD.EXE`.
- File ownership: port-core owns CMake changes, src/port/core*.c|h, src/port/port.h, tools/gen_port_*.py, any #ifdef VC2_PORT edits in src/game/ and
  src/generated/. port-plat owns src/port/plat_*.c|h, src/port/imports_*.c, docs/port-platform.md; it may READ src/render/* and reuse it unchanged
  (ask the coordinator in your report if render.c needs changes). Shared interface (port.h): port-core defines it; port-plat consumes these two
  contracts, which port-core must implement exactly:
    typedef struct { uint32_t iat_va; const char *dll, *name; void *fn; } PortImport;   /* exported by port-plat: port_imports[], port_imports_n */
    and port-plat provides `int plat_main(int argc, char **argv)`-style hooks: plat_init(), plat_pump() (window events -> the game's input state),
    plat_present(), plat_ticks_ms(), plat_shutdown(). port-core calls those from its main loop.
  If you need anything else from the other agent, stub it locally and list it in your report instead of editing their files.
- Leave no background watchers running. Time box about 2.5 h. Do not commit. Report in at most 250 words: what builds, what runs, the blocker list.

## Task (agent `port-core`): the VC2_PORT build skeleton
1. CMake: a new target `vc2port` (Linux, gcc -m32, -DVC2_PORT, same per-file flags as the hook build) compiling src/game/*.c + src/render/*.c + src/port/*.c,
   kept separate from the existing mingw targets (a separate build dir / toolchain switch; the mingw build must not change).
2. Memory image: the exe's globals must sit at their original VAs. Map the exe's sections at their VAs (Linux: mmap MAP_FIXED of the 0x400000.. range;
   check nothing else is mapped there with -m32, e.g. link the port with a high -Ttext-segment / -Wl,-Ttext-segment=0x08000000 or 0x10000000) and fill
   .data/.rdata (and zeroed .bss) from the user's PPJ2DD.EXE file at startup (parse PE headers). Do not load or run its .text.
3. Calls: generate src/generated/port_calls.h (tools/gen_port_calls.py from re/symbols/names.csv + hooks*.inc) so that under VC2_PORT the CALL macro
   resolves exe addresses to our `re_` functions at compile time where possible (or via a runtime table port_resolve(va) that aborts with the address
   if unknown, so missing targets are listed, not crashes). Exe-internal CRT routines (__ftol, memcpy, strlen, file I/O etc.) map to libc wrappers.
   Imports (calls through IAT slots) go to port-plat's port_imports[] table (stub a local empty table until theirs lands).
4. Asm: under VC2_PORT, give each naked function a portable C fallback following docs/asm-debt.md (class b: explicit residue value/constant; class c:
   C with the same operation order; class d: the C under #if 0 if it exists, else the closest C). It only has to compile and behave sensibly, not match.
5. main(): init memory image, call plat_init (stubbed), then the game's real entry (WinMain-equivalent in our C), with a frame loop that calls plat_pump/
   plat_present. Goal for this batch: `vc2port` compiles and links (unresolved symbols collected into a list rather than giving up), and runs as far as it
   can headless; record where it stops. Re-verify the hook build only if you touched shared src/game files (bar above).
Write docs/port.md (build instructions, design, open blockers).
