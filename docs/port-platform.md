# Portable build: platform layer and import table (port-plat)

Status 2026-11-09. Scope: everything the original exe gets from Windows (KERNEL32, USER32, COMCTL32, WINMM, DINPUT, DSOUND) and the
HGL renderer plug-in, reimplemented on SDL2 + libc for the native Linux i386 target (M5). Code: `src/port/plat_*.c|h`,
`src/port/imports_*.c`, generated `src/port/imports_table.c`. Proven in isolation by `src/port/plat_test.c` (section 5).

## 1. How the game reaches the outside world

* **Import table slots.** The exe's IAT is at 0x8072a0..0x8074ac (127 slots: 70 KERNEL32, 41 USER32, 13 WINMM, 1 each COMCTL32 ord 17,
  DINPUT, DSOUND). Game C reads them as `*(fn**)0x80xxxx` (`IAT(...)` macros in misc_b*.c) or, for about ten files, calls the Win32 name
  directly (`CreateFileA`, `GetPrivateProfileIntA`, ...). `port_imports[]` serves the first form (port-core copies `fn` into a fake IAT
  image at `iat_va`); every function is also an exported symbol with its real Win32 name, so the second form links against
  `src/port/plat_win32.h` (a minimal windows.h shim: types, constants, prototypes) with no table.
* **jmp thunks.** Five `jmp [IAT]` stubs live in the exe code and are CALLed by address from game C: 0x448788 DirectInputCreateA,
  0x44878e DirectSoundCreate, 0x449d9d GetOEMCP, 0x449db2 GetACP, 0x44cb6c RtlUnwind. `port_thunks[]` lists thunk VA -> slot VA; port-core's
  CALL redirection must map them to the matching `port_imports` entry (only the first two are used by ported code).
* **Calling convention.** All imports are `__stdcall` (wsprintfA: cdecl). `PSTD` also carries `force_align_arg_pointer`: game C is built
  with `-mpreferred-stack-boundary=2`, so an import can be entered 4-byte aligned, while SDL/libc/Mesa use `movaps` (the isolation test
  segfaulted inside SDL_CreateWindow before this). Keep that attribute on every new import.
* **HGL plug-in.** The exe finds renderers with `FindFirstFileA("HGL_*.dll")`, `LoadLibraryA`, `GetProcAddress("hGetDLLName"/"hFunc")`.
  Our `FindFirstFileA` shows exactly one match, the built-in `HGL_GL.DLL`; `LoadLibraryA` of that name returns a fake module whose
  `GetProcAddress` yields `plat_hGetDLLName` / `plat_hFunc` (plat_sdl.c), whose 15 slots are the ones of `src/hgl_gl/hgl_gl.c` with
  WGL/Win32 replaced by SDL (window, GL 3.3 core context via `SDL_GL_GetProcAddress` -> `rgl_load`, swap). Renderer core
  (`src/render/render.c`, `rgl.c`) is used unchanged. `vcop2.ini [GraphicDevice] Dllname/Devicename` are forced to `OpenGL` / empty when read
  (a Windows ini that says "Direct Draw" still selects it). Config: `hgl_gl.ini [hgl_gl]` (same keys as the Windows plug-in; render size default
  0 = follow the window) plus env `VC2_WINDOW_W/H`, `VC2_RENDER_W/H`, `VC2_VSYNC`, `VC2_DUMP_FRAME=N` (writes `vc2_frame.ppm`).
