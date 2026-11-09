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
