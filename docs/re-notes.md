# Reverse-engineering notes (M0 baseline)

Status: M0 Ghidra baseline, 2026-10-31. Target `PPJ2DD.EXE` (SHA1 `7ace55e8…94a`, US *Virtua Squad 2*).
Tags: **[V]** = verified by reading the decompiled code, **[G]** = a guess that needs confirming
(by debugger, Wine trace or deeper reading).

## 1. Tooling and how to reproduce

- Ghidra 12.2 headless on the DO droplet. **Ghidra 12.2 needs JDK 25.** JDK 21 fails with
  "Unable to prompt user for JDK path", so `openjdk-25-jdk-headless` was installed and
  `JAVA_HOME=/usr/lib/jvm/java-25-openjdk-amd64` is used.
- Project: `/work/ghidra/vc2` (project name `vc2`) holds all 9 modules, auto-analysed with default
  analysers. Function ID (`vsOlder_x86.fidbf`, which ships with Ghidra) names the MSVC CRT well.
- Tarball of the analysed and renamed project: `extract/ghidra/vc2-ghidra-project.tgz`. Decompile
  dumps: `extract/ghidra/decomp/<module>.c` (game code) and `<module>_crt.c` (CRT). CSV exports:
  `extract/ghidra/exports/`. All of `extract/` is gitignored.
- Scripts in `re/ghidra_scripts/` (Java GhidraScripts; `VcUtil.java` is a shared helper):

| Script | Output |
|---|---|
| `LabelCrt.java [0xSTART]` | Tags the CRT tail of `.text` with function tag `CRT`. The tail starts at the first FID-named global function. |
| `ApplyNames.java <csv>` | Applies `re/symbols/names.csv` (our names, functions and globals) to the matching module |
| `ExportFunctions.java <dir>` | `<mod>_functions.csv`: address,size,name,module,is_crt,source,thunk,callers,callees,namespace |
| `ExportImports.java <dir>` | `<mod>_imports.csv`: library,name,ordinal,iat_address,ref_count,referencing_functions |
| `ExportStrings.java <dir>` | `<mod>_strings.csv`: address,length,string,xref_count,xref_functions,xref_addresses |
| `ExportCallGraph.java <dir>` | `<mod>_calls.csv`: direct call edges (indirect calls through slot tables are not resolved) |
| `DecompileAll.java <dir>` | `<mod>.c` + `<mod>_crt.c` |
| `FixChkstk.java` | Sets the stock call-fixup `alloca_probe` on `__chkstk` (see section 2) |
| `SweepFunctions.java <report> [data=0xA-0xB]` | Code sweep of the game `.text` gaps (see section 2); marks padding and leftover jump tables |
| `FindPointerTables.java <csv> [label]` | Finds and labels function-pointer tables in `.data`/`.rdata`, writes `.singles.csv` and `.orphans.csv` (section 7) |
| `RegArgs.java <csv> [fix]` | Register-argument spot check (section 2) |
| `GapReport.java <txt>` | Diagnostic: lists `.text` ranges outside all function bodies |
| `DecompOne.java <addr...>` | Diagnostic: decompile single functions to the log |
| `run_pipeline.sh` | Whole PPJ2DD.EXE pipeline in one headless session (below) |

Typical run (from scratch, about 3 minutes in total on 6 cores):

```sh
export JAVA_HOME=/usr/lib/jvm/java-25-openjdk-amd64 GHIDRA_HEADLESS_MAXMEM=8G
H=/opt/ghidra/support/analyzeHeadless
$H /work/ghidra/vc2 vc2 -import /work/game/VCOP2/PROJECT/*.EXE /work/game/VCOP2/PROJECT/*.DLL -max-cpu 6
$H /work/ghidra/vc2 vc2 -process -noanalysis -scriptPath re/ghidra_scripts \
   -postScript LabelCrt.java -postScript ApplyNames.java re/symbols/names.csv \
   -postScript ExportFunctions.java out -postScript ExportImports.java out \
   -postScript ExportStrings.java out -postScript ExportCallGraph.java out \
   -postScript DecompileAll.java decomp
```

