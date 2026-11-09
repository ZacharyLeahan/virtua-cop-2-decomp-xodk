# Lane ACT: actor / task callbacks (enemy, object and effect behaviour)

Status: lane ACT started 2026-11-01 (batch act-b1). Sources: `src/game/act.h` (structs), `src/game/act_*.c`,
hook list `src/game/hooks_act.inc`, tools `tools/act/`. The act_*.c files are compiled with
`-mpreferred-stack-boundary=2 -fno-optimize-sibling-calls` (CMakeLists.txt, see section 3).

## 1. The actor model [V where code was read]

There are at least two kinds of "actor" record in PPJ2DD; the `tbl_ActorCallbacks_*` tables belong to the **stage objects**:

- **Stage objects** (`g_stageObjs`, 0x4dd160): a static array of **25 x 0x858-byte** `StageObj` records (act.h). Props,
  vehicles, doors, effects; anything a stage script places. This lane's tables drive them.
- **Enemies** (`g_actors`, 0x52bbe0, 10 x 0x5d0-byte `Enemy` records, enm.h) are a separate pool: section 1b.

**Per-stage tables.** `g_stageCtx` (0x4cf164) points to the current stage context; `*(int16_t *)(g_stageCtx + 0x18)` is the
stage number 0..7 that indexes three 8-entry pointer arrays in `.data`:

| Array | Indexed by stage, gives | Used by |
|---|---|---|
| 0x473f68 | per-type info table; `obj->typeInfo = tbl[stage][rec->type]` | `StageObj_Spawn` 0x41a9d0 |
| 0x473fa8 | the stage's spawn-script header; `g_stageObjScript` (0x4ea1f8) = it | 0x41a8f0 |
| **0x473fc8** | **the `tbl_ActorCallbacks_*` table**: `obj->fn = tbl[stage][rec->behaviour]` | `StageObj_Spawn` 0x41a9d0 |

0x473fc8 = { 0x48ae80, 0x475d70, 0x461640, 0x4ccd18, 0x4866f0, 0x48ae80, 0x4866f0, 0x46d858 } for stages 0..7, so
`tbl_ActorCallbacks_46d858` is stage 7's, `_475d70` stage 1's, `_461640` stage 2's, and stages 0 and 5 share 0x48ae80 (the
pointer-table scan found it as `_48ae7c`, one dword early; entry 0 is at 0x48ae80). Stage 7 has no spawn script
(0x473fa8[7] = 0). That is why these tables have no code xrefs: they are reached only through 0x473fc8.

