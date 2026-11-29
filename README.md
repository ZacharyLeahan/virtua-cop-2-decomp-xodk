# Virtua Cop 2 (PC, 1997) decompilation and port

A functional decompilation of the 1997 Windows version of *Virtua Cop 2* (sold in North America as
*Virtua Squad 2*), with a native Linux port and a WebAssembly port that runs in the browser.

**Play in the browser:** https://awkto.github.io/virtua-cop-2-decomp/ (you need your own copy of the game, see below).

## No game data here

This repository contains no game data: no executable, no models, textures, sounds, music or stage files,
and none are published with the web build. To play you need your own legally obtained copy of the PC game.
The port reads the files from your install at run time, including the data sections of your own
`PPJ2DD.EXE`. In the browser they are read locally and never uploaded.

Virtua Cop 2 is © SEGA. This is an unofficial fan project, not affiliated with or endorsed by SEGA.
The code in this repository is under the MIT licence (see `LICENSE`; third-party credits are in `NOTICE`).

## What it is

The game's code (`PPJ2DD.EXE`, about 1,600 functions) has been rewritten as C in `src/game`. It is a
functional decompilation, not a byte-matching one: each function was checked by replacing the original
inside the running game and replaying recorded inputs, and the per-tick game state and the stream of draw
calls had to stay identical to the original's.

Status:

- Every function exists in C. About 90% are verified by replay. The rest are never reached by any
  recording we have; they were written from the disassembly and are marked UNVERIFIED.
- The native port (Linux, 32-bit x86, SDL2 + OpenGL) and the WebAssembly port play the game with sound and
  music. On the test recordings both match the original running under Wine.
- A little hand-written x86 assembly is left in the x86 builds; the web build uses C for those parts
  (`docs/asm-debt.md`).

The exact game version this was made from is listed by SHA-1 in `hashes.txt`. Other releases will
probably not work.

## Playing in the browser

1. Open https://awkto.github.io/virtua-cop-2-decomp/.
2. Click **Choose folder** and pick the folder of your install, the one that contains `PROJECT`, `BIN`
   and `SE`. The page can keep the files in your browser's storage for the next visit.
3. The mouse is the gun: left click shoots, right click reloads. F11 toggles fullscreen.

For music, add a `MUSIC` folder with the CD audio tracks ripped from your own disc (`track02.ogg`,
`track03.ogg`, …) and any General MIDI soundfont (`.sf2`). `tools/rip_audio.py` helps with the ripping.

The page shows the game as it shipped: its own gun sight and HUD. The bar under the picture has two
optional extras. **Smooth motion** draws in-between pictures at your display's refresh rate (the game
itself runs at 30 ticks per second). **HUD: Modern** uses your mouse pointer as the crosshair and draws a
slimmer HUD.

## Building

Native port (Linux; it is a 32-bit program):

    sudo dpkg --add-architecture i386 && sudo apt update
    sudo apt install gcc-multilib cmake ninja-build libsdl2-dev:i386 libgl-dev:i386
    cmake -G Ninja -S . -B build-port -DVC2_PORT=ON
    ninja -C build-port
    build-port/vc2port /path/to/VCOP2          # the folder that has PROJECT/ BIN/ SE/

WebAssembly port (Emscripten 3.1.74, the version the Pages workflow uses):

    emcmake cmake -G Ninja -S . -B build-wasm -DVC2_WASM=ON
    ninja -C build-wasm
    # serve build-wasm/ (index.html, vc2port.js, vc2port.wasm) with any static web server

The default CMake target is the hook DLL used for verification. It is built with MinGW
(`cmake/toolchain-i686-mingw.cmake`) and injected into the original game under Wine; see `docs/harness.md`.

## Where things are

| Path | What |
|---|---|
| `src/game` | the decompiled game code |
| `src/port` | the native and web port: platform layer, Win32 stand-ins, page shell |
| `src/render`, `src/hgl_gl` | the OpenGL renderer and the renderer plug-in for the original game |
| `src/harness`, `src/proxy` | the hook DLL: function replacement, input record/replay, state and draw hashes |
| `re` | symbol names, progress tables, Ghidra scripts |
| `tools` | build, replay and verification scripts |

Docs worth starting with:

- `docs/port.md`: the native and web ports, how they were proven against the original, web page settings
- `docs/harness.md`: the hook harness and how a function gets replaced and verified
- `docs/recordings.md`: the input recordings used as tests (the recordings themselves are not in the repo)
- `docs/renderer.md`, `docs/re-notes.md`: the renderer plug-in interface and reverse-engineering notes
- `docs/decomp-r3d.md`, `docs/decomp-sys.md`, `docs/decomp-act.md`: notes per area of the game code
- `docs/KNOWN-ISSUES.md`, `docs/coverage-gaps.md`: what is not verified yet
- `PLAN.md`: the original plan and a survey of related projects

The docs are working notes written while the project was under way. They mention build machines and
paths (`/work/...`, "the droplet") from that setup; adjust them to your own.

## Credits

See `NOTICE`. The renderer plug-in interface was first documented by
[NeuralF/Rea-Virtua-Cop-2-VR](https://github.com/NeuralF/Rea-Virtua-Cop-2-VR), and
[jevarg/re-virtua-cop-2](https://github.com/jevarg/re-virtua-cop-2) documents the asset formats.
