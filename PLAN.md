# Virtua Cop 2 (PC, 1997): status and roadmap

The project started on 2026-10-31 as a functional decompilation of the PC game, aimed at a native port and a
browser port that run faster and smoother than the original. All three exist now. This file has the current
status, what is left, and the background the work was planned from.

## Status (2026-11-29)

| # | Milestone | State |
|---|---|---|
| M0 | Environment: data extracted, Ghidra import, game boots under Wine | done |
| M1 | Harness: injected DLL replaces functions; input record/replay plus per-tick state and draw hashes | done (`docs/harness.md`) |
| M2 | Renderer boundary: our own GL renderer plug-in runs the original exe | done (`docs/renderer.md`) |
| M3 | Asset loaders in C | done |
| M4 | Core game in C, replay identical to the original | done: all 1,589 functions in C. 1,430 (90%) are verified by replay. 159 are written from the disassembly and marked UNVERIFIED because no recording reaches them |
| M5 | Standalone native build | mostly done: Linux i386 SDL2 + OpenGL build that plays the game, identical to the original on the test recordings. It still loads the data sections of the user's `PPJ2DD.EXE` and keeps some x86 assembly (below) |
| M6 | WebAssembly build | done: https://awkto.github.io/virtua-cop-2-decomp/, built by `.github/workflows/pages.yml`. Players load their own install folder |
| M7 | Smooth rendering above 30 fps | done for the web build: in-between pictures blended at the display rate. The game logic stays at its native 30 ticks per second (`docs/port.md`, "m7-interp") |

How correctness is proven: every C function was swapped into the running original game, and replaying
recorded inputs had to give identical per-tick game state and an identical stream of draw calls. The ports are
checked the same way against the original running under Wine (`docs/port.md`). The recordings are listed in
`docs/recordings.md`. They aren't in the repo, because they're made with the game.

## What's left

1. **Exe data image.** The ports copy the non-code sections of the user's `PPJ2DD.EXE` (`.data`, `.rdata`,
   `.rsrc`) to the addresses the original used. The C still reaches game data through absolute addresses
   (`MEM()/GF()/M32()` in `src/generated/symbols.h`), and 1,466 `CALL(..., 0x4xxxxx, ...)` sites dispatch through a
   table keyed by original addresses (`docs/asm-debt.md` section 3). The next step is named globals and structs
   in place of addresses, and direct calls in place of the address table. That is what a 64-bit or non-x86
   native build needs. The initial data itself should keep coming from the player's own exe: shipping it
   would mean shipping game data.
2. **Assembly in the x86 builds.** The x86 builds still have naked-asm functions: entry stubs that read stack
   slots left by the original's frames, exact-depth wrappers and x87 precision cases. The web build already
   uses C for all of them. Making the native build use that C (and dropping the asm) is tracked in
   `docs/asm-debt.md`.
3. **UNVERIFIED functions.** 159 functions are never reached by any recording. New recordings would cover them,
   for example a closed-loop shooting bot for second-stage object states, the Proving Ground end card,
   two-player play and versus mode. `docs/coverage-gaps.md` groups the unreached code by how a recording could reach it.
4. **Two-player web HUD.** The Modern HUD assumes player 2's sprites match player 1's. No two-player
   recording has checked this yet.
5. **DirectPlay versus mode** is not ported. It could come back later over WebRTC.

## Background

### The game

`VirtuaSquad2.bin/.cue` is the US PC CD of *Virtua Squad 2* (the North American name for Virtua Cop 2),
published by SEGASOFT. It has one data track plus 35 Red Book audio tracks holding the music.

| File (VCOP2/PROJECT) | Size | Role |
|---|---|---|
| `PPJ2DD.EXE` | 992 KB (.text 302 KB, .data 511 KB) | The whole game: logic, camera, enemy AI, software T&L, input (DInput), sound (DSound), CD audio (WINMM) |
| `HGL_D3D.DLL` / `HGL_DD.DLL` | 111 / 54 KB | Renderer plug-ins (D3D5 HAL or DirectDraw). Two exports: `hFunc` (fills a function-slot table) and `hGetDLLName` |
| `DDGL.DLL` | 338 KB | Sega's software rasteriser, used by the HGL plug-ins |
| `PG_STG1..3.DLL` | 0.5–1 MB | Stage data in a DLL (export `GetPGDLLInfo`) |
| `DPCTRL.DLL` | 40 KB | DirectPlay versus mode |

Data in `VCOP2/BIN`: `P_*` models, `T_*` textures, `L_*` palettes, `MOT*` motions, `SCENE*` stage scripts,
`CAMMOV*` camera rails. Sound effects are `VCOP2/SE/*.WVP` and `SONG*.MDS`. The game was built with MSVC
4.x/5.0, has no debug info, renders at 640×480 and projects geometry itself, so the renderer gets
screen-space quads. The exact files this was made from are listed by SHA-1 in `hashes.txt`.

### Related projects

| Project | What it offers |
|---|---|
| [jevarg/re-virtua-cop-2](https://github.com/jevarg/re-virtua-cop-2) | The same PC build: a Ghidra project, ImHex patterns, a wiki on the P_/T_/L_ formats and a three.js asset explorer. It has no licence; this project refers to its format documentation only |
| [NeuralF/Rea-Virtua-Cop-2-VR](https://github.com/NeuralF/Rea-Virtua-Cop-2-VR) (MIT) | A drop-in `HGL_*.DLL` proxy. It documents the renderer slot table and the projection (credited in `NOTICE`) |
| [sp00nznet/virtuacop](https://github.com/sp00nznet/virtuacop) (MIT) | Static recompilation of the arcade Virtua Cop 1 (Model 2) |
| [vr4all-standalone/vcop2-vr](https://github.com/vr4all-standalone/vcop2-vr) | Arcade VC2 on a patched MAME core |

### Approach

The decompilation is functional, not byte-matching. Matching would have meant running MSVC 4.x/5.0 and comparing
every function's machine code. Instead each function is proven by differential testing, in the style of
isledecomp, re3 and OpenRCT2:

1. Ghidra import of the exe and DLLs, with the C runtime identified and set aside.
2. A hook DLL (`src/harness`) injected into the original game under Wine. It replaces each original
   function with the C version through a jump patch, so old and new code run side by side.
3. Recorded inputs replayed with original and replaced functions must give identical per-tick state (the
   `.data` region and the game heap) and identical draw calls.
4. Win32 and DirectX code is reimplemented, not decompiled. The ports provide it through a platform layer
   (`src/port`): SDL2 natively and Emscripten/WebGL2 in the browser.