PPJ2DD.EXE has an extended pipeline (M0.5, `re/ghidra_scripts/run_pipeline.sh`, about 10 minutes with `-max-cpu 4`).
Order matters: `LabelCrt.java 0x4487a0` (explicit CRT start, because after the sweep the CRT autodetect is fooled by
a sweep-found function named `__break` at `0x41786f`) -> `FixChkstk` -> `SweepFunctions ... data=0x4476e0-0x448786`
-> `FindPointerTables ... label` -> `ApplyNames` -> `RegArgs ... fix` -> the exporters -> `DecompileAll`.
`SweepFunctions` calls `analyzeAll()` between rounds, so use `-noanalysis` on the command line.
Caveat learned the hard way: do not mark "padding" bytes in gaps before all code is found (a `00`/`90` operand byte
inside undiscovered code becomes a data array and blocks disassembly); `SweepFunctions` only does it at the end.

`re/symbols/names.csv` is the source of truth for the names we assign. `re/symbols/<mod>_functions.csv`
is the exported list after applying them.

## 2. Function counts

| Module | Functions | CRT | Non-CRT | Notes |
|---|---|---|---|---|
| PPJ2DD.EXE | 1646 (was 1266) | 89 | 1557 (was 1177) | CRT = `0x4487a0–0x44cb72` (static libc, MSVC 4.x/5.0). Game code = `0x401000–0x448787`, 269,096 of 292,743 bytes (91.9%) in functions (was 217,291 = 74.2%) |
| HGL_D3D.DLL | 204 | 142 | 62 | 15 slot functions named |
| HGL_DD.DLL | 123 | 75 | 48 | 15 slot functions named |
| DDGL.DLL | 313 | 142 | 171 | Span rasteriser. `DdglFunc(fmt)` returns a 12-entry table per pixel format |
| DPCTRL.DLL | 106 | 74 | 32 | DirectPlay wrapper, 13 exports used by the EXE |
| WINCPUID.DLL | 261 | 254 | 7 | Intel CPUID helper, nearly all CRT |
| PG_STG1/2/3.DLL | 76 each | 75 | 1 (`GetPGDLLInfo`) | Pure data DLLs |

[V] The EXE's CRT is one contiguous tail after the game objects, with no CRT in the game range. FID found
names for 85 of the 89. The other 4 are the `__chkstk` stack probe at `0x448860` (named by hand), an
FP-hook initialiser at `0x4487d0` and two small helpers. The decompiler produces `in_stack_XXXX` garbage
in callers of `__chkstk` (big stack frames such as `R3d_DrawObject`). Fix that in Ghidra by marking
`__chkstk` as a stack-probe, or ignore it.

[V] **`__chkstk` fix (done).** Ghidra 12.2 `x86win.cspec` already ships a call-fixup `alloca_probe`
(pcode `ESP = ESP + 4 - EAX;`) whose targets are matched by function *name*. Our function was named `__chkstk` but the
fixup was never attached, so `FixChkstk.java` sets it with `Function.setCallFixup("alloca_probe")`. Verified: callers
now carry the banner `__chkstk replaced with injection: alloca_probe`, and `R3d_DrawObject` shows real locals
(`undefined1 auStack_36b0 [8000]; auStack_1770 [5996]`, passed to `FUN_00442400` / `R3d_DrawModel`) instead of
`in_stack_000036b4`. `in_stack_` hits in `ppj2dd.c` dropped from 29 to 6. The 6 left are real caller-supplied stack
parameters of two dialog helpers (around `ppj2dd.c` lines 4612 and 50133) whose signatures are still unknown.
Cosmetic leftover: a dead `uStack_4 = 0x4421ca;` return-address store appears in big-frame functions.

**Code sweep (done).** The old gap estimate was wrong in the other direction too: functions with non-contiguous bodies
(switch case chunks) hide gaps if you jump to the function's max address. `SweepFunctions.java` found **+380
functions** (1266 -> 1646 exported) in 3 rounds: 353+16 from `.data` function pointers and from the first non-padding
byte after an INT3 run, then a few follow-on functions. Coverage 74.2% -> 91.9%. What is left (23,647 bytes) is
data: ~11.4 KB of INT3/NOP padding (1480 runs, marked as byte arrays with an EOL comment `padding`), 108 switch
jump tables left in gaps (labelled `tbl_CodePtrs_XXXXXXXX`, pointer arrays) plus their 1-byte case-index tables, and
`0x4476e0–0x448786`, a 4 KB array of 20-byte records `{ptr 0x44def0, index, 0x8000000c|index, 0}` that lives in `.text`
(labelled `tbl_Records_004476e0`, passed to the sweep as `data=`; looks like an id/error-code table, meaning unknown).
Functions found by the sweep keep their `FUN_xxxxxxxx` names. Residual risk: a handful of sweep functions may be
fragments of switch statements whose parent never got a resolved jump table.

