# Virtua Cop 2 (PC, 1997) decomp → WASM port: plan & research

Status: **research / planning**, started 2026-10-31.

## 1. What we have

`VirtuaSquad2.bin/.cue` is the US PC CD of *Virtua Squad 2* (the North American name for Virtua Cop 2).
Publisher SEGASOFT, mastered by "SEEDY LOUNGE". It has 1 data track plus 35 Red Book audio tracks,
which hold the music.

| File (VCOP2/PROJECT) | Size | Role |
|---|---|---|
| `PPJ2DD.EXE` | 992 KB (.text 302 KB, .data 511 KB) | **The whole game**: logic, camera, enemy AI, software T&L, input (DInput), sound (DSound), CD audio (WINMM) |
| `HGL_D3D.DLL` / `HGL_DD.DLL` | 111 / 54 KB | Renderer plug-ins (D3D5 HAL or DirectDraw). Two exports: `hFunc` (fills a function-slot table) and `hGetDLLName` |
| `DDGL.DLL` | 338 KB | Sega's software rasteriser, used by the HGL plug-ins |
| `PG_STG1..3.DLL` | 0.5–1 MB | Stage data in a DLL (.text is only 10 KB; export `GetPGDLLInfo`) |
| `DPCTRL.DLL` | 40 KB | DirectPlay versus mode |
| `WINCPUID.DLL` | Intel CPU-ID helper |

Data in `VCOP2/BIN`: `P_*` models, `T_*` textures, `L_*` palettes, `MOT*` motions, `SCENE*` stage scripts,
`CAMMOV*` camera rails. Sound effects are `VCOP2/SE/*.WVP` and `SONG*.MDS`.

Toolchain clues:
- MSVC C runtime strings (R60xx errors). There is no Rich header, so the linker predates VC6: likely **MSVC 4.x/5.0**.
- No PDB or debug info. There are a few debug strings (`%2d FPS  Main %4dms`, `FrameSkip`).
- Build dates: EXE 1997-10-30, HGL_D3D 1997-10-31.
- Native resolution is 640×480. The game projects geometry itself, so the renderer gets already-transformed
  screen-space quads.

SHA1 `PPJ2DD.EXE` = `7ace55e8b269c97c8b61b8ffa6c58187b890b94a`. Other hashes are in `hashes.txt`.

## 2. Existing work (don't redo it)

