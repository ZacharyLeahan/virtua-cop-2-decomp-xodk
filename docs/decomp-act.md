# Lane ACT: actor / task callbacks (enemy, object and effect behaviour)

Status: lane ACT started 2026-11-01 (batch act-b1). Sources: `src/game/act.h` (structs), `src/game/act_*.c`,
hook list `src/game/hooks_act.inc`, tools `tools/act/`. The act_*.c files are compiled with
`-mpreferred-stack-boundary=2 -fno-optimize-sibling-calls` (CMakeLists.txt, see section 3).

## 1. The actor model [V where code was read]

There are at least two kinds of "actor" record in PPJ2DD; the `tbl_ActorCallbacks_*` tables belong to the **stage objects**:

- **Stage objects** (`g_stageObjs`, 0x4dd160): a static array of **25 x 0x858-byte** `StageObj` records (act.h). Props,
  vehicles, doors, effects; anything a stage script places. This lane's tables drive them.
- Enemies (`g_actors`, 0x52bbe0, 0x5d0-byte records, used by `Camera_SelectTargets` in camera.c) are a separate pool and
  are not covered here yet.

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
