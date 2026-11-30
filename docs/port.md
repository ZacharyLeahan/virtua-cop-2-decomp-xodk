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
HGL plug-in code pointers/enumeration (Wine D3D+DD vs built-in OpenGL), the DPCTRL module handle, and ten dwords per stage object (`+0x734+12*j`, j=0..8, and `+0x7a8`, stride 0x858) of the 'body' block
(`0x404560` Body_Ini) that hold uninitialised stack residue (the original copies stack garbage there; Wine happens to repeat it, a native stack does not).
The exclusions zero those bytes in the hash, so they are **not** covered by this proof. Everything else in `.data` and the state heap is.


### port-fix (batch 4): the replay proof tightened
Tooling: `tools/port/verify_port.sh` takes `BASES` (root of the `pb-<rec>` baselines), `EXCL` (exclusion list), `NCRES`, `DUMPS`/`VC2_DUMPTICK` (raw byte diff at a tick); `wine_baseline.sh` takes `NAME` and `EXCLUDE_FILE`
(an empty file = no exclusion, for raw dumps). A private Wine prefix is `cp -a` of a lane prefix + `M1_ROOT=/work/port-plat/m1` (+ `vcop2.ini.pinned`, `reg.pinned`); the hook DLL there is the lane's (HOOKS=none baselines).
1. **Windowed default.** The game sees the ini's mode (`GetInfo` reports the logical `g_fullscreen`, `s_SetDisplayMode` only changes the real window), so `verify_port.sh` matches with default settings (no `VC2_FULLSCREEN=1`).
2. **Window messages and pokes.** `core_replay.c` reads `<rec>/wmcmd.txt` (same format and timing as `src/harness/wmcmd.c`: `TICK CMD id|MSG msg wp lp [actions]`, sent through `SendMessageA` to the main window after tick TICK's hash)
   and `<rec>/pokes.txt`. A command that destroys the window (0x9c44) hashes the post-shutdown state as one extra tick and ends the run, like the harness. Dialogs: `src/port/imports_dialog.c` is a small model of modal dialogs:
   the template is parsed from the exe's `.rsrc`, controls keep class/style/text/check/combo items/tab items/enabled, `DialogBoxParamA` runs the exe's own dialog proc (WM_INITDIALOG, then the wmcmd actions one per "pump":
   `click:` = BM_CLICK + WM_COMMAND, `sel:` = CB/LB_SETCURSEL + WM_COMMAND(code), `tab:` = TCM_SETCURSEL + WM_NOTIFY, `text:`, `ok`/`cancel`/`close`/number; when the script is used up Cancel, OK, WM_CLOSE in turn). Outside
   a scripted command a dialog is cancelled at once (WM_COMMAND IDCANCEL).
   Wine-side facts reproduced for the two dialog recordings: the lobby command (0x9c50) loads DPCTRL.DLL, whose own session dialog the script cancels; in replay mode `LoadLibraryA("DPCTRL.DLL")` gives a stand-in module whose exports
   return 0 (`imports_core.c`, `DP_RC`), and its module handle (0x489d9c) is excluded; `DestroyWindow` sends WM_ACTIVATE(0) and WM_ACTIVATEAPP(0) first (g_appActive := 0 in the post-shutdown tick) and the replay's final tick sets
   the two DInput HRESULTs to DIERR_INPUTLOST like `DInput_Acquire(0)` does for the devices the port does not have. Trackbar (TBM_*) messages are modelled; other control messages are logged with `VC2_PLAT_LOG=1`.
3. **Draw determinism and the near-clip residue.** Cause of the t432 / t902 draw difference, measured with a trace build (`-DVC2_NCTRACE` in r3d_model.c: the 12 floats every Q1 recursion reads, written with a plain `write`/`WriteFile` on the
   private near-clip stack so the trace does not touch the game stack): the array is *game* data in both worlds (view-space corner arrays of earlier near-clip frames, left on the stack for several ticks; in Wine the first two words of
   the first call at t431 are zero, the other ten are the previous polygon's corners), but which bytes survive in that window depends on the frame layouts of every function that ran before, and the port's compiled C has other frames
   than the original asm. (HGL_D3D's own frames are not the source: restoring the stack around the HGL calls changes nothing at those words.) So the value cannot be derived, only observed. Two measures:
   (a) every real HGL call and the present path run *stack-transparent* in replay mode (8 KB below the stack pointer is saved before and restored after), so Mesa/libc frames never leave residue: two port runs of freeplay-all (1000 ticks)
   give identical `draw.bin` and `hashes.bin`; (b) `VC2_NCRESIDUE` (default `nc_residue.txt` beside the input): lines `tick ordinal w0..w11`, made by `tools/port/nc_residue.py` from the hook build's trace of the Wine run
   (cmake `-DCMAKE_C_FLAGS=-DVC2_NCTRACE`, HOOKS=all, `$GAMEDIR/../nctrace.txt`); replay mode overwrites the array with the words Wine read at that call (`port_nc_residue`, hook in r3d_model.c under `VC2_PORT`).
   With it the draw stream equals Wine's on every tick. This is an oracle for undefined behaviour of the original, not game logic; without the file the port is deterministic but differs at the known ticks.
4. **port_exclude.txt.** Reproduced by the port now (entries removed): the CD drive letter 0x455648 (replay reports the CD as D:, as the Wine baselines), the module name `C:\vcop2\PROJECT\PPJ2DD.EXE` (case: the exe derives the ini path
   at 0x4ceadb from it) and the CRT's copy of it at 0x4cefd0 (written at replay init). Raw byte diff at tick 3000 (arcade-stage1, empty exclusion list) classifies the rest as environment: Win32 handle values (0x456b84, 0x459638,
   0x4ea240, 0x4eb0e4, 0x52b87c, 0x52b8c4: Wine's depend on its handle table and even differ between two Wine runs), COM pointers (0x4ced84, 0x4cee54), the exe CRT state (0x4cd930-0x4ce800, 0x806a00-0x806d00: never run here),
   HGL plug-in code pointers / enumeration / configured plug-in name (0x4d4440-0x4d4520, 0x52b840-0x52b8d8, 0x52f600-0x52fc80, 0x5356f0, 0x786a50: Wine loads HGL_DD/HGL_D3D, the port has one built-in renderer), and the ten stage-object
   dwords per object (stack residue of `Body_Ini`, same class as the near-clip array but with no cheap oracle: not reproducible without the original frame layouts). The state heap needed no exclusion.

## port-wnd batch 2 (window procedure, Cd check, pacing, proof of play)
See docs/port-platform.md sections 7 and 8. Summary: `src/port/core_main.c` is now the full WinMain + MainWndProc (no game headers; the game is called by address through the
`jmp re_X` stubs with a register-saving wrapper); the real Cd_CheckDisc runs (drive Z:); pacing sleeps; `VC2_PORT_PROF=1`, `VC2_AUTOPLAY` / `VC2_SHOT_DIR` / `VC2_SHOT_EVERY` (src/port/plat_autoplay.c)
drive and photograph the headless run. Stage 1 of the arcade mode plays for 3300+ frames and exits cleanly. Shared-file edits: `src/port/core.c` (`port_resolve` accepts a `ret` byte at a stub address),
no src/game or src/harness change (hook build untouched). Rule found: every stdcall import used by C in src/port must be declared (implicit declaration = cdecl = stack creep).

Results, 2026-11-09 (port at HEAD of this batch vs Wine HOOKS=none, exclusions applied; `RESULT identical` = state hash and draw stream identical for every tick):
| recording | ticks | state hash | draw stream |
|---|---|---|---|
| proving-ground, -f2, -f3 | 9001/9501/9501 | identical | identical |
| arcade-stage1/2/3, freeplay-beginner | 6212/6191/6203/32522 | identical | identical (with the near-clip residue file, below) |
| freeplay-all | 76268 | identical | identical (residue file) |
| menus, rec7-d (wmcmd.txt + dialogs; rec7-d also pokes.txt) | 991/986 | identical | identical |
| menu8, padhud, rec7-a, rec7-b | 5601/2476/6191/6212 | identical | identical |

(port-fix, batch 4: all 14 recordings (docs/recordings.md), default window settings, fresh Wine baselines made with the shrunk exclusion list; the earlier "identical except tick 432" came from the near-clip residue, see port-fix below.)

**Draw stream, tick 432 (arcade-style intro scene, every recording that has it).** One DrawPoly of the original (hash dbb94e66) is 3 DrawPolys in the port. Cause: the documented stale-stack read in
`R3d_NearClipSubdivide` (Q1's recursion reads the corner array at `[esp+0x8c]` that was never written). Solved for replay by the residue file of port-fix (below); without it the port differs from Wine at those ticks only.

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

### wasm-b2 (batch 4): naked stubs replaced, play in the browser, perf
* **Stubs**: 19 of the 21 `port_naked_todo` functions are now portable C under `#if defined(VC2_WASM) || defined(VC2_PORTC)` (misc_b38 Menu_ItemUpdate/DrawVolume/DrawItemFrame4/3; misc_b33 StageObj_SpawnBatch/RunAll,
  Obj_Init41f550, Obj_State41f5a0; misc_fix3 Result_DrawPlayerStats414160, Obj_Init41f090; misc_b24 Obj_Init41f440; misc_b25 Obj_Launch_Update + the old C Obj_MultiPart_Update; misc_b35 State41fa20 (old C, wasm only);
  act_stage1 Obj_Init422d90; misc_b31 Obj_TableBodyState; misc_b5 SprCache_PrintNumber (rewritten from the asm); misc_b26 Cutscene_Offset; misc_b51 M8_PadPage from the Ghidra decompile + asm call sites).
  Stale-stack locals are 0 (kind index 0xff when unmatched in M8_PadPage). `-DVC2_PORTC` compiles the same C natively (cmake `-DCMAKE_C_FLAGS=-DVC2_PORTC`) for the replay check. Mat_LoadSinCos/Epilog A/B/C are jump-in
  fragments of the rotate-matrix functions that are C; nothing in the port can reach them (left as logging stubs). Result_DrawPlayerStats (misc_b42) is inside `#if 0`.
* **Ret stubs**: `0x401c70/80/90, 0x403650, 0x41a6a0, 0x429e50` (bare `ret` in the exe, called through the table by Scene_Switch etc.) get a no-op table entry (core.c). Before that the first stage entry trapped with `null function`.
* **Near-clip**: the wasm `re_R3d_NearClipSubdivide` zero frame made every Q1 recursion degenerate (the original reads stale stack there; native keeps a private stack). `r3d_nc_body` now fills Q1's corners too under
  `VC2_WASM || VC2_PORTNC`. `port_nc_residue` (port-fix, replay) is a no-op in core_wasm.c.
* **Browser run**: `tools/port/run_wasm_cdp.sh <env> <secs> <outdir> [autoplay.txt] [shotEverySecs]` starts Chrome (real time, SwiftShader) and `tools/port/wasm_cdp.js` drives it over CDP (node from emsdk): the page
  loads `?auto=auto.txt` into MEMFS `/auto.txt` (VC2_AUTOPLAY) and `VC2_SHOT_DIR=/shots`; PNGs written by the game are read back from MEMFS, plus Page.captureScreenshot and the console log. Script used:
  middle-click START at flips 1300, 1500, 1700, 1900, 2100 (title -> menu -> Arcade -> stage select -> stage 1). `VC2_DRAWSTAT=1` prints polys/quads/notex every 15 flips (rgl.c/render.c, debug only).
* **Perf** (Chrome headless/SwiftShader on a loaded 4-core droplet): Game_Frame 6-9 ms/tick in attract and stage 1 (budget 33 ms), Flip build+draw 0.2-0.7 ms, ~30 flips/s sustained. `long double` / fpcast cost not isolated (headroom is 4x).

### wasm-replay (batch 5): replay proof for the WASM build
`core_replay.c` now builds for wasm (cmake no longer filters it; the stubs in `core_wasm.c` are gone), so the wasm build replays `.vc2i` recordings and writes `hashes.bin`/`draw.bin` in the native format, under node (NODEFS) or in the browser page.
* **Options** are the native env vars (`VC2_INPUT VC2_HASHOUT VC2_EXCLUDE VC2_PGBASES VC2_NCRESIDUE VC2_MAXTICKS VC2_DUMPTICK VC2_DRAWDUMP VC2_DRAWHASH VC2_POKES VC2_FPUCW`; wmcmd.txt/pokes.txt/nc_residue.txt are read beside the input).
  Node: `wasm_pre.js` forwards `VC2_*` from `process.env` and mounts the whole host fs read-write at `/host` (NODEFS), so paths are `/host/work/recordings/x/input.vc2i`, output `VC2_HASHOUT=/host/...`. Browser: `index.html?src=/gamedata/&rec=/recs/<rec>/&recfiles=input.vc2i,wmcmd.txt&env=VC2_INPUT=/rec/input.vc2i,VC2_HASHOUT=/out,VC2_HEADLESS=1`
  (files go to MEMFS `/rec`, output to `/out`; console lines carry `[+ms]` timestamps; `EXTRAQ=... tools/port/run_wasm_cdp.sh` drives it).
* **Headless / null HGL backend** (`VC2_HEADLESS=1`, `plat_headless()` in plat_sdl.c, all marked `wasm-replay`): no SDL video/audio, fake window handle, no GL context; the HGL slots still run the renderer core's CPU side (texture upload table, draw lists) so GetInfo/return values are the real ones,
  `Flip` only counts. The draw hash wraps slots 7..14 exactly as natively, so it never needs GL. Works natively too (`VC2_HEADLESS=1 vc2port`: no X server needed; native default build replays identical to Wine headless, checked on arcade-stage1).
* **Fixed addresses without mmap**: `wasm_hole()` moves the sbrk break to 0x40000000 once (before the first big malloc): memory grows to 1 GB, the state/bulk arenas sit at the harness' 0x30000000/0x32000000 inside the hole, and `plat_pe_hint` places PG_STG*.DLL images at Wine's bases (imports_pe.c wasm branch)
  in the same hole; malloc continues above 1 GB. No ASLR re-exec, no x87 `fldcw`, no stack-transparent HGL wrapper (`STK_SAVE/RESTORE` are no-ops; wasm has no machine stack residue). `--wrap=LoadLibraryA/GetProcAddress/FreeLibrary/mciSendCommandA` added to the wasm link like native.
* **Stale-stack oracle** (`port_stale(site, v)` in core_replay.c, `tools/port/wasm_stale_sites.sh <repo copy>` instruments site 1 = `re_StageObj_InitPartModels_body`, NOT applied to the shared tree): a native run with `VC2_STALETRACE=f` records the stale dwords the naked asm passes, a wasm/PORTC run with `VC2_STALEUSE=f` consumes them.
  arcade-stage1: 33 calls, all 0x41a93e (a return address inside the exe: the dword at [esp-4]).
* **Tools**: `tools/port/verify_wasm.sh REC...` (per-run install with the recording's vcop2.ini, node replay, `replay_diff.py` vs the Wine baseline with `port_exclude.txt`; env `W BUILD BASES NCRES M1_ROOT MAXTICKS EXTRAENV NOBUILD`). Baselines and nc_residue for arcade-stage1, menus, freeplay-beginner copied from vc2-re-4 to `/work/port-wasm/base/{runs,nc}`.

#### Results (vc2-re-3, node 24, emsdk 3.1.74)
| recording | ticks | state | draw |
|---|---|---|---|
| menus (wmcmd, dialogs, window destroy) | 991 | **identical** (all 991 ticks) | first divergence t962 call 2 (DrawPoly) |
| arcade-stage1 | 6212 | identical to t1300 with the stale oracle (t1023 without) | t962 call 2 |
| freeplay-beginner | 32522 | t1010 (no oracle; same InitPartModels class) | t949 call 2 |
First-divergence diagnosis (all found by byte-diffing `dump_N.bin` against the native default port, which is identical to Wine, and gdb watchpoints on the PORTC+PORTNC native build):
1. **t242 (state + draw)**: `re_Math_Atan2` wasm branch computed `atan2l(a, b)`; the asm (`flds b; flds a; fpatan`) is atan2(b, a). One-line fix in src/game/math.c (`__builtin_atan2l(b, a)`); applied only on the droplet copy, wasm-render owns the file. It made `g_focalHalfW+0xe` (view half angle, 0x4cf83a) and `g_camera+0x1a` wrong, so every tick and every poly differed after the first camera setup.
2. **t1023 (state)**: `StageObj_InitPartModels_body` gets `stale = 0` in the wasm wrapper; the original's value is the return address 0x41a93e, ORed into `obj->mode` bits 8..31 (`g_stageObjs+0x19..0x1b`, one per stage object). Class: stale stack. Oracle above passes it; a constant wrapper value 0x41a93e would also do for this recording (unproven for the others).
3. **t1301 (state)**: `re_SprCache_PrintNumber` (misc_b5.c, the wasm/PORTC rewrite from the asm): `SprCache_Add/Show` called from `Hud_PlayerScoreDraw` store different entries (0x4d6122 area: bytes shifted by one, 0x4d9b30..: float 43.64 vs 29.09 = 1.5x, entries then shift by 8 bytes). Reproduces with native `-DVC2_PORTC -DVC2_PORTNC`, so it is portable C, not a wasm numeric problem.
4. **t962 (draw only, state identical)**: wasm emits 402 draw calls vs 389; call 2 is a polygon whose vertex words are pointer-like junk (0x00702bb8, 0x00185a70...). Also reproduces with native PORTC+PORTNC, near-clip residue substitutions differ (3845 vs 3877 in 965 ticks): R3d near-clip/DrawModel C path (wasm-render's area).

#### Measurements
* Node, headless, arcade-stage1 (6212 ticks): 58-68 s = ~100 ticks/s with both state hash and draw hash (freeplay-beginner 32522 ticks in 319 s). Real time is 30 ticks/s, so the replay runs ~3.3x real time.
* Chrome (headless-new, SwiftShader, `VC2_HEADLESS=1`, `VC2_DRAWHASH=0`, state hash on): ~8.8 ms/tick (1800 vs 300 ticks: 14.7 s vs 1.5 s, same as node). The normal play path (wasm-b2) is 6-9 ms/tick including the GL flip.
* Profile (`node --cpu-prof`, 1500 ticks, `--profiling-funcs` names): 51% `hash_words` (the per-tick 3.9 MB state hash, replay only), `long double` soft-float (`__multf3 __addtf3 __divtf3 __trunctfsf2 __extendsftf2`) 25% of all samples = about half of the game-logic time (~1.9 ms of ~3.6 ms/tick), fpcast-emu thunks 1.4%, rest (R3d transform/project, upload, GC) the remainder.
  So long double soft-float dominates the game, not EMULATE_FUNCTION_POINTER_CASTS. Replacing `long double` with double where the result is rounded to float immediately (Mat_*/R3d_* dot products, Sinlut) would roughly halve logic time but must keep the draw hash; not done.
* `-sEMULATE_FUNCTION_POINTER_CASTS=0` (relinked from the same objects, 2.56 MB vs 2.89 MB wasm): traps at the first `CALL()` in `safe_call` (null function or signature mismatch): the call sites cast table entries to other types (`CALL(R, conv, va, (args))`). It needs typed `CALL` sites (or generated trampolines), and the measured gain is at most the 1.4% above; not worth it.

## wasm-render (batch 5): why the WASM build lacked most 3D, found natively

> Status (coordinator, 2026-11-10): the portable-C bar is NOT met yet. With -DVC2_PORTC -DVC2_PORTNC the native port still diverges: arcade-stage1 state t1301 (re_SprCache_PrintNumber, suspected stale-stack read), proving-ground t2144, freeplay-beginner t1075 (not investigated). The missing-3D cause (Math_Atan2 wasm branch args swapped) is fixed; poly counts match native on arcade-stage1.
Method: the portable C of the wasm build compiles natively (`-DCMAKE_C_FLAGS="-DVC2_PORTC -DVC2_PORTNC -DVC2_PORTM"`; `VC2_PORTM` = math.c portable `long double` C, `VC2_PORTNC1/2/3` = the three near-clip
pieces separately: plain `r3d_call_at_sp`, the frame wrapper of `re_R3d_NearClipSubdivide`, Q1 own corners). cmake/port.cmake drops the `re_R3d_NearClipSubdivide` link alias when PORTNC/PORTNC2 is set.
Bisect by file: a `#include` of a selector header in each `#if defined(VC2_PORTC)` site (removed again), so one flag change rebuilds only 10 files. A wasm build also runs in node (`tools/port/verify_wasm.sh`, build on vc2-re-4 in /work/port-render/wb).
Wrong portable C, in order found:
1. **`re_Math_Atan2` (math.c), the missing 3D.** `fpatan` with ST0=a, ST1=b is atan(b/a) = `atan2l(b, a)`; the wasm branch had `atan2l(a, b)`. Result: the half view angle `g_camera+0x1a` / `0x4cf83a`
   (atan2(focal, winHalfH)) was wrong from tick 242 on and the frustum culling (Cam_ObjCulled) dropped most polygons (wasm 223 vs 675 DrawPoly at t242, ~0.2-0.3 of native per 250 ticks). After the fix wasm node replay of arcade-stage1
   has the same poly counts as native (ratio 1.000 per 250 ticks) and the same first divergences as native PORTC+PORTNC.
2. **`re_StageObj_InitPartModels` (misc_b2.c):** stale dword at entry esp-4 is the dead return-address slot of SpawnBatch's skeleton, constant 0x41a93e; the portable wrapper passed 0 (t1023, `g_stageObjs` mask high bits). Now 0x41a93e under WASM/PORTC.
3. **Near-clip wrapper (r3d_model.c):** a fresh zeroed 0x210 frame per call gave a junk/NaN polygon and 402 vs 389 draw calls at t962. One persistent frame per recursion level (not cleared) reproduces the original's
   "slots keep the previous call's values"; with it native PORTNC (plain calls + residue file) replays arcade-stage1 draw-identical. Q1 still gets its own corners when no residue exists (wasm), the evident intent.
4. `re_SprCache_PrintNumber` (misc_b5.c): the C was checked instruction by instruction against the asm (pad, step sign test, both digit loops, x restore): equivalent. The t1301 difference (one SprCache entry shifted)
   is the stale-stack class (a later draw call reads the locals the asm leaves below esp); not reproducible without the original frame, harmless for play. Left as is.
Width audit (grep, nothing to fix): no `long double` in structs/unions/statics, no int64 in structs, no va_list, no sizeof(long/void*) in src/game; `long double` is only used as expression temporary (x87 emulation; on wasm
it is fp128, results can differ in the last float bit from 64-bit-mantissa x87). Remaining risks to keep in mind: float->int casts saturate on wasm while x87 `fistp`/`__ftol` wrap (r3d_ftol goes through int64, fine up to 2^63),
`(uint32_t)float` and `(short)(int)rintl` out-of-range cases, uninitialised locals (port_stale sites).
Shared files edited (hook build text unchanged; all guarded): src/game/math.c (Atan2 fix + PORTM guard on 3 sites), src/game/misc_b2.c, src/game/r3d.h, src/game/r3d_model.c, cmake/port.cmake.

## Web builds (2026-11-10)
* **GitHub Pages** (`.github/workflows/pages.yml`): every push to main that touches src/cmake builds the WASM port with emsdk 3.1.74 and publishes
  index.html + vc2port.js + vc2port.wasm. No game data: the page asks for the player's own install folder (read in the browser, optionally kept in
  IndexedDB for the next visit).
* **Self-hosted with the game files** (private hosts only): the same page plus your own game files under `game/` with `game/manifest.json`; the
  page sees the manifest and offers "Play". Deploy with `tools/port/deploy_bundled.sh BUILD_DIR GAME_DIR DEST` (DEST = a local web root or an rsync
  target). Keep such a host on a private network or behind authentication: a public host must not hand out the game data.
* **Was unoptimised on purpose** (fixed by web-opt below: the default is now -O2). -O1/-O2 builds ran ~2.2x faster but diverged (draw from t730 on menus/arcade-stage1): many callers pass 16-bit
  arguments through 32-bit `CALL(...)` prototypes (e.g. B26_RECT -> re_Hud_DrawSpriteRect(int16_t...)), and clang's wasm ABI lets an optimised callee
  trust that small-int parameters are already sign/zero-extended, so a zero-extended negative coordinate becomes 65535-ish. Fix before optimising:
  make CALL prototypes match the callee's parameter types (generator check), or take such parameters as int32_t and narrow inside.
  `-sGLOBAL_BASE=16777216` (not `-Wl,--global-base`) keeps the exe image region free at every -O level.
* **Music** (all builds): with VC2_CDMUSIC / VC2_SOUNDFONT unset, the port looks in `<game dir>/MUSIC/` for `trackNN.ogg|wav` (CD audio the player
  ripped from their disc) and the first `*.sf2` (General MIDI soundfont for the SE/SONGn.MDS songs). The pro deployment bundles the user's ripped
  tracks (extract/audio) and TimGM6mb.sf2 there; GitHub Pages players add their own MUSIC folder to the install folder they pick.

## web-opt (batch 6): safe optimised WASM build, saved settings and scores
**Default WASM build is now -O2, no ASSERTIONS**, proven draw- and state-identical to the -O0 build on all 16 recordings (`VC2_WASM_OPT` / `VC2_WASM_ASSERTIONS` cmake cache vars;
`VC2_WASM_O0="regex;regex"` compiles matching sources at -O0, the bisect aid used below). pages.yml passes `-O2`.
Shared src/game edits (all `#ifdef VC2_WASM`, hook build and native port text unchanged): `r3d.h` (`r3d_fistp`, `r3d_ftol`), `r3d_model.c` (`re_R3d_DrawModelNearClip`), `r3d_proj.c` (`re_R3d_DrawObject`).

### 1. Narrow-argument ABI (the reason -O1/-O2 diverged on the menus from t730)
* `tools/port/check_call_abi.py` (+ `tools/port/abi_lib.py`, the prototype parser) lists every `CALL(R, CC, va|VA_FUN_x, (types))` use (also through the CALL0/CALLFN/PUSHCALL*/... wrapper macros and the `FUN_xxx` macros) whose
  address resolves to a `re_` function and whose parameter/return types disagree with the definition. Argument hazard = the callee has an int8/int16/bool parameter; return hazard = the CALLER declares a narrow return and the
  callee returns something else. 2543 resolved uses: 143 `re_` functions have narrow parameters (134 hooked ones are reachable from an exe address).
* **Fix without touching src/game:** `tools/gen_port_calls.py` now emits, under `#ifdef VC2_WASM` in `port_table.c`, a wrapper `pw_<va>(int32_t a0, ...)` for each of those 134 functions that narrows explicitly
  (`re_X((int16_t)a0, ...)`, extension happens in the wrapper's TU) and puts the wrapper (not `re_X`) in `port_fn_table`, which is what core.c installs at the VA in the wasm indirect table. So every CALL site and every
  function-pointer VA stored in exe data reaches the callee with correct extensions. Native port: unchanged entries (`#else` branch).
* Proof the wrappers are what matters: the same -O2 build without them diverges from -O0 at t730 on menus and rec7-d (draw only); with them `menus` and all others are identical.
* Residual return hazards listed by the checker (10 sites: Math_MulFtol, StageObj_TestPort, Enemy_Spawn, Math_Atan2 u16-vs-s16, R3d_IsOriginVisible, StageObj_UpdateFacingFlag, CheckTaskZone, Mn_ClickRow; callee returns a wider/other
  type than the narrow type the caller declares) are not wrapped; they are boolean/index results and the differential test below does not show them.
* The two `-O0`-only bugs that then showed up (found with the per-file `VC2_WASM_O0` bisect and `VC2_DRAWDUMP`), both fixed for every opt level:
  1. **Stack buffers below the frame.** `re_R3d_DrawObject` and `re_R3d_DrawModelNearClip` placed their view/screen/HglPoly buffers at the original esp-relative offsets via `__builtin_frame_address(0) - 0x36b0/0x3cf8`.
     On wasm that memory is the free shadow stack below the function, which the callees (DrawPoly slot, ...) overwrite: junk vertices in polygons after the first DrawPoly of a model, different at every -O level (rec7-a/arcade-stage2 t899, padhud t1052).
     Now `uint8_t area[...]` inside the frame (same relative layout). This is also a real artifact fix of the -O0 build.
  2. **fistp/__ftol out of range.** wasm `(int32_t)__builtin_rintl(x)` saturates at -O0 but the optimiser turns it into lrintl (different value), flipping the back-face test of far polygons (proving-ground-f3 t777).
     `r3d_fistp` now returns 0x80000000 for out-of-range like x87 `fistp`; `r3d_ftol` returns 0 above 2^63.

### 2. Differential proof (no Wine): -O2 vs -O0
`tools/port/diff_wasm_opt.sh REC...` (env REF/CAND build dirs, OUT, JOBS, MAXTICKS, REFONLY/CANDONLY): per recording the node replay of both builds (headless, state hash + draw hash) and `tools/replay_diff.py cand ref`.
Results (vc2-re-6, node 18/emsdk 3.1.74, final sources; ref = -O0 + ASSERTIONS, cand = -O2): **all 16 recordings identical, state and draw, full length** (freeplay-all 76268 ticks, freeplay-beginner 32522, proving-ground* 9001-9501,
arcade-* 4556-6212, rec7-a/b/d, menu8, menus, padhud, legacy-play-route). Wall time of the replay incl. the per-tick 3.9 MB state hash: arcade-stage1 78.5 s -> 36.1 s, freeplay-all 955 s -> 435 s, freeplay-beginner 438 s -> 220 s (2.0-2.2x; the hash is
a fixed cost of both, so game logic alone gains more). Chrome 150 headless (SwiftShader, replay of arcade-stage1, 2400 ticks, hash on): -O0 8.6 ms/tick, -O2 4.7 ms/tick. wasm size 2.90 MB -> 1.56 MB.
-O3 (1.60 MB) and -Os (1.45 MB) measure the same as -O2 within noise (Chrome 11.5 s / 12.0 s vs 11.3 s for 2400 ticks), so -O2 stays; -O1 is no faster. ASSERTIONS=0 is the default (no separate measurement; it only removes JS-side checks).
How it was bisected (kept as method): same 16-recording diff with `VC2_WASM_O0` compiling one directory/file at -O0 (all of src/ at -O0 with a -O2 link was identical, so the divergence was in codegen, not wasm-opt), then `__attribute__((optnone))` per function,
then `VC2_DRAWDUMP=<tick+1>` draw dumps of both builds to see which polygons exist in only one.
Run: `tools/port/diff_wasm_opt.sh $(ls /work/recordings)` with `REF=<-O0 build> CAND=<-O2 build>`.

### 3. Saved settings and scores (IndexedDB), both page modes
* The game writes exactly one file: `PROJECT/vcop2.ini` (settings, key/pad config, per-mode ranking tables, book keeping), and only from the window-close path (`Config_SaveIni`, 0x406eb0), which a browser tab never takes.
  `core_wasm.c` exports `vc2_save_config()` (calls Config_SaveIni; no-op until 90 flips so a half-initialised config never overwrites the player's file).
* `wasm_shell.html`: IndexedDB v2 has a second store `saves` (path relative to the install folder -> bytes). Before `callMain` (both bundled-manifest and own-folder/"play with saved files" modes) `restoreSaves()` writes them over the
  freshly loaded install; `FS.close` is wrapped (emscripten's `trackingDelegate` is FS_DEBUG-only) so every file closed after being opened for writing under `/game` is queued; `saveNow()` (every 20 s, `visibilitychange` hidden, `pagehide`) calls
  `vc2_save_config()` and flushes changed files to IDB. A "Clear saved settings and scores" button appears when saves exist. Test mode (`?src=`) neither restores nor saves.
* Tested in headless Chrome 150 on the droplet (bundled page and own-folder page via a synthetic FileList + "Play with saved files"): set DeviceSelect `2P` in game memory, save, reload the page (same profile), the restored ini gives `2P=3` and the value is read back from the game's memory after init (`ptest.js`/`ptest2.js` style: PASS in both modes).
  Not tested: finishing a real run (no real-time bot here), but ranking/book keeping live in the same ini written by the same function.

## wasm-exact (batch 6): the browser build's C matches the original
Baselines (vc2-re-5): Wine HOOKS=none port-format baselines (`tools/port/wine_baseline.sh`, `M1_ROOT=/work/lane-act`, display :93, Wine is fast: arcade-stage1 40 s, freeplay-all 10 min) and near-clip residue files
(hook build with `-DVC2_NCTRACE`, `HOOKS=all`, lane-sys; the trace path is hard-coded `Z:\work\port-plat\nctrace.txt`, so one run at a time; `nc_residue.py`) for all 16 recordings. The default native port replays
identical on arcade-stage1, proving-ground, menus, arcade-stage2, rec7-b (sanity of the new baselines).
Fixes (the wasm build now replays state+draw identical, see the table; native PORTC+PORTNC state-identical on all but rec7-b, see below):
1. **`re_SprCache_PrintNumber` portable C (misc_b5.c), the t1301 divergence.** The original tests `[esp+0x13]` right after `call Num_ToBcd` and *before* `add esp,4`, i.e. the pad byte (always nonzero), not the step's high byte. So it ALWAYS takes the
   right-align branch (the leading-zero strip loop is dead code) and pads advance the cursor even for a positive step. The C had assumed the sign test. Not a stale-stack read.
2. **x87 semantics on wasm** (the wasm-only divergences). (a) The original runs at cw 0x27f (53-bit mantissa, extended exponent) and evaluates float expressions in extended precision; clang/wasm uses f32 per op and binary128 `long double`.
   `cmake/port_wasm.cmake`: `-ffp-eval-method=extended` for src/game (FLT_EVAL_METHOD 2, like gcc -mfpmath=387) plus `--wrap=__addtf3/__subtf3/__multf3/__divtf3` onto `src/port/wasm_x87.c`, which rounds each binary128 result to 53 bits (nearest-even,
   `VC2_X87_BITS`) and returns the x87 "real indefinite" NaN (sign set, float 0xffc00000) for invalid operations (0/0: Osc_Step, arcade-stage3 t3063 / rec7-b t1802). (b) musl's binary128 `rintl/atan2l/sqrtl` are written in long double
   arithmetic (`x + 2^112 - 2^112`), which the rounding wrap breaks: `vc2_rintl/vc2_atan2l/vc2_sqrtl` (double based) in wasm_x87.c, used by Math_Atan2, Math_Sqrtf, r3d_fistp. (c) `Math_Atan2` returns 0x8000 for NaN / out of range like `fistps`
   (Enemy_AimAtCamera divides by sin(yaw)=0 -> NaN; proving-ground t2144, f2 t2040, f3 t5682).
   Performance did not change measurably (arcade-stage1 6212 ticks: 35 s with and without).
Method that worked: byte-diff `dump_N.bin` of the native default port (= Wine) against the wasm run (`VC2_DUMPTICK`), `gdb` hardware watchpoint on the divergent address in the native PORTC+PORTNC build (`apt install gdb` on the droplet), then
`fprintf` of the intermediates in a scratch copy of the tree, wasm vs native, diffed.
Native PORTC+PORTNC is not a faithful proxy any more for draw: its near-clip path (asm entry + private stack) leaves junk polygons on arcade-stage2/padhud/rec7-a/legacy-play-route/freeplay-beginner (draw only; state identical) where the wasm
build (persistent frames) is draw-identical. Use the wasm build for the draw bar.
Shared src/game edits (all inside VC2_WASM / VC2_PORTC / VC2_PORTM guards, hook build text unchanged): misc_b5.c (PrintNumber C), math.c (decls + vc2_* use + Atan2 0x8000), r3d.h (`vc2_rintl` in r3d_fistp, wasm branch).
New/changed port files: src/port/wasm_x87.c (new), cmake/port_wasm.cmake (eval-method + wraps).

Results, wasm build (-O2 default of web-opt, node, headless, nc_residue, 2026-11-10): **state AND draw identical to Wine on 15 of 16 recordings**: menus, menu8, rec7-a, rec7-d, padhud, legacy-play-route, arcade-autoselect, arcade-stage1/2/3,
proving-ground/-f2/-f3, freeplay-beginner (32522 ticks, 216 s). Not covered: freeplay-all (76k ticks, not run to the end). Remaining: **rec7-b** state diverges at t1841 (draw identical): one byte of `g_stageObjs+0x29d0` (obj 5 +0x18, the
stack-residue bits of `obj->mode`) is 0x0f in Wine and 0x0d here: the same stale-stack class as InitPartModels (docs/decomp-act.md misc-b33), a spawn path whose callee-frame residue the wasm wrapper does not reproduce; needs a `port_stale` oracle, not done.

## wasm-stale (batch 7): the last wasm divergence (rec7-b t1841) was not stale stack
* **Cause: a wrong portable C, not residue.** `g_stageObjs+0x29d0` is obj 5 `+0x18` (mode), a stage-1 object of type 0x1f, variant 3, spawned at t1841 by `Obj_Init422d90` (0x422d90, act_stage1.c). The original's tail
  dispatches on the variant with `test/je`, `cmp 1`, `cmp 2` only, i.e. it clears mode bit 1 for variants 0, 1, 2; the `VC2_WASM || VC2_PORTC` C used `v >= 0 && v <= 3`, so variant 3 lost bit 1 (0x41a90f in Wine, 0x41a90d here).
  The high bytes (0x41a9 = the InitPartModels return-address residue) were already right. Fix: `v <= 2` (act_stage1.c). Found by diffing `dump_1841.bin` of the native default port (= Wine) against the wasm run (`VC2_DUMPTICK=1841`, `replay_diff.py A B --dumps 1841`) and reading the object's fields from the dump.
* **Proof** (vc2-re-5): wasm -O2 replay vs the Wine baselines, **all 16 recordings state- and draw-identical to Wine** (menus, menu8, rec7-a/b/d, padhud, legacy-play-route, arcade-autoselect, arcade-stage1/2/3, proving-ground/-f2/-f3, freeplay-beginner 32522 ticks, freeplay-all 76268 ticks in 443 s); the native default port is identical on rec7-b, arcade-stage1 and menus; native PORTC+PORTNC is now also state- and draw-identical on rec7-b, arcade-stage1, menus, arcade-stage2, padhud, rec7-a, legacy-play-route (freeplay-beginner: identical state+draw over the first 8704 ticks, run stopped there for time, native is slow).
* **Native PORTC+PORTNC junk polygons (arcade-stage2 t899 call 160, padhud, rec7-a, legacy-play-route, freeplay-beginner), draw only.** Same cause as the web-opt "stack buffers below the frame" bug: with `VC2_PORTNC` the near-clip path makes plain calls
  on the real stack, so the view/screen/HglPoly buffers that `re_R3d_DrawObject` / `re_R3d_DrawModelNearClip` place at `__builtin_frame_address(0) - 0x36b0/0x3cf8` are overwritten by the callees' frames. The in-frame `area[]` variant (previously `#ifdef VC2_WASM`) is now also used for `VC2_PORTNC` (r3d_proj.c, r3d_model.c).
Shared src/game edits: act_stage1.c (`re_Obj_Init422d90`, WASM/PORTC branch), r3d_proj.c and r3d_model.c (guard widened to `VC2_WASM || VC2_PORTNC`). Hook build and the default native port compile the same text as before.

## m7-interp (batch 7): smooth presentation at the display rate (native and WASM)
Port-only. Simulation, state hash and the hashed draw stream (the HGL slot calls) are never touched; interpolation works on a copy of the renderer core's per-tick output. Off by default natively (`VC2_INTERP=1` or the page toggle turns it on).

### 1. How the port paced ticks and frames before
* **Tick rate**: the game ticks every 33 ms (`g_nextTickTime += 0x21` in `port_loop_step`, core_main.c; ~30.3 Hz, there is no 60 fps mode). One tick = one `Game_Frame` + one HGL `Flip` (slot 9: `r_build_frame` -> `rgl_draw` into the FBO -> `plat_present` = blit + `SDL_GL_SwapWindow`). When the loop is behind it runs up to 5 ticks without drawing (`g_skipDraw`, frame skip) and then resyncs.
* **Native**: after the Flip the loop `plat_sleep_ms(nextTick - now)`s, so the window is presented once per tick, 30 fps whatever the monitor does (vsync is on via `hgl_gl.ini vsync=1`, but there is only one swap per tick).
* **WASM**: `emscripten_set_main_loop(cb, 0, 1)` = requestAnimationFrame. A callback that is ahead of schedule returns at once (`g_wait_until`), a due one runs a tick and presents. Frames still reach the canvas at 30 Hz, with up to one rAF of jitter (50 ms gaps at 60 Hz are avoided only because `nextTick` advances by 33 ms, not from "now").

### 2. Design
* **Where**: after `r_build_frame` (screen space, depth-sorted quads), not before projection. Hooking the camera/object matrices would mean re-running the game's projection and culling per display frame (the game projects in software, with C that must stay bit-exact); the HGL boundary already has exactly the data the GPU needs. The cost is that interpolation is per screen-space quad (linear in screen space), which is what a 30 -> 60/120/144 Hz blend of a 33 ms step needs.
* **Matching** (`src/port/interp.c`): the renderer core sorts quads by depth, so output order differs between ticks. `render.c` now also exports, per output quad, `qsrc` (the index of the DrawPoly/DrawSprite call that produced it, i.e. the game's own traversal order, stable between ticks; HUD overlay sprites are numbered separately) and `qsig` (hash of flags + texture id). `interp_push` copies the new tick's frame and walks the previous and the new list in draw-call order, pairing equal signatures. A mismatch re-synchronises with a 16-entry look-ahead (a quad appeared/vanished); beyond that the pair is dropped. Unpaired quads are drawn as in the newest tick.
* **Artefact guards**: a pair is dropped if any vertex moved >= 120 px (view units), if the vertex motions inside the quad differ by > 60 px from their mean (near-plane flips, stretching), or if a coordinate is NaN or beyond +-8192. If < 25% of the 3D quads pair (scene cut, teleport) nothing is blended for that tick: the new picture shows at once. A tick interval outside 5..75 ms (stall, load, pause, frame skip) also disables the blend for that tick. HUD quads (software sprites: sight ring, ammo, score) are paired and blended the same way so they stay in step with the world; colour, UV, flags are always the newest tick's, so animated textures/lighting step at 30 Hz.
* **Timing**: `alpha = (now - flip_time) / 33 ms`, clamped. The Flip presents alpha 0 (the previous tick's picture), later frames move toward the newest, so the picture is one tick (33 ms) behind the simulation: the standard price of interpolation, and the reason it is a switch. Alpha 1 reproduces the plain frame exactly (checked pixel-exact, below).
* **Native** (`plat_interp_wait`, plat_sdl.c): instead of sleeping until the next tick the loop presents blended frames; vsync paces it (display rate: whatever the swap interval gives, 60/120/144). Without vsync it caps itself at `SDL_GetWindowDisplayMode` refresh (`VC2_INTERP_HZ=n` overrides). No new thread; events are still pumped once per tick as before.
* **WASM**: the rAF callback that has no tick due calls `plat_interp_frame()` (draw + present at the current alpha), so frames go out at the display rate and the tick accumulator (`g_wait_until` / `nextTick`) is unchanged. `vc2_set_interp(0|1)` (core_wasm.c) is the page toggle.
* **Controls**: env `VC2_INTERP=0|1|2` (1 = live; 2 = proof mode: the blend is computed at every Flip and drawn once, then the real frame is drawn as without it, also in replay), the play page's "Smooth motion" switch (launcher Settings card and the in-game ⚙ panel, saved in `localStorage` `vc2.smooth`, default on in the page; droplet test mode `?src=` stays off unless `&smooth=1`). Replay (`VC2_INPUT`) and `VC2_HEADLESS=1` never show blended frames.
* Debug: `VC2_INTERP_DUMP=<flip>,<flip>` (+ `VC2_INTERP_DUMP_DIR`) writes `f<flip>_off.ppm` and `f<flip>_a0..a4.ppm` (alpha 0, .25, .5, .75, 1); `VC2_INTERP_STATS=1` / `VC2_PORT_PROF=1` print pairing statistics and costs. The FPS text box (slot 7) is only drawn on the Flip's own present.

### Files
New: `src/port/interp.c`, `interp.h`. Edited (owned): plat_sdl.c, plat.h, core_main.c (2 call sites, marked m7-interp), core_plat_stub.c, core_wasm.c, wasm_shell.html. Shared: `src/render/render.c/.h` (additive `qsrc`/`qsig` outputs; nothing else reads them; the src/hgl_gl plug-in build is unaffected). `src/game` untouched; the hook build is untouched.

### 3. Proof (vc2-re-6, no Wine: HEAD build vs the m7-interp build, same recordings)
* **Native** (`-DVC2_PORT=ON`, gcc -m32, Xvfb :97 + llvmpipe, GL window, `VC2_INTERP=2` = the blend is built at every Flip and drawn, then the plain frame): `hashes.bin` and `draw.bin` are **byte-identical** (`cmp`) to the HEAD build on menus (991 ticks), arcade-stage1 (6212) and proving-ground (9001); `replay_diff.py` says `RESULT identical`.
* **WASM** (emsdk 3.1.74 -O2, node, `VC2_HEADLESS=1`): the HEAD-minus-m7 tree (same tree with the m7 files reverted, so wasm-stale's concurrent src/game edits are in both) vs the m7 build: `hashes.bin` and `draw.bin` byte-identical on menus, arcade-stage1, proving-ground. In headless mode the interpolation code is not reached at all (no GL, no blend), so this shows the build is unaffected rather than the blend; the blend itself is proven side-effect free by the native proof-mode run above. WASM in Chrome (below) ran the live path.
* **Alpha 1 = the plain frame**: at flips 800/1500/2500/4000 of arcade-stage1, `f<n>_a4.ppm` (alpha 1) is pixel-identical to `f<n>_off.ppm` (no bbox of difference). Mean |pixel - newest| over alpha 0 / .25 / .5 / .75 / 1: 3.97 / 3.21 / 2.36 / 1.45 / 0 (flip 800), 8.34 / 7.22 / 5.77 / 3.71 / 0 (1500), 21.77 / 19.37 / 15.49 / 10.07 / 0 (2500, fast pan): monotonic, the blend moves linearly between the two ticks. Pictures: crops of off | alpha 0 | alpha .5 in `extract/tmp/m7-interp/s3/crop2500.png` (the sight ring stays on the enemy because HUD quads are blended too).
* **Pairing statistics** (`VC2_INTERP_STATS=1`, replays): menus 94.4% of the 3D quads paired; arcade-stage1 93.4 / 89.2 / 92.2% (2000-tick windows), proving-ground 91.8-93.2% (137-181 quads per tick, 16-20 cut ticks per 2000); 2-4 delta-rejected quads per tick, 3-4 cut ticks per 2000 in stage 1, 6-18 HUD pairs per tick. The unpaired remainder are quads that appear/vanish or change texture between ticks.
* **Cost** (llvmpipe, software GL; a real GPU is far cheaper): `interp_push` (copy + pair) 0.06-0.09 ms per tick, `interp_blend` 0.03-0.06 ms per displayed frame. A blended frame costs the same as a normal one (`rgl_draw` ~2.4-3.9 ms + present ~5.5 ms here), so presenting at 60 Hz = 2 frames per tick doubles the GL work of the 30 Hz path; real run: `VC2_INTERP=1 VC2_INTERP_HZ=60` presented 240 frames per 120 ticks. At 120 Hz the software rasteriser gives ~90 fps (it is the bottleneck, not the blend). Not measured: a real GPU / 144 Hz display (none on the droplets).
* **WASM in headless Chrome** (swiftshader, real time, `tools/port/run_wasm_cdp.sh`, `?rafstat=1` logs the rAF rate): renders correctly with `VC2_INTERP=1` (screenshot in `extract/tmp/m7-interp/chrome/`), 40-55 blended frames per 120 ticks. rAF drops from 60/s (smooth off) to 38-43/s (on): swiftshader rasterising each frame on the CPU is the limit, so headless Chrome cannot show the 60/144 Hz rate; the ticks stay on their 33 ms schedule (120 ticks in 4.0 s).

### Not done / caveats
* The picture is one tick (33 ms) behind the simulation while smoothing is on. HUD debug text (FPS box) only shows on the tick frame. HUD elements whose texture slot changes between ticks pair by size, not by texture. No extrapolation, no per-frame crosshair (the crosshair is a HUD sprite blended like the rest).
* Native default is off; the web page default is on (checkbox "Smooth motion", saved per browser). Not tested on a real GPU or on a 120/144 Hz screen.
* Tools used (droplet only, not committed): replay and differential scripts in `/work/m7`.

## Web feedback fixes (2026-11-27)
- **Fullscreen slow/laggy**: SDL's resizable canvas followed the CSS size, so fullscreen rendered at the full (HiDPI) screen resolution. The web window is now a fixed
  1280x960 backing store (`VC2_WEB_SCALE`, default 2 x 640x480), not resizable; the page CSS scales it; the page owns fullscreen.
- **Gun position**: the page maps the pointer over the canvas rect to 640x480 (`Module.vc2mx/vc2my`), read every poll; independent of SDL's canvas scaling.
- **Live gun sight**: `re_Cursor_DrawSprite` (VC2_PORT) tags the player's sight quads (`r_quad_tag`, `RFrame.qtag`) and records its curX/curY (`r_sight_xy`).
  At presentation the player-1 sight is moved to the live pointer with the game's own mapping (display only; shots use the tick's position).
  `VC2_INTERP=3` = present at the display rate without blending (the page's "smooth motion" off), so the sight is live with smoothing off too.
- **Smooth-motion texture flicker**: quads were paired by draw order + flags/texture only, so after a quad appeared/vanished, repeated-texture tiles paired with
  their neighbours and slid across in-between frames. Now: the signature includes the quad's UVs; a pair whose motion disagrees with both draw-order neighbours
  is dropped; unpaired 3D quads move with their nearest paired neighbour (no tears between blended and unblended quads).
- Not checked: native compile of the VC2_PORT edits (pro has no i386 headers); hook build untouched (#else keeps the original text).
- **Follow-up (same day)**: user screenshots showed black spikes around car wheels / under cars and partial polygon edges with smooth motion on. Cause: untextured or
  repeated faces (tires, shadow pieces) whose visible set changes every tick paired with differently oriented faces and lerped into twisted bow-tie quads. Pairs
  must now keep their shape: each edge within 30% (+3 px) of its length/direction and the same winding / similar area; otherwise the quad moves rigidly with its
  neighbours. `VC2_INTERP_STATS` reports shape-rejected/tick (stage 1 replay: 7-11/tick). `VC2_INTERP_REPLAY=1` allows the blend during replay (debugging
  with `VC2_INTERP_DUMP`, which now also takes ':' separators for the page env); `VC2_INTERP_DBG` bits disable the UV signature (1), coherence (2), shape (4).
- **System crosshair** (`VC2_HWCURSOR=1`; default on at the time, now part of the Modern HUD and off by default, see "Web HUD modes"): the browser's own pointer, a crosshair image, is the gun sight (zero display latency); the
  game's player-1 sight quads are not drawn. Shots still use the game's tick position (same mapping). The page sets the cursor via a class with `!important`
  because emscripten's SDL writes inline canvas cursors; `plat_mouse_capture` no longer touches the cursor on the web.
- Build note: `index.html` is copied from `src/port/wasm_shell.html` only when vc2port relinks (POST_BUILD); copy it by hand after an HTML-only change.
- **Second follow-up (same day)**: "flickering still there; the on-screen cursor doesn't line up with the in-game cursor".
  - The absolute mouse never ran: `re_Cursor_UpdateMouse` tested `player == 0`, but port 0 (player 1) has player byte 1 (it is the HUD's cursor kind). The
    sight moved by SDL's relative deltas instead (too fast, drifting off the OS pointer). Now `p == INPUT_PORT(0)`.
  - Wrong mapping: the gameplay sight is not `re_Cursor_DrawSprite` (that is the shot flash) but the 16x16 box `re_Cursor_Place` (0x40eb20) draws through
    Gfx_DrawSaturnRect at (ux+2, uy+2)-(ux+18, uy+18), ux = cell*8 + sub, in Saturn units (352x240 across the screen: 640/352 px across, 2 down). The old
    `gx/2+8` used 2 px across. `port_pointer_cell` (input_decode.c) now puts the box centre (ux+10, uy+10) under the pointer; the live-sight offset uses it too.
  - Hiding/moving the sight: `re_Cursor_Place` sets `r_quad_tag` (1 = port 0) and `r_sight_xy` (cursor units); overlay sprites (dynamic textures) carry the tag too.
  - Flicker: model polygons now carry an identity (`r_quad_id`/`r_quad_obj`, r3d_model.c `draw_model` + `R3d_DrawModelNearClip`: model pointer, its draw
    count in the frame, polygon index; near-plane sub-quads a running sub-index; `RFrame.qid/qobj`). interp.c pairs by identity first (hash), then the old
    signature sequence for the rest. Identity pairs skip the coherence and edge-length tests, are rejected only on a winding flip or an edge turning > ~35 degrees;
    an unpaired model polygon borrows motion only from its own model instance. Stage 1 replay, blendable ticks: rejected pairs 27/tick -> 3-7/tick,
    ~640 identity pairs/tick. `VC2_INTERP_DBG` bit 8 disables identities.

### Web page: launcher settings, in-game panel, recording (2026-11-30)

- **Settings** (HUD, enemy rings, smooth motion) are one block (`#settings`). Before play it sits in the launcher's Settings card; `start()` moves it into
  the in-game panel, so both places are the same controls and every change applies live (`vc2_set_hud`, `vc2_set_hwcursor`, `vc2_set_interp`). A choice
  made in the launcher is applied when the game starts.
- **In game** there is no bar over the picture any more: one small ⚙ button in the window's top-right corner opens the panel (settings, Fullscreen,
  Record). When the window isn't 4:3 the button sits in the black side or top bar; at 4:3 it is a faint 34 px circle in the corner. Esc or a click outside closes the panel.
- **Keys the page keeps** (capture phase, never seen by the game; not in test mode `?src=`): F11 fullscreen, F9 record, Esc while the panel is open.
- **Recording** (F9 or the panel's Record button): MediaRecorder on a 2D canvas (4:3, 720 to 1080 lines from the on-screen size) plus the SDL audio
  output (`Module.SDL2.audio.scriptProcessorNode` connected to a `MediaStreamDestination`: effects and music are both mixed there). The WebGL canvas
  has no `preserveDrawingBuffer`, so it can only be read in the task that drew it: the page wraps `requestAnimationFrame` (the game's main loop runs
  in it) and, while recording, instance-level wrappers on the context's draw/clear calls tell whether the callback drew; if so the frame is copied (in
  Modern also the `#hud` canvas and the crosshair at the pointer) and `requestFrame()` is called, at most 60 a second, spread evenly on 120/144 Hz
  displays. Nothing is hooked when not recording. The file is `virtua-cop-2-<date>-<time>.mp4` (Chrome/Edge: H.264 + AAC) or `.webm` (Firefox,
  headless shell: VP9 + Opus), 16 Mbit/s at 1080 lines, held in memory until it is saved, about 120 MB a minute. `window.vc2_rec` = {start, stop, state} for tests.
- Checked in headless Chrome (SwiftShader) on a droplet: launcher at 1400 px and 390 px, smooth off chosen in the launcher reached the game, ⚙ panel,
  Classic -> Modern live, Esc, F9 start/stop: every frame the game drew was captured (53 of 53; SwiftShader draws ~4 fps), Opus audio with game sound
  (mean -17 dB). The 60 fps cap was checked by simulation at 30-240 Hz display rates.

### Web HUD modes: Classic / Modern (2026-11-29)

The Settings block (launcher card, and the in-game ⚙ panel) has **HUD: Classic | Modern** (saved per browser as `vc2.hud`; `?hud=classic|modern`) and, in Modern, **Rings: Subtle | Off**
(`vc2.rings`, `?rings=`).

**Default: Classic (since the public release).** A first-time visitor gets the original picture: the game's own gun sight and HUD, nothing hidden or
redrawn. Modern, and with it the system crosshair (`VC2_HWCURSOR`), is only on by choice: the Settings button (which stores `vc2.hud=modern`) or
`?hud=modern`. The older `vc2.hwcur` key is no longer read. Smooth motion is a separate setting and stays on by default. Test mode (`?src=`) is as
before: the page only passes `VC2_HWCURSOR=1` when `?hud=modern` is given, and without `?hud=` it now also stays Classic after start-up (it used to
switch the Modern presentation on once the runtime was up, which changed pictures but never state or the draw stream).

- **Classic**: the game as it ships: its own sight, revolver drum, hearts, RELOAD banner, lock-on rings, credits and prompts.
- **Modern**: the OS pointer is the crosshair (`VC2_HWCURSOR`, as before); the classic HUD sprites and lock-on rings are hidden at presentation and
  the page draws its own HUD over the canvas (`#hud`, 2D canvas, `vc2hud` in wasm_shell.html): P1/P2 label + score (top corners) with the hit-score
  popup (`+N`, `JUSTICE`) beside it, a small flat revolver drum (chambers = ammo, amber rim at <= 2) with hearts and a small RELOAD (bottom corners),
  small `CREDITS n` (bottom centre), small `PRESS START` prompts, and a thin muted ring per lock-on ring (grey -> sand -> muted red with the shot timer,
  about half the size of the game's ring, which shrinks with it) unless Rings is Off.
- **Which sprites**: found with `VC2_HUD_PROBE=<flip>:<flip>...` (logs every sprite draw of those flips with its sprite-cache layer/slot/definition and
  the player/port records) over the arcade recordings. `misc_b5.c hud_tag_entry` (called by Sprite_FlushBuckets per cache entry) tags by definition
  pointer: layer 1 drum 0x456c00..0x456e9f (7), heart 0x456ea0 (8), RELOAD 0x457280..0x4572bf (9), CREDIT(S) 0x457400/0x457410 + digit
  0x457590.. at y >= 400 (10), PRESS START 0x457690 (11), popup digits 0x457590.. at y < 100 (12), continue-screen SCORE label 0x457430 (14, noted only);
  layer 2 JUSTICE SHOT 0x4573b0 (13). Lock-on rings: `re_Cursor_Draw` (misc_b35.c, 0x42de60) tags 3 + cursor record and stores its progress in
  `r_ring_t`. Continue / game over / result / menu screens use other definitions and are untouched.
- **Presentation**: `interp_set_hud(1)` hides tags 3..13 in `interp_blend` (moved off screen, restored from the newest tick at the next call) after
  `hud_collect` notes what they showed: presence per side (x of the sprite), heart count, ring circles (bbox of the ring quads in the blended picture,
  so the rings move smoothly) and progress. `plat_sdl.c hud_to_page` adds the numbers from the game records (player +1 state, +2 lives, +0x10 score,
  +0x2c last award, port (+0xc) +0x28 ammo; stage context +0xd credits) and calls `Module.vc2hud` each presented picture. The page mirrors the game's
  own visibility (blinking prompts, HUD off during cut-scenes) because it only draws what the game drew that picture. Read-only: the tags never reach
  game memory or the draw stream. Needs the display-rate presentation (the web build always has it: Smooth motion on = 1, off = 3).
- **Proof**: arcade-stage1 node replay with `VC2_EXCLUDE`: state hashes and draw stream byte-identical to the previous build (arcade-stage2: draw identical).
  Browser replay (droplet, swiftshader) at flips 1500..6000: classic picture unchanged; Modern pictures as designed (`VC2_DUMP_NOHUD=1` also writes
  `f<n>_nohud.ppm` with the HUD and rings left out, for design captures).
- **Not covered**: player 2's drum / hearts definitions are assumed to be the same families as player 1's (no two-player recording); the native port
  has the tags but no Modern HUD (the page draws it).

### Smooth motion: spinning wheels (2026-11-29)

User: "tires still glitching". A car wheel turns more than ~35 degrees a tick, so some of its faces failed the identity shape test (snapped to the
newest tick) while the others were blended between two angles: the tire ring slid off the hub and dark slivers showed under the car. Now the decision
is per model instance (`interp.c` rigid instances): if any identity face of an instance fails the shape test, none of its faces are blended and the
whole instance shows the newest pose moved by its mean motion (mean over all its matched faces: the rotation cancels, the hub's travel is left), so
it glides with the car and only its spin steps at 30 Hz. Stage 1 replay: 1-12 such instances on ~950 of 6200 ticks (car wheels, fast-swinging limbs).
Before/after mid-blend crops at flips 1080, 1100, 2250: the wheels stay whole. `VC2_INTERP_DBG` bit 16 turns it off, bit 32 logs the count per tick.

### Smooth motion: look-alike enemies (2026-11-29)

User: stage 3, several black-suited enemies on screen, one dying: "the smoothing is ... confusing the live player with the dead player". Polygon
identities numbered the instances of a model by draw order (render.c `r_model_base`), and a dying enemy blinks (drawn every other tick), so the
enemies drawn after it swapped numbers each tick and their limbs blended toward another enemy (scattered limbs, a body missing mid-blend). Now
`r_model_base` keeps the model hash in bits 11..31 and the draw count in bits 1..10, polygon identities are `obj ^ an even per-polygon term` (sub-quads
too), and `interp.c match_instances` renumbers each newest instance to the previous tick's instance of the same model nearest on screen (centroid
+ depth, greedy closest first, within maxd); an instance without a partner gets an unused number and shows unblended (the blink stays a blink).
Stage 3 replay: the old numbering was wrong on 866 ticks (alternating runs at 1206-1222, 1946-1962, 2799-2807 = the deaths); old vs new blend at
flips 1207-1219, 1949-1953, 2800-2804: limbs no longer scatter. Replay state identical to the previous build. `VC2_INTERP_DBG` bit 64 turns it off;
bit 32 also logs renumbered / swapped instances per tick.
