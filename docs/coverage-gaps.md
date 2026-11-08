# Coverage gaps: todo functions no recording reaches (rec-b5, after `proving-ground`)

Measured with COVERAGE mode (`HOOKS=none`) over the 9 recordings in `re/coverage.csv`. Before `proving-ground`: 448 of 526 non-done
functions (75941 bytes) were never executed. The `proving-ground` recording covers 104 of them (19402 bytes); **344 functions /
56539 bytes remain** (`re/coverage.csv`, column empty in every recording). Grouping below is by caller analysis of
`ppj2dd.c` (function-pointer-only entries have no direct caller) and could not be cross-checked at run time.

| Path | Fns | Bytes | How to reach / status |
|---|---|---|---|
| Win32 dialogs and WndProc menu commands (`DialogBoxParamA` procs under `MainWndProc` 0x40d950: Settings / Device / Help dialogs, roots 0x4336e0, 0x405130, 0x407c50, 0x408090, 0x438ca0, ...) | 81 | 21438 | Not reachable by an input.vc2i replay: the recorder only stores the keyboard/mouse DInput state plus two WndProc flags (0x459620/24). Needs a `WM_COMMAND` injection feature in the harness, then xdotool clicks on the menu bar. Dialogs are modal. |
| Netplay (0x42c860, 0x42c86c: `Net_LoadDpCtrl`, DirectPlay lobby) | 3 | 1183 | Needs DirectPlay, absent under Wine. Treat as unreachable. |
| Mode 8/9 front-end menu pages (table 0x4b6420, pages 0x43a0b0..0x43d100, 0x4389f0) | 64 | 9115 | **Dead in the PC build as far as found**: `Mode_MenuInit` (mode 8) is only reached from the dispatch table and nothing writes `g_gameMode = 8` (objdump of 0x401000-0x446400: only values 0-7, 9, 0xb, 0xc are stored; 0x425256 stores 0). Probably the Saturn service/test menu. |
| Stage-object and enemy state functions (fn-pointer entries, no direct caller): 0x41fba0-0x421070 (~3.4 KB), 0x422430-0x4228e0, 0x4234d0-0x4237f0, 0x4274e0-0x427c10, 0x41d3f0-0x41dcf0, 0x418dc0-0x419170, 0x42f637-0x4302d0 | ~75 | ~11000 | Scene/enemy types that the played arcade scenes (Beginner/Medium/Expert/4th course, all cleared in `freeplay-all`) never spawn. **Fields 2 and 3 were tried (`proving-ground-f2/-f3`, mouse dx>3 on the select screen = next field) and cover none of them (0 new functions)**, so they are not field-specific. Remaining guess: arcade branches reached only by rarely-taken paths (other stages / continue / bonus rounds), or dead code. Next step: static callers of the fn-pointer tables, then arcade stage-4/bonus routes. |
| HUD / cursor styles / sprites (0x40cde0, 0x40cf10, 0x40d0f0, 0x40e520, 0x40ec60, 0x40f870, 0x40fd80, 0x410bf0) | ~20 | ~3500 | Cursor styles for other pointer devices (pad / gun / Saturn mouse), 2-player HUD. Reached by 2-player or non-mouse input; not producible by mouse-only recordings (a keyboard/joystick profile is needed). |
| Error / rare paths and helpers (0x426ac0-0x426b70 stubs, 0x403980-0x404100, 0x4096f0-0x409c00, 0x436790-0x436e20, 0x4410xx, 0x4471d0, ...) | ~100 | ~11000 | Not classified individually. 0x4368xx/0x436b-d are a 9-entry state table (`tbl_StateFns_436800`, caller 0x436790 never runs); 0x4096f0.. are one-tick-per-call tiny helpers. Check each caller by hand before deciding. |
| PG mode-12 sub-state 26 (0x42c5d0, end card) | 3 | 203 | Reached when a full Proving-Ground match is won; the open-loop bot loses every round on fields 1-3 (rec-b6). Needs a closed-loop bot that reads enemy positions. |

## Proving Ground route (found, reproducible)
Title: click (title -> menu), click (menu), then **a downward mouse delta of +40 over 4 ticks before the third click** moves the menu
cursor from *Arcade Game* to *Proving Ground* (`Title_State1` -> 0x411250 -> 0x411310 sets mode 0xb). The pointer is a relative
device, so a `dy>0` burst is the selection, not a position. Mode 0xb loads, mode 0xc: sub 1 = how-to page ("Press the shoot Button
to start"), click -> sub 3 select the field, click -> sub 5..23 (entry-point select 7/9, play 11, round result 17/19, set end 21, ...).
Input is only the mouse: left button = shoot (edge), right = reload; the loop from sub 5 runs by itself, so even idle input cycles
through rounds (the AI wins "SET1 YOU LOSE", 0 vs 1).