**Register arguments (spot check, done).** `RegArgs.java` decompiles every non-CRT function and flags those that read
EAX/ECX/EDX before writing them, then counts how many direct callers load that register in the 12 instructions before the
call. 13 functions flagged, **0 genuine register-argument functions**: all are partial-register reads (a `char`/`short`
returned in AL/AX and re-used, or uninitialised high halves) which Ghidra shows as `in_EAX`. The earlier
`__fastcall` / `__thiscall` labels on `FUN_00403660`, `FUN_0040eb20`, `FUN_00416e8f`, `FUN_00418830` were artefacts of that.
So the game uses plain cdecl; the `short`-typed arguments are pushed as 32-bit values with undefined upper halves
(`CONCAT22(uVar,...)` in the decompile is noise). No signature changes were needed.

**Callers.** 492 game functions have no direct call or jump reference (was 314 of 1171; the sweep added more
table-only code). **361 of them are targets of the 36 pointer tables below**; of the other 131, 112 have a data/other
reference (e.g. `push offset` callbacks) and 19 have no reference at all (`re/symbols/` orphan list is in
`extract/ghidra/tables/pointer_tables.csv.orphans.csv`).

## 3. Program structure (PPJ2DD.EXE)

Toolchain: MSVC 4.x/5.0 static CRT, `WinMain` called from CRT `entry` (`0x448ae0`).
The window class is literally named `"NvTut"` (left over from an nVidia tutorial skeleton).

**This is a Sega Saturn port.** Leftovers include Saturn GFS-style file-request lists, stubbed SMPC/GFS calls
(`0x426a90–0x426cc0` are `return 0` / `return 0x100` stubs), Saturn-style peripheral IDs in the input
decoder, and a fixed 30 Hz game loop. The game logic is presumably close to the Saturn source.

### 3.1 WinMain `0x40d5a0` [V]
1. `CreateMutexA("VirtuaCop2")` single instance → `Locale_InitDefault` → `Net_LoadDpCtrl` probe → `Cd_CheckDisc`.
2. `RegisterClassA("NvTut", MainWndProc)`, `CreateWindowExA` sized for a 640×480 client.
   `WM_CREATE` (in `MainWndProc`) does `Config_LoadIni`, `Hgl_EnumPlugins`, `Hgl_SelectByName`
   (falling back to "Direct Draw"/"default") and `PgStg_LoadAll`.
3. `Ime_Disable`, `LoadAcceleratorsA`, `Game_Init` (`0x4461b0`, sets `g_gameMode = 0`), then the main loop.

### 3.2 Main loop and timing [V]: the key finding for the framerate goal

The loop is inline in WinMain (`0x40d5a0`). Pseudocode:

```c
for (;;) {
  while (!PeekMessage(...)) {
    if (g_appActive) {                              // 0x45961c, cleared by WM_ACTIVATEAPP
      g_tickStartTime = timeGetTime();
      if (!g_cfgFrameSkip) g_nextTickTime = g_tickStartTime + 33;   // no catch-up
      if (timeGetTime() < g_nextTickTime) {         // on time: tick + render
        g_hgl_BeginFrame();                         // slot 8
        Gfx_UpdateViewport();                       // slot 6 GetInfo + projection
        g_skipDraw = 0;
        Game_Frame();                               // ONE logic tick, emits slot 11/12 draws
        Sprite_FlushBuckets();                      // 2D buckets -> slot 12
        g_mainMs = timeGetTime() - g_tickStartTime;
        if (g_showFps) g_hgl_DrawText("%2d FPS[  Main %4dms]");   // slot 7
        frames++;
        g_hgl_Flip(showText);                       // slot 9
        while (timeGetTime() < g_nextTickTime) ;    // busy-wait to the deadline
      } else {                                      // late: tick without rendering
        g_hgl_BeginFrame(); Gfx_UpdateViewport();
        g_skipDraw = 1;  Game_Frame();
        if (g_skippedFrames++ > 4) { g_nextTickTime = timeGetTime(); g_skippedFrames = 0; }
      }
      g_nextTickTime += 33;
    }
    once per second: g_fpsCount = frames;   // capped to 30 for display
  }
  if (msg == WM_QUIT) break; TranslateAccelerator/Translate/Dispatch;
}
```

- **Logic tick = 33 ms, i.e. 30.30 Hz, fixed.** `Game_Frame` runs exactly once per 33 ms deadline,
  and every game timer counts ticks (`g_tickCounter` `0x4cf168`, `g_stageTimer` `0x4db8d8`).
  The arcade ran at 57.5 Hz, so the PC port is the Saturn-style 30 Hz game.
