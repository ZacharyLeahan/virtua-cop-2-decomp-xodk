# Native port (VC2_PORT, target `vc2port`)

Status 2026-11-09 (port-core batch 1): `vc2port` builds and links on Linux i386, loads the user's PPJ2DD.EXE data image, boots the
game's own C (Locale/Config/HGL plug-in select/PG_STG load/Game_Init) and runs the fixed-step main loop headless under Xvfb with
SDL's dummy audio: g_gameMode goes 2 -> 6, 1100+ frames, no crash. Output correctness (pixels, input, sound) is not checked yet.

## Build and run
```
dpkg --add-architecture i386; apt install gcc-multilib cmake ninja-build libsdl2-dev:i386 libgl-dev:i386
cmake -G Ninja -S . -B build-port -DVC2_PORT=ON        # separate build dir; the mingw hook build is untouched (option defaults OFF)
ninja -C build-port                                    # unresolved symbols are linker WARNINGS (--warn-unresolved-symbols): grep 'undefined reference'
SDL_AUDIODRIVER=dummy DISPLAY=:96 build-port/vc2port /work/game/VCOP2      # arg or VC2_GAMEDIR = install root (PROJECT/, BIN/, SE/)
```
Env: `VC2_EXE` (exe path, default `<game>/PROJECT/PPJ2DD.EXE`), `VC2_MAXTICKS=n`, `VC2_PORT_MODELOG=1` (g_gameMode every 60 frames), `VC2_PORT_LOG=1` (game re_log).
Game data is only read at runtime from the user's install; nothing is embedded or committed.

## Design
* `cmake/port.cmake` (pulled in by `-DVC2_PORT=ON`): gcc -m32, `-DVC2_PORT`, same per-file flags as the hook build (preferred-stack-boundary=2 for
  mode_/input_decode/task_alloc, plus -fno-optimize-sibling-calls for act_/misc_), compiles src/game + src/render + src/port + generated/port_table.c.
  Link base `-Ttext-segment=0x10000000` keeps 0x400000..0x830000 free for the image. `src/port/compat/windows.h` is a small `<windows.h>` stand-in
  (types, `__cdecl/__stdcall`, MCI structs) for src/game; the Win32 function bodies are port-plat's (src/port/imports_*.c).
* Memory image (`core.c`): mmap MAP_FIXED_NOREPLACE of the PE SizeOfImage at 0x400000; every non-code section is copied from the exe file
  (.data tail beyond raw size stays zero = .bss); .text is NEVER loaded, it is filled with int3. `MEM()/GF()/M32()` therefore work unchanged.
* Calls: `tools/gen_port_calls.py` -> `src/generated/port_calls.h` + `port_table.c` from the `HOOK(...)` lists (active and commented UNVERIFIED) plus
  re/trivial.csv stubs (1570 addresses). Under VC2_PORT `CALL(R,CC,addr,ARGS)` expands to `port_fn(addr)`, an always-inline switch that gcc folds to a
  direct `re_` call for literal addresses and otherwise calls `port_resolve(va)` (aborts naming the address). At start `port_install_stubs()` also
  plants `jmp re_X` at each original entry, so function-pointer tables in the exe data, `call 0x4xxxxx` inside the naked asm and ret-address tricks all
  land in our C with no change. Extras: thunk aliases and CRT natives (`ALIAS`/`NATIVE` in the generator, `core_crt.c`), copied `jmp [IAT]` thunks (0x448788/0x44878e).
  An int3 in unported .text raises SIGTRAP; the handler prints the exe address, return address and registers (that is how stops are found).
* Imports: `port_bind_imports()` parses the exe import directory and writes each IAT slot from port-plat's `port_imports[]` (match by iat_va, else dll+name);
  anything unknown gets a trampoline that exits naming the import. Weak fallbacks for the plat_* API are in `core_plat_stub.c`.
* Asm: ELF has no leading underscore but the asm spells `_name`: `tools/gen_port_alias.py` -> `cmake/port_alias.txt` (linker --defsym, 18 entries; regenerate
  from `nm` when naked code changes). With the entry stubs the naked/stale-stack functions run natively as they are (x86-32 Linux, same layout). Not yet replaced by
  portable C (docs/asm-debt.md plan still applies for WASM/M6): class (b)/(d) naked wrappers, `re_Math_Atan2`, R3d_NearClipSubdivide's private stack, `r3d_call_at_sp`.
  Done so far under VC2_PORT: `hgl_draw_sprite_as_*` (r3d_sprite.c) call the HGL slot directly; `VCALL` (loaders_wvp.c) uses fixed-arity stdcall casts.
