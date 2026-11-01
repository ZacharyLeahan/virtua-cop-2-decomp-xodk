# Lane R3D: 3D pipeline, maths and camera

Status: bulk-decomp lane R3D, 2026-11-01. This lane covers the matrix stack, projection, the per-vertex and
per-polygon software T&L that ends at the HGL slot calls, the 2D submit helpers in `0x441000–0x446200`,
the maths helpers in `0x404000–0x405100`, and the camera (CAMMOV rail, target tracking, view matrix).

Sources: `src/game/r3d.h` (structs and FP helpers), `r3d_matrix.c`, `r3d_proj.c`, `r3d_model.c`,
`r3d_sprite.c`, `camera.c`, `math.c`, and `frame.c` (`Camera_CopyToRender`). The hook list is
`src/game/hooks_r3d.inc`.

## 1. What is replaced (handoff status, 2026-11-01)

**86 replacements** are written. 84 are in `src/game/hooks_r3d.inc`: 70 enabled, and the 14 unexercised
ones in an `#if 0` `UNVERIFIED` block at its end. `Math_SinLut` and `Math_CosLut` are the other 2. They are still in `hooks.inc`. Every entry has been replayed against original code on `arcade-stage1`, `arcade-stage2` and
`arcade-stage3`, with `RESULT identical` for both the state hash and the draw stream.

**Final check.** The 69 enabled hooks (the 67 in `hooks_r3d.inc` plus `Math_SinLut` and `Math_CosLut`)
were run together on all three recordings: `RESULT identical`, state and draw.
- The `HOOKS` string is 1053 characters, safely below the length problem in §5, item 7.
- The droplet copy of that list is `/work/lane-r3d/hkfinal.txt`.
- r3d-b1 added `Body_Collide` and `Body_ContactK`. They were verified with `VC2RE_HOOKS=all` (both lanes, with the SYS files
  at HEAD) on all three recordings: `RESULT identical`, state and draw.
- r3d-b2 added `Gfx_DrawSpriteRot` (0x444360). `VC2RE_HOOKS=all` (181 hooks, tree at f4267c6 plus this batch) on all three recordings: `RESULT identical`,
  state and draw. The recordings only reach angle 0, anchor mode 0, positive scale, depth inside the far plane. Every other
  case (16 anchors x axis/rotated, negative/zero/-0 scale, near/far clamps, the x87 leak) passed an in-run A/B against a
  relocated copy of the original: 200000 random inputs, 0 differences (droplet `/work/lane-r3d/rotab.c`, see §4).
