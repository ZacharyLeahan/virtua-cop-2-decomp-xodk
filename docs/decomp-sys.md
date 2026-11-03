# Lane SYS: loaders, task/event system, input decode, game modes

Status: working notes of the bulk decomp, lane SYS. Source: `src/game/loaders_*.c`, `task_alloc.c`, `input_decode.c`,
`mode_dispatch.c`, `mode_arcade.c`, structs in `src/game/sys.h`, hook list `src/game/hooks_sys.inc`.
Tags: **[V]** verified by byte-exact replay against the original (state hash + HGL draw stream, all three
`arcade-stageN` recordings) or by the differential self-test, **[G]** read from the code only.

Every replacement keeps the original's side effects and their order. Win32 file APIs are called directly (they are
the same imports); allocations that the original made with `GlobalAlloc`/`LocalAlloc` from a bulk-asset function go
through `re_bulk_alloc` / `re_bulk_free` (src/harness/arena.c), because the harness chooses the deterministic arena by
the caller's address, and our code lives in vc2re.dll.

## 1. How the loaders work

### 1.1 Central BIN loader [V]
`Asset_LoadFile(name, dest)` (0x41a490) is the only way game data enters memory:

1. `File_OpenBin(name)` (0x426b90): try `..\BIN\<name>` (relative to `PROJECT\`, via `wsprintfA("%s%s")`), then
   `<g_cdRoot>BIN\<name>` with `g_cdRoot = "X:\vcop2\"`. Opened `GENERIC_READ`, share read, `OPEN_EXISTING`. If both fail it
   shows a MessageBox titled `not found` with the CD path and returns 0; `Asset_LoadFile` retries forever.
2. `File_ReadRequests(handle, &g_gfsReq)` (0x426c40): a Saturn GFS leftover. The request list (`g_gfsReq`, 0x4ea220) is
   `{u32 head; GfsReqEntry e[]}`, `GfsReqEntry = {void *dest; u32 sectorSize(0x800); u32 count(0x200); u32 endFlag}`;
   `head == 2` means empty, `endFlag == 2` marks the last entry. For every entry with `dest != 0 && count != 0` it does
   `ReadFile(handle, dest, GetFileSize(handle), ...)` (the whole file, into a fixed `.bss` buffer; no malloc, no size
   check), then `CloseHandle`. Returns 0, or -1 if a `ReadFile` failed (the caller retries).
3. Bookkeeping: `g_assetLoaded = 1`; `g_assetFlags` (bit 0 = queued run, bit 1 = remember the handle, bit 2 = reuse the
   remembered handle instead of opening) decide whether `Asset_RememberHandle` copies the handle to `g_assetFileKept`.
4. A 10-entry ring queue of `{loader fn, int8 arg}` (`Asset_QueuePush` / `Asset_QueuePump`, `g_assetQueue`) lets a
   stage load in the background while the game runs (arcade sub-state 22/23 pump it once per tick).

### 1.2 File tables [V]
`{char name[16]; void *dest}` (0x14 bytes). `dest` is where the file is read; the same buffer is shared by several files
that are never resident together.

| Table (VA) | Loader | Entries |
|---|---|---|
| `g_motFileTable` 0x472e90 | `Asset_LoadMot(i)` (then `Mot_SelectTable(i)`) | 0 MOTCMN->0x576020, 1 MOTSTG1, 2 MOTSTG2, 3 MOTSTG3, 4 MOTFAED, 5 MOTADV (all but 0 ->0x5d69f0) |
| `g_modelFileTable` 0x472f20 | `Asset_LoadModelPack(i)` (then `Model_RelocatePack(dest)`) | 0 P_COMMON->0x6069f0, 1 P_STG1C, 2-4 P_STG10-12, 5 P_OPTION, 6 P_SEL, 7 P_STG2C, 8-10 P_STG20-22, 11 P_STG3C, 12-14 P_STG30-32, 15 P_FANG, 16 P_ADV, 17 P_NAME, 18 P_MINI_C. Dest 0x6569f0 for the `C` packs and menu packs, 0x6769f0 for the numbered stage packs |
| `g_camMovFileTable` 0x4733c0 | `Asset_LoadCamMov(i)` loads entry `i/3` | CAMMOV0, CAMMOV2, CAMMOV1, CAMMOV3 -> 0x7569f0 |
| `g_sceneFileTable` 0x473430 | `Asset_LoadScene(i)` (then `Scene_Relocate()`) | SCENE10-12, 20-22, 30-32, FA, AD -> 0x556020 |
| `g_texPackTable` 0x458fe8 (0x18 bytes) | `Tex_LoadPack(i)` | see 2.2 |

`Asset_LoadCommon` (boot) = MOT 0, MOT 3, texture pack 0 (T_COMMON), model pack 0 (P_COMMON).

### 1.3 Replacements (lane SYS), all [V] unless noted
`File_OpenBin`, `File_ReadRequests`, `Asset_Init`, `Gfs_PollStatus`, `Asset_RememberHandle`, `Asset_LoadFile`,
`Asset_LoadMot/ModelPack/TexPack/CamMov/SoundSet/Scene/Common`, `Asset_LoadWithRemember`, `Asset_QueuePush`
(self-test only), `Asset_QueuePump` (self-test only), `Tex_LoadPack`.
`Snd_LoadWvp`: **unverified**. It needs a DirectSound device (`g_dsound`), headless Wine has none, so only the early-out
(`return 0`) runs in the recordings. The rest was transcribed from the disassembly.

## 2. File formats confirmed

All values little endian. Sizes below are from the CD image.

### 2.1 `P_xxx.BIN` model pack [V for the relocation, G for the meaning]
A zero-terminated array of 16-byte entries starting at offset 0:
`{u32 offA, u32 offB, u32 offC, u16 x, u16 y}`; the terminator has `offA == 0`. `Model_RelocatePack` adds the load address
to the first three dwords of every entry in place, so after loading they are pointers. The three offsets of an entry are
non-decreasing from entry to entry and point at three separate blobs further in the file (P_COMMON: 441 entries, table
ends at 0x1ba0 = first blob; P_STG10: 1321 entries, P_ADV: 745). The two shorts look like extents of the model
(P_COMMON 16,14; P_STG10 208,108). The blob contents (vertices/polygons) are consumed by the 3D lane.

### 2.2 `T_xxx.BIN` + `L_xxx.BIN` texture pack [V]
`T_xxx.BIN`: raw 8-bit palettised pixels, all textures of the pack back to back. Its size equals
`sum(w*h)` over the pack's descriptor table (checked for T_COMMON 1,148,215, T_STG10 813,760, T_SELECT 707,571).
`L_xxx.BIN`: the palette data (T_COMMON 9280 bytes, T_STG10 17408, T_SELECT 4608); the renderer plug-in reads 0x400 bytes
from the start of it per upload.
The per-pack descriptors live in the EXE, not in the files: `TexPackEntry {texName, palName, table, first, pCount, bank}`
(sys.h). `table` is an array of 16-byte `{u16 w, u16 h, u32 flag(0/1), u32 aux, u32 0}` descriptors, `first` is the id of
the first texture (0 for COMMON, 1600 for bank 1 packs, 1900 for bank 2 packs), `*pCount` the number of textures
(COMMON 1548, STG10 507, ...), `bank` the HGL texture bank (0 common, 1 per-course/menu, 2 per-stage).
`Tex_LoadPack` frees the pack that was in the bank, reads both files into the bulk arena, calls HGL slot 10
`UploadTexture(pix, pal, table, first, count, bank)` and records the arguments in the 32-byte slot `TexSlot` at
0x52f610+bank*32 (used to re-upload after a plug-in reload). Missing T file: bank left empty; missing L file: the open
handle is `INVALID_HANDLE_VALUE` and is closed anyway.

### 2.3 `SCENExx.BIN` stage script [V]
Header: six u32 offsets (SCENE10: 0x1817c, 0x18194, 0x181a4, 0x182e4, 0x18384, 0x18394) to six event lists.
An event list is `{i32 offset, u32 time}` pairs terminated by `{0, 0xffffffff}` (`{0, other}` = an empty slot); the pair
`(offset, time)` fires at stage time `time` (SCENE10: `(24, 55)`, `(684, 112)`). `offset` points at an array of
20-byte records whose first dword is an offset into the stage data buffer `g_sceneDataBase` (0x6069f0 region) and which ends
with a negative first dword. `Scene_Relocate` converts all the offsets into pointers in place (the end marker is zeroed).

### 2.4 `MOTxxx.BIN`, `CAMMOVn.BIN` [G]
Plain float arrays (MOT: keyframe curves, `0x3f0b2f00 = 0.545` etc.; CAMMOV: camera rail positions). The loader does not look
inside; `Mot_SelectTable(i)` only copies the `i`-th set of 0x274 motion pointers (`g_motTables[i]`) into `g_motTable`.

### 2.5 `SE\*.WVP` sound bank [G, never run]
`'W' 'V' 'P' x`, `u32 count`, `u32 maxId`, then `count` entries of 0x28 bytes
`{u32 id; WAVEFORMAT {u16 tag, u16 channels, u32 rate, u32 avgBytes, u16 align, u16 bits}; u32 reserved; u32 dataSize;
u32 loopStart; u32 loopEnd; u32 userParam}` and then the PCM data of every entry with `dataSize != 0`, in entry order.
Each becomes a static DirectSound buffer. Bank ids 0..0x98; the file list is the `{id, name}` table at 0x4b4048.
`Snd_LoadSet(n)` (0x437de0) maps a stage/screen number to the banks to load (e.g. set 3 = banks 0x20, 0x12).

### 2.6 `SONG*.MDS` [G, not reached in the recordings]
RIFF `MIDS`: `'RIFF' size 'MIDS'`, `'fmt '` chunk (>= 12 bytes: `dwTimeFormat, cbMaxBuffer, dwFlags`), `'data'` chunk
(`u32 cBlocks`, then `cBlocks` of `{u32 tkStart; u32 cb; u8 data[cb]}`). `File_MapWhole` (0x446e70) maps the file (or takes
a memory image), `Mids_Parse` (0x446fd0) builds one slot of `cbMaxBuffer + 0x40` bytes per block; if `dwFlags & 1` each
block is in a packed form that `Mids_ConvertBlock` (0x4471d0) expands to `MIDIEVENT` records.

### 2.7 PG_STG data DLLs [V for loading, G for fields]
`PG_STG1..3.DLL` export `GetPGDLLInfo(PgStgInfo *)` (ordinal 1) which fills a 0x88-byte record (sys.h `PgStgInfo`):
id, seven pointers to the playfield's data in the DLL, 16-bit camera/limit values at +0x24..+0x2e, texture
pixels/palette/table/first/count for HGL bank 2 (+0x30..+0x40), a pointer to four `{u32,u32,u16}` triples (+0x44) and a name
("FIELD 1") at +0x48. `PgStg_LoadAll` loads `PG_STG*.DLL` from the current directory, `PgStg_BuildList` fills
`g_pgStgList`; the netplay branch of `PgStg_BuildList` is [G] (no recording has netplay).

## 3. Task / event RAM (`task_alloc.c`) [V]
`g_eventRam` (0x4dbda0, 0x1000 bytes) holds task bodies; `g_nodePool` (0x4db990) is a pool of 64 16-byte headers
(`EvNode`: `u8 state, u8 id(0xff), u16 size, u8 *data, fn, next`). `g_taskList` is the address-ordered list of all headers,
free ones (state 0) included. `Event_Alloc(size)` rounds to 4 bytes, first-fit over free headers (splitting the rest into a
new free header, `EvNode_SplitAfter`), otherwise appends at the end after compacting if the tail has no room; the new
task has state 0x21 and `fn = 0`. `Task_Free` marks a header free and merges with a free predecessor/successor;
`EvList_Compact` slides live bodies down over dead ones (16-bit byte counts as in the original). `Task_RunPhase10/20`
(task.c) run the callbacks. Overflow prints `EVENT RAM OVER` and spins.

## 4. Input decode (`input_decode.c`)
PC devices -> Saturn peripheral blocks (`PadRaw`, `g_padRaw`) -> per-player ports (`InputPort`, 0x52b8f0, 0x50 bytes).
`Input_ReadPort(raw, player)` handles the device in `g_padDevice[player]`: 0 mouse, 1/2 keyboard sets, 3/4 analog joystick,
5/6 joystick as pad, 7/8 real Saturn pad through `segajoy.vxd`. Button words are active-low (0x8000 right, 0x4000 left,
0x2000 down, 0x1000 up, 0x0800 Start, 0x0400 A/fire, 0x0200 B/reload, 0x0100 C). `edge = ~previous | held`.
`Input_DecodePort` selects the cursor handler by peripheral id (0x02 pad, 0x16 analog, 0x25 gun, 0xe3 mouse, 0xff none).
Mouse, keyboard and the cursor handlers for mouse/analog run in the recordings [V]; the joystick / Saturn branches,
`Cursor_UpdatePad/Gun/None` and `Input_DecAnalog/DecGun` were checked with the differential self-test only.

## 5. Game modes (`mode_dispatch.c`, `mode_arcade.c`)
`Game_ModeDispatch` is a 20-byte dispatcher: soft reset check (`Mode_CheckSoftReset`: A+B+C held with Start newly pressed
runs `Mode_SoftReset`, back to the title), then a jump through the table at 0x4afcb0. The 13 handlers are code
chunks that Ghidra folded into one 6 KB function; here they are separate functions (`Mode_Boot`, `Mode_LogoInit`, `Mode_Logo`,
`Mode_TitleInit`, `Mode_Title`, `Mode_DemoInit`, `Mode_Demo`, `Mode_Arcade`, `Mode_MenuInit`, `Mode_Menu`, mode 10 = nothing,
`Mode_StageLoad`, `Mode_StagePlay`). Mode 7 (arcade game) dispatches through the 27-entry table at 0x47ff70 to the
`Arc_*` handlers in `mode_arcade.c`; sub-state 9 (`Arc_Play`) is the gameplay frame skeleton: input -> camera ->
`Enemy_UpdateAll` -> `SceneEvent_Update` -> `Task_RunPhase10` -> ... -> `Task_RunPhase20` -> `Stage_TimedEvents` -> HUD.
`g_gameMode` and the sub-state (0x4cf120) are 16-bit values written as words.
Not replaced: sub-states 18 and 19 (ranking), the sub-state tables of mode 4/6/9/12, and everything those call.

## 6. Verification, and what the recipe does not warn about

`tools/sys/verify.sh SYS` replays the three recordings with the baseline and with all SYS hooks and compares the state
hash and the draw stream (`RESULT identical`). `src/game/sys_selftest.c` (`VC2RE_SYSTEST=1`; on the droplet
`/work/lane-sys/selftest.sh`) runs original and replacement on synthetic state and compares the whole `.data` image after
each call, for the code the recordings do not reach (event RAM allocator with compaction, loader queue, all input device
branches, cursor handlers, a subset of the mode handlers). `-DSYS_COVERAGE` builds log `COV <fn> tick N` lines for the
functions that run.

Things found on the way that the harness recipe (docs/harness.md section 2) does not mention:

1. **Stale-stack reads in the original.** `R3d_NearClipSubdivide` (0x442930) reads a local array it has not written, so
   the polygons it emits depend on stack bytes left by earlier calls at a fixed depth. A C replacement of any ancestor whose
   compiled frame is a different size (alignment padding, `sub esp,12`, saved registers, `and esp,-16` realignment) changes
   those bytes: in the attract demo (tick 432) the draw stream differed by 2-5 calls while the state hash stayed identical, and
   it differed from run to run. Fix used here: the SYS files are compiled with `-mpreferred-stack-boundary=2` (CMakeLists.txt),
   hot-path calls with constant arguments are pushed inline (`PUSHCALL1`, `C1..C3` in mode_arcade.c), coverage probes are compiled
   out of the normal build, and the tail-jumping dispatchers (`Game_ModeDispatch`, `Mode_Arcade`, `Mode_StagePlay`) are naked
   asm so the handlers run at the same stack depth as in the original. See also the lane R3D notes in r3d_proj.c.
   Any SYS handler whose original has a different frame depth than the C (`Mode_Demo` sub 0x10, `Demo_State1`/`Arc_Continue`/
   `Arc_BgLoadInit` frameless) must be naked asm: the freeplay-beginner continue-screen draws diverged (+4 DrawPoly at t10951)
   when these used a C frame of 0x20/4/8/4 bytes.
2. **The length of `HOOKS=` in vc2re.ini changes the state hash.** A long line changes Wine's heap layout, which shifts where
   LoadLibrary maps `PG_STG*.DLL` (module handles and DLL addresses end up in `g_pgStgInfo`/`g_pgStgModules`) and the CRT heap.
   `HOOKS=@file` (src/harness/main.c) reads the list from `<exe dir>\file`, so the ini is identical for every run;
   `tools/sys/verify.sh` uses `vc2re_hooks.txt`. The `HOOKS` buffer is 8192 bytes now (was 1024).
3. `tools/m1/env.sh game_pid` is `pgrep -x PPJ2DD.EXE`, which also matches other lanes' games on the same droplet, so `launch.sh` waits for
   their runs. `tools/sys/launch_sys.sh` is a copy with a per-WINEPREFIX test.
4. Allocations the original made from a bulk-asset function (`Tex_LoadPack`, `Snd_LoadWvp`, `File_MapWhole`) must use
   `re_bulk_alloc/re_bulk_free` (arena.c): the arena is chosen by the return address of the caller.
5. `0x456b84` (an `HMENU` from `CreateMenu`) differs between runs now and then under load (seen once in 20 runs); it is not
   caused by any replacement and probably belongs in `vc2re_exclude.txt`.

## 7. HANDOFF (end of the first SYS session)

Read this section first; sections 1-6 are the detail.

### Build / run on the droplet
- Workspace `/work/lane-sys` (repo copy `repo/`, prefix `prefix/`, Xvfb `:94`). Sync from pro with `rsync` (exclude extract/build/.git),
  `cmake -G Ninja -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-i686-mingw.cmake`, `ninja -C build`.
  If the other lane's `camera.c` does not link (it used `FUN_xxxxxxxx` names that were renamed later), build with
  `-DCMAKE_C_FLAGS="-DFUN_00429240=Camera_LoadRail -DFUN_00429520=Camera_ZoomToTarget -DFUN_004293d0=Camera_SelectTargets"` on the droplet only.
  A failed link leaves a stale `build/vc2re.dll` that `deploy.sh` still copies: check `ninja` printed no FAILED before verifying.
- `tools/sys/verify.sh SYS [recording...]` = baseline (cached in `/work/lane-sys/base`, delete it after any harness change) + run with all non-commented
  hooks of `hooks_sys.inc`; prints one `RESULT` line per recording. Needs a clean build first.
- Differential self-test: `MODE=off TMO=100 /work/lane-sys/selftest.sh 400` (copy of the script is in the session scratch; it sets
  `VC2RE_SYSTEST=1 VC2RE_HOOKS=Asset_LoadScene`, see `sys_selftest.c`). Last result: tasks 7234 cases / 0 mismatches, loader queue 400 / 0,
  input decode ~7000 / 0 (Input_Update needs the DInput polls stubbed, done in the test); `test_modes` was added afterwards and never run.
- Coverage: build with `-DSYS_COVERAGE` (adds `COV <fn> tick N` lines to vc2re.log). The normal build has no probes, on purpose (section 6, point 1).

### Done and verified: final full run of every non-commented hook in hooks_sys.inc, arcade-stage1/2/3: state hash AND draw stream identical (ticks 6212/6191/6203)
Task/event RAM: Task_InitPools, EvNode_Pop/Push, EvList_Append, EvNode_SplitAfter, Event_Alloc, Task_Free, EvList_Compact.
Loaders: File_OpenBin, File_ReadRequests, Asset_Init, Asset_LoadFile, Gfs_PollStatus, Asset_RememberHandle, Asset_LoadMot/ModelPack/TexPack/CamMov/
SoundSet/Scene/Common, Asset_LoadWithRemember, Asset_QueuePush/Pump, Tex_LoadPack, PgStg_LoadAll/FreeAll/LoadDll/BuildList.
Input: Input_PollHw, Input_PollDevices, Input_ReadPort, Input_Update, Input_DecodePort, Input_DecPad/DecMouse/DecAnalog/DecGun, Input_PortLazyInit,
Input_ResetPort(s), Input_InitCursorStyle, Input_ClearTable, Cursor_UpdatePad/Mouse/Gun/None.
Modes: Game_ModeDispatch (naked), Port_SoftResetCombo, Mode_CheckSoftReset, Mode_SoftReset, Mode_Boot/LogoInit/Logo/TitleInit/Title/DemoInit/Demo/
MenuInit/Menu/StageLoad, Mode_Arcade (naked), Mode_StagePlay (naked), Title_State0/1, Demo_State0-4, and the mode-7 handlers Arc_* (mode_arcade.c).
Which of these the recordings really execute was only measured with an earlier build (probes were then removed); not exercised by the
recordings and covered only by the self-test or by nothing: Asset_QueuePush/Pump, EvList_Compact (self-test), Cursor_UpdatePad/Gun/None,
Input_DecAnalog/DecGun, joystick and Saturn branches of Input_ReadPort (self-test), PgStg_FreeAll, netplay branch of PgStg_BuildList, Mode_MenuInit/Menu/
StageLoad/StagePlay and several Arc_* (Continue, GameOver, NameEntry, Results, BgLoad, EndCard...) which only run after a stage clear / game over / menus.
Treat those as **unverified** until a recording reaches them.

### In the `// UNVERIFIED` block of hooks_sys.inc (written, compile, not proven)
Snd_LoadWvp (needs DirectSound; headless Wine has none), File_MapWhole / Mids_Parse / Mids_ConvertBlock / Mids_Free (MIDS songs, not reached),
Input_PortStep / Input_PlayersUpdate / Input_PortAttract (0x40c830 / 0x40c7d0 / 0x40c8c0, written last, never run).

### Next candidates (small, same method: read asm, write C, hook, verify)
- Mode-7 sub-states 16/17 callees 0x424750, 0x4247b0; sub-states 18/19 (0x417db0, 0x417f50, ranking); mode 12 table at 0x489cc8 (27 handlers), mode 9 menu
  table at 0x4b6420 (13), mode 4/6 tables are done. Callee-less helpers 0x40d4a0, 0x40d540, 0x40d300/0x40d330 (cursor sprite draw).
- Snd_LoadSet (0x437de0), Snd_Init, Tex_UploadFromMemory (0x40a8c0: stores its 6 args into TexSlot), Hgl_* plug-in loading (platform code).
- Cursor style handlers 0x40cd10-0x40d0f0 and 0x40ebe0/0x40ec60 (HUD).
- Run `test_modes` of the self-test and fix what it reports before enabling more mode handlers.

### Gotchas (also section 6)
- The cached baselines in `/work/lane-sys/base` are only valid for the exact vc2re.dll they were made with (Wine places the PG_STG DLLs by
  address-space layout, and the DLL size changes it): delete `base/` after every rebuild, or you get a bogus divergence at tick 1 in `g_pgStgInfo`.
- The loaders_*.c files must NOT use `-mpreferred-stack-boundary=2` (Wine APIs want a 16-byte aligned stack; FindFirstFileA found nothing).
- Calling convention: everything is cdecl; read argument widths from the asm (`movsx word`, `mov al`). Ghidra's decompile of Game_ModeDispatch and the
  mode chunks loses all call arguments: always take them from the pushes in the disassembly (`objdump -d -M intel`).
- Chunks that Ghidra folded into one function (mode handlers, sub-states) are reached by `jmp [table]`; hook each at its own address.
- 16-bit stores/compares are everywhere (`g_gameMode`, sub-state 0x4cf120, event RAM counters): copy the width exactly, the hash is byte-exact.
- Uninitialised stack reads in original code make draw streams depend on stack depth: keep ancestors of the render calls frame-free (section 6).
- Never let `HOOKS=` grow in vc2re.ini: use `HOOKS=@vc2re_hooks.txt`.
- `symbols.h` is shared and regenerated by both lanes (`python3 tools/gen_symbols.py`); names can be renamed by the other lane under you.
- Function names marked guesses (Mode_*, Arc_*, Title_*, Demo_*) are in names.csv with `V:` comments only where behaviour was read from code.
- (sys-b1) Always count the pushes before a call in the asm: 0x445820 (Hud_Box*) takes 3 args, the third a `push 0` made earlier; leaving it out gave draw divergence at the first HUD box. Callee-less cursor/HUD helpers 0x40d300/0x40d330/0x40d4a0/0x40d540/0x40ebe0/0x40ec60 live in input_decode.c; use `volatile float` for fields the original rounds through `fstp` memory.
- (sys-b1) Unverified (not reached by arcade-stage1/2/3): Arc_NameEntryTick 0x4247b0, Arc_RankInit 0x417db0, Arc_RankTick 0x417f50, Hud_Box1 0x40ec60. Arc_NameEntrySetup runs at tick 240 (attract) and is verified.
- (sys-b1) Full both-lane hook set on pro's current tree diverges on arcade-stage1 at tick 2043 (.data page 0x4de000) with the R3D hooks alone (hooks_r3d.inc without `#if 0`); SYS hooks alone (with this batch) are identical on all three. verify.sh's `SYS` shortcut ignores `#if 0` blocks in other inc files, so build the hook list with awk when combining.