* `core_harness.c`: re_log / re_bulk_alloc / re_bulk_free / g_reTick (the record/replay harness is not part of the port). `core_main.c`: WinMain +
  MainWndProc(WM_CREATE, the posted WM_COMMAND 0x9c50) written from the decompile (neither is ported in src/game); the 33 ms tick/frame-skip loop with
  `plat_pump()/plat_present()/plat_ticks_ms()`.

## Shared-file edits (all behind `#ifdef VC2_PORT`, hook build text unchanged)
src/generated/symbols.h (CALL macro; also in tools/gen_symbols.py), src/game/loaders_wvp.c (VCALL), src/game/r3d_sprite.c (3 shims), CMakeLists.txt (option + early return).
Not re-run through tools/act/verify.sh: preprocessed hook-build code is identical by construction; the coordinator may want one `verify.sh all` run.

## Open blockers / next
1. Cd_CheckDisc is bypassed (0x459640 = 1, otherwise the DirectPlay lobby path 0x42c860 is taken and calls a NULL DPCTRL pointer). Net play is out.
2. MainWndProc is otherwise missing: WM_ACTIVATEAPP/ACTIVATE, WM_PAINT, WM_SIZING, WM_KEYDOWN (Alt+Enter), menu commands, WM_DESTROY (Config_SaveIni, shutdown) are not routed from plat_pump.
3. Hgl fallback values (cfg width/height) in `wm_create` are a stub; `Ordinal_17` (InitCommonControls) skipped.
4. Frame rate under Xvfb/llvmpipe is ~12 fps (not profiled); the busy-wait loop in the tick pacing should use plat_sleep_ms.
5. Naked-asm portability (above) for M6; stale-stack residue values are native-correct only on 32-bit x86 Linux.
6. Sound path (Snd_LoadWvp, DirectSound) now executes for real for the first time; unverified beyond not crashing.
7. 0x41786f stub is int3 padding, intentionally unresolved. `sys_selftest.c` references VirtualProtect (no body), harmless warning.