- **Rendering is at most once per tick**, so the PC game is capped at about 30 fps.
- **FrameSkip** (`[System] FrameSkip`, default **1**, toggled by menu id `0x9c4c`), held in `g_cfgFrameSkip`:
  - `1`: a late tick runs `Game_Frame` with `g_skipDraw = 1`. Draw entry points such as `R3d_DrawObject`
    and `R3d_DrawObjectAlt` return early, but `BeginFrame` is still called. On every 6th skip
    (`g_skippedFrames` is not reset by rendered frames) the deadline is re-based to now, so a machine
    that is far too slow stops trying to catch up.
  - `0`: the deadline is re-based every tick, so it never skips. A slow PC runs the game in slow motion.
- The idle loop busy-waits (`timeGetTime` spin) and polls `PeekMessage` without sleeping, so it uses 100% CPU.
- Consequences for the port: the logic must stay at 30.30 Hz (fixed step, 33 ms). Interpolated
  rendering needs (a) a split between logic and draw, which the code already has because draw calls
  can be suppressed by `g_skipDraw`, and (b) previous and current transforms for camera and actors. The
  camera struct `g_camera` (`0x4db8b0`) is copied into the render camera in `Game_Frame` via
  `FUN_00441840`, which is a good interpolation hook point.

### 3.3 Game_Frame `0x446210` [V]
`Saturn GFS poll stub` → `Input_Update` (`0x40beb0`: device poll, netplay sync, two ports) →
copy camera (`FUN_00441840`) → **`Game_ModeDispatch` (`0x436e30`)** → `++g_tickCounter` →
debug print `TIME:` → `Game_FrameEndHook`.

`Game_ModeDispatch` switches on `g_gameMode` (`0x4cf1b4`): 0 = boot (loads common assets),
1–2 = logo/attract, 3–6 = title/select (6 is the attract demo), **7 = Arcade Game: course select (BEGINNER/MEDIUM/EXPERT = FILE 1/2/3) and the arcade stage play itself, observed in Wine (docs/recordings.md)**, 8–9 = front-end menus through table `0x4b6420`,
0xb = stage load (MOT, P_, T_/L_ packs), **0xc = in-game** (in the one session that reached it this was a Versus-like game, probably Proving Ground, not the arcade course) with its own sub-state switch (0..0x1a). The
in-game sub-state 9 is the per-tick gameplay update. In order it calls: player input/gun
(`0x40c7d0`), `Camera_Update` (`0x4296d0`), stage/scene timers, enemy/actor update `Enemy_UpdateAll`
(`0x414b10`, 0x5d0-byte records at `0x52bbe0`), scene events `SceneEvent_Update` (`0x42a2f0`), the task-list runners
`Task_RunPhase10/20` (`0x41bfe0`/`0x41c010`), `Stage_TimedEvents` (`0x401f10`, a large per-stage switch on
`g_stageTimer`), HUD and player state. Mode numbers beyond 0 and 0xc are [G].

### 3.4 HGL renderer plug-in interface [V]
- Discovery: `Hgl_EnumPlugins` (`0x409de0`) runs `FindFirstFile("HGL_*.dll")`, calls
  `hGetDLLName(buf)` (name plus a device list via `DirectDrawEnumerate`) and builds the *Device* menu.
- Selection: `Hgl_SelectPlugin` (`0x40a0e0`) calls `LoadLibrary`, then `hFunc(&g_hgl /*0x52b840*/, deviceName)`,
  which fills **15 slots**. Then it calls `slot0(hInst, hWnd, {"opening.bmp",...}, &g_hglInfo)` and
  `slot2(g_cfgDisplayMode)`. On failure it retries at 640×480×16. Finally it re-uploads any resident
  texture packs via slot 10.
- `g_hglInfo` (`0x52b880`): width, height, bpp, (windowed flag at +0xc), ini path… It is filled from the ini and
  refreshed through slot 6 every tick. Width and height are clamped to 320–640 × 240–480.

