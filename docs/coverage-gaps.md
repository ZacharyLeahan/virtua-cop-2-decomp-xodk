# Coverage gaps: todo functions no recording reaches (rec-b5, after `proving-ground`; `menu8`/`padhud` poke recordings since harness-poke: 60 more todo functions / 11359 bytes covered, so ~284 / ~45000 bytes remain)

Measured with COVERAGE mode (`HOOKS=none`) over the 9 recordings in `re/coverage.csv`. Before `proving-ground`: 448 of 526 non-done
functions (75941 bytes) were never executed. The `proving-ground` recording covers 104 of them (19402 bytes); **344 functions /
56539 bytes remain** (`re/coverage.csv`, column empty in every recording). Grouping below is by caller analysis of
`ppj2dd.c` (function-pointer-only entries have no direct caller) and could not be cross-checked at run time.

| Path | Fns | Bytes | How to reach / status |
|---|---|---|---|
| Win32 dialogs and WndProc menu commands (`DialogBoxParamA` procs under `MainWndProc` 0x40d950: Settings / Device / Help dialogs, roots 0x4336e0, 0x405130, 0x407c50, 0x408090, 0x438ca0, ...) | 81 (49 now covered) | 21438 (13543 now covered) | **Mostly covered** by the `menus` recording (`wmcmd.txt` window-message injection, docs/harness.md): **49 newly covered todo functions, 13543 bytes** (`extract/tmp/menus_todo.txt`): Device Select + mouse/keyboard pages (0x4336e0, 0x433a70.., 0x434350, 0x434780), Mode Settings (0x405130/0x405250.., needs mode != 7/0xb/0xc), Book Keeping (0x407c50..), Display Ranking (0x408090..), net New Game (0x42c860/0x42c86c), WM_INITMENU/WM_TIMER handlers (0x407b30, 0x412c60), and the exit path (`Config_SaveIni`, `Hgl_Shutdown`, `DInput_Shutdown`, `Snd_Shutdown`). Still unreached: the Saturn-port device page 0x434b80 (its radio buttons are disabled under Wine) and the other pad pages 0x435510/0x435c00/0x436060, the DirectPlay lobby 0x42cdb0-0x42d0c0 (needs `DAT_00489d8c` == 1, i.e. netplay), WinHelp (0x9c49 deactivates the app). |
| Netplay (0x42c860, 0x42c86c: `Net_LoadDpCtrl`, DirectPlay lobby) | 3 | 1183 | Needs DirectPlay, absent under Wine. Treat as unreachable. |
| Mode 8/9 front-end menu pages (table 0x4b6420, pages 0x43a0b0..0x43d100, 0x4389f0) | 64 -> ~10 left | 9115 | **Covered by poke recording `menu8`** (54 todo fns / 9384 bytes): poke `g_gameMode`=8 (nothing in the PC build stores 8, so it is the Saturn service/test menu, synthetic), then page index `DAT_004cf120` 0..12 + a menu bot. Reproduce: docs/recordings.md `menu8`, docs/harness.md "Memory pokes". Remaining few: sub-pages the bot's inputs do not reach. |
| Stage-object and enemy state functions (fn-pointer entries, no direct caller): 0x41fba0-0x421070 (~3.4 KB), 0x422430-0x4228e0, 0x4234d0-0x4237f0, 0x4274e0-0x427c10, 0x41d3f0-0x41dcf0, 0x418dc0-0x419170, 0x42f637-0x4302d0 | ~75 | ~11000 | Scene/enemy types that the played arcade scenes (Beginner/Medium/Expert/4th course, all cleared in `freeplay-all`) never spawn. **Fields 2 and 3 were tried (`proving-ground-f2/-f3`, mouse dx>3 on the select screen = next field) and cover none of them (0 new functions)**, so they are not field-specific. Remaining guess: arcade branches reached only by rarely-taken paths (other stages / continue / bonus rounds), or dead code. Next step: static callers of the fn-pointer tables, then arcade stage-4/bonus routes. |
| HUD / cursor styles / sprites (0x40cde0, 0x40cf10, 0x40d0f0, 0x40e520, 0x40ec60, 0x40f870, 0x40fd80, 0x410bf0) | ~20 -> ~14 left | ~3500 | **Partly covered by poke recording `padhud`** (6 fns / 1975 bytes: 0x40cde0, 0x40cf10, 0x40d0f0, 0x40f870, 0x40fbc0, 0x40fd80): the port record's style byte +0x3a and handler pointer +0x3c are poked (styles 2, 3, 6, flag 0x4dcdb9). 0x40e520 / 0x40ec60 are Win32 dialog code (see the dialog row); 0x410bf0 not reached. |
| Error / rare paths and helpers (0x426ac0-0x426b70 stubs, 0x403980-0x404100, 0x4096f0-0x409c00, 0x436790-0x436e20, 0x4410xx, 0x4471d0, ...) | ~100 | ~11000 | Not classified individually. 0x4368xx/0x436b-d are a 9-entry state table (`tbl_StateFns_436800`, caller 0x436790 never runs); 0x4096f0.. are one-tick-per-call tiny helpers. Check each caller by hand before deciding. |
| PG mode-12 sub-state 26 (0x42c5d0, end card) | 3 | 203 | Reached when a full Proving-Ground match is won; the open-loop bot loses every round on fields 1-3 (rec-b6). Needs a closed-loop bot that reads enemy positions. |