## Port replay (port-replay batch 2): vc2port vs the Wine baseline
`vc2port` replays `.vc2i` recordings and writes `hashes.bin` + `draw.bin` in the harness format, so `tools/replay_diff.py <wine baseline> <port run>` compares them directly.
```
tools/port/wine_baseline.sh REC            # Wine HOOKS=none replay honouring tools/port/port_exclude.txt -> $M1_ROOT/runs/pb-REC (needs a private Wine prefix: copy of a lane's)
tools/port/verify_port.sh REC [REC ...]    # build-port + per-run install copy (recording's vcop2.ini) + replay + replay_diff vs $BASE (default m1/runs/pb-REC)
```
Env of the port: `VC2_INPUT=<file.vc2i> VC2_HASHOUT=<dir>` (enables replay), `VC2_EXCLUDE=<file>`, `VC2_PGBASES=a,b,c`, `VC2_MAXTICKS`, `VC2_DUMPTICK=n` (dump_n.bin, `replay_diff --dumps n`),
`VC2_DRAWDUMP=n` (draw_n.bin), `VC2_DRAWHASH=0`, `VC2_POKES=file|none` (default `pokes.txt` beside the input), `VC2_FPUCW` (default 0x27f).
Code: `src/port/core_replay.c` (hash/draw-hash/input/poke code is a verbatim copy of the harness' with stdio instead of Win32; call sites in core_main.c are marked `/* port-replay */`),
`core_extra.c` (exe chunk entries reached through tables), `core_harness.c` (re_bulk_alloc routes to the bulk arena in replay mode).

What replay mode does (all of it replay-only, normal runs are unchanged): `fixed-step` loop `port_replay_loop()` = the harness' virtual clock (V starts 100000, +33 per tick, timeGetTime IAT returns V); input fed
at the same place (the unverified `re_DInput_Poll*Native` call a hook when set, with the harness' pokes); state hash of `.data` (0x44f000+0x3b8000) + the 'state' heap arena after `Sprite_FlushBuckets`;
draw hash by wrapping HGL slots 7..14 (the DrawSprite builder is identified by `g_port_spr_ra`, set by the three shims in r3d_sprite.c, instead of the return address); ASLR is switched off by a re-exec so libc/mmap
addresses are reproducible; fixed arenas at 0x30000000/0x32000000 with the harness' allocator (IAT `GlobalAlloc` -> state arena, `re_bulk_alloc` -> bulk arena); the x87 control word is set to 0x27f (Windows default).

Differences that were matched (so the hash needs no exclusion): PG_STG1..3 load addresses and module handles (Wine places them at 0x4940000/0x4e50000/0x5300000 for the baselines made by wine_baseline.sh; the bases depend on the
Wine run's ini strings, so `verify_port.sh` reads them from the baseline's `dump_1.bin`; the port's PE loader takes `plat_pe_hint`, `--wrap=LoadLibraryA` in cmake/port.cmake translates handles); DirectSoundCreate fails like on the
droplets (no audio device: nothing allocated, `Snd_Init` returns 0); MCI cdaudio opens (device 1) and every later MCI command fails; `fps_n` residue register 0x7bb90000; the 0x1e0-byte DirectSound scratch.

Differences that cannot match and are excluded in BOTH runs (`tools/port/port_exclude.txt`, each entry says why): Win32 handle values, COM pointers, the exe's own CRT state (the port never runs the CRT),
HGL plug-in code pointers/enumeration (Wine D3D+DD vs built-in OpenGL), module file name/drive letter, and ten dwords per stage object (`+0x734+12*j`, j=0..8, and `+0x7a8`, stride 0x858) of the 'body' block
(`0x404560` Body_Ini) that hold uninitialised stack residue (the original copies stack garbage there; Wine happens to repeat it, a native stack does not).
The exclusions zero those bytes in the hash, so they are **not** covered by this proof. Everything else in `.data` and the state heap is.


## port-wnd batch 2 (window procedure, Cd check, pacing, proof of play)
See docs/port-platform.md sections 7 and 8. Summary: `src/port/core_main.c` is now the full WinMain + MainWndProc (no game headers; the game is called by address through the
`jmp re_X` stubs with a register-saving wrapper); the real Cd_CheckDisc runs (drive Z:); pacing sleeps; `VC2_PORT_PROF=1`, `VC2_AUTOPLAY` / `VC2_SHOT_DIR` / `VC2_SHOT_EVERY` (src/port/plat_autoplay.c)
drive and photograph the headless run. Stage 1 of the arcade mode plays for 3300+ frames and exits cleanly. Shared-file edits: `src/port/core.c` (`port_resolve` accepts a `ret` byte at a stub address),
no src/game or src/harness change (hook build untouched). Rule found: every stdcall import used by C in src/port must be declared (implicit declaration = cdecl = stack creep).

Results, 2026-11-09 (port at HEAD of this batch vs Wine HOOKS=none, exclusions applied; `RESULT identical` = state hash and draw stream identical for every tick):
| recording | ticks | state hash | draw stream |
|---|---|---|---|
| proving-ground-f2, proving-ground-f3 | 9501 | identical | identical |
| arcade-stage1/2/3, rec7-a/b, menu8, padhud (pokes) | 6212/6191/6203/6191/6212/5601/2476 | identical | identical except tick 432 (below) |
| freeplay-all | 76268 | identical | identical |
| freeplay-beginner | 32522 | identical | identical except tick 432 |
| menus, rec7-d | not run | | need `wmcmd.txt` window-message injection (Win32 dialogs): not implemented in the port |

**Draw stream, tick 432 (arcade-style intro scene, every recording that has it).** One DrawPoly of the original (hash dbb94e66) is 3 DrawPolys in the port. Cause: the documented stale-stack read in
`R3d_NearClipSubdivide` (Q1's recursion reads the corner array at `[esp+0x8c]` that was never written, i.e. whatever deeper calls left on the stack, among them the HGL plug-in's frames, see r3d_model.c).
The port's residue comes from its own HGL (Mesa, libc), Wine's from HGL_D3D, so the polygon differs; the value is not stable between two port runs either (606 vs 608 draw calls). Every other tick matches (1 of ~5800).
Fixing it would mean making the near-clip recursion read defined data, which changes the original behaviour: left as is.

Bugs found and fixed on the way (port, not game logic): `CALL()` on a runtime pointer (an IAT value such as lstrlenA) aborted in `port_resolve`; four table-entry chunks that the hook build runs from the original
bytes had no C (0x427260, 0x4095b0, 0x42aad0, 0x42c000, 0x436530; core_extra.c), plus the table functions 0x411900 and 0x4318d0 and the `__ftol` at 0x448808 and the `add esp,4; ret` return-address target 0x438f1a (core_extra.c);
the first port-side `HGL BeginFrame` call was missing in the old loop (`HGL0(slot);` without `()`), so the draw stream had no BeginFrame.

Shared files touched (all `#ifdef VC2_PORT`, hook build text unchanged apart from line numbers; the coordinator may want one `verify.sh all`): src/game/r3d_sprite.c (3 shims set `g_port_spr_ra`),
src/game/misc_unv_b5.c (poll hook), src/game/misc_b46.c (re_Pk_ContinueScreen split into entry + `re_Pk_ContinueTick`), src/port/imports_pe.c (`plat_pe_hint`), src/port/core.c (extras), src/port/core_main.c (3 marked call sites), cmake/port.cmake (`--wrap`).

## WASM (port-wasm batch 3, M6 groundwork)
Status 2026-11-09: the Emscripten build compiles and links (`-DVC2_WASM=ON`), loads the user's game files into a virtual FS, and in headless Chrome (software WebGL2) reaches the main loop
and draws the SEGA logo (`Game_Init` incl. PG_STG load, HGL_GL on WebGL2 and SDL audio all initialise). 21 naked-asm functions still return 0 (list below), so play beyond the logo is untested; no
timing/perf work and no replay proof (replay mode is not built for wasm).

### Build and run (droplet, emsdk 3.1.74 in /work/emsdk, work dir /work/port-wasm)
```
tools/port/sync_wasm.sh [host] [workdir]          # rsync + background ninja (-j3: each clang job needs ~1.5 GB); log $W/build.log, ends with BUILD-DONE
#  = emcmake cmake -G Ninja -S repo -B build -DVC2_WASM=ON ; ninja -C build      -> build/vc2port.js, vc2port.wasm, index.html
tools/port/run_wasm_chrome.sh [VC2_MAXTICKS=900,VC2_PLAT_LOG=1] [seconds]   # local http server + headless Chrome (chrome-for-testing in $W/chrome, SwiftShader GL); console -> stdout, $W/shot.png
tools/port/run_wasm_node.sh                       # node has no WebGL/screen: stops in SDL video init (kept for the pre-GL part: image load, table, imports)
```
Test mode of the page: `index.html?src=/gamedata/&env=A=1,B=2` fetches the files listed in `manifest.json` (made by run_wasm_chrome.sh from the host install) into MEMFS `/game` and calls `main('/game')`.
Plain page = the shipping flow (nothing is bundled or published, no `--preload-file`): the user picks their own install folder (`<input webkitdirectory>`), the files are written to `/game`
(32 MB for this install, so MEMFS in wasm memory is fine), then `callMain(['/game'])`. A persistent cache (IndexedDB) and a drag-and-drop / zip option are not written yet.
Env vars reach the C side through `Module.vc2env` / NODEFS (`src/port/wasm_pre.js`). Node mounts `$VC2_GAMEDIR_HOST` with NODEFS at `/game`.

### What replaces the native-only mechanisms (all behind `VC2_WASM`)
* **Memory image** (core.c): wasm-ld puts the stack first (0..1 MB) and `--global-base=16777216` moves statics/heap above 16 MB, so linear memory 0x400000..0x82e000 is free; the PE sections are
  copied there at their VAs (checked at start). `MEM()/GF()` work unchanged. Initial memory 256 MB, growth allowed.
* **Function pointers = VAs**: instead of `jmp` stubs the indirect-function table is grown to 0x449000 entries and every `re_X` is installed AT the index equal to its exe VA
  (`vc2_table_alias` = `wasmTable.set(va, wasmTable.get(&re_X))`, EM_JS in core.c; 1578 entries from `port_fn_table` + `port_extra_fns`, plus the CRT `jmp [IAT]` thunks). Therefore every
  VA stored in exe data / written by game C (`task->fn = 0x4120c0`, tables at 0x4afcb0, 0x47ff70, 0x489cc8, 0x48f4d0, 0x48f498, 0x480048, 0x475c90, 0x48aa88, 0x4b4c98, 0x4b6420, 0x461670,
  `Camera.update`, `InputPort.update/cursorFn`, EvNode.fn, ...) is callable as is and **no indirect call site had to be changed**; `CALL()/port_fn(va)` is `(void *)va` (no 1570-case switch: that made clang
  need 1.5 GB per file). `port_resolve` aborts with the address when a VA in the image has no table entry. `-sEMULATE_FUNCTION_POINTER_CASTS=1` makes call_indirect with mismatching C types
  (CALL() casts, void/int returns, int bits into float params: bit-reinterpreted) work; costs speed, a later step can generate typed trampolines. Unported-address traps show as a wasm
  `null function` RuntimeError (link has `--profiling-funcs` for names).
* **Imports**: IAT slots hold table indices of port_imports[] (wsprintfA stays variadic); unresolved ones get one of 128 C stubs (core_wasm_miss.inc) that report the import name.
* **PG_STG*.DLL** (imports_pe.c): the PE is mapped with calloc + relocations; `GetPGDLLInfo` is run by a 25-opcode interpreter over the exported function's (already relocated) bytes, so the DLL's data section is
  read in place (no copy of data into the repo). One stub per loaded module (8 slots).
* **Main loop** (core_main.c): the body is `port_loop_step()`; native `while(!step())`, wasm `emscripten_set_main_loop(cb, 0, 1)` (rAF). The pacing `plat_sleep_ms` became a gate (`g_wait_until`), no ASYNCIFY.
* **GL**: rgl.c already had the GLES3 path (`RGL_GLES`, `#version 300 es`); builds with `-sFULL_ES3 -sMIN/MAX_WEBGL_VERSION=2`. plat_sdl.c asks for desktop 3.3 core, translated to ES 3.0 by `--wrap=SDL_GL_SetAttribute`
  (core_wasm.c) so port-audio's file is untouched. Nothing WebGL2 lacked showed up (shaders compile, framebuffer complete); `emscripten_set_main_loop_timing` warning from SDL_GL_SetSwapInterval before the loop exists is harmless.
* **Not built for wasm**: core_replay.c (ASLR re-exec, fixed arenas, mmap), signal handlers; stubs in core_wasm.c. `__cdecl/__stdcall` are empty macros (the attributes crash clang on indirect calls), `-fno-common` (wasm-ld has no common symbols).
* **Inline asm / naked** (docs/asm-debt.md classes): r3d.h `r3d_call_at_sp` = plain call, `r3d_fistp` = rintl; math.c SinLut/CosLut/Atan2/Sqrtf in C on `long double` (**long double is 128-bit soft float in wasm: slow and not x87-exact**;
  replace by double/exact emulation when perf or the draw hash matters); PUSHCALL*/ACT_CALL1 = CALL(); ANGLE_DELTA30 in C; R3d_NearClipSubdivide = C wrapper that builds a zeroed frame for `r3d_nc_body`
  (the original's stale-stack bug is not reproduced); the `.data` pointer-slot global asm blocks are `#ifndef VC2_WASM`.
  `tools/port/wasm_wrap_naked.py` wrapped all 62 naked definitions as `#ifdef VC2_WASM <C> #else <original naked> #endif`: class (b) entries call their C body with stale=0 (act_obj, act_stage*, misc_b2/b22/b24/b31 ...).
  Written as portable C from the asm: Game_ModeDispatch, Mode_Demo, Mode_Arcade, Mode_StagePlay, Demo_State1, Intro_Dispatch, Intro_Render, Hud_CacheReset, Cam_DrawSetup, StageObj_State438f10, Obj_TestTrigger,
  Scene_KickA/B, Stage_OutroStep, Hud_BlinkIcon, Arc_Continue, Arc_BgLoadInit, Clear_TickPhase, Obj_State41c2a0, Obj_State422e90.
  **Still `port_naked_todo` (log once, return 0)**: Obj_Init422d90, Cutscene_Offset, Obj_MultiPart_Update, Obj_Launch_Update, Menu_ItemUpdate, Menu_DrawVolume, Menu_DrawItemFrame4/3, Obj_Init41f440,
  Mat_LoadSinCosA/B/C + Mat_EpilogA/B/C (shared asm snippets, see misc_b20.c), StageObj_State41fa20, M8_PadPage (799 lines), Result_DrawPlayerStats + 414160, Obj_TableBodyState, Obj_Init41f090,
  SprCache_PrintNumber, StageObj_SpawnBatch, StageObj_RunAll, Obj_Init41f550, Obj_State41f5a0. Most of these have a pre-naked C version in the same file under `#if 0` (misc_b42/b25/b35/fix3) to start from.

### Open points / next
1. Port the remaining naked functions above (stub log line names the first one hit); then run the title -> stage 1 path like `VC2_AUTOPLAY` natively and compare screenshots.
2. Perf: `long double`, EMULATE_FUNCTION_POINTER_CASTS and per-call table dispatch; measure fps in a real browser. 3. Mouse as gun (SDL mouse events are already the native input path), audio (SDL audio worked at init), pointer lock.
4. Replay proof for wasm (node cannot do GL; the replay loop is GL-free but needs core_replay.c without mmap/personality). 5. IndexedDB cache for the user's files, `--closure`/size trimming, a CI step for the emsdk build.
6. `overlay: cannot resolve opening.bmp` appears once in node/Chrome logs before the splash is found (case-insensitive resolve on MEMFS works on the second try).