| Project | What it gives us |
|---|---|
| [jevarg/re-virtua-cop-2](https://github.com/jevarg/re-virtua-cop-2) | **Same PC build.** Ghidra project (`vc2.gpr`), ImHex patterns for exe/models/palettes, wiki on the P_/T_/L_ formats, TypeScript/three.js asset explorer ([live](https://jevarg.github.io/re-virtua-cop-2/)). On and off; last push 2026-05. **No licence file**, so we can read it and ask the author, but not copy code until they add one. |
| [NeuralF/Rea-Virtua-Cop-2-VR](https://github.com/NeuralF/Rea-Virtua-Cop-2-VR) (MIT) | A ~9k-line drop-in `HGL_*.DLL` proxy. It maps the **renderer slot table** (init=0, flush=9, texture upload=10, quad=11, sprite=12, light=14), recovers the projection (fov 60, `w` = depth + priority layer) and handles input injection. This is the best map of the game↔renderer boundary. |
| [sp00nznet/virtuacop](https://github.com/sp00nznet/virtuacop) (MIT) | Static recompilation of the *arcade* VC1 (Model 2, i960 → C) plus `model2recomp`. It's a different target, but a fallback route to VC2 *arcade*. |
| [vr4all-standalone/vcop2-vr](https://github.com/vr4all-standalone/vcop2-vr) | Arcade VC2 on a patched MAME core. Not a decomp. |
| celsowm/vf2-decomp, daytona-arcade-recomp | Model 2 decomp/recomp methods, for reference. |

There is **no existing decomp of VC2's game code**, and that is the gap this project fills.

## 3. Strategy

Goal: readable C that runs natively and in WASM, at a framerate above the original's.
A **byte-matching** decomp is not required for that. Matching would mean finding and running MSVC 4.x/5.0
and checking every function against the original. That buys accuracy proof but slows everything down.

**Recommended: a functionally equivalent decomp, checked by differential testing (the isledecomp/re3/OpenRCT2 style)**

1. **Ghidra baseline.** Import PPJ2DD.EXE plus all DLLs. Pull in jevarg's labels where useful (after asking the author).
   Apply MSVC 4/5 CRT signatures (FID) to strip the runtime. Expect roughly 1.5–2.5k functions in the 302 KB of .text.
2. **Hook harness (Wine/Windows, i686).** `vc2re.dll` is injected into the original EXE. Each decompiled C function
   replaces the original through a JMP patch at its address. The game keeps running with a mix of old and
   new code, so each function is tested in place. Build with `i686-w64-mingw32-gcc` or clang-cl.
3. **Deterministic test oracle.** Record inputs (mouse, buttons, RNG seed) and dump game state each tick
   (the .data region). Replaying with original vs. replaced functions must give identical state.
   This replaces byte matching as the correctness proof.
4. **Decomp order.** Main loop/timing → file I/O and asset loaders (formats already partly documented) →
   camera/CAMMOV rails → SCENE scripting → enemies/collision/hit-test → HUD/2D → sound/CD audio.
   Win32/DirectX code is reimplemented rather than decompiled.
5. **Platform layer.** Once the EXE no longer calls the original code, link it standalone against a thin
   platform API: SDL2/SDL3 for window, input and audio, a renderer that implements the HGL slot interface
   in GL/WebGPU, and VFS file loading.
6. **WASM.** Build with Emscripten against WebGL2 and SDL audio, ship assets as a preloaded pack the user
   provides (we never distribute game data), and fake CD audio by playing user-ripped tracks as OGG.
   This needs 32-bit-pointer-clean structs (WASM32 already is) and no inline asm.

## 4. Framerate plan

- The game runs a fixed logic tick, probably 30 Hz with optional frame skip; arcade VC2 ran at 57.5 Hz.
  **Measure this first** from the main loop and timer (`timeGetTime`, WINMM).
- Step 1: unlock rendering from the tick in the hook harness, with logic still at its native rate.
- Step 2: **interpolate** camera and object transforms between ticks. This only works once the software
  T&L is in our C code, so we can transform at render time instead of drawing the game's pre-projected quads.
- Step 3, optional: run logic at 60 Hz with time-scaled constants. This is risky for timing-sensitive
  scripts, so do it only after step 2.
- Also feasible: widescreen/hi-res (projection constants are known from the VR mod) and perspective-correct
  filtering in the new renderer.

## 5. Milestones

| # | Milestone | Done when |
|---|---|---|
| M0 | Environment | Repo, extracted data, Ghidra headless import of all modules, function list. Game boots under Wine. |
| M1 | Harness | Injected DLL replaces one trivial function; input record/replay plus state-hash diff works |
| M2 | Renderer boundary | Our own HGL plug-in (GL) runs the original EXE, including at hi-res and uncapped present |
| M3 | Asset & loader code | All BIN loaders decomped; assets readable by our C code |
| M4 | Core game | Main loop, camera, scenes, enemies decomped; replay diff stays clean through stage 1 |
| M5 | Standalone native | Builds without PPJ2DD.EXE on Linux via SDL |
| M6 | WASM | Emscripten build, playable in browser with mouse as gun |
| M7 | Framerate | Interpolated 60/120/144 fps rendering |

## 6. Open questions / risks

- Legal: the decomp source may be public; game data and audio never are. Users supply their own disc.
- jevarg's repo has no licence. Contact the author before reusing their Ghidra DB, or redo the work independently.
- Self-modifying code or timing quirks in the EXE: unknown.
- DirectPlay versus mode: drop it, or redo it later over WebRTC.
- MSVC 4/5 codegen in Ghidra is generally clean, which suits a functional decomp.
