# Inline-asm debt for the portable (SDL / WASM) build

Inventory of every live (not `#if 0`) asm site under `src/game/*.c`, `src/game/*.h` and `src/harness/*.c`, taken 2026-11-09 (tree at 3861fef plus the
Math_FloatToInt / Math_MulFtol change in section 4). The port target (PLAN.md M5) is portable C with no inline asm and no PPJ2DD.EXE.

Totals: 66 `__attribute__((naked))` definitions (incl. 6 one-liners in misc_b20.c), 3 global-asm blocks that define a function
(`re_Math_Atan2`, `re_R3d_NearClipSubdivide`, plus the `.data` pointer slots in misc_b25/b33/b35/fix3), 7 non-naked inline-asm helpers/macros.
Separate from asm, and far larger: **1466 `CALL(..., 0x4xxxxx, ...)` sites reaching 506 distinct exe addresses**, plus `MEM()/GF()/M32()` absolute-address
data access (`src/generated/symbols.h`). Those are not asm, but they are the same class (a) problem at scale (section 3).

Class key: (a) call thunk to an ORIGINAL exe address, (b) stale-stack / return-address residue, (c) x87 precision/order, (d) whole verbatim port,
(e) other. Owner column: `b3` = being worked by asm2c-b3 (do not touch).

## 1. Site table