## Proving Ground route (found, reproducible)
Title: click (title -> menu), click (menu), then **a downward mouse delta of +40 over 4 ticks before the third click** moves the menu
cursor from *Arcade Game* to *Proving Ground* (`Title_State1` -> 0x411250 -> 0x411310 sets mode 0xb). The pointer is a relative
device, so a `dy>0` burst is the selection, not a position. Mode 0xb loads, mode 0xc: sub 1 = how-to page ("Press the shoot Button
to start"), click -> sub 3 select the field, click -> sub 5..23 (entry-point select 7/9, play 11, round result 17/19, set end 21, ...).
Input is only the mouse: left button = shoot (edge), right = reload; the loop from sub 5 runs by itself, so even idle input cycles
through rounds (the AI wins "SET1 YOU LOSE", 0 vs 1).

## rec-b7 update (spawn-script and device-page pokes; recordings `rec7-a`, `rec7-b`, `rec7-d`, docs/recordings.md)
59 more todo functions / 11827 bytes covered (154 / 19338 bytes remain; list `extract/tmp/rec7_todo.txt`). The "stage-object and enemy state
functions" row was not dead code: the spawn scripts list batches whose stage timers the bot never reaches. Poking `g_stageObjScript` and the entry's timer word
fires them (stage 1: 0x41fba0-0x421070, 0x422740/0x4228e0; stage 2: 0x418e30-0x419130, 0x43f160; stage 0: 0x42ff70.., 0x436790.., 0x438ea0; stage 6/4:
0x4274e0-0x427c10, 0x427610-0x4279a0). Device pages 0x434b80, 0x435510, 0x435c00, 0x436060 and their helpers are reached by poking the device-type variables
before the Device Select command. Still unreached: init callbacks 0x4275d0 / 0x427790 (spawning them crashes the renderer: they need stage-6 assets),
0x415350 (stage 7, no script), the second state functions of stage-1 objects (0x41fd60, 0x41ff80, 0x420050, 0x420260, 0x4206d0: they run only after the
object is shot / reaches a later state, needs a closed-loop bot), 0x4096f0-0x409c00 / 0x403aa0-0x403eb0 / 0x4410xx / 0x4463xx helpers (error paths, not analysed),
DirectPlay lobby 0x42cdb0-0x42d2c0, PG end card 0x42c5d0, cursor/HUD 0x40e520 / 0x410bf0, mode-8 pages left from `menu8`.
