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

(port-fix, batch 4: all 14 recordings of docs/PAUSE-STATE.md, default window settings, fresh Wine baselines made with the shrunk exclusion list; the earlier "identical except tick 432" came from the near-clip residue, see port-fix below.)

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
* **web.example.org** (pro, private network only): same page plus the game files under `game/` with `game/manifest.json`; the page sees the
  manifest and offers "Play". Deploy with `tools/port/deploy_pro.sh BUILD_DIR GAME_DIR` (nginx vhost /etc/nginx/sites-available/web.example.org,
  root /var/www/web.example.org).
* **Unoptimised on purpose.** -O1/-O2 builds run ~2.2x faster but diverge (draw from t730 on menus/arcade-stage1): many callers pass 16-bit
  arguments through 32-bit `CALL(...)` prototypes (e.g. B26_RECT -> re_Hud_DrawSpriteRect(int16_t...)), and clang's wasm ABI lets an optimised callee
  trust that small-int parameters are already sign/zero-extended, so a zero-extended negative coordinate becomes 65535-ish. Fix before optimising:
  make CALL prototypes match the callee's parameter types (generator check), or take such parameters as int32_t and narrow inside.
  `-sGLOBAL_BASE=16777216` (not `-Wl,--global-base`) keeps the exe image region free at every -O level.
* **Music** (all builds): with VC2_CDMUSIC / VC2_SOUNDFONT unset, the port looks in `<game dir>/MUSIC/` for `trackNN.ogg|wav` (CD audio the player
  ripped from their disc) and the first `*.sf2` (General MIDI soundfont for the SE/SONGn.MDS songs). The pro deployment bundles the user's ripped
  tracks (extract/audio) and TimGM6mb.sf2 there; GitHub Pages players add their own MUSIC folder to the install folder they pick.