### (b) thin naked entry stubs: read a dead stack slot, pass it to a C body
Pattern: `movl -N(%esp),%reg` (a slot below the entry esp that the ORIGINAL's frame left holding a local the callee later reads), push it as an extra
argument, call the C body, ret. The C body has an explicit `stale` parameter.

| file:line | function / addr | slot read at entry | consumer |
|---|---|---|---|
| act_obj.c:94 | re_Obj_Init41e950 (0x41e950) | esp-0x10 (local written only for variants 0/1) | `act_Init41e950(o, stale)` damping/spring k |
| act_obj.c:250 | re_Obj_Init41ed70 | esp-8 | `act_Init41ed70` |
| act_stage0.c:458 | re_Obj_Init41c070 | esp-8, esp-0xc | `act_Init41c070` |
| act_stage1.c:289 | re_Obj_State41edc0 | esp-8 | `act_State41edc0` |
| misc_b2.c:126 | re_Shot_CopyOwnerPos | byte at esp-1 (owner index) | `re_Shot_CopyOwnerPos_body` |
| misc_b2.c:207 | re_StageObj_InitPartModels | esp-4 | `re_StageObj_InitPartModels_body` |
| misc_b22.c:565 | re_Enemy_ScriptOp | esp-4 | `re_Enemy_ScriptOp_body` |
| misc_b24.c:156 | re_Obj_PartsBreak41c7a0 | esp-8 | `misc_PartsBreak41c7a0` |
| misc_b24.c:203 | re_Obj_SpringTilt41cae0 | esp-8 | `misc_SpringTilt41cae0` |
| misc_b24.c:558 | re_Obj_State41f370 | esp-8 | `misc_State41f370` |
| misc_b24.c:582 | re_Obj_State41f490 | esp-8 | `misc_State41f490` |
| misc_b31.c:557 | re_Obj_FragBreakState | esp-8 | `misc_Obj_FragBreakState` |
| misc_b31.c:797 | re_Obj_StageDropState | esp-4 and esp-8 | `misc_Obj_StageDropState` |
| misc_b18.c:338 | re_StageObj_State438f10 | pushes the return address 0x438f1a itself, `jmp 0x41d5a0` (callee copies that slot into the object) | exe 0x41d5a0 (also class a) |
| misc_b34.c:306 | re_Obj_TestTrigger (0x43f4c0) | tail jump to 0x41bfa0 so it sees the caller's frame | exe 0x41b770 / 0x41bfa0 (also a) |
| misc_b15.c:380 | re_Cam_DrawSetup | C call, then `jmp 0x440df0` (tail, caller's frame) | exe 0x440df0 (also a) |

Frame-depth-sensitive (frameless / exact-depth) naked wrappers: the callees below them read uninitialised stack, so no compiler frame may be added.

| file:line | function | note |
|---|---|---|
| mode_dispatch.c:74 | re_Game_ModeDispatch | call 0x436e70 then tail-jump to the mode handler; handlers run at Game_Frame's depth |
| mode_dispatch.c:243 / 300 / 401 / 499 | re_Mode_Demo / re_Mode_Arcade / re_Mode_StagePlay / re_Demo_State1 | table tail jumps (0x47ff70, 0x489cc8, 0x48f4d0) and verbatim call chains (also d, a) |
| mode_arcade.c:27,29 | PUSHCALL2 / PUSHCALL3 macros (sys.h:175-183 PUSHCALL1*, act.h:92 ACT_CALL1) | inline `push; call *addr; add esp` so no outgoing-arg area exists (also a) |
| mode_arcade.c:440 / 555 | re_Arc_Continue / re_Arc_BgLoadInit | frameless chains of exe calls (also a, d) |
| misc_b43.c:426 | re_Pg_Start (b3) | call-skeleton over a pointer table `re_b43_s40_tbl` |
| r3d.h:129 | `r3d_call_at_sp(sp, call)` | calls fn with args pushed on a stack at the ORIGINAL esp (used by r3d replacements that mimic the original frame) |
| r3d_model.c:226 | global asm `re_R3d_NearClipSubdivide` | rebuilds the original 0x1e0-byte frame + 4 pushes, runs `r3d_nc_body` on a private 64 KB stack; reproduces an ORIGINAL BUG (Q1 recursion reads stale `[esp+0x8c]`), see decomp-r3d.md section 4 |
| r3d_sprite.c:27,42,222 | `hgl_draw_sprite_as_445aa3/4458f3/444a3e` | fake return address so drawhash.c (harness) names the same sprite builder; harness-only, see (e) |

### (a) call thunks to original exe addresses (the asm part)
Most are inside (d) verbatim ports, but these naked functions are *only* a thunk or a thunk plus a few instructions:

| file:line | function | what |
|---|---|---|
| misc_b32.c:428 | re_Hud_CacheReset (0x436680) | `call 0x4298b0; movb $1,0x4929f4; jmp 0x418b30` |
| misc_b34.c:306 | re_Obj_TestTrigger | see (b) |
| misc_b15.c:380 | re_Cam_DrawSetup | see (b) |
| misc_b38.c:400,412 | re_Scene_KickA / re_Scene_KickB | push constants, tail-call 0x424140 (Cutscene_Offset) |
| misc_b38.c:133,159,206,238 | re_Menu_ItemUpdate / DrawVolume / DrawItemFrame4 / DrawItemFrame3 (0x40cd10/50/0x40d030/90) | call chains into 0x40cb20, 0x40cbf0, 0x40f770/0x40f870/0x40f970/0x410070/0x40ff40, 0x429900/a20/c30 (also d) |
| misc_b38.c:498 | re_Hud_BlinkIcon (0x40ee70) | calls 0x4125c0 + sprite cursor 0x429900/a20/ac0 (also d) |
| misc_b38.c:426 | re_Stage_OutroStep (0x40e920) | float drift (c) + calls 0x40edb0, 0x412710, 0x418b50, 0x424380, 0x437bb0/bc0 |
| misc_b26.c:330 | re_Cutscene_Offset (0x424140) | fadds/fstps x3 then tail-jump 0x424380 (c + a) |
| misc_b11.c:430 | re_Clear_TickPhase (0x416e10) | 0x40f030, 0x416f90, 0x424ea0 chain (d) |
| misc_b32.c:227,241 | re_Intro_Dispatch / re_Intro_Render | table 0x48f498[stage] indirect call; 0x403730, 0x404ea0, 0x4084b0, 0x441a70.. (d) |
| act_stage0.c:473, act_stage1.c:398 | re_Obj_State41c2a0 / re_Obj_State422e90 | 0x41b030, 0x41d780, 0x41c2f0/0x41c410 or 0x422ef0/0x423200/0x423260 (d) |

### (c) x87 precision / order tricks
| file:line | function | what |
|---|---|---|
| math.c:24,30 | re_Math_SinLut / CosLut (b3) | `LUT_INTERP`: table[i] + (table[i+1]-table[i]) * frac[f], result left in ST0 unrounded (`long double` return) |
| math.c:53 | re_Math_Atan2 (b3) | global asm: fpatan, fmuls by 0x46fffe00 constant stored in the frame, 16-bit fistp, result in ax only (upper eax untouched; C version diverged proving-ground t2144) |
| math.c:113 | re_Math_Sqrtf | `fsqrt` via constraint `"+t"` then round to float |
| misc_b20.c:200-205 | re_Mat_LoadSinCosA/B/C, re_Mat_EpilogA/B/C | sin/cos LUT interpolation into the CALLER's frame (`[ebp-8]`, `[ebp-4]`), 16-bit load keeps eax upper half; shared epilogue reached by jmp (also b) |
| misc_b26.c:330 | re_Cutscene_Offset | float adds into camera step values, fxch order (also a) |
| misc_b38.c:426 | re_Stage_OutroStep | `flds/fadds/fstps` (also a) |
| misc_b38.c:457,465 | re_Math_FloatToInt / re_Math_MulFtol | **converted to C in this pass** (section 4) |
| misc_b44.c:291 | `ANGLE_DELTA30` macro | 16-bit `sub; cwd; idiv cx` (/30 on int16, only ax/cx/dx touched) |
| r3d.h:159 | `r3d_fistp` | fistpl with the current rounding mode (round to nearest) |
| r3d_sprite.c:388 | `if (far_leak) asm("flds g_farZ")` | deliberately leaves a value pushed on the x87 stack (ORIGINAL BUG reproduced; later code/frame sees it) |
| misc_b25.c:838 | re_Obj_Launch_Update (b3) | `flds/fsubs/fstps` mixed with frame-dependent calls (also b, d) |
| misc_b33.c:353-618, misc_b35.c:339 (b3) | RunAll (`fildl/fmuls/fstps`), State41f5a0, State41fa20 | `fsubs/fxch` sequences inside verbatim ports (also d) |

### (d) whole verbatim ports
asm2c-b3 (b3) owns: misc_b33.c (re_StageObj_SpawnBatch :353, re_StageObj_RunAll :460, re_Obj_Init41f550 :579, re_Obj_State41f5a0 :616, plus `.data` slots :341/:449/:575/:607),
misc_fix3.c (re_Result_DrawPlayerStats414160 :258, re_Result_Update :394, re_Hud_AllUpdate :555, re_Obj_Init41f090 :605, `.data` slot :17),
misc_b25.c (re_Obj_MultiPart_Update :475, re_Obj_Launch_Update :838, `.data` slots :455), misc_b35.c (re_StageObj_State41fa20 :339, `.data` slots :317),
misc_b43.c (re_Pg_Start :426), misc_b51.c (re_M8_PadPage :438), math.c (Sin/CosLut, Atan2).

Verbatim, NOT owned by b3 (candidates for a later asm2c wave; each exists because a C version diverged, usually through stale stack):
act_stage0.c:473 re_Obj_State41c2a0, act_stage1.c:304 re_Obj_Init422d90 (0x20-byte local table, 0x4231c0 runs 0x20 lower), act_stage1.c:398 re_Obj_State422e90,
misc_b11.c:430 re_Clear_TickPhase, misc_b24.c:595 re_Obj_Init41f440 (stale y = return-address slot), misc_b31.c:811 re_Obj_TableBodyState (table 0x48ae1c callbacks),
misc_b32.c:227/241/428 (Intro_Dispatch, Intro_Render [0x442060 gets stale upper half of 0x4db8c4], Hud_CacheReset), misc_b38.c:133/159/206/238/426/498,
misc_b5.c:150 re_SprCache_PrintNumber (digit buffer left below esp is read later by a draw call), mode_arcade.c:440/555, mode_dispatch.c:243/300/401/499.

### (e) other
| file:line | what | port plan |
|---|---|---|
| src/harness/coverage.c:63 | naked VEH entry for the coverage tool | harness only: exclude from the port |
| r3d_sprite.c:27,42,222 | fake-return-address HGL calls for drawhash | harness only: in the port call the builder directly |
| misc_b25.c:455, misc_b33.c:341/449/575/607, misc_b35.c:317, misc_fix3.c:17 | `.data` slots holding absolute exe call targets so `call *slot` keeps registers untouched | part of (d): disappear with the ports |
| misc_b43.c:424 | `re_b43_s40_tbl` pointer table of exe addresses | same |

## 2. Portable strategy per class

Mechanism: add a `VC2_PORT` macro (CMake option, off for the hook build). Every `#ifdef`-ed branch keeps the hook build text unchanged, so the hook build stays bit-identical.

**(b) residue as explicit state.** The C bodies already take the stale value as a parameter, so under `VC2_PORT` the naked wrapper is replaced by a plain C function
`re_X(o)` that calls `body(o, g_residue_<slot>)`. The slot value is a *deterministic function of what the previous call at that depth wrote*, so for a portable
game that does not need to match the original exe bit-for-bit (a native build has no recording to match; it only has to behave sanely), pass the value the original
would have had in the common case (documented per site: e.g. variant 0/1 locals, `0x438f1a` return address) or a zero. Only if a cross-check against recordings is wanted,
mirror the slot in a global written by the caller (`g_residue_41e950 = ...`) at the producing call. Return-address residue (0x438f1a, State41f440 stale y) becomes a constant.
Frame-depth wrappers (mode_dispatch, mode_arcade, PUSHCALLn, `r3d_call_at_sp`, NearClipSubdivide): under `VC2_PORT` `PUSHCALLn` -> ordinary `CALL`, `r3d_call_at_sp` -> direct call,
NearClipSubdivide -> the plain recursive C body with the 12-float corner array initialised (fixes the original bug deterministically, accepting a one-object visual delta).

**(c) x87 as C, order preserved.** Under `VC2_PORT` use `long double` with explicit casts (`(float)` where the original `fstps`), keeping the operand order
(`a*b` vs `b*a` is exact for floats; `x+y+z` grouping must follow the asm). Sin/Cos LUT: `s = lo + (hi-lo) * frac[f]` evaluated in `long double`, returned as `long double`
(already the ABI of these functions). Atan2: `(int16_t)lrintl(atan2l(b,a) * 32767.0L/3.1415925L)`; `fpatan` and `atan2l` agree to the last ulp on glibc/musl x87 but NOT under WASM
(no x87): there use `double` and accept a +-1 angle-unit difference. `r3d_fistp` -> `lrintl`. `fsqrt` -> `sqrtl`. `ANGLE_DELTA30` -> `(int16_t)((int16_t)(v-g) / 30)`. The leaked
`flds g_farZ` (`far_leak`) is dropped in the port (it only exists to keep the x87 depth identical).

**(a) call thunks -> direct calls.** Generate from `re/symbols/names.csv` a header `port_calls.h` with `#define ORIG_<addr> re_<Name>` and make `CALL(R, CC, addr, ARGS)`
expand to `((R (CC*) ARGS) ORIG_<addr>)` under `VC2_PORT` (506 distinct targets; every function exists in C, `progress.py` shows 0 todo). Since `addr` is a literal, the
preprocessor resolves it (`ORIG_##addr`). Naked thunks that tail-jump (`Cam_DrawSetup`, `Scene_KickA/B`, `Hud_CacheReset`, `TestTrigger`, `Cutscene_Offset`) become
`{ body(); return re_Target(args); }`. `MEM()/GF()/M32()` stay (they are the game's globals; in the port back them with a linked `.bss` image at the same addresses or a
struct) -- that is the next-larger port task and independent of asm.

**(d) verbatim ports.** Not portable by construction. Under `VC2_PORT` each needs a hand C version: asm2c-b3's job. Where it diverged only through stale stack, the (b) treatment applies;
keep the asm under `#ifndef VC2_PORT` and write the C body under `#ifdef VC2_PORT`. Order of attack: wrappers that merely call 3-6 other re_ functions (misc_b38 menu/HUD, misc_b32, misc_b11) first.

**(e)** drop harness-only sites from the port target.

## 3. Priority
1. Add `VC2_PORT` + `port_calls.h` generator (unlocks class a everywhere, incl. the 1466 CALL sites).
2. Class (b) thin stubs: 16 sites (table 1), mechanical, one `#ifdef` each.
3. Class (c): 9 sites; write the `long double` versions and diff against the asm on random inputs with the existing selftest (`sys_selftest.c`).
4. Class (d) unowned (about 30 functions), after b3 finishes its batch.
5. R3d frame emulation (NearClipSubdivide, `r3d_call_at_sp`, HGL shims) last: needs a decision on matching the original's stack bug.

## 4. Part 2 conversions (hook build must stay identical)
- **misc_b38.c re_Math_FloatToInt / re_Math_MulFtol**: converted from naked tail-jumps to `__ftol` into plain C (`(int32_t)(int64_t)(long double)` with the same operand order).
  Verified: hooks (1340), all 14 recordings (6 standard + proving-ground-f2/f3, menus, menu8, padhud, rec7-a/b/d) state and draw stream identical.
- Skipped (diverge-prone or frame-dependent): everything in (b) (the stale slot is the point), `Cutscene_Offset`/`Scene_Kick*`/`Hud_CacheReset`/`TestTrigger`/`Cam_DrawSetup`
  (tail jumps; the callee sees the caller's frame, so a C call changes the stack depth the callee's stale reads see). `Hud_CacheReset` and `Cam_DrawSetup` are the best next
  candidates (callee 0x418b30 / 0x440df0 would need checking for stale reads first).