**Spawning.** The script header's first dword is the stage-timer value at which the next batch spawns, `+4` points to
24-byte `StageObjRec` records (act.h) ended by `type == -1` (`-3` clears that slot's 0x80 flag, `-2` skips it).
`StageObj_RunAll` (0x41ad60) runs `StageObj_SpawnBatch` (0x41a910) when `*g_stageObjScript == g_stageTimer` and advances
the script by 4 dwords. SpawnBatch fills slots 0, 1, 2... in record order (`slot` = index), then clears 0x80 on the rest of
the 25 slots; `g_stageObjCount` (0x4ea1fc) = number of records. After `StageObj_Spawn` it calls 0x41aae0, 0x41ab40,
0x41ac60, 0x41ace0 on the object (not decompiled yet).

**Running.** `StageObj_RunAll` (0x41ad60; stage play) and `StageObj_RunAllSimple` (0x4243c0, all 25 slots) set up the camera
matrix and then call `obj->fn(obj)` for every slot with `flags & 0x80`. One cdecl argument, the object; no return value.
So a callback table entry is the object's **initial** `fn`: an "init" callback that sets up the work area and stores
the real per-tick state function in `obj->fn` (e.g. 0x41f090 sets `fn = 0x41ef80` and calls it once in the same tick).
The state functions are not table entries and mostly start inside what Ghidra thinks is a larger function.

**The shared callbacks.**
- `0x41b450 Obj_DrawOnly` (index 0 of every table) is itself a per-tick function: it just calls `StageObj_Draw`
  (0x41aec0: matrix push, translate `pos`, rotate by `rot[2], rot[1], rot[0]`, save the matrix at +0x370, draw `model`
  if `mode & 1` unless `flags & 0x40`, draw `nParts` sub-parts with 0x41bab0, pop).
- `0x4310e0 Obj_InitBodyByVariant`: `Body_Init(obj, &obj->u, params[variant])` from the {params, ?} pairs at 0x48ae18.
- `0x422980 Obj_InitDrawFlagsByVariant`: `mode` = first byte of the 12-byte per-variant record at 0x475d30.
- `0x422d90`, `0x41c070` (the other two of the five "common" entries) are not in table 46d858.

**The work area** at +0x730 (0x128 bytes) is per behaviour: a `RigidBody` (Body_Init, see R3D lane), a `Spring`
(0x410820 `Spring_Init(s, k[3], damping)`: zeroes the state, stores k and the damping), or a raw descriptor (0x411520).
Several behaviours also initialise one of two stage-wide spring arrays indexed by `variant`: 0x4dcde0 + 0x48*i and
0x4dd070 + 0x48*i (variant is the player / side index 0..2 in these callbacks).

Field knowledge (offsets in `StageObj`, act.h): +0 flags (0x80 active, 0x40 hidden), +4 slot, +5 type (rec[0]), +6 nParts,
+7 variant (rec[2]; some inits overwrite it), +0xa group (rec[1]), +0xf, +0x14 typeInfo, +0x18 mode (bit 0 draw model;
bit 2 and 0x780 cleared by 0x430770), +0x1c savedMode, +0x24 rec+0x10, +0x34 link (another StageObj), +0x38 fn,
+0x3c model, +0x8c pos[3], +0x98 pos2[3], +0x278 rot[3] (int16; Body_Init reads them, so inits set them first),
+0x36e rec+0x16, +0x370 matrix, +0x730 work area.

**Recordings -> stage number (act-b2, `StageObj_Spawn` coverage, settled).** arcade-stage1 plays **stage 0** (table 0x48ae80; entries 0,1,4,5?,7-13,27,28),
arcade-stage2 plays **stage 1** (table 0x475d70; behaviours 3,5,6,7,8,10), arcade-stage3 plays **stage 2** (table 0x461640; behaviours 5,7,8,19,20).
The stage-0 spawns (0x4310e0, 0x430770, 0x430c30, 0x42f4c0, ...) also appear in the stage2 and stage3 runs: that is the attract demo before
the course, not the course itself. So "stage N of the game" = stage number N-1; stages 3..7 are not reached by any recording.

## 1b. Enemies [V where code was read; enm-b1]

Sources: `src/game/enm.h` (Enemy, EnemyType, EnemyHitPart, EnemySpawnRec, EnemySpawnEntry), `src/game/act_enemy.c`.

**Pool.** `g_actors` (0x52bbe0) = 10 x 0x5d0-byte `Enemy` records (0x52bbe0..0x52f600; 0x40a990 zeroes all 0xe88 dwords).
Byte +0 = active. Not a linked list: every loop walks the 10 slots.

**Spawning (scene script -> wave -> slot).**
- `Enemy_LoadScene` 0x4175f0 [G name]: scene table = `*(g_stageCtx+0x20)[ctx+0x1a]`, entry `[ctx+0x1c]` (8 bytes: record list, +6 shuffle flag,
  +7 hp-scaling flag -> 0x52b32c). It fills the **spawn list** 0x52b330 (8-byte `EnemySpawnEntry` {live, slot = -1, rec*}, count int16 0x52b43e)
  from 0x24-byte `EnemySpawnRec` records ended by kind 0xff. So ctx+0x1a / +0x1c are the scene / rush point; this is the SCENE-script level.
- `Enemy_SpawnWave` 0x4146b0 (per tick, from the gameplay tick 0x416d20, just before Enemy_UpdateAll): `g_stageCtx[0]` is the current wave.
  If no entry of the wave is pending or alive, the wave advances and the wave delay ctx+0x14 reloads from ctx+0x12. While both delays
  (ctx+0x14, ctx+0x10) are 0 it spawns pending entries of the wave; each spawn reloads ctx+0x10/+0x12 from rec+2, so one enemy per delay.
  Entries with `rec->group > (int8)ctx[4]` are dropped. The entry index becomes `Enemy.prio` (+0xa, the camera's priority).
- `Enemy_Spawn` 0x414830: first free slot; `type = tbl 0x4927f0[rec->type]`; `Enemy_Init` 0x40a9b0 (identity root + 16 bone matrices,
  pos = attachOfs = rec pos, heading rec+0x18); copies the record fields (enm.h); hp = rec[3], scaled by float tbl 0x46d898[ctx[0xc]]
  (difficulty) when 0x52b32c; `attach` (rec[6]) is resolved from a stage-object id (StageObj +0xb) to a g_stageObjs slot; state = 0 ->
  `fn = tbl_EnemyState[0]`; weapon parts (0x40bb50); then the AI-class init by kind (8: 0x43d5e0, 0x10: 0x43e6d0, 0x18: 0x4260c0, 0x20: 0x436f10).

**Per tick** (`Enemy_UpdateAll` 0x414b10, every active slot, in order):
1. `Enemy_RunState` 0x415d70: `e->fn(e)`, then `Enemy_RunAi` 0x43dee0 (per AI class: 8 0x43d630, 0x10 0x43e7e0, 0x18 0x426100, 0x20 0x436fa0;
   then 0x414600). **State functions**: `tbl_EnemyState` = 0x46d8a8 (was `tbl_ActorCallbacks_46d8a8`), indexed by `Enemy.state` (+8);
   `Enemy_SetStateFn` 0x415e30 sets `fn = tbl[state]`. Entries 0 0x42af40, 1 0x414c00, 4 0x415070, 5 0x42b010, 9 0x414cd0, 0x21 0x42b0d0, ...
   (0x1a is null). Coverage (stage1 recording): states 0, 4, 5, 9, 0x21 go through 0x415e30; kinds 1, 5, 0x40 spawn. State fns also store fn directly.
2. 0x415f50 `Enemy_Attach` [G]: if attached (`attachObj != 0xff`): `attachMtx` (+0x598) = unit x translate(obj pos) x rot(obj rot; type 0x12
   objects differ) x translate(attachOfs) x rotY(attachRot); `pos` = its translation; `rot[1] = obj rot.y + attachRot`.
3. `Enemy_TickBody` 0x40b570: motion step 0x40ac10 (+0x44 frame, +0x4a request, 0x431a30 start, 0x431af0 apply into `joint[]`), **root
   matrix 0x426e50**, projection 0x426f40 (`viewPos`, `screen`, `onScreen`), clears the hit result; if on screen: head tracking 0x427040,
   **`Enemy_Draw` 0x40b350**, hit sparks 0x40b830, muzzle flash 0x40bb00, **`Enemy_HitTest` 0x40b610**; then motion events 0x40b970 (sounds,
   muzzle flash, 0x431ee0 triggers).
4. 0x414b90: `prevWorldPos = worldPos` while `(flags & 0xe) == 0`; otherwise releases the camera's target.
5. 0x4165b0: nearest enemy (Manhattan, to 0x4db8b8) that was hit this tick -> 0x52b460 / 0x52b464.
6. 0x416210: push-away from effect tasks (task type 3 in g_taskList). 7. 0x4163f0: stage-object riding rules (detach, follow).

**World transform (for M7 interpolation).** The enemy's world transform is `rootMtx` (+0xa4), rebuilt every tick by 0x426e50 inside
Enemy_TickBody: `Mat_PushUnit; translate(pos +0x18); rotY(rot[1]) rotX(rot[0]) rotZ(rot[2])` or, when attached, `load attachMtx (+0x598)`;
then `translate(rootOfs +0x58)` (motion root offset; only y if +0xd7). `worldPos` (+0x70) = its translation and `worldVel` (+0x64) its delta.
The 16 bone matrices `bone[]` (+0x13c, 0x30 each) are rebuilt by `Enemy_BuildBones` 0x40acc0 = first half of the draw pair, from rootMtx, the
type skeleton (`type->skel`) and `joint[]` (+0xdc, int16 x3 per bone, written by the motion player). They are world-space and are
also what the hit test uses, so they are rebuilt only for on-screen enemies and only during the tick. Inputs to interpolate: `pos`, `rot[3]`,
`rootOfs`, `joint[16][3]` (or the resulting matrices), plus the stage object's pos/rot for attached enemies. Everything is computed in
the update tick (draw and update are not separated), so an interpolating renderer must re-run 0x426e50 + 0x40acc0 from blended inputs,
or blend `rootMtx` / `bone[]` between two ticks.

**Draw.** `Enemy_Draw` 0x40b350: pair (0x459478)[drawKind & 0xf, or 2 if drawKind & 0x10] = {0x40acc0 build bones, 0x40b3a0 / 0x40b410 /
0x40b470 draw}. 0x40b3a0 draws the 15 `partModel[i]` with `R3d_DrawObject` under (current view matrix x bone[1+i]). Hit sparks
(0x40b830) and muzzle flash (0x40bb00, `muzzleMtx`) are drawn with R3d_DrawObject too. The current matrix on entry is the camera's.

**Gun hit test.** `Enemy_HitTest` 0x40b610 (only `shootable == 1`, only on screen): for each player port that fired this tick (g_port1 0x52b8f0,
g_port2 0x52b940; byte +2), `Enemy_HitTestCoarse` 0x40b6a0 tests 2 spheres (static 0x459428) and, if hit, `Enemy_HitTestParts` 0x40b710
tests the 21 `EnemyHitPart` spheres of `type->hitParts` and keeps the one nearest the eye (|x|+|y|+|z| in view space). Sphere test
`Shot_HitSphere` 0x431df0: centre through (view x bone) matrix, projected with g_focal / z; hit if the aim point (port +0x14/+0x16)
is within (projected radius + port+0x30). Results for this tick: `hitBits` (+0x553: 1/2 coarse P1/P2, 0x10/0x20 part P1/P2),
`hitBone` (+0x4cc), `hitPart` (+0x4c8). Port1 +0xe bit 0x10 forces a hit (debug). The state functions read these (state 9 follows a hit).
**Scoring hooks** [G]: 0x413960 (via 0x414590) adds to per-player counters g_player1+0x29/+0x38 (or g_player2's, if hitBits & 0x20) for the
enemy in 0x4dcdd9; entries are retired from the spawn list (`live = 0`) by states 0x415150, 0x4151d0, 0x415390. Not decompiled yet.

## 2. What is replaced

act-b1 (table 46d858, `act_obj.c`): 16 written.
- **Verified (6):** Obj_DrawOnly 0x41b450, Obj_Init41e950, Obj_Init41ed70, Obj_Init430770, Obj_Init430c30,
  Obj_InitBodyByVariant 0x4310e0. All 187 enabled hooks of all lanes (tree at a75e51f + act-b1; r3d_sprite.c / r3d_model.c
  / hooks_r3d.inc at HEAD, because r3d-b2 was editing them) give `RESULT identical`, state and draw, on arcade-stage1/2/3.
  Coverage (ACT_COVERAGE build): stage1 runs DrawOnly, 430770, 430c30, 4310e0 (tick 1022); stage2 runs 41e950 (tick 1050)
  and 41ed70 (tick 3547, the stale k.y read, identical); stage3 runs 430770, 430c30, 4310e0.
- **UNVERIFIED (10, `//` block of hooks_act.inc):** 0x411520, 0x41f090, 0x41f1e0, 0x41f760, 0x41f9c0, 0x421f70, 0x422030,
  0x4220d0, 0x422980, 0x42fa30. No recording spawns those behaviours.

act-b2 (`act_obj.c` + new `act_stage0.c`): 15 written, **all verified** (all 208 enabled hooks of all lanes, `RESULT identical`, state and draw,
on arcade-stage1/2/3; tree = lane files at the working copy, r3d-b3 in-progress files included and building fine).
- `StageObj_Spawn` 0x41a9d0 (leaf; the coverage probe lives in it: `ACT_COVERAGE` logs `COV spawn s<stage> b<behaviour> fn <addr> type <t>` per pair).
- Stage 0 (table 48ae80), stage1 recording: inits 0x42f0e0, 0x42f2f0, 0x42f390, 0x42f460, 0x42f4c0, 0x42f520, 0x42f570; setup 0x42f420;
  states 0x42f350, 0x42f3e0, 0x42f480, 0x42f4e0. Stage 1 (475d70), stage2 recording: inits 0x41e840, 0x41f0c0.
- Not written (in the recordings, left for later): 0x41c070 (stage 0 entry 4, large), 0x422d90 (stage 1 entry 3, large), 0x4215d0 (stage 1 entry 10, 7-state
  machine), 0x41e870, 0x41f0f0, 0x42f160, 0x42f580, 0x42edf0 (states with jump tables), stage 2 entries 0x411430, 0x411f00, 0x43f0d0, 0x440750, 0x440970.

act-b3 (`act_stage1.c`, `act_stage2.c`, helpers in `act_obj.c`): 14 written, **all verified** (all enabled hooks of all lanes, `RESULT identical`, state and draw,
arcade-stage1/2/3; normal and ACT_COVERAGE builds; harness files at the working copy). Stage 1 (475d70): states 0x41e870, 0x41f0f0, 0x4215d0;
helpers 0x41b770, 0x41b7a0 (asset-ready tests, run in all three recordings), 0x41bfa0. Stage 2 (461640): inits 0x411430, 0x411f00, 0x43f0d0, 0x440750,
0x440970 and states 0x411340, 0x411e60, 0x4408d0.
Left for later (in the recordings): 0x422d90 and 0x41c070 (large), states 0x41e9c0 (~0x3a0 bytes, of 0x41e950), 0x41edc0 (of 0x41ed70), 0x440480 (stage 2 b7 state,
x87 juggling), 0x43f1a0 (b5 work-area init, ~190 insns), 0x42edf0/0x42f160/0x42f580 (stage 0 states), 0x4407d0, 0x41b0e0, 0x41b160, 0x41bc40, 0x41b2b0.

enm-b1 (`act_enemy.c`, `enm.h`; section 1b): 12 written, **all verified** (all 244 enabled hooks, `RESULT identical`, state and draw, arcade-stage1/2/3, normal and ACT_COVERAGE builds; tools/m1 + src/harness at git HEAD because rec-b1 was editing them). All 12 run in all three recordings.
- Enemy_Init 0x40a9b0, Enemy_Draw 0x40b350, Enemy_TickBody 0x40b570, Enemy_HitTest 0x40b610, Enemy_HitTestCoarse 0x40b6a0, Enemy_HitTestParts 0x40b710,
  Enemy_SpawnWave 0x4146b0, Enemy_Spawn 0x414830, Enemy_UpdateAll 0x414b10, Enemy_RunState 0x415d70, Enemy_SetStateFn 0x415e30, Enemy_RunAi 0x43dee0.
- Coverage of states via 0x415e30: 0, 4, 5, 9, 0x1d, 0x1e, 0x21; spawn kinds 1, 3, 5, 0x40. Next: the state functions of tbl_EnemyState (0x46d8a8),
  Enemy_BuildBones 0x40acc0 (long, matrix-only), 0x426e50 / 0x426f40 (root matrix / projection, M7-relevant), 0x415f50, 0x40ac10 (motion), 0x4175f0.

enm-b2 (`act_enemy_states.c`): 18 written (17 state functions + helper 0x4150d0 Enemy_DeathFade), **all verified** (all 262 enabled hooks, `RESULT identical`, state and draw, arcade-stage1/2/3; tools/m1 + src/harness at the working copy).
- States 0x42af40, 0x42af70, 0x414c00, 0x415070, 0x415150, 0x4151d0, 0x415300, 0x415370, 0x415390, 0x415460, 0x42b010, 0x42b030, 0x42b050, 0x42b070, 0x42b090, 0x42b0b0, 0x42b0d0.
- Left for later: 0x414cd0 (state 9, jump table by kind), 0x415230 (state 7), 0x4152d0, 0x415400, 0x4154d0, 0x415520, 0x415540, 0x415560, 0x415620, 0x4156b0, 0x4157a0, 0x4159a0, 0x415aa0 (the last two ran in stage2), 0x415bc0, 0x42b1b0, 0x42b290, 0x415cd0.
- (enm-b2) Coverage of state fns that ran (ACT_COVERAGE logs `COV enmfn <addr>` from Enemy_RunState): stage1 0x414c00 0x414cd0 0x415070 0x415150 0x415370 0x415460 0x42af40 0x42af70 0x42b010 0x42b030/50/70/90 0x42b0d0; stage2 adds 0x4151d0 0x415300 0x415390 0x415560 0x4159a0 0x415aa0; stage3 0x415300 0x42b0b0.
- 0x437c10 only reads the low word of its 2nd arg, so the stale upper bits in `and eax,0xffff00ff` don't matter: pass `hp`.

enm-b3 (`act_enemy_states.c`): 5 verified + 13 unverified written. Verified (all 267 enabled hooks, `RESULT identical`, state and draw, arcade-stage1/2/3; tools/m1 + src/harness at the working copy): State 9 0x414cd0, 0x415560, 0x4159a0, 0x415aa0 (stage2), 0x415840 (knock-back picker called from state 9).
- UNVERIFIED (compiled, hooks commented in hooks_act.inc, no recording runs them): 0x415230, 0x4152d0, 0x415400, 0x4154d0, 0x415520, 0x415540, 0x415620, 0x4156b0, 0x4157a0 (= 0x415230), 0x415bc0, 0x415cd0, 0x42b1b0, 0x42b290.
- (enm-b3) **x87 excess precision:** the original does `fstp [w1]` then `fld [w1]` (rounded to float). GCC forwards the extended value from the register, which was a 1-ulp divergence (0x415560, tick 2033 stage2). Re-read through `VF(x)` (volatile float load) whenever the original reloads a just-stored float.
- (enm-b3) 0x414fd0 (dead-kind check) and 0x415020 are left as original calls; 0x414cd0's jump table maps only kinds exactly 8/0x10/0x18/0x20 to 0x43dab0/0x43efe0/0x426530/0x437690.

act-b4 (act_obj.c, act_stage0/1/2.c): 16 hooks, verified (all enabled hooks, arcade-stage1/2/3): helpers 0x41b0e0, 0x41b160, 0x41b2a0, 0x41b2b0, 0x41bc40, 0x4407d0;
states 0x41e9c0, 0x41edc0 (stale k.y slot, naked entry), 0x42edf0, 0x42f160, 0x42f580, 0x440480, 0x41c2a0, 0x422e90; inits 0x43f1a0 (work area), 0x422d90.
- **0x41c070 written but hook DISABLED:** it diverges in stage2 (tick 4713) and stage3 (tick 5573) recordings, five bytes at w+7..w+0xb one tick after the init. Stale
- (ver-b2) RESOLVED: 0x41c070 (it stored a dword where the original stores a word at w+8 and a byte at w+4), the pair 0x41c2a0/0x422e90 (now naked, original frame), 0x422d90 (naked verbatim port: its 0x20-byte local table puts 0x4231c0 lower on the stack) and Enemy_Hit415840 (case 0 must not set attachObj) are enabled; with the other 20 formerly commented act/sys hooks all four standard recordings are identical.
  slots k.y (entry esp - 8) and the stage record (esp - 0xc) are handed in by the naked entry, and the spring state matches, so the cause is the stack residue the original
  frame leaves for the later state call. Fix: write the init as naked asm mirroring the original frame (or find the garbage reader in 0x41c2f0 handlers).
- Still not written: 0x4231c0, 0x422ef0, 0x423200, 0x423260, 0x41d780, 0x41c2f0/0x41c410/0x41c750, 0x43f390 and its callees (0x43f410, 0x43f6a0, 0x43f4c0, 0x43f4e0), 0x41ab40, 0x41aba0, 0x41bb90.

## 3. Gotchas

- **Stale locals.** 0x41ed70 never writes k.y of the vector it passes to `Spring_Init` (the local at entry esp - 8) and
  0x41e950 leaves the damping local (entry esp - 0x10) unset for variants other than 0/1. The value lands in `.bss`, so
  it is in the state hash. The replacements are naked entries that read that exact stack slot and pass it to the C body.
  The bytes there come from whatever ran before at that depth, so the replacement is only exact if the code before
  it leaves the same bytes. Keep these frames close to the original.
- Floats passed by value or copied are handled as raw `uint32_t` bits (Spring_Init's prototype takes the bit patterns), so
  no x87 load/store can quiet an sNaN in a stale value.
- `-fno-optimize-sibling-calls` for act_*.c: the inits that end with "set fn, call fn" would otherwise tail-jump, and the
  state function would run 8 bytes higher on the stack than in the original.
- `mov eax,[x]; mov [y],eax` copies (pos -> pos2) are done as dword moves, not float assignments.

## 4. HANDOFF (end of act-b1)

### Build / run on the droplet
- Workspace `/work/lane-act` (repo copy `repo/`, Wine prefix `prefix/` copied from lane-sys, Xvfb `:93`, recordings symlinked as in
  lane-sys). Sync from pro with `rsync -a --delete --exclude extract --exclude build --exclude .git --exclude 'build*'`.
  `build/` = normal build, `build-cov/` = `-DCMAKE_C_FLAGS=-DACT_COVERAGE` (ACT_COV() probes; COV lines in vc2re.log).
- `tools/act/verify.sh ACT|all|<list> [recordings]`. `all` = every enabled hook of hooks.inc + hooks_r3d/sys/act.inc
  (skips `#if 0` blocks, `//` lines and HOOK_TEST). Use `BUILD=/work/lane-act/repo/build-cov` for a coverage run.
  **Delete `/work/lane-act/base` after every rebuild** (and when switching between build and build-cov).
- One verify run of 3 recordings is about 5 minutes (baseline + hooked, about 45 s per run).

### How to pick the next table
- `tbl_StageObjInit` (0x473fc8) gives each stage's table: stage 0/5 0x48ae80, 1 0x475d70, 2 0x461640, 3 0x4ccd18, 4/6 0x4866f0,
  7 0x46d858. The arcade recordings play stages 1..3 of the game. Settled in act-b2 (section 1): stage1 = stage number 0 (0x48ae80), stage2 = 1 (0x475d70), stage3 = 2 (0x461640).
- Best next: **0x475d70** (52 entries; 12 already written here, so most of what is left is new) and the per-tick
  **state functions** the inits install (0x431110, 0x430340, 0x430820, 0x41e9c0, 0x41edc0, 0x4229b0, ...). They are not table
  entries, and Ghidra put most of them inside larger functions: take the bounds from the disassembly, and hook each at
  its own address (like the SYS mode chunks).
- Also unread: the post-spawn helpers 0x41aae0 / 0x41ab40 / 0x41ac60 / 0x41ace0, and StageObj_Draw's part drawer 0x41bab0.

### Gotchas
- Inits that end with "fn = X; X(obj)" must really call X (not tail-jump): act_*.c has `-fno-optimize-sibling-calls`.
- Stale locals (section 3): read the exact entry-esp slot in a naked entry and pass it to the C body (act_obj.c, 0x41ed70).
- Body_Init reads `rot[]`: keep the angle stores before it.
- `variant` (+7) indexes tables with no bounds check, and some inits overwrite it (0x421f70 sets 0, 0x422030 1, 0x4220d0 2).
- __ftol truncates via a 64-bit fistp: `(uint8_t)(int64_t)f` is the exact match.
- (act-b3) State functions are often inside a bigger Ghidra function; jump tables sit right after them (read with `objdump -s`). `call 0x448808` is
  `__ftol`, not rand: `(int32_t)(int64_t)(f * k) & 7` in C. Several states share a shape (asset test, impulse via Body_AddForce at attachment `work+0x84+12*i`,
  blink, deactivate at b09 > 0x5a): 0x411340, 0x41f0f0.
- (enm-b1) Enemy hit test compares the |x|+|y|+|z| sum in x87 precision (`fcom` before `fstp`) and treats unordered as "less": `!(sum >= best)` on a
  `long double`. 0x43dee0 tail-jumps to 0x414600 (no locals there, so a plain call is exact). Jump tables of 0x414830 / 0x43dee0 only map kinds 8/0x10/0x18/0x20.
- (enm-b1) verify.sh's COV summary is empty for these runs ("binary file matches"): read COV lines with `grep -a COV runs/<tag>-<rec>/vc2re.log`.
- (act-b4) Several states pass an uninitialised local (`sub esp,N` frame with one slot never written, e.g. 0x41edc0 k.y at entry esp - 8): same naked-entry trick as 0x41ed70. If a state/init diverges one tick *after* it runs with a few unaligned bytes off, suspect residue of the original frame left on the stack (0x41c070).
- (act-b4) 0x41b160 compares the reloaded pos.y with `!(x >= floor)` (unordered counts as below); reload stored floats with VF(). `ran` bytes and 8-bit loop counters (`jbe` on uint8) wrap: use uint8 loops.
- (misc-b1) `tools/act/verify.sh`'s `all`/hooklist only reads `hooks.inc hooks_r3d.inc hooks_sys.inc hooks_act.inc` (awk does not follow `#include`), so `hooks_misc.inc` is skipped: pass the misc hooks in the list explicitly, or extend the hooklist. A full lane list is ~310 hooks.
- (misc-b1) `windows.h` (via generated/symbols.h) already pulls in `mmsystem.h`, so `MCI_OPEN_PARMSA`, `MCI_OPEN`, `MCI_OPEN_TYPE` and `mciSendCommandA` are declared; do not re-declare them (conflicting-type error). The replacement needs `winmm` in `target_link_libraries`; the MCI device id it stores (0x52b47c) is stable across replays, so it can stay hashed.
- (misc-b1) 0x410b60 divides a sign-extended int16 by 256 with a sign fixup (`(v + ((v>>31)&0xff)) >> 8`, low byte) - equivalent to a truncating `(int8_t)(v/256)`; 0x410b60/0x410b00 output a menu-nav record at 0x52b484+player*4 that `Input_DecPort` (0x410ce0) pre-zeroes.
- (misc-b2) Two stage-object post-spawn helpers read uninitialised stack: 0x41aae0 seeds its model-presence mask (+0x18) from the dword at entry esp-4 and only clears the low byte (the value is the caller's `push obj`, so mode = (obj & ~0xff) | bits), and 0x419ec0 reads the byte at entry esp-1 when owner+0x4f1 is neither 1 nor 2. Both use a naked entry that passes the exact slot through.
- (misc-b2) 0x41a1f0 (shot integration) stores vel to memory and reloads it (rounded) before `pos += vel`: reload with VF() or the unrounded extended value leaks into pos and diverges ~200 ticks later.
- (misc-b2) A `__asm__ volatile("...")` with no operands is *basic* asm: use `%esp`, not `%%esp`, and reference a called C body by its PE-mangled name (`_name`, leading underscore on i686-w64-mingw32) or the linker will not find it.
- (misc-b3) re/coverage.csv cells are the FIRST TICK a function ran (empty = never ran; 0 = startup). The standard 4 recordings miss some functions that only run late in freeplay-all (e.g. 0x40e870/0x40e8d0 at ~70k ticks, 0x40ed70/0x40edb0 at ~21k): verify those with freeplay-all.
- (misc-b4) The HUD sprite-slot API (0x429900 pos, 0x429a20 anim, 0x429ac0 draw) and 0x436720 read only 16-bit args, so stale upper halves of pushed registers in the originals (e.g. `edi`, post-`movsx ax`) are harmless; write them as uint16_t.
- (misc-b5) 0x429c30 (digit printer) leaves its stack frame (digit buffer, locals) as stale bytes that a later draw call reads: a C replacement diverged the draw stream (state hash identical) at arcade-stage1 t1301; a verbatim naked-asm copy (calls through ecx/eax, local labels) is identical. A draw-only divergence with equal state hashes in a pure-state function means stale stack.
- (misc-b5) `tools/bisect_hooks.sh` does NOT deploy the build: run `tools/m1/deploy.sh` after every ninja build, or you bisect the old DLL.
- (misc-b6) Straight-line 16-bit mirror code (0x431b80) can be transcribed mechanically from objdump with a script (reg vars + H(off) macro) and is exact; `fst`-then-`fmul` chains (0x431df0) are reproduced by keeping the value in a `long double` and storing the float copy separately. MSVC-style one-arg tail calls (0x431030 -> 0x430d30) ended up 8 bytes deeper in GCC; no divergence seen in 5 recordings.
- misc-b8: script opcode handlers take (obj, script) with the op pointer at script+4, but 0x423630 stores into the script (scr+0x2c), and 0x4231c0 writes its second arg. Check which arg each store targets, since a swapped arg diverges only in the recording that runs it.
- (misc-b9) x87 compare in 0x425b10 treats NaN as 'less' (fcomp C0=1 on unordered); C `<` differs only for NaN keys, not seen in any recording. Tail `jmp` (0x425450 -> 0x4253d0) is replaced by a plain call.
- (misc-b10) Float literals with an f suffix are still folded as exact long double constants under the pragma (0.00125f became the long double 0.00125, diverging 0x419c80): put every inexact float constant in a `static const float` and check the emitted `fld DWORD` (not `fld TBYTE`) against the original.
- (misc-b11) 0x416e8f is the middle of 0x416e80 (after a nop pad), not a function: not hooked. x87 compares of float sums against a stored float (0x416210, 0x4165b0) need long double temporaries to keep the unrounded value; ftol of a float product goes through 0x40e9a0.
- (misc-b11) An original that tail-jmps into a drawing function (0x416e10 -> 0x416f90) must be naked asm: a C wrapper's extra frame shifts the stack and changed draw output (2 polys missing, state identical). tools/bisect_hooks.sh does NOT redeploy: run tools/m1/deploy.sh after each rebuild.
- (misc-b12) `re_hooks_install` copies the HOOKS list into `char cfg[8192]`: a list of ~520 names is silently truncated mid-name ("unknown replacement 'Cursor_Dra'", exit 3 at tick 0). Until it is enlarged, verify with `tools/act/verify.sh "all,"` (the harness `all` token, same set). Also: stage-object x87 distance maths (0x41b460) stays in long double and is rounded to float only where the original `fstp`s; "abs" of a float is a signed-int test of its bits (`jle` includes +0, so +0 becomes -0).
- (misc-b13) 0x41d1a5, 0x41e89b, 0x41e8f4 are mid-function addresses (live esi, no prologue), not hookable entries; stage-script ops (0x41d050..0x41d430) take (obj, script state: +4 flags 0x80, +8 s16 counter, +0xc cmd ptr) and advance the cmd pointer themselves; 0x41d5a0 spills x87 temps as TBYTE under excess-precision=standard (harmless: x87 stack empty there).
- (misc-b14) 0x42e4a0 float-bit ladder: model index from `(int32)bits < 0x3e19999a...` thresholds on the stored float ratio, first test is an extended-precision compare against 0.05f at 0x44d928; locals all written before read, no stale stack seen.
- (misc-b15) Camera-script ops (0x440010..0x440430, (a, s) with op pointer at s+0) wait on an x87 distance sum compared on the unrounded value (`sum >= thr` on long double; abs picks the negate path for 0/NaN); 0x440c40 tail-jumps to 0x440df0 so its entry is naked (C body + jmp); GCC's `fld st0` for a repeated 0.1f constant used one more x87 slot than the original, harmless in these leaf ops.
- (misc-b16) 0x43d8e0/0x43d960 compare the float at +0x98 as raw integer bits (signed/unsigned mixed, `cmp ecx,0x42b00000; jle`): port with int32/uint32 exactly, not as float compares. Pushed `dl`/`ax` args have stale upper bits; callee reads only the byte, so a uint8/uint32 param is fine.
- (misc-b17) 0x43e9c0 passes ecx (still the arg pointer on the random-move paths) as the move count to 0x43ebe0, which divides by it as an int: port the leak, not a constant; 0x43e340/0x43e030 keep `k/n` and the ease ratio in long double (Ghidra shows a float).
- (misc-b18) A stage-object state that is a bare `call X(o)` wrapper (0x438f10 -> 0x41d5a0) leaves its return address (0x438f1a) as stale stack that X's callees copy into object memory: a C wrapper diverged freeplay-beginner t6581 (page diff shows an original-code return address 0x00438f1a vs a mingw 0x77.. address); make it naked: `pushl 4(%esp); pushl $0x438f1a; jmp X` so the unhooked tail `add esp,4; ret` still runs. The Snd_* layer (0x4383c0..0x438bc0) is only verified on its g_dsound==NULL early-outs (headless Wine has no IDirectSound).
- (misc-b19) The boss-1 cluster 0x437030..0x437690 only runs in freeplay-all (first ticks ~68.5k-70k), so only that recording exercises it; 0x4371fe is the middle of Enemy_PickReaction (0x4371f0, `nop` pad before it), not a hookable entry. 0x437770 reads only its second argument (first is dead); `0x403940` is really a 2-arg cdecl (3, 0/1) although Ghidra shows void.
- (misc-b20) 0x441ba7/0x441cb2/0x441db2 are `call`ed helpers that use the CALLER's ebp frame ([ebp+8] angle, [ebp-8]/[ebp-4] results) and 0x441bea/0x441cf5/0x441df5 are shared-epilogue chunks reached by `jmp`: hook them as verbatim naked asm (no prologue; the harness jmp lands with the caller's ebp/esp intact). `re_Hud_DrawSpriteAt` is already taken (0x404140, r3d_sprite.c): grep `re_<Name>` before naming (duplicate symbol only shows at link). `call esi` with esi=[0x807458] is the sprintf import: call it through the same pointer.
- (misc-b22) Win32 calls the original makes through its import table (LoadLibraryA/GetProcAddress/FreeLibrary/SetFocus at 0x8072c4/0x8072c0/0x8072d0/0x807444 ...) must also go through the IAT slot (`MEM(fnptr, 0x8072c0)`) in a replacement: the harness hooks GetProcAddress there to wrap the plug-in's draw slots, and a direct call from the DLL (Hgl_SelectPlugin 0x40a0e0) made every draw call vanish from tick 1 (state identical, draw stream empty). MEM() needs typedef'd function-pointer types. 0x40b970 (enemy script op 3) reads its uninitialised local (dword at entry esp - 4) as the bone index when e+0x4f1 is not 1/2: naked entry like misc-b2's 0x419ec0.
- (misc-b21) Calls to timeGetTime/mciSendCommandA/SetTimer/CreateFileA from a replacement must go through the EXE's IAT slots (0x8074ac, 0x8074a8, 0x8073e4, 0x8072e8): the harness virtualises timeGetTime only in the EXE's import table, so our DLL's own import would return real time. Music_PlayTrack/0x412690 ran only on early-out paths in headless Wine (no CD device), so their MCI branches are unexercised.
- (misc-b23) The name-entry screen (0x4181d0..0x418830) reads the tile-grid depth float 0x52b158 as raw dword bits (`cmp ebp,0x42b40000` equality, then a signed integer `jle`): port with uint32/int32, not float compares. Callee-side `byte` args are passed as dwords with stale upper bytes (0x4183a0 gets `[esp+0x12]` = player in the low byte only). 0x41a3d0's tail jump goes to a bare `ret` (0x41a6b0) and 0x41a6a0 is a `ret` stub, so plain returns are exact; 0x418a10's `1/i` is an extended fdivr rounded at the float store (`(float)(1.0L/(long double)i)`).
- (misc-b24) The 3-float vectors the originals pass to Spring_Set (0x410870) / Spring_Init (0x410820) from locals (0x41c7a0, 0x41cae0, 0x41f370, 0x41f490, 0x41f440) leave the middle y float unwritten: it is the stale slot at entry esp - 8, so use the naked-entry pass-through (`movl -8(%esp),%eax` + push); an init that then calls the state directly (0x41f440 -> 0x41f370) must be a verbatim naked port so the inner call reads the return-address slot of its own Spring_Init call. All five verified identical on all 5 recordings.
- (misc-b26) `rsync --delete` into a lane workspace: the lane's source lives in `$M1_ROOT/repo/` (prefix, recordings, runs, base are siblings of it), so sync into `/work/lane-sys/repo/`, never `/work/lane-sys/` (the `--exclude 'build*'` also protects `repo/build` and makes `--delete` wipe the rest of the workspace); the continue screen (0x4239e0..0x424040) is exercised by every recording, and 0x424140 (tail-jmp to 0x424380) is a verbatim naked port with `jmp *%edx`.
- (misc-b27) All 20 hooks identical on all 5 recordings (815 hooks). x87 state fns that store a float then compare a re-read sum (0x4263e0) port as `!(sum >= limit)` on long double with VF-style volatile reloads; the boss cluster 0x4260c0..0x426480 only runs in freeplay-all. Lane-sys verify via `M1_ROOT=/work/lane-sys M1_DISPLAY=:94 tools/act/verify.sh all` (tools/sys/verify.sh takes a literal list).
- (misc-b28) All 20 hooks identical on all 5 recordings (835 hooks); the parts object (0x427ca0..0x4285c0, sub-struct +0x730) and the Move handlers 0x428710..0x428a70 run only in freeplay-all / freeplay-beginner-full. x87 compare + `test ah,0x40` (fcomp then C3) is "equal OR unordered": port as `!(a < b) && !(a > b)`, not `a == b`; 0x426f40 stores `focal/z` as a float but multiplies the UNROUNDED quotient into +0x98 (keep a long double q, reload +0x94 for +0x9c). A one-off `freeplay-beginner` "divergent first_tick=1" with empty pages and the `launch_act.sh: /proc/N/environ: No such process` line is a launch race with the other lane's Wine (baseline vs hooked differ at tick 1): re-run that recording alone (`verify.sh all freeplay-beginner` after `rm -rf base/freeplay-beginner`) before bisecting.
- (misc-b31) 0x431110 (table-callback body state: `push esi; push edi`, then `call [var*8+0x48ae1c]`) diverged arcade-stage1 t2321 (page g_stageObjs obj+0x408.., sub-struct) as a C function and is exact as a verbatim naked port at the original frame depth: callbacks that run under a state read stale stack, so a plain-call wrapper state needs the original depth. 0x430d30 writes only the low half of the spring vector's y and never z (entry esp-8 / esp-4: naked entry passes both); 0x42fd71 and 0x42ff0e are mid-function (x87 live) and not hooked; the global `0x4d42a8` flag is set by the first stage-timed drop only.
- misc-b30: Net_* (and any EXE code calling timeGetTime/LoadLibrary/GetProcAddress) must call the EXE's own IAT slots (0x8074ac, 0x8072c4, 0x8072c0, ...), not the DLL's imports: the harness virtualises the clock and wraps GetProcAddress through the EXE's IAT only.
- misc-b30: `fcom` abs idiom (compare unrounded x87 value with 0, store float, negate the stored float if not > 0) = `f=(float)v; v>0 ? f : -f` with v long double; gives -0.0 for 0 (not fabs).
- (misc-b32) DInput_PollKeyboard/PollMouse (0x433270/0x4332c0) are owned by the harness input layer (src/harness/input.c), never list them in a hooks file. Naked asm calls to absolute game addresses must go through a register (`movl $0x403730,%edx; call *%edx`): a plain `call 0x403730` assembles as a rel32 from the DLL's own base. DInput_Init returns the failing DirectInputCreate HRESULT (not 1); Joy_Init/DInput_Init run at start-up and need the EXE's IAT slots (joyGetPosEx 0x8074a4, joyGetDevCapsA 0x8074a0, CreateFileA 0x8072e8, DeviceIoControl 0x807320).
- (misc-b34) All 20 hooks identical on all 5 recordings. 0x437b00 hooked whole (jump-table switch; case 0x437b20 unreachable); 0x43f4c0 tail-jmps 0x41bfa0 so it is naked asm; x87 anim steppers (0x43fd50) keep Z*0.1 unrounded in the sum (long double zx * rounded zf); the g_stageTimer compares are unsigned u16; Mat_RotY/X/Z ignore the stale upper half of the pushed angle.
- (misc-b36) All 20 hooks identical on all 5 recordings. Many "callee" targets are one-byte `ret` stubs (0x41a6a0, 0x401c80, 0x401c90, 0x403650, 0x429e50): the original still pushes args to them, so call them (or skip them) but ignore their stale-register arguments. 16-bit loads (`mov ax,[m]`) leave stale high bits that only matter if the callee reads a dword: check the callee (here every one used movsx/word reads). x87 `fcom` + `fstp` + `test ah,1` clamps compare the UNROUNDED value; integer compares on float bit patterns (`cmp eax,0x43b00000; jle`) are signed, the `>0x80000000` ones unsigned (negative non-zero floats).
- (misc-b38) Hgl_QueryPlugin's `hGetDLLName(buf)` fills `{char name[0x100]; int count; char dev[n][0x100]}` (Ghidra's decompile of it is garbage: args come from the stack after `__chkstk`); the plug-in entries are 0x304 bytes (file, DLL name, device name, id dword). Cd_FindDrive/Hgl_*/Ime_Disable go through the EXE IAT slots (0x807300-0x807310, 0x8072b8-0x8072d0, 0x807440-0x807458). 0x40e990/0x40e9a0 are `fld; jmp __ftol` (naked, jmp via edx); 0x40ee70 tail-jumps 0x429ac0 (naked, jump via ecx since 0x429ac0 writes cx/edx first). WinMain cannot be hooked while the fixed-step clock keys on return addresses inside its loop.
- (misc-b40) HUD sprite-cache callers: Ghidra drops args (0x4366a0 is ClearLayer(2,1), two pushes); stage-object states pass a draw-parts mask whose low byte only matters; x87 oscillator 0x4108b0 keeps new positions unrounded (long double) for the velocity difference, only stores are float; random-force ftol is (int64)(long double)(float*float).
- (misc-b33) Stale-stack residue includes the dead RETURN-ADDRESS slots of the original's own calls: 0x41a910 (StageObj_SpawnBatch) calls 0x41a9d0, then 0x41aae0 which seeds its presence mask from the dword at entry esp-4 = the dead slot where the 0x41a9d0 call left its return address (0x41a93e), so +0x19..+0x1b of every spawned object held 0x41a9xx and a port that returned from calls to DLL code diverged `g_stageObjs` at the first spawn. Verbatim naked ports now write `movl $<orig retaddr>,-4(%esp)` after each `call` (generator: extract/tmp/b33/gen.py, objdump -M att, labels per address, absolute callees through `call *vc_ADDR` pointer slots in .data so no register is clobbered); all 8 asm ports in misc_b33.c use it.
- (misc-b42) Ghidra can split a function's first bytes into a bogus entry (0x406090 + Config_LoadIni "0x40609f": one function, prologue `sub esp,0x210` at 0x406090, 0x40609f mid-function): hook the real entry only. `re_` names must be unique across all misc_*.c (re_Result_DrawStats clashed with misc_b20 at link time). Float-ratio score code (0x413a10) must keep fdiv/fmul in long double with the float round only where the original stores (`fstp dword`), then `(uint32_t)(int64_t)x & 0xffff`.
- (misc-b35) Cursor tween 0x42db60 keeps `1/n` in an unrounded x87 register (fdivr then fmul, no float store): port as long double, not float. 0x428cd0 pushes a stale-upper-bits arg built from a table pointer (`(ptr & ~0xff) | byte`); 0x428cd0 with kind>3 reads an unwritten stack slot (never seen). 0x41fa20 leaves y of the spring vector unwritten (entry esp-8): naked entry like 0x41edc0.
- (misc-b37) Ghidra shows tail-jumped / `push ecx`-then-call callees without parameters: 0x438480 (Snd_Command) really reads arg1 from the pushed ecx, while 0x438bc0/0x438ca0/0x412a40 read none, so a tail-jump dispatcher (0x431ee0) can be plain calls; check every callee prologue for [esp+4] before dropping the arg. Clip test 0x440e20 keeps focal/z in an unrounded x87 reg (long double k) and rounds only the two products to float.
- (misc-b42) The number printer 0x429c30 (SprCache_PrintNumber) reads an uninitialised stack byte ([esp+0x10] of its frame, leading-zero flag). On freeplay-all tick 72458 (first result overlay, deepest call chain yet) it reads residue left at STARTUP by Config_LoadIni's 0x210-byte frame, so hooking 0x406090 / 0x406e40 with a smaller GCC frame diverged there (bisected; PARKED, would need a verbatim naked port). Hooking 0x414160 / 0x414370 / 0x414590 (the chain above it) also changes that residue: parked too. A bisect that only tests the first diverging half can hide a second culprit.
- (fix-b3) The parked misc-b42 chain (0x406090, 0x406e40, 0x414160, 0x414370, 0x414590) plus 0x421a10 and 0x41f090/0x41f1e0 are now generator-made verbatim naked ports in src/game/misc_fix3.c (extract/tmp/fix3/gen.py = b33 gen + `jmp *fx3_ADDR` for tail jumps such as 0x414590 -> 0x414370, `fx3_` slot prefix so the .data symbols do not clash with misc_b33's `vc_`); keeping the original frame and dead return-address slots fixed freeplay-all t72458/t38356/t27311. Two functions with the same name in different hook files link-fail (hook name = `re_<name>`), e.g. 0x414160 is Result_DrawPlayerStats414160 and 0x441560 is Result_DrawStats.
- (misc-b43) Proving-ground recording diverges at draw tick 2144 (state identical) with every hook on; bisect (tools/bisect_hooks.sh proving-ground 2200, MATCH='DRAW TICK: 2144') names the older hook Math_Atan2 as the sole culprit (not misc-b43); verify with `"all,-Math_Atan2"` until fixed. `verify.sh all` with ~1090 hooks dies at tick 0 (list truncated): pass `"all,"`.
- (misc-b43) Stage-setup code that increments an uninitialised frame slot (0x417a50 `[esp+0x1c]` -> 0x42c470) and its caller 0x417a20 must both be verbatim naked ports (stack depth); objdump -> GAS intel inline asm is mechanical (calls through a `_tbl` memory table, `rep movs` -> `rep movsd`); MEM() cannot take function-pointer types: cast `(fn*)(uintptr_t)MEM(uint32_t, addr)`.
- (misc-b44) Net sync-word builders (0x41e2f0..0x41e750) and the proving-ground result-screen draws are plain C; a tiny leaf with no frame (0x4272d0 Pg_SetView) must still be a verbatim naked port, because GCC's `push ebx` writes the dead slot under the return address and that diverged the draw stream (2 polys missing, state identical) at proving-ground t1004. The `re_` name Pg_DrawBackdrop was taken by misc_b43 (link error). Mode entries/ticks (0x4270e0, 0x427180, 0x4271f0 incl. chunk 0x427260) and 0x42a9b0/0x42a9e0/0x42b350 are generator naked ports (extract/tmp/b44/gen.py); 0x42a9e0's Ghidra size covers part of the separate function 0x42aad0, hooked only to its jmp at 0x42aac0. Proving-ground diverges at draw tick 2144 only because of Math_Atan2 (verify with "all,-Math_Atan2": identical).
- (misc-b45) The 19 Proving Ground select/stage functions 0x42b4d0..0x42c470 (small mode ticks that tail-jmp or call deep chains, incl. 0x42bee0 -> jmp 0x418ad0) are all generator-made verbatim naked ports (extract/tmp/b45/gen.py, adapted from b44); the 0x42bfd0 Ghidra size (258) is short by 3 bytes, its trailing `jg`/`jmp 0x42c210` end at 0x42c0e0, so give the generator the real end.
- (misc-b47) All 19 results-screen / MIDS player fns are plain C and identical: Ghidra folded 0x43cee0 into 0x43ce20 (tail `jmp`, emitted as `jmp eax` with __attribute__((optimize("optimize-sibling-calls"))); hook both); midiStream* calls go through the EXE IAT slots 0x807480..0x80749c; 0x447560 is a stdcall MidiOutProc (ret 0x14); digit-row helpers need no x87 care (all constants exact in float).
- (misc-b46) 0x42ce10/0x42ce1c is one function split by Ghidra at a nop (hook only 0x42ce10); 0x436510 is 0x167 bytes and falls into the tick at 0x436530 (inlined). The Pk marker/HUD x87 code (project to Saturn, rect floats stored once, extended precision between) is plain C under excess-precision=standard; the earlier naked ports were not needed.
- (fix-b4) misc-b45's 19 Pk select/stage fns are now plain C (the asm earlier needed no stale-stack/return-slot reproduction): tail `jmp`s to arg-less targets (0x418ad0, 0x42c210, 0x42c100, 0x4013f0, 0x40d300) are plain calls; 16-bit args (`mov cx,[..]; push ecx`) are read as words by Gfx_SetPerspective/Mat_RotY so pass (uint16_t); float args to Mat_Translate travel as raw uint32 words; call EXE helpers by address, own-file fns directly.
- (misc-b51) 0x403980/0x403a60 are jump-table case bodies of 0x404080 (`jmp [0x4519e0+(mode&0xf)*4]`) but have a clean entry/ret, so they hook fine as functions; 0x408ba0 (pad config page) reads uninitialised stack locals when the device type is not in table 0x456b48 and passes stack slots (`[esp+0x13]`) straight to callees, so it is a generator-made verbatim naked port (tbl-call pattern; no C attempted); the rest are plain C (cdecl, shorts passed as dwords with garbage upper halves, callee reads only the low 16 bits).
- (fix-b5) proving-ground-f2 t5290 (2 bytes, body rot[4] low mantissa at obj+0x740) was NOT a single culprit: bisect pointed at 0x41fa20 (misc_b35), but its C/naked-entry port fixed alone still diverged, and so did 0x421c70 alone; only BOTH as verbatim naked ports (generator pattern of misc_fix3.c: absolute callees through .data slots, original return address rewritten into the dead slot) match. Both Body_* callers leave frame residue the rigid-body callees see. Parked-and-now-enabled, identical on proving-ground, -f2, -f3 and the standard set: Camera_UpdateNoRail/Refresh/Drift, Actor_FaceCamera, R3d_DrawObjectAlt, R3d_PolyShade, R3d_ProjectToSaturn, R3d_DrawModelAlt, File_MapWhole, Mids_Parse, Mids_Free (1175 hooks). Bisect tip: other lanes' in-progress files rsynced into your lane produce bogus divergences (Pg_SetView, Pg_Start); sync git HEAD versions of files you don't own.
- (asm2c-b1) All 13 verbatim naked ports are now C or mostly C (clean C: 0x409500, 0x416bb0, 0x417a20, 0x417a50, 0x4270e0, 0x427180, 0x4271f0, 0x4272d0, 0x42a9b0, 0x42a9e0, 0x42b350 and Hud_ClearLayer3 0x40eed0; 0x416a40 is a hybrid, below), identical on all recordings. The "dead slot under the return address" theory for the 0x4272d0 draw divergence was wrong: the real bug was in the port itself (0x4db910 is the a-term `(a-0x4db8b8)*k`, 0x4db914 the b-term; the old comment had them swapped, and those two globals are in no state hash, only the draw stream sees them). C needs no frame tricks there beyond `LEAF` (omit-frame-pointer + optimize-sibling-calls, so tail `jmp 0x418ad0` stays a `jmp eax`); for 16-bit `sub ax / cwd / idiv cx` use one inline-asm block with memory operands so GCC pushes no callee-saved register. 0x416a40 Pg_Start stays an asm call skeleton (two C helpers for its data blocks): it calls Pg_SetPage with no argument, so SetPage's page (0x4d5098) is whatever the earlier arg-less callees left in the word on top of Pg_Start's frame (0x04a3a680), not the saved esi. 0x417a50's word 0x52b43e is the number of entries filled in (it reads [esp+0x16] while one arg is pushed, i.e. the frame slot +2 that the loop increments).
- (asm2c-b2) 8 of the 16 naked ports in misc_b33.c / misc_fix3.c are clean C now (4 of misc_fix3's 8: Config_LoadIni, Config_ReadBookKeep, Obj_ClampPos_A, Obj_Init41f1e0; plus 4 of misc_b33's 8). Obj_Init41f090 stays naked (bisected: its C version diverges freeplay-all t27311 in g_stageObjs); Result_DrawPlayerStats414160, Result_Update and Hud_AllUpdate stay naked as a precaution (stale-stack number printer 0x429c30; not shown to diverge individually); StageObj_SpawnBatch 0x41a910, StageObj_RunAll 0x41ad60 (residue: Rng_Next16 address left in esi; C diverged freeplay-all t32460, rec7-b) Obj_State41f5a0 0x41f5a0 (C diverged freeplay-all t32460) and Obj_Init41f550 0x41f550 (its local vec3 has an uninitialised middle float that 0x410820 copies into the object: real residue, C diverged freeplay-all t31672) stay verbatim naked (a C version diverged at arcade-stage1 t1023: its five callees read the dead return-address slots / frame depth). A stuck PPJ2DD.EXE left from a killed run makes every later verify fail with `read_hashes` errors: kill it first.

- misc-b48 (menus): dialog procs are `__stdcall` hooks (ld warns `resolving _re_X by linking to _re_X@16`, harmless). Win32 calls via IAT slots 0x807424 SendMessageA, 0x807428 GetDlgItem, 0x80742c ShowWindow, 0x807430 DialogBoxParamA, 0x80741c PostMessageA, 0x807420 EndDialog, 0x807468 CheckRadioButton, 0x80744c GetMenu, 0x80745c CheckMenuItem, 0x807460 EnableMenuItem, 0x8072fc WritePrivateProfileStringA, 0x807458 wsprintfA. `verify.sh menus` alone runs the default recordings; use `verify.sh all menus`. 0x407a60 is a static-buffer itoa (the original also leaves the ini filename on the stack as a dead extra arg).

- misc-b49 (menus): Ghidra splits 0x4080d0/0x4080dd and 0x42c860/0x42c86c at a `nop` after the prologue; the second halves are bodies, not entries (not hooked, the first halves cover them). Function-pointer slots (0x52b844, 0x52b84c, 0x4d4450..0x4d4464) are read as `*(uint32_t*)slot` and called `__stdcall` (callee pops, no `add esp` after the call). Dialog-proc message tables are indexed by msg-0x48; unlisted messages return 0. Second TCM_INSERTITEM uses index 2 in the original (kept).
- (misc-b52) 0x43add0/0x43adf0/0x43ae10/0x43ae30 are the compiled-out text printers: callers push (x, y, string, number...) but the callee only does SprCache_SetCursor(x, y, 3 or 2), so the string/number/tick computations around them (0x43b0b0, 0x43bb50 d/h/m/s split) are dead and omitted. 0x43bb5b is not an entry: 0x43bb50 (sub esp,8 / mov ecx,0x708 / sub edx,edx / nop) falls into it, so hook 0x43bb50 only. 0x4125f0 is a 1-byte `ret` followed by int3 padding (5-byte patch is safe). Byte compares in the option handlers are mixed signed (`jle`) and unsigned (`jbe`): copy per case.
- (misc-b53) mode 8/9 menu rest (0x43bc70..0x43cb40): all pad-state/option-page code is plain C; 0x43c530 (option row label) has two branches that both reduce to SprCache_SetCursor(byte 0x4b6418[sub-menu], y), and the 0x43c5e0/0x43c730/0x43c920 pages call 0x43b0b0 with (x, y, selected, kind) where only (x, y) survive. 0x43c6f0 tail-jumps to 0x43c4f0 / 0x43ca10 (both zero-arg; 0x43ca10 reads ecx/eax garbage upper halves but 0x412690 only uses the low 16 bits of its id). 0x43c470 tail-jumps to 0x43c060. The scroll floats 0x4cf930 / 0x4cfb88 are compared as raw signed ints in 0x43c380 and as floats (fcomp, C3 = equal) in 0x43c470. Several cursor words are signed 16-bit (`movsx`), the pad step bytes at 0x52b489 + 4*i are signed.

- misc-b50 (menus dialogs): variadic function-pointer typedefs (`...`) force cdecl even with `__stdcall`, so COM vtable calls need fixed-arity typedefs. Dialog procs hooked by entry address work when passed to DialogBoxParam as the original address. Ghidra hides the last EnableWindow/Play argument in indirect calls (`(*pcVar2)(h)`): read the disassembly.
- (fix-b6) StageObj_RunAll (0x41ad60) must stay a verbatim naked port: the C version (bigger frame, mov-built args, esi=0x4050b0 held live) leaked 0x004050b0 into 3 padding bytes of a spawned part object (obj7+0x7a8) on rec7-b t2263 via the stack residue the spawn callees copy; deploy.sh does not build, run `ninja -C build` before verifying.
- misc-b54: Obj_KickBody (0x420ee0) hands Body_AddForce uninitialised stack for variants other than 0/1 (stale stack); C zero-fills, only variants 0/1 are exercised (rec7-a/b). Its +9 counter test `byte > 300` can never be true, so state 2 never ends.
- misc-b55 (rec7-a/b/d): the 0x434b80 device dialog is a switch with jump tables; Ghidra reuses `uVar5` as both control id and loop index, read the asm. Its combo-dedupe loop walks 4 combos (3 on the 3-device page, with 3 passed to 0x4354e0) and restarts each search from the chosen device. 0x4279a0 inner loop top is 0x427a98 (not 0x427a94), so the pos/target pointers advance per component; its Mat_Rot* word args carry stale upper halves in the original (only the low word is read). 0x42ffb0 dispatches `call [0x48ae08+state*4]` and passes `(flags & ~0xff) | (u8)(+6 - 1)` to 0x41bab0. 0x421070 state 2's `>300` exit is dead (byte counter), kept in C. 0x4228e0's `ecx<0x80` neg path is dead (setl result).
- misc-b56 (rec7-b/d): the Device Select pages 0x435510/0x435c00/0x436060 share one dedupe shape (device byte compare in 0x435bd0/0x436040/0x4364f0, wrap at 2/2/8; the game pad one takes a count arg); Ghidra drops the 2nd arg of the 0x404e60 call in 0x436800 (hyp, y) and the 0x4050f0 arg-slot reuse. 0x436800 keeps x87 grouping: `v*m+x` is one long-double expression rounded on store.
- unv-b1 (UNVERIFIED, src/game/misc_unv_b1.c is not matched by the misc_*.c CMake glob, so it builds without -mpreferred-stack-boundary=2; add it to the glob before enabling any hook there).
- unv-b1: `Cutscene_Offset` (0x424140) callers pass the floats as raw dword pushes; pass uint32 bit patterns, and `return` its result (it ends in a tail jump to 0x424380).
- unv-b1: 0x40bca0 returns in AL only (callers compare the byte with '\n'); do not rely on the upper EAX bits.
- (unv-b2) UNVERIFIED (never run): 0x418e60 case 14 passes Spring_SetState a vec3 whose y slot is never written (stale stack), C uses 0; 0x41d870 passes 0x440f50 a {uninit dword, x, y, z, short 3} struct; 0x41d990 state 0 stores 0x2600 to +0x2f0 of parts 3..6 and then unconditionally overwrites it with 0x1300 (kept); 0x40f430/0x414080 push `movsx ax` results with the upper half of eax left as-is (modelled as zero-extended uint16).
- unv-b3 (unverified, misc_unv_b3.c): 0x424560 passes UNINITIALISED stack (force x/z, point x) to Body_AddForce when o[7] is not 3/4; the C uses zeros. 0x422660 compares float bit patterns as unsigned dwords (negative floats), keep it that way. 0x422bc0 reads Mat_TransformPoint's out.y as raw bits (> 0x80000000 = negative). 0x4234d0..0x4237f0 are a second track-script engine whose cursor is ctx+4 (b2's is ctx+0xc). The door sequences compare only the LOW WORD of the stage timer 0x4db8d8.

- unv-b4: Ghidra's decompile of netplay waiters 0x42cf50/0x42d020 is wrong (it shows a bare loop); the disassembly returns 1/0 for msg type 0x23/0x24 (0x42cf50) or buf[2] for type 0x22 (0x42d020), and the recv buffer is the same stack buffer as the sent message.
- unv-b4: 0x427841 is a jump-table case body of 0x427810 (Ghidra "unaff_ESI" split), not an entry. 0x42c5d0 and 0x42cdf0 end in tail jumps (0x418ad0, 0x42d240).
- unv-b5 (UNVERIFIED): 0x433270/0x4332c0 are replaced by the harness' own input.c in record/replay, so the C bodies are named `*Native` (hook name must not clash). Script commands read `ctx+4` as a live cursor; "started" is ctx+0x44 bit 7. In 0x43a140 the 3rd arg of 0x41bab0 keeps the upper 3 bytes of the object flag word (eax after `dec al`).
- unv-b6 (unverified, misc_unv_b6.c): 0x43e430 reads the Boss2_EaseRatio result from st0 and adds a float before the store, so C uses `long double` for the call result (single rounding). 0x4464b0 rank rows use 8-byte records {dword score, 3 initials, icon byte}; the cursor/number args are 16-bit in the callee so stale upper bits are dropped. 0x43ca80 pushes edx with only DL valid to 0x426a90 (C passes the zero-extended byte).
- (asm2c-b3) Back to clean C: Result_Update 0x414370 and Hud_AllUpdate 0x414590 (plain C, no frame; the number-printer residue worry did not materialise), Math_Atan2 (C with one asm block for fpatan + 16-bit fistp; upper eax and frame residue do not matter), Pg_Start 0x416a40 (all C). Still naked: StageObj_SpawnBatch 0x41a910 (a C version passing 0x41a93e explicitly to re_StageObj_InitPartModels_body is identical on arcade/freeplay-all but diverges rec7-b t2263: 3 padding bytes of obj7+0x7a8), Obj_Init41f090 (C diverges freeplay-all t27311: 3 stale bytes at body+0x95..0x97 of a part object), Obj_Init41f550 (stale-vec3.y stub + C body diverges freeplay-all t31672: 3 bytes of body+0x34 hold the params pointer 0x46ac30 in the original, a stack address otherwise), Obj_State41f5a0 (stub + C body diverges t32460), StageObj_RunAll (C version diverges freeplay-all t32460 on its own, confirmed with State41f5a0 disabled), Result_DrawPlayerStats414160 (not retried), M8_PadPage 0x408ba0 (~1460 bytes, reads uninitialised locals and passes `[esp+0x13]` slots to callees), Obj_MultiPart_Update / StageObj_State41fa20 (pg-f2 t5290, Body_* residue, not retried). The 3-byte residue seems to come from Body_Init's Mat_* chain (matrix funcs reading uninitialised stack), which is the likely common root of the Body_* cases.