- r3d-b3 added `R3d_NearClipSubdivide` (0x442930), `Gfx_SetBackColor` (0x445cd0) and the frame helpers `Game_ResetStageCtx`,
  `Game_FrameCallback`, `Game_CopyBlock4929f0`, `Game_ClearTable4cf170` (0x446270-0x4462d0, in `frame.c`). `VC2RE_HOOKS=all` (the full pro working
  tree, ACT's in-progress files included) on all three recordings: `RESULT identical`, state and draw. All six run in all three recordings
  (`Game_CopyBlock4929f0` from ticks ~1500). 0x442930 also passed an in-run A/B against a relocated copy of the original: 20000 random
  quads (depth 1..0x47, shading on/off, random stack prefill), 0 differences in the slot-11 polys (all 27 dwords) and x87 TOP
  (droplet `/work/lane-r3d/ncab.c`).

| Area | Functions |
|---|---|
| Matrix stack (`r3d_matrix.c`, `frame.c`) | `Mat_GetCurrent` `Mat_ResetStack` `Mat_Multiply` `Mat_Pop` `Mat_Push` `Mat_PushUnit` `Mat_RotX/Y/Z` `Mat_Scale` `Mat_Translate` `Mat_InvertRotation` `Mat_SetUnit` `Mat_RotateVector` `Mat_Copy` `R3d_IsOriginVisible` `Camera_CopyToRender` (= slLoadMatrix) |
| Projection / T&L (`r3d_proj.c`) | `Gfx_SetPerspective` `Gfx_UpdateProjection` `Gfx_SetWindow` `Gfx_SetZDisplayLevel` `R3d_TransformVerts` `R3d_QuadCentreOnScreen` `R3d_ProjectVertex` `R3d_DrawObject` `R3d_DrawObjectAlt` |
| Polygon pass (`r3d_model.c`) | `R3d_DrawModel` `R3d_DrawModelAlt` `R3d_DrawModelNearClip` (0x443c90) `R3d_PolyFacing` `R3d_VecFacing` `R3d_PolyShade` |
| 2D submit (`r3d_sprite.c`) | `Gfx_DrawSpriteRot` `Gfx_DrawSprite` `Gfx_DrawRectPoly` `Gfx_DrawSaturnQuad` `Gfx_DrawSaturnRect` `R3d_ProjectToSaturn` |
| Camera (`camera.c`) | `Camera_Update` `Camera_UpdateNoRail` `Camera_Refresh` `Camera_Drift` `Camera_StoreWorld` `Camera_ApplyView` `Camera_CalcHalfFovY` `Camera_RailStep` `Camera_AimAngles` `Camera_LookAtTarget` `Camera_TrackTarget` `Camera_CheckTargets` `Camera_StartTracking` `Hud_SyncFocal` `Camera_Reset` `Camera_ResetAll` `Camera_RestartRail` `Camera_LoadRail` `Camera_HoldFov` `Camera_ScriptWait` `Camera_ReturnToRail` `Camera_SelectTargets` `Camera_ZoomToTarget` `Camera_CalcReturnSteps` `Camera_AimFromPoint` `Actor_FaceCamera` |
| Maths (`math.c`, `math_body.c`) | `Math_Atan2` `Math_Sqrtf` `Mat3_Det` `Mat_TransformPoint` `Mat_FromRotVec` `Vec_Dot` `Vec_ZeroSmall` `Rng_Next` `Rng_Next16` `Num_ToBcd` `Body_AddForce` `Body_Init` `Body_Step` `Body_Update` `Body_Collide` `Body_ContactK` (rigid bodies) |

**Not exercised by any recording.** These are unverified and disabled in the `UNVERIFIED` block. Coverage comes from an instrumented build (`-finstrument-functions`, first call of
each `re_*` logged; see §5):
- `R3d_DrawObjectAlt` and `R3d_DrawModelAlt`
- `R3d_PolyShade`: only with `[System] Shading=1`, and the recordings pin `Shading=0`
- `Gfx_DrawRectPoly`, `Gfx_DrawSaturnQuad`, `R3d_ProjectToSaturn`
- `Camera_UpdateNoRail`, `Camera_Refresh`, `Camera_Drift`
- `Actor_FaceCamera`
- the HUD wrappers `Hud_DrawSpriteAt` (0x404140), `Hud_DrawTableSprite` (0x404090), `Hud_DrawPortIcon` (0x4040c0)
  and `Hud_DrawSpritePair` (0x404100), in `r3d_sprite.c` (r3d-b1: hooked but never called in arcade-stage1/2/3)

Some functions run in only part of the recordings:

| Function(s) | Exercised in |
|---|---|
| `R3d_IsOriginVisible` | stage 1 and stage 2 |
| `Vec_ZeroSmall`, `Mat_FromRotVec`, `Body_AddForce`, `Body_Step` | stage 1 only |
| `Body_Collide`, `Body_ContactK` | all three. They first run at ticks 1023, 4713 and 5573. The friction tail first runs at stage 1 tick 2042. |

Nothing is in progress: every file in `src/game` that this lane owns builds, and nothing is half-written.

**Left as original code:**
- `0x441000–0x4416a0`: actor callbacks and HUD result screen. They are in the address range but are not 3D.

**Next candidates, in small batches:**
1. (`0x444360` `Gfx_DrawSpriteRot`: done in r3d-b2.)
2. The camera's scripted callers in the 0x426d00+ range, and the actor draw sites that build object matrices.
   These are needed for the M7 draw-list capture.

## 2. The model: Saturn SGL on a PC

The PC port keeps the SGL programming model of the Saturn version. The function names follow SGL:

- **Matrix stack** `g_matStack` (0x4cf280): 30 entries of 3x4 floats, with the top pointer at `g_matTop` (0x4cf24c,
  formerly `g_renderCamera`). A matrix is three rotation rows plus a translation row. Points are row vectors:
  `p' = p.x*row0 + p.y*row1 + p.z*row2 + t`.
- Every operation **pre-multiplies** the top, so the operation called last applies first to a model point:
  `Mat_RotX/Y/Z`, `Mat_Translate`, `Mat_Scale`, and `Mat_Multiply(m)` (top = m x top).
  - `Mat_Push` duplicates the top. `Mat_PushUnit` pushes the identity. `Mat_Pop` drops the top.
  - Overflow and underflow return 0.
  - The asm-era ops also write the scratch matrix `g_matScratch` (0x4cef98). It sits in `.data`, so the C
    versions write it too.
- **Projection:**
  - `Gfx_SetPerspective(fov)` (slPerspective) sets:
    - `g_focalHalfW = winHalfW / tan(fov/2)`
    - `g_projScaleX = viewHalfW / tan(fov/2)`
    - `g_projScaleY = 1.5 * viewHalfH / tan(fov/2)`
  - `Gfx_SetZDisplayLevel` (slZdspLevel) puts the near plane `g_nearZ` at focal x 1/2, 1/4 or 1/8.
  - `Gfx_SetWindow` (slWindow) ignores everything except zlimit. Each call moves `g_priorityBase` down one
    HGL priority layer (−0x40000). `Game_FrameEndHook` resets it to 0xc0000 (layer 3) every tick.
- **Models** (`R3dModel`, PDATA-like):
  - point table, polygon table, attribute table;
  - point count;
  - a packed word: polygon count in the low 12 bits, and in the top 2 bits the object kind
    (0 = plain, 1–3 = may cross the near plane).
  - Polygons (`R3dPolygon`, 20 bytes) hold 4 point indices and a face normal.
  - Attributes (`R3dAttr`, 10 bytes) are the HglPoly header: flags, texture, colour, gouraud index.

## 3. The per-tick transform path (milestone M7)

Each step below is a C function now. The only exception is the subdivider `0x442930`.

1. **Screen-scale base matrix.**
   - `Game_Frame` → `Camera_CopyToRender(g_cameraSelect ? g_cameraB : g_cameraA)` loads the matrix-stack base with
     `S = diag(∓176, −160, 160)`. These are SGL units to the 352x240 Saturn screen.
   - The x sign flips for the mirror mode (`g_cameraSelect`).
   - Nothing resets the stack pointer during play. Every draw site pairs `Mat_Push`/`Mat_Pop`, so the base stays
     the frame's root.
2. **Camera pose.** The in-game state calls `Camera_Update` (0x4296d0) once per tick (from 0x416d40 and 0x424b1b).
   It runs these steps in order:
   1. picks targets (0x4293d0) and runs `Camera_CheckTargets`;
   2. `Camera_RailStep`: one **CAMMOV key per tick**. A `CamKey` is 16 bytes: `pos[3]`, yaw, pitch.
      - Some player states take half-steps instead.
      - At the key indices in `stops` the rail pauses.
      - Past `keyEnd` the scene advances (0x429240).
   3. the behaviour callback `g_camera.update`: `Camera_TrackTarget` (turns over N ticks), `Camera_LookAtTarget`,
      or the scripted 0x4292f0;
   4. `Hud_SyncFocal`;
   5. `Gfx_SetPerspective(g_camera.fov)`.

   **The complete camera state is the `Camera` struct `g_camera` (0x4db8b0):**
   - `pos[3]` (float);
   - `rx`, `ry`, `rz` (16-bit binary angles);
   - `fov` (16-bit).

   Everything else in the struct is behaviour bookkeeping.
3. **View matrix.**
   - `Camera_ApplyView(&g_camera)` pre-multiplies `RotZ(−rz)`, `RotX(−rx)`, `RotY(−ry)` and `Translate(−pos)` onto the
     base. The base becomes `V·S`, with `V = T(−pos)·Ry(−ry)·Rx(−rx)·Rz(−rz)` in row-vector order.
   - `Camera_StoreWorld` stores the inverse (camera to world, with S⁻¹) in `g_cameraWorld` (0x4db940).
     Billboards and effects use it.
   - The light direction `g_lightDir` is `(−1/√2, −1/√2, 0)` rotated by the camera angles.
4. **Objects.**
   - Each draw site does `Mat_Push`, then builds the object's world transform on the stack:
     - `Mat_Multiply(objMatrix)`. For example, scene objects in the list at 0x4d5094 keep a 3x4 matrix at `obj+0xc`.
     - Or `Mat_Translate`/`Mat_RotY`/... from actor fields. Actors (0x5d0-byte records) compose their bone
       hierarchies from MOT data.
   - Then optionally `R3d_IsOriginVisible`, then `R3d_DrawObject(model)`, then `Mat_Pop`.
   - The top matrix at the draw is `M = W·V·S` (model to screen-scaled view space).
5. **Vertices.** `R3d_TransformVerts` computes `view = p·M` per point. `R3d_ProjectVertex` then gives:
   - `x = g_scrCenterX + clamp(view.x·g_projScaleX/z)` and `y = g_scrCenterY + clamp(view.y·g_projScaleY/z)`,
     with the clamp at ±10000;
   - `depth = z·g_depthScale (8.0) + g_priorityBase`;
   - `w = round(depth)`;
   - `w = 0` (rejected) in front of `g_nearZ`;
   - a fixed depth word for `z > 32767`.
6. **Polygons.** `R3d_DrawModel` handles each polygon in this order:
   1. counts it in `g_polyCount`;
   2. rejects it if any vertex has `w <= 0`;
   3. runs the backface test (`R3d_PolyFacing`: the normal rotated by M, dotted with the first view point) unless
      the attribute flag `0x8000` is set;
   4. tests visibility (`R3d_QuadCentreOnScreen`, then the outcodes and the edge table `0x44ddc0`);
   5. applies optional flat shading (`R3d_PolyShade`, with `Shading=1`);
   6. sends the poly to **HGL slot 11** with its four screen vertices.
7. **Kinds 1–3.**
   - `R3d_DrawModelNearClip` (0x443c90, now C) transforms and projects the points the same way.
   - It sends polygons that cross the near plane to `0x442930`. That function splits them recursively into
     quadrants (up to depth 0x20) and projects each piece.
8. **2D.**
   - `Gfx_DrawSprite` and `Gfx_DrawRectPoly` take 640x480 units.
   - `Gfx_DrawSaturnRect` and `Gfx_DrawSaturnQuad` take 352x240 units.
   - `0x444360` draws rotated sprites.
   - These run in screen space, already final.

### What an interpolating renderer needs

The game draws from inside the logic tick: actor callbacks call `R3d_DrawObject` while they update. So the
practical design is **record per tick, render later**. While the tick runs, keep a draw list. The renderer
then draws `alpha` of the way between the last two lists.

**Per tick, record the following:**
- **Camera:**
  - `g_camera.pos[3]`, `rx`, `ry`, `rz`, `fov`;
  - `g_cameraSelect`;
  - the viewport values `g_viewHalfW/H` and `g_zDisplayLevel`.
- **For each `R3d_DrawObject` call:**
  - the model pointer and the kind;
  - `g_priorityBase`;
  - the top matrix `M`;
  - a pairing key: the model pointer plus the caller's return address plus an occurrence index.
  - From `M` and the tick's `V·S`, the object's world matrix is `W = M·(V·S)⁻¹`. `V·S` is easy to invert:
    a rotation, a translation and a diagonal scale.
- **For the 2D calls:** the arguments of `Gfx_DrawSprite`, `Gfx_DrawSaturnRect/Quad` and `0x444360`, or simply the
  HglSprite/HglPoly blocks they send, keyed by call order.

**At render time:**
- **Camera:**
  - interpolate `pos` linearly;
  - interpolate the angles as wrapped 16-bit deltas (`(int16_t)(b − a)`) and the fov;
  - run `Camera_ApplyView` on a scratch copy of `g_camera`, on a scratch stack base of `S`.

  Every piece is C now: `Mat_*`, `Camera_ApplyView`, `Gfx_SetPerspective`.
- **Objects:**
  - interpolate `W` (decompose to translation plus a quaternion, or lerp the rows and re-orthonormalise);
  - set `M' = W'·V'·S`;
  - run `R3d_TransformVerts` and `R3d_DrawModel` (or the kind 1–3 path) with `M'` as the stack top.

  These functions are pure apart from three side effects, so a render-time pass must save and restore them
  (or use copies):
  - `g_polyCount` (statistics, in `.data`);
  - `g_matScratch`;
  - the `g_matTop` stack.
- **Unpaired objects** (spawned or destroyed this tick): draw them at the newer tick's matrix.

**Hazards:**
- The CAMMOV rail is already one key per tick. Camera interpolation between two ticks is therefore exactly
  interpolation between consecutive rail keys. Half-step states and target tracking are also smooth per tick.
  Cuts (scene changes) show up as a large jump in `pos`. Detect them and do not interpolate across them (snap).
- The kind 1–3 near-plane path depends on stale stack (§4). At render time it gives the *intended* result (the
  first quadrant is garbage in the original either way). This is cosmetic, but it means a render-time draw of
  such objects can differ from the 30 Hz original for those polygons.
- The projection constants are recomputed every tick (`Gfx_UpdateProjection` runs from `Gfx_UpdateViewport`).
  `Gfx_SetWindow` changes `g_priorityBase` between draw groups, so record it per object as above.

## 4. Findings and traps

- `Body_Collide` (0x404220) reloads `ebx` with `up` after the Cramer solve, so the friction tail adds `up`, not `v`. Track register reuse across calls.
- To A/B check a C function against the original inside one run, copy the original bytes into an RWX buffer, restore the 5 patched bytes, fix the outward `E8` rel32 calls and call both on copies of the state. r3d-b1 used this for Body_Collide.
- The SYS lane's uncommitted edits in the pro working tree make `VC2RE_HOOKS=all` draw-diverge (tick ~730, slot 12). Push the SYS files to the droplet at `git HEAD` when verifying R3D. Don't `rsync src` as it is.
- A rare harness flake: `RESULT divergent first_tick=1` with the static `.data` page 0x456000 and the draw stream identical. A rerun was identical.
- **x87 exactness.**
  - Every lane file includes `r3d.h`, which sets `#pragma GCC optimize("excess-precision=standard")`.
    With GCC's default (`fast` in GNU C), a value stored to a float in memory may be reused unrounded from a
    register. The original rounds at every `fstp dword`, so results would differ.
  - Under the pragma, `float` variables round, `long double` is a register temporary, and sum grouping follows
    the disassembly. **Ghidra prints the wrong grouping for several functions** (for example `Mat_Translate`:
    `(r0·x + r1·y) + (r2·z + t)`; `R3d_TransformVerts`: `((m·x + t) + m·y) + m·z`). Always read the x87 stack.
  - Inexact double constants (0.3 in `R3d_PolyShade`) must be `static const double` variables. Under
    excess-precision=standard, a literal `0.3` is folded as a long double.
  - Use the exact constant bits when the .rdata value is not the obvious one (0x44de70 is 0.0028409, not 1/352;
    the π in `Math_Atan2` is 0x40490fdc).
  - `__ftol` truncates through a 64-bit `fistp`; `r3d_ftol` mirrors it. Plain `fistp` (round to nearest) is
    `r3d_fistp`.
- **Stack-garbage dependence in the original (0x442930).**
  - The near-plane subdivision passes its first sub-quad from a 12-float local (`[esp+0x88]`) that it fills only
    afterwards, for the later quadrants. So its output depends on stale stack bytes at a fixed depth below the
    caller.
  - A C `R3d_DrawObject` with a different frame size changed one kind-1 object's polygons at tick 432
    (draw-only divergence).
  - `re_R3d_DrawObject` therefore calls its callees with the original esp (`call_at_sp`), and keeps the
    point buffers at the original frame addresses. Any future replacement of `0x443c90` or of the
    `R3d_DrawObject` callers must keep this. Otherwise the draw stream will differ in rare ticks.
  - r3d-b3: `0x442930` is now C, and it **emulates the stale read frame-exactly** rather than pinning it (a pinned value would change
    the draw stream). An asm entry (`r3d_model.c`) does the original `sub esp,0x1e0` and four pushes, then runs `r3d_nc_body` on a
    private 64 KB stack (4 KB per level). The body writes every local at its original `[F+off]` and calls everything at F. The stack then
    differs from the original only in return-address and saved-register slots, none inside a `[esp+0x8c]` window. So the callers' original-esp
    and fixed-buffer workarounds are **still required**, not simplified: the dependence on the absolute stack is reproduced by design.
  - Never call Win32 or `re_log` from the private-stack body: a log there killed the game silently (Wine stack checks). Log from a caller.
- **Draw-hash builder identity.**
  - `drawhash.c` mixes the return address of slot 12 calls into the hash (0x4458f3, 0x445aa3, 0x444a3e).
  - The C sprite builders call the slot so that it returns through the original epilogue at that address
    (`hgl_draw_sprite_as_445aa3/4458f3`). This is a small asm shim; see the harness notes in §5.
- `Gfx_DrawSpriteRot` (0x444360): with angle 0 and `pos[2] > g_farZ` the original does `fld g_farZ; fist` (rounded, no `g_priorityBase`) and leaves farZ on the x87 stack. The C version re-pushes it after the slot call (`flds`). The rotated far case uses `__ftol` and pops.
- `Gfx_DrawSpriteRot` anchors are not symmetric: modes 0x600/0x900/0xb00 add the half size on one side and the full size or nothing on the other; mode 0x900 rotated spills `sn*w` to a float. A negative scale gives a square (w = h). Transcribed from an x87 stack simulator (scratch tool), not from Ghidra.
- In-run A/B of a big function: copy the original bytes to an RWX buffer, restore the 6 prologue bytes, re-target the `E8` calls, swap the HGL slot pointers (0x52b86c/0x52b870) for capture stubs, and compare written dwords plus the x87 TOP. `/work/lane-r3d/rotab.c` is the template.
- drawhash's slot-12 mask for 0x444a3e (0x663b7) skips dwords 3, 6 and 10 (x0, w0, w1), which 0x444360 does write. Harmless, but weaker than it could be.
- `Camera_CopyToRender` is really slLoadMatrix of the screen-scale base, not a camera copy.
- `g_cameraA` and `g_cameraB` are constant `diag(−176/176, −160, 160)` matrices.

## 5. Harness notes (problems found)

1. **Run directory name length leaks into `.data`.** Replays whose `OUT` directories differ in length (`base-…`
   vs `b1-…`) differ in page 0x806000 from tick 1. It is the CRT environment/command-line area. Compare runs
   whose names have the same length. (`m1.sh`'s `orig1`/`all` names hide this.)
2. **Shared pinned ini.**
   - `deploy.sh` re-pins `vcop2.ini` from the game directory into `$M1_ROOT` on every deploy.
   - With several prefixes or parallel runs, one run's baseline was divergent from tick 1 (page 0x456000)
     and the others were not.
   - Lane R3D now gives each parallel slot its own `M1_ROOT` with a fixed copy of `/work/m1/vcop2.ini.pinned`
     (`/work/lane-r3d/jobs.sh`). After that, all runs agreed.
   - Proposal: pin once, never re-pin from the game dir.
3. **A flaky run.** One single-hook run (`R3d_IsOriginVisible`) diverged at tick 5790 (page 0x4e1000) and did not
   reproduce in two reruns. It was probably the ini problem above. Rerun before bisecting.
4. **`game_pid` sees other prefixes.** `pgrep -x PPJ2DD.EXE` also matches the other lane's game, so `launch.sh`
   waits for it. The lane copy of `env.sh` on the droplet filters by `WINEPREFIX` in `/proc/<pid>/environ`.
5. **drawhash and replacements.** Keying slot 12 on the return address penalises C sprite builders. A
   replacement-settable "builder id" (for example a global the replacement sets before calling) would remove the
   asm shims.
6. **Coverage.** Building a second tree with
   `CMAKE_C_FLAGS_RELWITHDEBINFO="... -finstrument-functions -finstrument-functions-exclude-file-list=src/harness,…"`
   and a `__cyg_profile_func_enter` that logs first calls works well. Wine relocates `vc2re.dll`, so map the
   addresses with a fitted delta against `nm`. Worth adding to the harness.
7. **Long `HOOKS` values perturb the state.**
   - With a `HOOKS` value of about 1200 characters or more, the state hash diverges from tick 1, even when
     every listed hook is verified. The test was the verified 67-hook list padded with duplicate names to
     1248 characters. The divergent pages are 0x4cd000, 0x535000 (`g_pgStg*`) and 0x806000 (the CRT environment).
   - The 1127-character list passed.
   - Probably the length of the ini line or of the environment shifts the EXE's CRT heap.
   - Verify long lists in parts, or give the harness a way to name a hook *group* (for example `HOOKS=lane:r3d`).
8. **Stale build objects.** `rsync -a` from pro keeps older mtimes, so ninja may not rebuild after a sync.
   `touch` the synced sources, including `src/harness/*.c` and `src/game/*.inc`, before building.
9. **Rebuild the baselines when the harness changes.** After the harness or the other lane's code changes, the
   old `o0` baselines diverged from tick 1. Regenerate the baseline with the current build before comparing.
10. **Lane R3D scripts on the droplet** (`/work/lane-r3d`):
    - `jobs.sh NAME:REC:HOOKS ...` runs up to 3 parallel replays on their own prefixes and displays, each with a
      fixed pinned ini, and diffs each against `o0-REC`. Use 2-character names.
    - `cov.sh PREFIX` produces the coverage table from a `build-cov` run.
    - `build-cov` contains the droplet-only file `src/game/zz_r3dcov.c`. It is inert without `-DR3D_COV`.

- r3d-b4: `0x4080d0` and `0x406090` are Ghidra mis-splits (13/15-byte "functions" that are the head of the 282-byte rank dialog filler and of the 3.5 KB `Config_LoadIni` at 0x40609f); not done. `0x404080` is a dead jump through a data table (no callers). `math_misc.c` holds 15 option-dialog/format helpers; only `Math_Table4096` runs in the recordings; the pure ones passed in-run A/B vs relocated originals (0 diffs, 20k-200k inputs). Radio/combo/Refresh wrappers are unverified.