| Slot | Offset | Our name | EXE caller(s) | Notes |
|---|---|---|---|---|
| 0 | +0x00 | Init(hInst,hWnd,bmpNames,info) | Hgl_SelectPlugin | |
| 1 | +0x04 | Shutdown() | Hgl_Unload | |
| 2 | +0x08 | SetDisplayMode(fullscreen) | Hgl_SelectPlugin, Alt+Enter in WndProc | |
| 3 | +0x0c | Suspend(flag) | Gfx_SetSuspend (on deactivate) | D3D: leaves exclusive mode [G] |
| 4 | +0x10 | Paint(flag) | WM_PAINT | |
| 5 | +0x14 | ConfigDialog(1) | menu 0x9c41 | device settings dialog |
| 6 | +0x18 | GetInfo(&info) | Gfx_UpdateViewport (every tick), WndProc | |
| 7 | +0x1c | DrawText(str) | WinMain (FPS) | queues ≤32 debug lines |
| 8 | +0x20 | BeginFrame() | WinMain (every tick, also when skipping) | clears with the slot 13 colour |
| 9 | +0x24 | Flip(textFlag) | WinMain | |
| 10 | +0x28 | UploadTexture(tex,pal,a,b,c,id) | Tex_LoadPack, Tex_UploadFromMemory, Hgl_SelectPlugin | 6 args |
| 11 | +0x2c | DrawPoly(poly*) | R3d_* (0x442530..0x445dd0, 8 sites) | screen-space quad, already projected |
| 12 | +0x30 | DrawSprite(spr*) | Gfx_DrawSprite (0x4459d0), 0x444360, 0x445820 | 2D, priority buckets |
| 13 | +0x34 | SetBackColor(&rgb) | Gfx_SetBackColor (0x445cd0) | RGB555 clear colour in the D3D plug-in |
| 14 | +0x38 | SetLight(&rgb) | Gfx_SetLight (0x437bc0) | (0x50,0,0) = "off" special case in D3D |

This agrees with the NeuralF VR proxy (slots 0/6/9/10/11/12/14). It adds slots 1–5, 7, 8 and 13, and shows that
slot 13 is the clear colour. Projection [V]: `Gfx_UpdateProjection` (`0x442100`) computes
`fx = (w/2)/tan(fov/2)` and `fy = 1.5*(h/2)/tan(fov/2)`, which gives `fy = 1.125·fx` at 640×480, from the angle in `0x4cf264`.
The software T&L lives in `0x441000–0x446200`.

