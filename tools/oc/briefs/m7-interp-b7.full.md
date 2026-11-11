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


## Context (batch 7)
Read docs/port.md first (Port replay, port-fix, WASM, wasm-render, wasm-replay, Web builds, web-opt, wasm-exact). State at HEAD:
- Hook build: 14 recordings identical (1340 hooks).
- Native port (`-DVC2_PORT=ON`, gcc -m32, SDL2): replays identical to Wine.
- WASM build (emsdk 3.1.74, -O2 default): replays 15 of 16 recordings state- and draw-identical to Wine. The exception is rec7-b, state at t1841.
Web builds are live: GitHub Pages (auto from main) and two private hosts.

Droplets (both provisioned):
- Game install: /work/game/VCOP2/{PROJECT,BIN,SE}.
- Recordings: /work/recordings/<rec>/.
- emsdk: /work/emsdk.
- gcc-multilib and libsdl2-dev:i386, plus Xvfb.
- vc2-re-5 also has Wine lanes /work/lane-act (:93) and /work/lane-sys (:94).
- Wine port-format baselines: /work/lane-act/runs/pb-<rec>. Near-clip residue: /work/wx/nc/<rec>/nc_residue.txt.
- Example verify run: `REPO=... BUILD=... BASES=/work/lane-act/runs NCRES=/work/wx/nc M1_ROOT=/work/lane-act tools/port/verify_wasm.sh <recs>`. verify_port.sh works the same way for native.

Ground rules:
- The hook build (vc2re.dll) must stay bit-identical. Port-only code goes behind #ifdef VC2_PORT/VC2_WASM or in src/port/. List every shared src/game file you edit.
- The default native port and the WASM build must keep replaying identical where they are identical now.
- Game data is never committed or published.
- Builds and runs happen only on the droplets, never on pro. Sync the live tree from pro with `rsync -a --exclude extract --exclude 'build*' --exclude .git`, then touch the synced sources.

## Wave rules (2 agents run in parallel)
- Machines:
  - m7-interp: vc2-re-6 (root@203.0.113.15), no Wine. Work dirs under /work/m7, Xvfb :97.
  - wasm-stale: vc2-re-5 (root@203.0.113.16). Work dirs under /work/ws; Wine lanes and baselines are there. Don't delete /work/lane-act/runs/pb-* or /work/wx/nc.
- File ownership:
  - m7-interp: src/port/plat_sdl.c, plat.h, the HGL/render backends in src/port (hgl_*, gl_*), core_main.c, core_wasm*.c, wasm_shell.html, cmake/port*.cmake.
  - wasm-stale: VC2_WASM/VC2_PORTC/VC2_PORTNC #ifdef edits in src/game, core_replay.c, tools/port/verify_*.sh, nc_residue.py, port_exclude.txt, new stale-stack tools.
  - Shared (minimal, marked with your label): src/port/core.c, port.h.
  - Each agent appends its own section to docs/port.md.
- Leave no background processes running. Time box about 3 h. Don't commit. Report in at most 250 words.

## Task (agent `m7-interp`): M7, smooth 60/120/144 fps rendering in the native and WASM port
The game logic runs at a fixed tick rate. On a 120/144 Hz monitor, or whenever the display rate isn't a multiple of the tick rate, the picture should stay smooth.
1. Find out how the port paces ticks and presents frames today, natively (plat_sdl, core_main) and in the browser (emscripten main loop, rAF). Also find the game's tick rate. Write it down.
2. Design and implement interpolated presentation, port-only. Simulation stays at the fixed tick rate. The renderer presents at the display rate, blending the last two ticks' output with alpha = time since the last tick / tick length.
   - The game projects in software and submits screen-space polygons through HGL, so the likely approach is to record each tick's draw list in the port's HGL backend. Then, where consecutive draw lists line up (same sequence of texture/state/vertex counts, per primitive or per run), draw the lerped vertex positions; where they don't line up, show the newest list unchanged.
   - If you find a cleaner hook (for example the camera or object matrices before projection), say so and justify it.
   - Avoid artefacts: no lerp across a cut or teleport (bound the screen-space delta), and no lerp for 2D/HUD layers if that looks wrong.
3. Controls: off/on via env `VC2_INTERP` and a toggle on the play page, saved like the other settings. Default to on only if it looks right.
   - Native: vsync, presenting at the display rate.
   - WASM: requestAnimationFrame at the display rate, while ticks keep the fixed timestep with an accumulator.
4. Proof:
   - Replay, headless and VC2_HASHOUT paths must be byte-identical with interpolation compiled in. Interpolation must never touch game state or the hashed draw stream. Show this with a native and wasm differential on at least menus, arcade-stage1 and proving-ground (HEAD build vs your build, hash outputs identical).
   - Show it working visually: on Xvfb, take native screenshots at fractional alpha, or capture headless Chrome frames, side by side with interpolation off and on.
   - Measure the frame-time cost.
5. Document it in docs/port.md, section "m7-interp".