* **Data image.** `CreateDevice` is called with GUID pointers 0x44ded0 / 0x44dee0 (inside the exe's code section); both are recognised by
  address, so no exe bytes are needed for them, but the port-core data image should still contain .text/.rdata constants other C reads.

## 2. Platform API (src/port/plat.h)

`plat_set_game_dir(dir)` / `VC2_GAME_DIR` (VCOP2 or VCOP2/PROJECT), `plat_init()`, `plat_pump()` (SDL events -> `plat_input` + message queue, returns 1
after quit), `plat_present()`, `plat_ticks_ms()` (= `timeGetTime`), `plat_sleep_ms()`, `plat_shutdown()`. Window creation is lazy: the game's own
`RegisterClassA` + `CreateWindowExA` (sends `WM_CREATE` synchronously) creates the SDL window; `HGL Init` creates the GL context.

* **Messages.** `PeekMessageA` pumps SDL and returns queued messages (`WM_ACTIVATEAPP`, `WM_PAINT`, `WM_LBUTTONDOWN/UP`, Alt+Enter as
  `WM_SYSKEYDOWN` VK_RETURN with the alt bit) and finally `WM_QUIT`; `DispatchMessageA` calls the registered window proc. WinMain and MainWndProc
  (0x40d5a0 / 0x40d950) are not ported (parked), so port-core's own main loop either replaces them or runs this message path.
* **Input.** DirectInput is a real COM vtable implementation (imports_dinput.c): keyboard GetDeviceState = 256 bytes indexed by DIK scancode (SDL
  scancode -> AT set 1 table in plat_sdl.c), mouse = DIMOUSESTATE with relative `lX/lY/lZ` + 4 buttons (the gun: left = trigger; the button roles are the
  game decoder's business). Absolute 640x480 position is also kept in `plat_input.mouse_x/y`. Acquiring the mouse turns on SDL relative mouse mode.
  Joystick: `joyGetPosEx`/`joyGetDevCapsA` report no device.
* **Files.** Handles are table indices (`0x1000 + 4*i`), backed by stdio. Paths: `\` -> `/`; relative to PROJECT (the original cwd); `X:\VCOP2\...`
  and `X:\...` map into the install (VCOP2 = parent of PROJECT); every component is matched case-insensitively against the real directory; missing
  tails are kept verbatim so create works. `\\.\segajoy.vxd` fails. `GetLogicalDrives` reports drive Z: as a CD-ROM holding the install, so
  `Cd_FindDrive` succeeds, `g_cdRoot` = `Z:\vcop2\` resolves into the install and `Cd_CheckDisc` never opens its dialog.
  `GetModuleFileNameA` returns `C:\VCOP2\PROJECT\PPJ2DD.EXE` (the game cuts it at the last `\` to build the ini path).
* **ini.** `GetPrivateProfileInt/String`, `WritePrivateProfileString` parse/rewrite the file in place (case-insensitive, CRLF kept).
* **Memory.** `GlobalAlloc/Lock/Handle/Free` (handle == data pointer, 16-byte header), `VirtualAlloc` (mmap), file mappings (whole-file copy).
* **PG_STG*.DLL.** `imports_pe.c` is a ~100-line PE32 loader: maps sections, applies relocations, resolves imports by name against
  `port_imports`, does not run DllMain/CRT start-up. `GetPGDLLInfo` runs natively (verified on PG_STG1.DLL). Any other DLL (HGL_D3D, HGL_DD, DDGL,
  DPCTRL, WINCPUID) is refused with ERROR_MOD_NOT_FOUND: no netplay.
* **Audio.** DirectSound is a software mixer (imports_dsound.c): static secondary buffers from CreateSoundBuffer (Lock/Unlock), DuplicateSoundBuffer shares
  PCM, Play (looping), Stop, SetVolume (1/100 dB), SetPan, SetFrequency, GetStatus; 8/16-bit mono/stereo at any rate, nearest-sample resampling to
  44.1 kHz s16 stereo, mixed in the SDL audio callback (`SDL_AUDIODRIVER=dummy` works). If no audio device exists `DirectSoundCreate` fails like a
  machine without a sound card (the game then runs silent).

## 3. Not done / blockers for port-core

1. **Music.** Done in batch 3 (section 8): MIDS songs through TinySoundFont when `VC2_SOUNDFONT` is set, CD tracks from ripped files when `VC2_CDMUSIC` is set; silent otherwise.
2. **HGL extras.** Done in batch 3 (section 9): splash bitmaps, FPS text, 640x480 window. Slot 5 (config dialog) is still a no-op.
3. **Dialogs/menus.** `DialogBoxParamA` returns 0 without showing anything (settings, statistics, netplay dialogs); menu calls are accepted and ignored.
4. **Time.** `timeGetTime` is `SDL_GetTicks`; the original WinMain busy-waits on it. A port main loop should `plat_sleep_ms` instead.
5. **COMCTL32 ord 17 (InitCommonControls)** and all CRT slots are "unused" (a logging stub); WinMain-only imports are implemented (window, messages)
   but untested against the real WinMain because it is not ported.
6. `GetModuleHandleA`, `GetCommandLineA`, `Heap*`, `GetStartupInfoA`, ... are CRT start-up and unused once the CRT is libc.
7. Fullscreen is `SDL_WINDOW_FULLSCREEN_DESKTOP` via slot 2; the original's mode list / resolution clamp is not emulated.
8. The `-m32` toolchain needs `gcc-multilib libsdl2-dev:i386 libgl-dev:i386` (installed on vc2-re-4).

## 4. Import inventory

"used-by" = textual references in `src/game` (slot VA or API name, comments included; 0 means ported C never touches it).
Status: **implemented** = real behaviour; **stubbed** = accepted with a faithful failure/no-op result; **unused** = not reachable from ported C (logging stub).
Regenerate with `python3 src/port/gen_imports.py <PPJ2DD.EXE> <repo>` (writes `imports_table.c`; table below from the same run).

| slot VA | dll!name | used-by | status |
|---|---|---|---|
| 0x008072b8 | KERNEL32.dll!FindFirstFileA | 3 | implemented |
| 0x008072bc | KERNEL32.dll!FindNextFileA | 2 | implemented |
| 0x008072c0 | KERNEL32.dll!GetProcAddress | 7 | implemented |
| 0x008072c4 | KERNEL32.dll!LoadLibraryA | 5 | implemented |
| 0x008072c8 | KERNEL32.dll!lstrcpyA | 2 | implemented |
| 0x008072cc | KERNEL32.dll!FindClose | 2 | implemented |
| 0x008072d0 | KERNEL32.dll!FreeLibrary | 6 | implemented |
| 0x008072d4 | KERNEL32.dll!lstrcmpA | 2 | implemented |
| 0x008072d8 | KERNEL32.dll!CloseHandle | 12 | implemented |
| 0x008072dc | KERNEL32.dll!ReadFile | 8 | implemented |
| 0x008072e0 | KERNEL32.dll!GlobalAlloc | 5 | implemented |
| 0x008072e4 | KERNEL32.dll!GetFileSize | 4 | implemented |
| 0x008072e8 | KERNEL32.dll!CreateFileA | 9 | implemented |
| 0x008072ec | KERNEL32.dll!ReleaseMutex | 0 | unused |
| 0x008072f0 | KERNEL32.dll!WaitForSingleObject | 0 | unused |
| 0x008072f4 | KERNEL32.dll!GlobalFree | 7 | implemented |
| 0x008072f8 | KERNEL32.dll!GetPrivateProfileIntA | 9 | implemented |
| 0x008072fc | KERNEL32.dll!WritePrivateProfileStringA | 2 | implemented |
| 0x00807300 | KERNEL32.dll!_lclose | 1 | implemented |
| 0x00807304 | KERNEL32.dll!_lopen | 1 | implemented |
| 0x00807308 | KERNEL32.dll!GetDriveTypeA | 1 | implemented |
| 0x0080730c | KERNEL32.dll!lstrcatA | 1 | implemented |
| 0x00807310 | KERNEL32.dll!GetLogicalDrives | 1 | implemented |
| 0x00807314 | KERNEL32.dll!GlobalLock | 2 | implemented |
| 0x00807318 | KERNEL32.dll!GetLastError | 3 | implemented |
| 0x0080731c | KERNEL32.dll!lstrlenA | 2 | implemented |
| 0x00807320 | KERNEL32.dll!DeviceIoControl | 4 | stubbed |
| 0x00807324 | KERNEL32.dll!UnmapViewOfFile | 1 | implemented |
| 0x00807328 | KERNEL32.dll!LocalFree | 0 | unused |
| 0x0080732c | KERNEL32.dll!MapViewOfFile | 1 | implemented |
| 0x00807330 | KERNEL32.dll!CreateFileMappingA | 1 | implemented |
| 0x00807334 | KERNEL32.dll!LocalAlloc | 0 | unused |
| 0x00807338 | KERNEL32.dll!GetPrivateProfileStringA | 6 | implemented |
| 0x0080733c | KERNEL32.dll!lstrcmpiA | 2 | implemented |
| 0x00807340 | KERNEL32.dll!GlobalHandle | 5 | implemented |
| 0x00807344 | KERNEL32.dll!CreateMutexA | 0 | unused |
| 0x00807348 | KERNEL32.dll!GlobalUnlock | 3 | implemented |
| 0x0080734c | KERNEL32.dll!GetACP | 0 | unused |
| 0x00807350 | KERNEL32.dll!GetEnvironmentStringsW | 0 | unused |
| 0x00807354 | KERNEL32.dll!FreeEnvironmentStringsW | 0 | unused |
| 0x00807358 | KERNEL32.dll!WideCharToMultiByte | 0 | unused |
| 0x0080735c | KERNEL32.dll!MultiByteToWideChar | 0 | unused |
| 0x00807360 | KERNEL32.dll!FreeEnvironmentStringsA | 0 | unused |
| 0x00807364 | KERNEL32.dll!GetEnvironmentStrings | 0 | unused |
| 0x00807368 | KERNEL32.dll!RtlUnwind | 0 | unused |
| 0x0080736c | KERNEL32.dll!GetCurrentProcess | 0 | unused |
| 0x00807370 | KERNEL32.dll!UnhandledExceptionFilter | 0 | unused |
| 0x00807374 | KERNEL32.dll!ExitProcess | 0 | unused |
| 0x00807378 | KERNEL32.dll!GetVersion | 0 | unused |
| 0x0080737c | KERNEL32.dll!TerminateProcess | 0 | unused |
| 0x00807380 | KERNEL32.dll!GetStartupInfoA | 0 | unused |
| 0x00807384 | KERNEL32.dll!GetCPInfo | 0 | unused |
| 0x00807388 | KERNEL32.dll!GetOEMCP | 0 | unused |
| 0x0080738c | KERNEL32.dll!GetCommandLineA | 0 | unused |
| 0x00807390 | KERNEL32.dll!LCMapStringW | 0 | unused |
| 0x00807394 | KERNEL32.dll!GetFileType | 0 | unused |
| 0x00807398 | KERNEL32.dll!GetStdHandle | 0 | unused |
| 0x0080739c | KERNEL32.dll!SetHandleCount | 0 | unused |
| 0x008073a0 | KERNEL32.dll!HeapCreate | 0 | unused |
| 0x008073a4 | KERNEL32.dll!GetModuleFileNameA | 2 | implemented |
| 0x008073a8 | KERNEL32.dll!HeapDestroy | 0 | unused |
| 0x008073ac | KERNEL32.dll!VirtualFree | 0 | implemented |
| 0x008073b0 | KERNEL32.dll!WriteFile | 0 | implemented |
| 0x008073b4 | KERNEL32.dll!HeapFree | 0 | unused |
| 0x008073b8 | KERNEL32.dll!HeapAlloc | 0 | unused |
| 0x008073bc | KERNEL32.dll!VirtualAlloc | 3 | implemented |
| 0x008073c0 | KERNEL32.dll!GetStringTypeA | 0 | unused |
| 0x008073c4 | KERNEL32.dll!GetModuleHandleA | 0 | unused |
| 0x008073c8 | KERNEL32.dll!GetStringTypeW | 0 | unused |
| 0x008073cc | KERNEL32.dll!LCMapStringA | 0 | unused |
| 0x008073d4 | USER32.dll!SetWindowTextA | 1 | implemented |
| 0x008073d8 | USER32.dll!KillTimer | 1 | stubbed |
| 0x008073dc | USER32.dll!LoadAcceleratorsA | 0 | stubbed |
| 0x008073e0 | USER32.dll!MessageBoxA | 1 | stubbed |
| 0x008073e4 | USER32.dll!SetTimer | 2 | stubbed |
| 0x008073e8 | USER32.dll!PostQuitMessage | 6 | implemented |
| 0x008073ec | USER32.dll!GetClientRect | 0 | implemented |
| 0x008073f0 | USER32.dll!DestroyWindow | 0 | implemented |
| 0x008073f4 | USER32.dll!WinHelpA | 0 | stubbed |
| 0x008073f8 | USER32.dll!DrawMenuBar | 0 | stubbed |
| 0x008073fc | USER32.dll!DefWindowProcA | 2 | implemented |
| 0x00807400 | USER32.dll!LoadIconA | 0 | stubbed |
| 0x00807404 | USER32.dll!CreateWindowExA | 0 | implemented |
| 0x00807408 | USER32.dll!RegisterClassA | 0 | implemented |
| 0x0080740c | USER32.dll!GetSystemMetrics | 0 | implemented |
| 0x00807410 | USER32.dll!ShowCursor | 6 | stubbed |
| 0x00807414 | USER32.dll!SetForegroundWindow | 1 | stubbed |
| 0x00807418 | USER32.dll!UpdateWindow | 0 | stubbed |
| 0x0080741c | USER32.dll!PostMessageA | 1 | implemented |
| 0x00807420 | USER32.dll!EndDialog | 14 | stubbed |
| 0x00807424 | USER32.dll!SendMessageA | 8 | implemented |
| 0x00807428 | USER32.dll!GetDlgItem | 9 | stubbed |
| 0x0080742c | USER32.dll!ShowWindow | 1 | implemented |
| 0x00807430 | USER32.dll!DialogBoxParamA | 10 | stubbed |
| 0x00807434 | USER32.dll!DestroyMenu | 1 | stubbed |
| 0x00807438 | USER32.dll!TranslateMessage | 0 | implemented |
| 0x0080743c | USER32.dll!DispatchMessageA | 0 | implemented |
| 0x00807440 | USER32.dll!AppendMenuA | 1 | stubbed |
| 0x00807444 | USER32.dll!SetFocus | 11 | stubbed |
| 0x00807448 | USER32.dll!CreateMenu | 1 | stubbed |
| 0x0080744c | USER32.dll!GetMenu | 5 | stubbed |
| 0x00807450 | USER32.dll!InsertMenuA | 1 | stubbed |
| 0x00807454 | USER32.dll!SetDlgItemTextA | 3 | stubbed |
| 0x00807458 | USER32.dll!wsprintfA | 31 | implemented |
| 0x0080745c | USER32.dll!CheckMenuItem | 3 | stubbed |
| 0x00807460 | USER32.dll!EnableMenuItem | 13 | stubbed |
| 0x00807464 | USER32.dll!EnableWindow | 1 | stubbed |
| 0x00807468 | USER32.dll!CheckRadioButton | 11 | stubbed |
| 0x0080746c | USER32.dll!TranslateAcceleratorA | 0 | implemented |
| 0x00807470 | USER32.dll!PeekMessageA | 0 | implemented |
| 0x00807474 | USER32.dll!LoadCursorA | 0 | stubbed |
| 0x0080747c | WINMM.dll!midiOutPrepareHeader | 2 | stubbed |
| 0x00807480 | WINMM.dll!midiOutReset | 2 | stubbed |
| 0x00807484 | WINMM.dll!midiOutUnprepareHeader | 2 | stubbed |
| 0x00807488 | WINMM.dll!midiStreamClose | 2 | stubbed |
| 0x0080748c | WINMM.dll!midiStreamPause | 3 | stubbed |
| 0x00807490 | WINMM.dll!midiStreamOpen | 2 | stubbed |
| 0x00807494 | WINMM.dll!midiStreamProperty | 2 | stubbed |
| 0x00807498 | WINMM.dll!midiStreamOut | 4 | stubbed |
| 0x0080749c | WINMM.dll!midiStreamRestart | 3 | stubbed |
| 0x008074a0 | WINMM.dll!joyGetDevCapsA | 1 | stubbed |
| 0x008074a4 | WINMM.dll!joyGetPosEx | 3 | stubbed |
| 0x008074a8 | WINMM.dll!mciSendCommandA | 4 | stubbed |
| 0x008074ac | WINMM.dll!timeGetTime | 17 | implemented |
| 0x008072a8 | DINPUT.dll!DirectInputCreateA | 1 | implemented |
| 0x008072b0 | DSOUND.dll!DirectSoundCreate | 0 | implemented |
| 0x008072a0 | COMCTL32.dll!ord17 | 0 | unused |

## 5. Isolation test

`src/port/plat_test.c` + `src/port/plat_test.mk` (no change to CMakeLists.txt). On vc2-re-4:

    rsync -a --exclude extract --exclude 'build*' --exclude .git ./ root@203.0.113.11:/work/port-plat/repo/
    cd /work/port-plat/repo && make -f src/port/plat_test.mk          # gcc -m32 -> build-plat/plat_test
    Xvfb :97 -screen 0 1024x768x24 +extension GLX &
    DISPLAY=:97 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 build-plat/plat_test /work/game/VCOP2     # 50 checks, 0 failed

Covers: case-insensitive/relative/drive-letter file access through the table, Cd_FindDrive logic, `PG_STG*.DLL` / `HGL_*.dll` enumeration, ini
read/write/override, PE loading + `GetPGDLLInfo`, RegisterClass/CreateWindow (WM_CREATE), the HGL path (`LoadLibrary("HGL_GL.DLL")` -> `hFunc` -> all
15 slots; a textured poly and a sprite rendered through render.c/rgl.c on llvmpipe, 64000 red pixels = 240x240 + 80x80 exactly), injected SDL key/mouse
events read back through the DirectInput vtables and the message queue, and a 440 Hz DirectSound buffer mixed through the SDL dummy audio driver.

## 6. Ownership / hook-build safety

Only new files under `src/port/` and this document; no edit to `src/game`, CMake or the hook build, so `vc2re.dll` is unaffected.

## 7. Batch 2 (port-wnd): window procedure, pacing, proof of play

Status 2026-11-09. `vc2port` now runs title -> mode select -> stage select -> arcade stage 1 (briefing "FILE1. BIG CHASE!", then gameplay with
enemies, crosshair, life marks, RELOAD, credits) under Xvfb with scripted input, ~3300 frames, and shuts down cleanly (WM_CLOSE -> WM_DESTROY ->
Config_SaveIni, exit code 0).

* **WinMain / MainWndProc** (`src/port/core_main.c`, whole file is port-wnd's): written from the decompile, same order as the original: Locale_InitDefault,
  Net_CheckLobby, the **real** Cd_CheckDisc (drive Z: is a CD holding the install, so the lobby path is not taken; -1 aborts), RegisterClassA +
  CreateWindowExA (sends WM_CREATE: ini, HGL plug-in enumeration/selection, PG_STG DLLs), ShowWindow, Game_Init, the posted 0x9c50 only if the CD check
  failed or a lobby exists, then the PeekMessage loop with the 33 ms tick. The window proc handles WM_CREATE, WM_DESTROY (Hgl/DInput/Snd shutdown, Music_Stop,
  Config_SaveIni, PgStg_FreeAll, PostQuitMessage), WM_ACTIVATE(APP), WM_PAINT (HGL slot 4), WM_CLOSE, WM_POWER, WM_SYSKEYDOWN (Alt+Enter toggles windowed /
  full screen through HGL slot 2, Alt+F4), WM_SYSCOMMAND, WM_TIMER, WM_INITMENU, WM_MENUSELECT, WM_ENTERMENULOOP and every WM_COMMAND id (0x9c41..0x9c54, HGL plug-in
  menu ids). Dialogs stay stubbed (DialogBoxParamA returns 0), so the dialog commands pause/resume and do nothing else. WM_WINDOWPOSCHANGING (0x46) just returns 0:
  the SDL window is the client area.
* **SDL events -> messages** (`plat_sdl.c`): SDL_QUIT / window close post WM_CLOSE (`plat_request_close()`), focus changes post WM_ACTIVATE + WM_ACTIVATEAPP,
  left button posts WM_LBUTTONDOWN/UP, Alt+Enter posts WM_SYSKEYDOWN. `DefWindowProcA(WM_CLOSE)` calls DestroyWindow.
* **Pacing**: the busy-wait on timeGetTime became `plat_sleep_ms(next_tick - now)` (a guard resets a pathological next-tick deadline). An inactive window sleeps 5 ms per turn.
  `VC2_PORT_PROF=1` prints per-frame averages every 120 frames. Measured under Xvfb/llvmpipe (12-core droplet, 1024x768 fullscreen-desktop window):
  Game_Frame 0.4-3 ms, Sprite flush 0.01 ms, r_build_frame 0.02-0.2 ms, rgl_draw 0.3-6 ms (GL is asynchronous, the rest lands in the swap), **present + SwapBuffers
  7-22 ms (the X11 software copy; this is where time goes)**, sleep 17-25 ms: the game holds its **30 ticks/s** (33 ms) and idles about 45 % of every tick. The "~12 fps"
  seen in batch 1 was the busy-wait loop plus the stack creep below (and the frame-skip path), not the renderer.
* **Proof of play** (`plat_autoplay.c`, only active when asked for): `VC2_AUTOPLAY=<script>` (lines `<flip> move dx dy | down|up l|r|m | key <name> down|up|tap | shot <name> | quit`)
  injects SDL events with SDL_PushEvent (same path as real input); `VC2_SHOT_DIR=<dir>` + `shot` / `VC2_SHOT_EVERY=<n flips>` write PNGs (own stored-deflate encoder, glReadPixels via
  `rgl_read`). Screenshots stay on the droplet (`/work/port-plat/shots`), never in the repo. Input facts learned: the default 1P device is the **mouse** (`[DeviceSelect] 1P=0`): left = shoot,
  right = reload, **middle = START**; the cursor is relative (about 1.4 x / 2 x the raw delta in x / y).
  Screens verified correct: SEGA logo, AM2 logo, attract demo with the tutorial captions, "PRESS START BUTTON", title (Virtua Squad 2 / Arcade Game / Proving Ground),
  STAGE SELECT (three file pictures, cursor, CREDITS), stage 1 briefing, in-stage 3D with enemies, sight ring, ammo drum, life marks, RELOAD, credits, game over / continue flow.
  Visibly missing at that time (all fixed in batch 3, sections 8 and 9): splash bitmaps, FPS text, window opened fullscreen at the desktop size, music and CD audio silent.
* **Bugs found on the way (all in the platform layer)**:
  1. **Implicit declarations of stdcall imports are cdecl**: `TranslateMessage`, `RegisterClassA`, `CreateWindowExA`, ... were not declared in plat_win32.h, gcc called them as cdecl while
     the callee pops its arguments, so the stack crept up 4 bytes per message-loop turn and the process died (return to 0x5000 = HWND, or a stack pointer stored in g_nextTickTime) as soon as
     a message was dispatched. All the window API used by core_main.c is now declared; `gcc -Wimplicit-function-declaration` over src/port/*.c is clean (run it after adding any import).
  2. `return g_proc(a,b,c,d)` in the 1-argument stdcall `DispatchMessageA` was compiled as a tail jump (callee pops 16 instead of 4): `#pragma GCC optimize("no-optimize-sibling-calls")` in imports_user.c.
  3. GetLogicalDrives/Cd_FindDrive needed the game dir: `plat_game_dir()` falls back to the cwd (the port chdirs to PROJECT).
  4. thunk 0x401c90 (a 5-byte jump to a `ret` stub, called by Scene_Switch) had no entry: core_main plants a `ret` there and `port_resolve` accepts a ret byte.
  5. Locals of port_winmain live in registers: the loop state is `static volatile` and game functions are called through a wrapper that saves ebx/esi/edi/ebp/esp.

## 8. Audio / music (batch 3, port-audio)

Source: `src/port/audio_music.c` (new), `imports_dsound.c` (calls `music_mix`), `plat_sdl.c` (`music_pump`, report), vendored `src/port/third_party/` (tsf.h MIT, stb_vorbis.c MIT/PD, with licences).
No game data, soundfont or audio is in the repo.

What the game plays: CD ids 0x00..0x2c are MCI "cdaudio" tracks (the track number is the id; audio starts at track 2), ids >= 0x2d are `SE\SONGn.MDS`
(`Song_Play` / `Midi_StreamPlay`, only reached in Proving Ground: 0x2d = PG start, 0x2e = PG menu). SFX are DirectSound (section 2) and unchanged.

* **MIDS songs** (`midiStreamOpen/Property/Out/Restart/Pause`, `midiOutPrepareHeader/UnprepareHeader/Reset`; IAT slots 0x80747c..0x80749c, no changes in src/game).
  `VC2_SOUNDFONT=<file.sf2>` (any General MIDI bank) is loaded on the first `midiStreamOpen` (tsf, 64 voices, -9 dB). Without it `midiStreamOpen` returns MMSYSERR_NODRIVER exactly as before and the game plays no songs.
  The stream is a clock inside the audio callback: queued MIDIHDRs are walked event by event (MIDIEVENT delta * tempo / timediv, converted to output frames, split at every event so notes are sample-accurate);
  short messages go to tsf channels (note on/off, CC, program, pitch bend; channel 9 is the drum bank), MEVT_TEMPO changes the tempo, long messages are skipped. A finished header gets MHDR_DONE and its
  `MOM_DONE` is delivered to the game's `Midi_StreamProc` (0x447560) by `music_pump()` on the game thread once per `plat_pump` (never from the audio thread, so game code stays single threaded);
  `midiOutReset` (what the game uses as "stop") returns all headers synchronously. Looping works through the game's own requeue in the callback (a one-frame gap at most).
* **CD audio** (`mciSendCommandA`: OPEN, CLOSE, SET time format, STATUS length/position/mode, PLAY from track, PAUSE, STOP, RESUME).
  `VC2_CDMUSIC=<dir>` with `trackNN.ogg` or `trackNN.wav` (NN = MCI track number, 02, 03, ..., 16 bit PCM wav or any ogg; any rate, resampled to 44.1 kHz stereo). A track is decoded in full when the game asks for its length
  (STATUS_LENGTH always precedes PLAY), played from the mixer, and reports mode playing/paused/stopped for the game's pause/resume logic; the game's own loop timer replays it. Missing files fail the MCI call
  (the game continues silently). Without `VC2_CDMUSIC` MCI open fails as before ("no drive"). Rip the disc to the files with any tool (the droplet test used a python script over the .bin/.cue + ffmpeg to ogg).
* Replay mode (`core_replay.c`) overrides these IAT slots with its own fakes, so the hashed state is unchanged (verify_port.sh arcade-stage1: state identical).
* **Proof (droplet vc2-re-4, headless, `SDL_AUDIODRIVER=disk`, GM bank TimGM6mb.sf2 from the Debian package timgm6mb-soundfont, GPL, test only; ids from the track rip of the game's own disc image):**
  `VC2_PLAT_LOG=1` prints per-second RMS of the MIDI and CD contributions at shutdown (`music: midi rms per second:`) plus event/note/MOM_DONE counters.
  Title -> Proving Ground (auto7.txt, 2700 ticks, 90 s): CD track 2 on the title (RMS 2.7k..4.8k for 8 s), `midiStreamOpen` at flip 662 and MIDI RMS 2.6k..6.8k for the rest of the run (3626 events, 1739 notes, the song loops, 16 MOM_DONE).
  Arcade run (auto4.txt, 1300 ticks): CD tracks 2, 5, 6, 10 played (flips 0, 662, 974, 1132), RMS 1.5k..3.2k per second while playing, 0 between; with both variables unset the same run is silent apart from SFX.

## 9. Visuals (batch 3)

Source: `src/port/plat_overlay.c` (new), `plat_sdl.c`. All drawing is `glBlitFramebuffer` from a texture-backed FBO to the window (no shaders), after the render core's own present.

* **Window.** Opens windowed at `window_width x window_height` (hgl_gl.ini, default 640x480; `VC2_WINDOW_W/H`), resizable, 4:3 letter/pillar-boxed (`aspect=keep`), `VC2_FULLSCREEN=1` for a fullscreen start, Alt+Enter toggles (slot 2).
  The first `SetDisplayMode` call (the ini's mode) is only recorded as the logical mode the game reads back through `GetInfo` (it is hashed game state); later calls toggle the real window state.
* **Splash.** `OPENING.BMP` ("PAUSE...") and `PLEASE.BMP` ("PLEASE WAIT...") are loaded from the install via the `bmpNames` of slot 0 (8/24/32 bit BMP). `Suspend(1)` / `Paint(1)` draw PAUSE (the game only suspends when its logical mode is
  windowed and the window loses focus); PLEASE WAIT is drawn at Init. Autoplay got `blur` / `focus` commands to test it, and scripted shots are served while paused.
* **FPS text.** Slot 7 `DrawText` queues lines (<= 32) drawn at the top-left as a 2x white-on-black box using `stb_easy_font.h` (public domain, vendored). The game shows it after menu 0x9c52: F3 toggles it, or `VC2_SHOWFPS=1` at start.
* Screenshots (`VC2_SHOT_DIR`) are now read from the window's back buffer after the overlay, so they show splash, letterbox and text. Checked: title -> stage select with "30 FPS", pause bitmap, 800x480 window pillarboxed, fullscreen toggle.