### 3.5 File and asset loading [V]
- Path resolution: first `..\BIN\<name>` (relative to `PROJECT\`), then `<cd>\VCOP2\BIN\<name>`, where
  `g_cdRoot = "%c:\vcop2\"` comes from `Cd_FindDrive`. A missing file shows a "not found" MessageBox (`File_OpenBin` `0x426b90`).
- `Asset_LoadFile(name, dest)` (`0x41a490`) calls `File_OpenBin`, then `File_ReadRequests` (`0x426c40`), which reads the
  **whole file** into a **fixed, preallocated destination buffer** (Saturn-style, no malloc).
- File tables are `{char name[16]; void *dest;}` (0x14 bytes each):
  `g_motFileTable` `0x472e90` (MOTCMN…MOTINT), `g_modelFileTable` `0x472f20` (P_COMMON…P_MINI_C),
  `g_camMovFileTable` `0x4733c0`, `g_sceneFileTable` `0x473430` (SCENE10…SCENEAD).
- Loaders: `Asset_LoadMot` `0x41a5e0` (+`Mot_SelectTable`), `Asset_LoadModelPack` `0x41a610`
  (+`Model_RelocatePack`, offset→pointer fixup), `Asset_LoadCamMov` `0x41a660` (index/3),
  `Asset_LoadScene` `0x41a6d0` (+`Scene_Relocate` into `0x556020`), `Asset_LoadCommon` `0x41a750`.
- Textures: `Tex_LoadPack(id)` (`0x40a630`) reads T_xxx.BIN and L_xxx.BIN (table `g_texPackTable` `0x458fe8`,
  0x18-byte entries) into GlobalAlloc buffers and uploads them with HGL slot 10. The renderer owns texture memory.
- Sound: `Snd_Init` `0x437c60` (DirectSound), `Snd_LoadWvp` `0x437ff0` (`SE\sound12.wvp` etc., same
  ..\ then CD fallback).
- Music: `Music_PlayTrack(id)` `0x412780`. For `id ≤ 0x2c` it plays a **Red Book CD track via MCI**
  (`CdAudio_Open` opens "cdaudio") and uses a `SetTimer` for the loop length. For `id > 0x2c` it plays `SE\SONG*.MDS` through a
  MIDI stream (`Song_Play` `0x4475a0`, `Midi_Stream*` `0x447330..`). Pause and resume happen on focus change.

### 3.6 Input [V, details G]
- `DInput_Init` `0x4334e0`: `DirectInputCreateA(…, 0x500)`. The mouse uses DISCL 5 (exclusive|foreground)
  and `GetDeviceState` reads a 16-byte `DIMOUSESTATE` into `0x4cedf8`. The keyboard uses DISCL 6 (non-exclusive) and
  reads 256 bytes into `0x4cee90`. Joysticks use `joyGetPosEx` plus Sega's `segajoy.vxd` (`Joy_Init` `0x433310`).
- Per tick, `Input_PollDevices` `0x426a50` polls the keyboard and mouse, then `Input_ReadPort(&raw, player)` (`0x432840`)
  converts PC devices into **Saturn-style peripheral blocks** for 2 ports. `Input_DecodePort` `0x40bfe0`
  decodes them by peripheral ID (0x02 pad, 0x16, 0x25, 0xe3, 0xff none [G]: the IDs look like Saturn
  pad/analog/gun/mouse). The mouse-as-gun mapping is inside `Input_ReadPort` and is the hook point for SDL.
- Key bindings are DIK scan codes from `[KeyConfig]` (defaults: 1P Up 0x11 'W', Fire 0x2f 'V' …).
- In netplay, `Net_SyncInput` `0x42cc90` exchanges the port blocks through DPCTRL every tick (lockstep).

### 3.7 vcop2.ini [V]
`Config_LoadIni` `0x40609f` reads (and `Config_SaveIni` `0x406eb0` writes) `vcop2.ini` next to the EXE:
`[System] FrameSkip=1, Shading=0`; `[Secret] DebugString=ON` (adds "Main %4dms" to the FPS
text); `[GraphicDevice] Dllname="Direct Draw", Devicename=default, Width, Height, Color(8/16/24/32), Mode=1`;
`[DeviceSelect] 1P, 2P`; `[KeyConfig]`, `[PadConfig]`, `[StickConfig]`, `[MouseConfig]`, `[SSMouseConfig]`,
`[SSDeviceConfig]` (Saturn-device mappings); `[GameSetting] Difficulty, Continue, SightOff, Extra, VC1Mode,
ClearCnt, Mirror, BigHead, Random, Single, GunSelect, ReloadType, GunSpecial, 1PLife, 2PLife, 1PGunExt, 2PGunExt`;
`[BookKeep]` stats; `Language`; per-mode ranking tables `VC1%d_%d`/`VC2%d_%d`.

### 3.8 PG_STG DLLs [V for mechanics, G for purpose]
`PgStg_LoadAll` (`0x409cb0`) loads every `PG_STG*.DLL` and calls `GetPGDLLInfo(&g_pgStgInfo[n])`, which fills a
0x88-byte record. Fields: id, pointers to model, scene and motion data, 16-bit camera and limit values, texture,
palette and upload parameters (+0x30..+0x40), and a name such as "FIELD 1" at +0x48.
`PgStg_BuildList` (`0x41e120`) builds `g_pgStgList` (`0x535700`). In netplay only the IDs both peers have are kept.
The consumer is the mode code around `0x42b730–0x42bc90`. It copies the record fields into
globals and uploads the field's textures with `Tex_UploadFromMemory` (`0x40a8c0`, slot 10). **G:** these are the
playfields for the PC-only network/versus ("PG") mode. They are not used by the arcade story stages.

## 4. Subsystem map (PPJ2DD game code, by address)

MSVC links object files in order, so address ranges roughly follow source files. Each range was
characterised from named anchors, string and import references, and the call graph. The boundaries are approximate [G].

| Range | Subsystem | Funcs | Bytes |
|---|---|---|---|
| 0x401000–0x404000 | Stage scripted events / misc gameplay (`Stage_TimedEvents`) | 37 | 10820 |
| 0x404000–0x405100 | Math: sin/cos LUT, vectors/matrices | 21 | 4072 |
| 0x405100–0x406000 | Win32 option dialogs | 16 | 1899 |
| 0x406000–0x408000 | Config ini load/save, bookkeeping | 11 | 7723 |
| 0x408000–0x409cb0 | Camera math helpers + dialogs | 23 | 4954 |
| 0x409cb0–0x40a990 | Plug-in loading: PG_STG, HGL, texture packs | 14 | 3215 |
| 0x40a990–0x40d5a0 | Input port decode, gun/cursor, player input | 48 | 8413 |
| 0x40d5a0–0x40ea00 | WinMain, WndProc, CD check | 11 | 4074 |
| 0x40ea00–0x412680 | Fades, HUD text/number printing, player HUD | 102 | 11925 |
| 0x412680–0x412d00 | Music: CD audio via MCI | 9 | 1567 |
| 0x412d00–0x418000 | Players, shots, enemy update, effects (task callbacks) | 88 | 14992 |
| 0x418000–0x41a400 | Sprite/frame managers, name entry | 51 | 6992 |
| 0x41a400–0x41a900 | Asset loaders (MOT/P_/CAMMOV/SCENE) | 25 | 1032 |
| 0x41a900–0x41c100 | Camera/light setup, task runner | 40 | 6144 |
| 0x41c100–0x426000 | Actor behaviour callbacks (enemies/props), player state, PG list | 125 | 24470 |
| 0x426000–0x426d00 | Event/task RAM allocator, Saturn API stubs, file I/O | 36 | 2433 |
| 0x426d00–0x42c600 | Camera rail, sprite lists, scene events, PG field mode | 97 | 15431 |
| 0x42c600–0x42d400 | Netplay glue (DPCTRL.DLL) | 18 | 2918 |
| 0x42d400–0x432800 | Actor behaviour callbacks (stage objects/bosses?) | 81 | 14278 |
| 0x432800–0x436680 | Input devices (DInput, joystick, segajoy), config dialogs | 37 | 7619 |
| 0x436680–0x437b00 | Debug print, `Game_ModeDispatch` | 53 | 10384 |
| 0x437b00–0x438d00 | Sound (DirectSound, WVP) | 20 | 4511 |
| 0x438d00–0x43a000 | Misc gameplay objects | 10 | 4037 |
| 0x43a000–0x43d000 | Front-end menus: options, ranking, title | 44 | 6353 |
| 0x43d000–0x441000 | 2D/HUD sprites, effects, misc objects | 69 | 12753 |
| 0x441000–0x446200 | 3D pipeline: matrices, projection, model T&L, poly/sprite submit | 57 | 20288 |
| 0x446200–0x448787 | Game init, file mapping, MIDI songs | 28 | 3979 |
| **total** | | **1171** | **217276** |

Code that stays in C versus code that becomes the platform layer:
- Rewrite as platform code (do not decompile line by line): WinMain/WndProc, dialogs, the ini UI, DInput, DSound, MCI/MIDI,
  DirectPlay, CD check. That is about 150 functions in 0x405100–0x406000, 0x40d5a0–0x40ea00, 0x412680–0x412d00,
  0x42c600–0x42d400, 0x432800–0x436680, 0x437b00–0x438d00 and 0x446e70+.
- Decompile as game code: everything else, about 1000 functions.

## 5. Recommended decomp order

1. **Frame skeleton**: `WinMain` loop → `Game_Frame` → `Game_ModeDispatch` (shell only, calling originals).
   Make the 33 ms tick and the render/skip split explicit. This is the first M1 harness target.
2. **3D pipeline** `0x441000–0x446200` (57 funcs): matrices, `Gfx_UpdateProjection`, `R3d_*`, sprite submit.
   This is the HGL boundary, and owning it is the prerequisite for hi-res, widescreen and interpolation (M2/M7).
3. **Asset loaders + relocation** (`0x41a400–0x41a900`, `Model_RelocatePack`, `Scene_Relocate`, `Tex_LoadPack`,
   file tables). These are small, and the formats are partly documented already (jevarg wiki / ImHex).
4. **Math + camera** (`0x404000–0x405100`, `0x408000–0x409cb0`, `Camera_Update`, CAMMOV rail in 0x426d00+).
5. **Task/event system** (`Event_Alloc`, `Task_RunPhase*`, list compaction in 0x426000) and `Game_ModeDispatch` states.
6. **Scene events / stage scripts** (`SceneEvent_Update`, `Stage_TimedEvents`).
7. **Actors**: enemy update plus the ~200 behaviour callbacks (0x412d00–0x418000, 0x41c100–0x426000,
   0x42d400–0x432800). This is the bulk of the work and parallelises well.
8. **HUD/2D, menus, name entry, ranking** (0x40ea00–0x412680, 0x418000–0x41a400, 0x43a000–0x441000).
9. **Input decode** (`Input_DecodePort`, `Input_ReadPort`). Replace the PC-device side with SDL and keep the Saturn-port format.
10. **Platform rewrite**: sound, music, ini and netplay last (or drop netplay).

## 6. Open items / next steps
- Done in M0.5: `.text` sweep, `__chkstk` call-fixup, `.data` pointer tables (sections 2 and 7).
- Name the ~380 sweep-found `FUN_` functions via their table slots (section 7) and fix the remaining 19 reference-less functions.
- Identify the `0x4476e0` record table and the actor-definition structs behind the `tbl_ActorCallbacks_*` tables.
- DLLs were not re-swept (cheap check: they are small and CRT-dominated); run `GapReport` on them if needed.
- Struct recovery: `g_hglInfo`, poly and sprite structs (cross-check hgl_view.c), the 0x5d0 actor record,
  the 0x44 player record, the 0x50 port record, the camera struct `0x4db8b0`, and the PG_STG 0x88 record.
- Confirm the meaning of each `g_gameMode` value and of in-game sub-state 0..0x1a in a Wine run (breakpoints).
- Confirm the Saturn peripheral IDs and the mouse→gun mapping in `Input_ReadPort`.

## 7. Pointer tables (M0.5) [G unless marked]

`FindPointerTables.java` scans `.data` and `.rdata` for runs of >= 2 aligned dwords that all point into `0x401000–0x448787`
and are mostly function entries. It found **36 tables**, all in `.data`. They are typed as pointer arrays, labelled in
Ghidra, and listed in `re/symbols/names.csv` (rows `label`, module `ppj2dd`) and `re/symbols/ppj2dd_pointer_tables.csv`
(start, count, xref functions, targets). Full run data (orphan list, single pointers) is in `extract/ghidra/tables/`.
Switch jump tables inside `.text` are separate: `tbl_CodePtrs_*` (108 left in gaps) and Ghidra's own `switchdataD_*`.

| Table | Entries | Name | Notes |
|---|---|---|---|
| `0x4b6420` | 13 | `tbl_ModeDispatch_Menus` | **[V]** front-end menu handlers, indexed from `Game_ModeDispatch` (g_gameMode 8-9) |
| `0x4b6400` | 5 | `tbl_MenuPages_4b6400` | menu page handlers `0x43c6f0–0x43c9d0`, next to the menu table |
| `0x489cc8` | 27 | `tbl_ModeDispatch_Stages` | read by `Game_ModeDispatch`; mixed stage/mode handlers (21 entries are function entries, 6 are mid-function, so treat as partly switch data) |
| `0x45fc08`, `0x480048`, `0x48f4d0` | 2 / 6 / 5 | `tbl_ModeDispatch_<addr>` | other tables read by `Game_ModeDispatch` |
| `0x461640`, `0x46d858`, `0x475d70`, `0x48ae7c`, `0x4ccd18`, `0x4866f0` | 28 / 16 / 52 / 31 / 6 / 13 | `tbl_ActorCallbacks_<addr>` | each starts with the same five callbacks `41b450, 4310e0, 422980, 422d90, 41c070` (probably init/update/draw/destroy/hit of a common actor/task base), then per-type handlers. No code xref: they are walked through a pointer in a record. |
| `0x46d8a8`, `0x46d914`, `0x46d964`, `0x475c60`, `0x475c90`, `0x476718`, `0x47ff10`, `0x47ffe0`, `0x4867c0` | 26 / 19 / 29 / 11 / 24 / 23 / 23 / 12 / 8 | `tbl_ActorCallbacks_<addr>` | further actor/task callback arrays in the `.data` definition area (`0x46d8a8–0x46d964` is one contiguous block of three) |
| `0x451930`, `0x4519e0`, `0x459478`, `0x4899a8`, `0x489c30`, `0x48aa88`, `0x48ae08`, `0x48f480`, `0x48f498`, `0x4afc88`, `0x4afd04`, `0x4afd14`, `0x4b4c98`, `0x4b7388`, `0x4b8690` | 2-15 | `tbl_StateFns_<fn>` | small per-subsystem state/handler tables; `<fn>` is the function that indexes them (e.g. `tbl_StateFns_43f410`: 15 entries in `0x440010–0x440450`) |

How to use them: for a caller-less function, look it up in `ppj2dd_pointer_tables.csv` (targets column); the table name
gives the subsystem (mode dispatch, actor type, menu). Decompile `Game_ModeDispatch` and the indexing function to see
the index variable and turn `tbl_*_<addr>` into real names (`tbl_ActorCallbacks_46d964` -> an enemy-type table, etc.).
Not covered: tables whose entries are interleaved with non-pointer fields (the runs break at the first int), and
callback pointers stored singly in structs (`pointer_tables.csv.singles.csv` lists only 13 clean ones).
