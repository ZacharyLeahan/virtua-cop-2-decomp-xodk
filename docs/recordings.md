# Input recordings for the M1 harness

All recordings are **input-only** (`input.vc2i`, about 46 bytes per tick) plus the `hashes.bin` / `draw.bin` /
`vc2re.log` of the recording run. They live on the droplet under `/work/m1/recordings/<name>/` (not in git; each
input is under 300 KB, the draw logs are about 12 MB). Replay one with
`tools/m1/m1.sh /work/m1/runs/x <name>` or `VC2RE_INPUT_UNIX=/work/m1/recordings/<name>/input.vc2i tools/m1/launch.sh ...`.
Make a new one with `tools/m1/record.sh OUT <route> [gameplay-seconds]` (see below).

**A correction to earlier notes:** the title menu entry *Arcade Game* leads to **game mode 7**, not 0xb/0xc.
Mode 7 is the arcade stage select (`FILE 1 BEGINNER`, `FILE 2 MEDIUM`, `FILE 3 EXPERT`: "BIG CHASE" city street,
the ship at PIER 10, the VIRTUA CITY subway) and the arcade stage play that follows, with credits and CONTINUE?.
The earlier reference recording (`play.sh` route, which clicks *Arcade Game*) is therefore an arcade recording too,
not Proving Ground. Modes 0xb (stage load) and 0xc (in-game with sub-states) were seen only in an exploratory
session: a Versus-style game ("Time Left", "Select point to rush into!", "Total Score Player 1 : Player 2",
"SET2 YOU LOSE") that was reached by random clicking on the title menu. That is most likely **Proving Ground**
(the PC-only PG_STG playfields). I could not find a repeatable xdotool route to it (see Blockers), so **no recording
covers modes 0xb/0xc**. Treat the mode numbers 7 = arcade and 0xb/0xc = Proving Ground as inferred from screenshots
(the log of the exploratory session showed `0x7` for ticks 1817-3202 and `0xb`, `0xc` from tick 3331).

## Recordings

| Name | Ticks | Wall time | Modes (tick ranges) | What it plays |
|---|---|---|---|---|
| `arcade-stage1` | 6212 | 205 s | 2 boot/logo 1-238, 5/6 attract 239-451, 3/4 title 452-726, **7 arcade 727-4806**, 1/2/3/4 title again 4807-4912, **7 again 4913-6212** | Beginner course, FILE 1 "BIG CHASE" (city street). Mode-7 gameplay 4080 ticks, then Game Over, back to the title, a second arcade game for 1300 more ticks |
| `arcade-stage2` | 6191 | 204 s | same shape: **7 at 724-4100**, title 4101-4209, **7 at 4210-6191** | Medium course, FILE 2 (ship, PIER 10): 3377 ticks, Game Over, second game 1981 ticks (its course is the default, Beginner) |
| `arcade-stage3` | 6203 | 205 s | **7 at 730-4956**, title 4957-5068, **7 at 5069-6203** | Expert course, FILE 3 (VIRTUA CITY subway): 4227 ticks, Game Over, second game 1135 ticks (Beginner) |
| `arcade-autoselect` | 4556 | 150 s | boot/attract/title as above, **7 at 715-4556** | Course select left to time out (cursor never steered), then shooting. Ends in a CONTINUE? screen with `CREDIT 1` and a score of 16823, so four continues were used |
| `legacy-play-route` | 2476 | 82 s | 2, 5/6, 3/4, **7 at 761-2476** | The original `play.sh` route (Arcade Game, how-to pages, course select, a few clicks). It is the file used in earlier docs, and it has no `draw.bin` |

Every row has at least 3000 ticks of mode 7 (the arcade stage under player control). The player shoots, kills enemies,
reloads, is hit (hearts drop, the red/yellow attack rings turn into damage) and loses lives. The driver presses
Start every few seconds, so a `CONTINUE?` prompt is answered; credits go 5 -> 0 in a run like this (seen in the exploratory
sessions, and `arcade-autoselect` ends on a CONTINUE? screen at CREDIT 1). The recordings were made by a closed-loop
driver, so enemies are aimed at, not shot at random: about 35-50 aimed volleys and 120-160 exploratory shots per
recording (`drive.out`). I did not count kills; the score reached 16823 in `arcade-autoselect`.
The stage-clear path (finishing a course, boss, ranking screen) is **not** covered: the bot dies first. A longer
`GAMEPLAY_SECONDS` or a better bot is needed for that.

## Determinism checks

Two replays of each recording with the original code (`HOOKS=none`, `DRAWHASH=1`), compared with
`replay_diff.py` on both the state hash and the draw stream:

| Recording | Ticks | State hash | Draw stream (slot calls) |
|---|---|---|---|
| `arcade-stage1` | 6212 | identical | identical (2,481,080) |
| `arcade-stage2` | 6191 | identical | identical (2,574,178) |
| `arcade-stage3` | 6203 | identical | identical (2,656,030) |
| `arcade-autoselect` | 4556 | identical | identical (1,770,761) |

A record run is **not** comparable with its own replay (the state hash differs from tick 1: the recording is made in
real time with other pacing, and the earlier `rec_play` pipeline showed the same). Always compare replay with replay.

## Reaching the stages

- Title: click once (attract -> title), click again (title -> menu with *Arcade Game / Proving Ground*), click once more
  (fires on the highlighted entry, which is *Arcade Game*) -> mode 7, course select with a countdown of about 8 s.
- The course-select cursor starts over **MEDIUM**. It integrates mouse deltas and the game rate-limits it, so
  absolute clicks do not work: `drive.py select N` moves it with small relative steps and fires. Keyboard keys do not
  move the cursor (the pointer is player 1's device).
- If the 8 s run out, the game picks FILE 1.
- There is no stage-select cheat: `vcop2.ini [Secret]` has only `DebugString` (the FPS text), which `deploy.sh` pins to
  OFF. The Medium and Expert courses are directly selectable from the arcade course select, so none is needed.
- In-game input: left button = shot, right button = reload, `space` = 1P Start (answers CONTINUE?). The middle
  button is speed-up, not pause.

## Making a recording

```sh
tools/m1/record.sh /work/m1/recordings/<name> arcade1|arcade2|arcade3 [seconds-of-shooting, default 200]
python3 tools/m1/recinfo.py /work/m1/recordings/<name>      # tick count and game-mode timeline
```
`record.sh` runs the game in record mode in real time under Xvfb `:98`, `tools/m1/drive.py` does the clicks and the
shooting (it grabs a screenshot with ImageMagick `import`, finds the enemies' attack rings and the blue cursor by colour,
and moves the pointer in small steps), then `recinfo.py` prints the mode timeline. `vc2re.log` holds a live
`game mode X at tick N` line for every mode change. Do not run two recordings or replays on display `:98` at the
same time (`launch.sh` kills every wineserver).

## Blockers and open items

- **Proving Ground (modes 0xb/0xc) is not recorded.** In the title menu the highlighted entry is not chosen by cursor
  position, by Up/Down keys or by the right mouse button in anything I tried; clicks always fired *Arcade Game*. It was
  reached once by many random clicks during an exploratory session. A route needs either a look at the menu code in
  `ppj2dd.c` (mode 4 handler) or the original input mapping (joystick / Saturn pad Down, which is not recorded).
- The bot never clears a course; it dies after 3-4 thousand ticks. Boss and stage-end code stay uncovered.

## Draw-stream proof (`Gfx_SetBackColor_DRAWONLY`)

`tools/m1/m1.sh /work/m1/runs/s2full arcade-stage2` (output kept in `/work/m1/runs/s2full/m1.log`):

| Check | Result |
|---|---|
| original vs original | state identical, draw stream identical (2,574,178 calls, 6191 ticks) |
| original vs all replacements | state identical, draw identical |
| `Math_SinLut_BROKEN` (state bug) | state divergent at tick 1 (g_gameMode 2); the byte diff at tick 1 names `DAT_004cf258`, `DAT_004cf820`, `DAT_004cf82c`; the draw stream diverges from tick 242 (first DrawPoly) as well |
| `Gfx_SetBackColor_DRAWONLY` (draw-only bug) | **state hash identical for all 6191 ticks**; draw stream divergent from tick 1, call index 3 = slot 13 `SetBackColor`; the field-level diff says `data dword 1 (+0x04) A=00000000 B=00000008` (the green channel +8); 5257 of 6191 draw ticks differ in all (the back colour is sent most ticks); `RESULT draw-divergent first_draw_tick=1 call=3 slot=13 ... (state identical)` |


## Whole-course recordings (`rec-b1`, memory-reading bot + the game's own free-play settings)

**Assist: the game's own ini options, no memory pokes.** `vcop2.ini [GameSetting]` is read by `Config_LoadIni` (0x40609f):
`Continue=10` is stored as -1 = unlimited continues (the HUD shows `FREE PLAY`, CONTINUE? still appears on death but never
runs out, so no Game Over) and `1PLife=9` (range 0..9; the HUD heart counter shows `9`). `Difficulty` is 1..2 and was left at 1.
`tools/m1/record2.sh` copies `$M1_ROOT/vcop2.ini.rec` (the pinned ini with those two keys) to `<recording>/vcop2.ini`;
`launch.sh` now uses a `vcop2.ini` found beside the replayed `input.vc2i` (or `M1_INI=`), so record and replay run with
the identical config and nothing is written into game memory. The old recordings have no such file and keep the pinned ini.
Recordings made this way **must be replayed with that ini**; it is part of the recording directory.

**Bot: `tools/m1/drive2.py`.** Reads game memory via `/proc/PID/mem` (Windows addresses are file offsets):
mode 0x4cf1b4, arcade sub-state 0x4cf120, tick 0x4cf168, player-1 cursor i16 x,y at 0x52b904/6, enemy pool 0x52bbe0
(+0 active, +0x4ce state bits, +0xa0 visible, +0x98/+0x9c f32 screen x,y in cursor units: screen px = (x+176)*1.818,
(y+120)*1.92 in the 640x461 client). Pointer motion maps 1:1 to cursor units. Findings: the old bot's yellow/red "attack ring"
is centred on the actor's anchor, **not** on the model (sliding or falling soldiers are 25-30 units away), so aiming at
the ring mostly missed; `0x550` is only the camera-target flag, not "shootable". The new bot targets visible, not-dying
actors (attacking ones, state&7==7, first), sweeps a 12-point pattern (+-34 units) around the anchor, reloads every 5 shots,
presses Start + click outside gameplay (CONTINUE?, results, ranking, name entry), logs every (mode, sub-state) change and exits
when the game falls back to the title. Accuracy reached about 38% (SCENE results screen: 222 shots, 86 hits).
Debug: `DRIVE_DEBUG=1` prints the actor table each second. `record2.sh OUT COURSE [max-seconds]` (BOT= overrides the bot).

| Recording | Ticks | What it is | Determinism (orig vs orig, HOOKS=none, DRAWHASH=1) |
|---|---|---|---|
| `freeplay-beginner` (`/work/m1/recordings/freeplay-beginner/`, with its own `vcop2.ini`) | 32522 (mode 7 for 31805, about 18 min of play) | Course 1 with free play + 9 lives, the new bot, 1700 s cap, stopped by hand | state identical, draw identical (13,665,328 calls) |

**Result: no course was cleared.** The bot survives for ever (continues are free) and advances through scenes (a
"SCENE 1" results overlay with 38% accuracy appeared), but in this run it sat in sub-state 9 or 13 for the last ~15 minutes at
a scene where an enemy stands behind a cracked glass pane (bullet holes shown, ticks 17000-32500) and never reached
stage clear, boss, results, ranking or name entry. Sub-states seen: 7, 8, 9, 12, 13 only (the old recordings: the same
plus 14/15 game over). So the new recording adds no new mode or sub-state; it adds about 18 minutes of continuous mode-7 play
across several scenes. Next steps: find why that scene never advances (glass probably needs hits on a specific actor or the
`0x4ce` state, or the aim offset is wrong there; the cursor was reading (4,4) = its reset value), then run Medium and Expert.

### freeplay-beginner stall diagnosis (`rec-b2`)

Not a glass pane. Replaying freeplay-beginner to tick 17000-19600 and reading the pool: slots 0, 1, 2 sit in state 0x15 with
`shootable` (+0xb) = 0, `onScreen` = 1 and screen y about +110 (bottom edge, outside the pointer's reach), while the real enemy
(slot 4, state 3, hp 40, behind a crate) never lost hp for 2000 ticks. The old bot picked the actor nearest to the cursor among
visible ones, chose the unshootable slots at y=110, could never get within 9 units, so it fired no shots (the 40-shot blacklist
counted shots only) and the cursor stayed at (-39,96) while the player died every ~800 ticks. Fix in `drive2.py`: only
`shootable == 1` actors with |y| < 100 are targets, plus a 240-tick give-up timer per target. With that the first stall point
(17000) is passed (scene advances), but a second stall appeared around tick 20000-21000: the pointer sat in the bottom-left
corner (4,476) while the game cursor read (4,4) with an enemy (state 3, hp 35, slot 1) alive; the cursor responded again once
the pointer was moved by hand, so the bot's relative closed loop winds the pointer into the clamp when the cursor does not follow
(suspect: pointer warped out of the game window / dinput relative-motion reset after a continue). Not yet fixed: re-centre the
pointer (xdotool mousemove to the window centre) whenever the cursor has not moved for ~60 ticks. Boss, clear, results,
ranking and name entry are still unrecorded; Medium not attempted.

### freeplay-beginner-full (`rec-b4`, max-speed recording)

The second stall is fixed by the pointer re-centring rec-b2 left untested: `drive2.py` keeps the X pointer away from the
window edges and re-centres it (`xdotool mousemove` to the window centre, then a small relative nudge) whenever the game
cursor has not moved for ~60 ticks. With it the bot survives past tick 20000.

To fit a whole run into a session the recording is made at **max speed**: `VC2RE_REALTIME=0` runs the game ~5x faster than
wall time (the input stream is still one record per tick, so replays are unaffected). Two bot changes make that work:

- **Title navigation from memory** (`drive2.py nav`, called by `record2.sh`): fixed-sleep `drive.py click`/`select` do not
  line up at max speed (the attract/title cycle races past), so `nav` polls `g_gameMode` and clicks until mode 7. It must
  use **tiny relative** moves: an absolute `mousemove` drags the game's own cursor down onto *Proving Ground* (**mode 0xc**,
  the PC-only mode the notes above list as unrecorded); nudging up keeps *Arcade Game* highlighted. The course select is then
  left to time out, which picks FILE 1 (Beginner).
- `drive2.py` presses Start/click **only** in the sub-states that need it (continue 12/13, ranking 18/19, results 24/25,
  name entry 16/17), never during the course select (1..8) — otherwise the click fires the highlighted entry and starts
  Medium. `DRIVE_FAST=1` shrinks the sleeps. Memory reads are wrapped so a dead game process ends the bot cleanly instead
  of raising `struct.error`.

`freeplay-beginner-full` (`/work/m1/recordings/freeplay-beginner-full/`, its own `vcop2.ini`) is 100726 ticks (mode 7 from
tick 431). It clears **Beginner** (`cleared=0x1`, tick 22204) and **Medium** (`cleared=0x3`, tick 44742), starts **Expert**
(course 2, tick 45366) and then **stalls**: for the last ~55000 ticks a single `alwaysOn`, unshootable actor (state `+8` =
0x39, kind `+0x4ce` = 0x18, `shootable` `+0xb` = 0, hp 50, type 0x4927c0) pans across the screen and the bot can never
target it, so the scene never advances. Sub-states reached: 1,2,3,4,5,6,7,8,9,11,12,13,22,23 — new versus the old
recordings (7,8,9,12,13,14,15) are 1,2,3,4,5,6,11 and 22/23 (course-select setup/select, course intro, intro wait, stage
setup, players-start, stage-end, background load). Results (24/25), ranking (18/19), name entry (16/17) and the end card (26)
are still unrecorded: they only run after **all four** courses are cleared (`0x4dcdaf & 0xf == 0xf`; `Arc_MenuInit` sets
course 3 once bits 0-2 are set, so a full clear is four courses, not three).

Determinism (orig vs orig, `HOOKS=none`, `DRAWHASH=1`): **state identical over all 100726 ticks, draw stream
identical (46,812,831 slot calls)** — `RESULT identical ticks=100726 draw=identical`. (Two replays must run on the
*same* Wine prefix: two copies of the prefix at different paths give different module placement and hash differently
from tick 1.)

### The Expert stall: the course-2 tank boss (`rec-b5`)

The stall at the end of `freeplay-beginner-full` is the **Expert (course 2) boss, a tank**, and it is *not* a glass pane or
a target outside the |y| filter. Replaying to tick 63129 shows the boss: enemy slot 0, `kind` (+0x4ce) = 0x18, state
(+8) = 0x38/0x39, `shootable` (+0xb) = 0, `onScreen` = 1, screen (+0x98) near (0,0), attached (+0x500) to StageObj slot 0.
That object is type 0x15 (21), `fn` = 0x427d40, world pos about (420..467, 4, 117).

- **Why it is unshootable.** `Enemy_Spawn` sets `shootable = 0` only for `kind == 5`, but the boss's spawn AI
  `FUN_004260c0` explicitly writes `enemy[0xb] = 0` (and `hp=100`, `DAT_004cf90e=100`). `Enemy_HitTest` (0x40b610) runs
  only when `shootable == 1`, so the bot can never hit the enemy.
- **How it is really damaged.** Boss state 0x39 = `FUN_004262a0`: each tick it reads the *attached stage object's* byte
  +8 (`DAT_004dd168`, i.e. `StageObj.b08`) and, when it is 1, decrements `DAT_004cf90e` and the hit counter. The tank's
  own callback `FUN_00427d40` → `FUN_00427d90` sets `b08 = 1` and decrements `b0f` whenever `FUN_0041b770` reports a hit,
  and `FUN_0041b770` is set by the *stage-object* shot test `FUN_0041b840` (screen-space spheres from `typeInfo+0xc`, the
  same `Shot_HitSphere` path used for barrels/glass). So the player damages the tank by shooting the tank model's hit
  spheres, which sit around the enemy root; after ~100 hits (`b0f`/`0x4e5` = 100) the boss advances.
- **The bug in `drive2.py`.** The candidate filter required `shootable == 1`, so the boss was invisible to the bot; it
  drifted to the screen centre and died forever. Fix: actors with `kind & 0x38 == 0x18` are treated as targets even when
  `shootable == 0`, aimed at their root screen position with a wider sweep (`JITBOSS`, ±44 units) and never blacklisted.

**The 4th course bit.** `0x4dcdaf` bit N = course N cleared. Bits 0-2 are the three selectable courses (Beginner/Medium/
Expert); bit 3 is a **fourth, final course** that `Arc_MenuInit` (sub-state 1) unlocks the moment `0x4dcdaf & 7 == 7`:
it jumps straight to sub-state 3 with `PROFILE+0x18 = 3` instead of showing the course select. Clearing it sets 0xf, and
`Arc_EndInit` (sub-state 10) sends `cleared == 0xf` to the end card (sub-state 0x1a = 26) rather than the stage-end
screen (0xb); the end card then goes to name entry (16/17). So a full clear is **four** courses, not three.

### `freeplay-all` (`rec-b5`)

`/work/m1/recordings/freeplay-all/` (and `/work/rec/recordings/freeplay-all/`, its own `vcop2.ini`) is 76267 ticks,
mode 7 from tick 402. It clears **all four courses** with the fixed bot:

| tick | event |
|---|---|
| 21085 | Beginner cleared (`cleared=0x1`), sub 11 |
| 45726 | Medium cleared (`cleared=0x3`) |
| 68030 | Expert cleared (`cleared=0x7`) — the tank boss was beaten |
| 68324 | course 3 (the fourth/final course) starts directly from sub 1 (no course select) |
| 70457 | end card, sub **26**, `cleared=0xf` |
| 70548 | name entry, sub **17** (`course=4`) |
| 72456 | results, sub **24/25** |
| 72607 | ranking, sub **18/19** |

Sub-states reached: 1,2,3,4,5,6,7,8,9,11,12,13,17,18,19,23,24,25,26 — new versus the old recordings are 17 (name entry),
18/19 (ranking), 24/25 (results) and 26 (end card). The bot pressed Start + clicked through name entry and ranking
(1558 shots, 311 reloads). Determinism (orig vs orig, `HOOKS=none`, `DRAWHASH=1`, two replays run **sequentially on the
same prefix**, `replay_diff.py`): **state identical over all 76268 ticks, draw stream identical (32,301,748 slot calls)** —
`RESULT identical ticks=76268 draw=identical`. (Running the two replays on two different prefixes gives a bogus
divergence at tick 1 in `.data`/`g_pgStgInfo`; use one prefix, sequentially — `/work/rec/replay_seq_all.sh`.)


### `proving-ground` (`rec-b5`, Proving Ground, mode 0xb/0xc)

`/work/recordings/proving-ground/input.vc2i` (also `extract/recordings/proving-ground/`) is 9000 ticks, no ini (pinned one). It is
the first `freeplay-all` prefix (boot, attract, title, to tick 700) with the **third title click preceded by a +40 `dy` burst** at
ticks 396-399 (the menu cursor then lands on *Proving Ground*, mode 0xb at tick 402, 0xc at 403), a click at 720-733 (how-to page ->
select the field) and at 800-813 (field 1 -> start). From tick 814 an **open-loop** bot (built with `tools/m1/vc2i_gen.py`):
dx = 14cos(t/17)+6cos(t/5.3), dy = 10sin(t/13)+5sin(t/4.1), left button 3 of every 8 ticks, right button (reload) every 60 ticks. The
file was generated by script, not recorded; replays are what counts. Sub-states reached in mode 0xc: 0,1,3,4,5,6,7,8,9,10,11,12,16,17,18,19,
20,21,23 (every handler in the 0x489cc8 table except 26 = end card). The AI opponent wins every set (no win recorded), sets
restart; at ~5400 the game ends (sub 20/21/23), back to the field select.

Determinism (orig vs orig, `HOOKS=none`, `DRAWHASH=1`, two sequential replays on one prefix): **state identical over 9000 ticks,
draw stream identical (1,659,937 slot calls)** -- `RESULT identical ticks=9000 draw=identical`.
Coverage (`COVERAGE=1`): 162 listed functions run, **104 newly covered todo functions (19402 bytes)**; 344 todo functions (56539 bytes) remain
uncovered, see `docs/coverage-gaps.md`. Column `proving-ground` in `re/coverage.csv`. Note that
the 3500-tick prefix already covers 88 of the 104; the remainder comes from later rounds.

The earlier statement "no repeatable route to Proving Ground" is superseded: the menu cursor is moved by a relative mouse `dy`
(positive = down), see `docs/coverage-gaps.md`.


### `proving-ground-f2` / `proving-ground-f3` (`rec-b6`, Proving Ground fields 2 and 3)

`/work/recordings/proving-ground-f2|f3/input.vc2i` (also `extract/recordings/proving-ground-f2|f3/`, generator `mk6.py`, usage
`python3 mk6.py out.vc2i 9500 <field>`; 9100 ticks replayed, no ini). Same prefix and open-loop bot as `proving-ground`, but on the field
select screen (mode 0xc sub 3) the mouse is nudged **right** (`dx=+10` for one tick, at ticks 745 and, for field 3, 775) before the confirm click
(820-833). Why: `Pk_ReadPad` (0x43a780) decodes the mouse as pad type 0x16: `dx>3` = bit 4 (right), `dx<-3` = bit 8 (left), `dy>3` = 1, `dy<-3` = 2;
`Pk_ModeSelect` (0x42b510) takes 0x404 as next stage / 0x808 as previous stage (wraps; `PG_COUNT` = 3 stages), 0x1010 (button) = confirm. A slide
animation of 15 ticks follows each change; a click picks the shown field. Checked by memory snapshot: `PG_SEL` (0x4d4690) = 1 / 2 at tick 830/1000.
No match is won (the AI still wins every set), so sub 26 (end card) is still not reached.
Determinism (`HOOKS=none`, `DRAWHASH=1`, two sequential replays): `RESULT identical ticks=9100 draw=identical` for both; a COVERAGE replay is also identical
to the plain one. Coverage: 68 (f2) / 67 (f3) listed functions run, **0 newly covered todo functions**: everything they reach is already covered by
`proving-ground`. Fields 2/3 only change the scene, not the enemy/stage-object types, so the ~75 fn-pointer state functions in
`docs/coverage-gaps.md` are NOT Proving-Ground-field-only. Columns `proving-ground-f2`, `proving-ground-f3` in `re/coverage.csv`.
Hook verification (`tools/act/verify.sh all`, 1164 hooks): `proving-ground-f3` identical (9501 ticks, draw identical); `proving-ground-f2` **diverges at
tick 5290** (state only; draw stream identical; `.data` 0x4e4000 page, `g_stageObjs+0x6ea0`). `tools/bisect_hooks.sh proving-ground-f2 5400` (MATCH='TICK: 5290')
-> single culprit **Obj_MultiPart_Update (0x421c70, misc_b25.c)**, a multi-part scenery object only field 2 spawns. Not fixed (reported to the coordinator).


### `menu8` and `padhud` (poke recordings, `harness-poke`; synthetic paths)

Both use the new **memory pokes** (docs/harness.md "Memory pokes"): the recording dir holds `input.vc2i` plus `pokes.txt`
(`/work/lane-act/recordings/<name>/`, also `extract/recordings/<name>/`). Everything they reach is code the shipped PC build never runs by itself.

**`menu8`** (5601 ticks). Input: `legacy-play-route` up to tick 500 (boot, attract, title), then an open-loop menu bot (`mkmenu.py`:
mouse nudges dx/dy +-10 for one tick = pad right/left/down/up, and 4-tick clicks, one action per 14 ticks, seed 2). Poke 1 at tick 500:
`g_gameMode` (0x4cf1b4, byte) = 8, so `Game_ModeDispatch` runs `Mode_MenuInit`, which sets mode 9 and page `DAT_004cf120` = 0
(the arcade-machine service/options menu: difficulty, 1P/2P, sight, ...). Mode 9 then dispatches `tbl_ModeDispatch_Menus` (0x4b6420) on
`DAT_004cf120` (a short). Pages 1..12 are forced by poking `DAT_004cf120` (and the cursor `DAT_004cfb8c` = 0) every 400 ticks
(tick 900, 1300, ... 5300); the bot's clicks also walk some pages by themselves (page 4 at 2962, 9 and 10 via items). All 13 table entries run.
Game mode stays 9 for the whole run, no crash. Determinism (`HOOKS=none`, `DRAWHASH=1`, two sequential replays): `RESULT identical ticks=5601 draw=identical`;
COVERAGE replay identical to the plain one. `tools/act/verify.sh all menu8 padhud`: 1164 hooks, both identical (state + draw). With poke.c in the build the standard set was still identical: arcade-stage1/2/3, freeplay-beginner, proving-ground, proving-ground-f3 (freeplay-all not re-run; f2 diverges at 5290 as before).

**`padhud`** (2476 ticks, `legacy-play-route` input unchanged). Pokes the pointer-style fields of the port record (`g_port1` 0x52b8f0, `g_port2`
0x52b940; `+0x3a` style byte, `+0x3c` handler pointer, set normally by `FUN_0040d200` from the style table) to the cursor styles of other
devices: style 2 (`FUN_0040cf10`, tick 1500), 3 (`FUN_0040cde0`, 1700), 6 (`FUN_0040d0f0`, 1900), plus `0x4dcdb9` = 1 (alternate HUD
flag, makes style 0 call `FUN_0040f870`) at 2050-2200 and 2350-2450, and port 2 style 3 at 2250. Determinism and hook verification as above: identical.
(Style 2..6 are normally chosen from the device dialog or a button cycle in `FUN_0040c8c0`; the handlers' stage-play state is not re-initialised by the pokes.)
Not reached: 0x40ec60 and 0x40e520 (Win32 dialog procs), 0x410bf0.

Coverage (`COVERAGE=1`): **60 newly covered todo functions, 11359 bytes** (menu8 54 / 9384 bytes, padhud 6 / 1975 bytes; list in `extract/tmp/poke_todo.txt`).
Columns `menu8`, `padhud` in `re/coverage.csv`.


### `menus` (`harness-cmd`, menu commands and dialogs via `wmcmd.txt`)

`extract/recordings/menus/` (on the droplet `/work/lane-rec/recordings/menus/`): `input.vc2i` is the first **1000 ticks of `arcade-stage1`** (cut with
`tools/m1/vc2i_trunc.py`; mode 2 attract, 6, 4 title, mode 7 from tick 727) plus `wmcmd.txt`, which the harness reads
(docs/harness.md, "Window-message injection"). It replays 991 ticks: the last command (tick 990, File > Exit 0x9c44) destroys the main window
and the replay ends one tick later, with the post-shutdown state hashed. Nothing in `input.vc2i` is special; the whole recording is the
command script:

| Tick | Command | What runs |
|---|---|---|
| 100, 600 | 0x9c48 (modes 2 / 4 only) | Mode Settings dialog (0x405130 -> proc 0x405250, tabs) |
| 800, 950 | 0x9c46 | Device Select (0x4336e0) -> P1 page -> P2 page (mouse 0x434780 / keyboard 0x434350 incl. OK and a key-combo change); at 950 P1=keyboard, P2=mouse |
| 820 | 0x9c41 | HGL plug-in "Display Settings" (cancelled; plug-in code, no EXE function) |
| 840 / 860 | 0x9c4e / 0x9c4f | Book Keeping / Display Ranking (tab switches) |
| 880 | 0x9c50 | network New Game dialog, cancelled |
| 900-907 | WM_INITMENU, WM_MENUSELECT, WM_ENTERMENULOOP, WM_ACTIVATEAPP 0+1, WM_TIMER 1, WM_WINDOWPOSCHANGING, WM_SYSCOMMAND | MainWndProc cases |
| 990 | 0x9c44 | Exit: `Config_SaveIni`, `Hgl_Shutdown`, `DInput_Shutdown`, `Snd_Shutdown` |

Determinism (`HOOKS=none`, `DRAWHASH=1`, two sequential replays): `RESULT identical ticks=991 draw=identical`; a `COVERAGE=1` replay is identical to the plain one.
Regression: with no `wmcmd.txt` the harness is inert; replays of arcade-stage1/3, freeplay-beginner, proving-ground, proving-ground-f2 with the new `vc2re.dll`
vs a build with the two call sites removed are identical (state + draw).
Coverage: **49 newly covered todo functions, 13543 bytes** (list `extract/tmp/menus_todo.txt`, column `menus` in `re/coverage.csv`). Dialog proc
HWND values and `.data` are the same in both runs; the dialogs only run between ticks, so wall-clock time never enters the game state.


### `rec7-a`, `rec7-b`, `rec7-d` (rec-b7: spawn-script and device-page pokes; synthetic)

Files in `extract/recordings/rec7-*/` (droplet `/work/recordings/rec7-*`); `rec7-a/mkpoke.py` generates the stage-object chains
(`mkpoke.py T0 STEP ORIG_STAGE STAGE ENTRY...`). Pokes use the new `@SRC` / `*PTR+OFF` syntax (docs/harness.md "Memory pokes").

**`rec7-a`** (6191 ticks; input = `arcade-stage2`, stage number 1). From tick 3399 the script pointer `g_stageObjScript` is pointed at the
stage-1 spawn list 0x461600..0x461620 (5 batches, timers 1440..2350, never reached by the shot-down bot) and each batch timer word is set to the
current `g_stageTimer`, so `StageObj_SpawnBatch` spawns them 25 ticks apart. At tick 3790 the behaviour bytes of two records (0x461123, 0x46113b) are set to 46 / 47
and the first batch fires again, which runs the unused init callbacks 0x422740 / 0x4228e0 (behaviours 46, 47 of table 0x475d70). 20 todo fns.
**`rec7-b`** (6212 ticks; input = `arcade-stage1`, stage 0). Same trick with: stage-2 list 0x4ca3c0..0x4ca3f8 (tick 1800), stage-6 list 0x4b3c98 /
0x4b3cc0 / 0x4b3cd8 (2200-2230; the tables 0x473fc8[0] / 0x473f68[0] are swapped for stage 6's / stage 2's during the three spawn ticks only, because
changing `g_stageCtx->stage` itself crashes), stage-0 list 0x4753d8 / 0x4753e0 (2262). The stage-6 entries 0x4b3cb8 and 0x4b3ce0 (behaviours 5, 9:
0x4275d0, 0x427790) crash in the renderer (0x44243e, bad model pointer) and 0x4b3c98's objects crash after ~24 ticks, so each batch is replaced quickly.
26 todo fns. **`rec7-d`** (986 ticks; input = first 1000 ticks of `arcade-stage1` as in `menus`, plus `wmcmd.txt`). Before each `Device Select` command the pad
device variables `DAT_0048f8b8/bc` (P1/P2 device type) and `DAT_004cedac/b0` are poked (GamePad, Joystick, Saturn port/pad/mouse...) and the dialog's
Next button opens the matching settings page, which the disabled radio buttons made unreachable: 13 todo fns (0x434b80, 0x435160, 0x4351a0, 0x4354a0, 0x435510,
0x435a10, 0x435a40, 0x435c00, 0x435f90, 0x435fc0, 0x436060, 0x436420, 0x436450).
**Caveat for rec7-d:** the dialogs save `vcop2.ini` (device types) and `tools/m1/deploy.sh` re-pins the live ini into `vcop2.ini.pinned` at every run, so after
running `rec7-d` (or `menus`) restore the pinned ini from a clean copy (`/work/recordings/freeplay-beginner/vcop2.ini`) before other runs. The other
recordings' stage timing changed with a polluted pin (rec7-b went from 6212 to 1874 ticks).
Determinism (`HOOKS=none`, `DRAWHASH=1`, two sequential replays, plus the COVERAGE run): identical for all three (`rec7-a` 6191, `rec7-b` 6212, `rec7-d` 986 ticks, draw identical).
Hook check (`tools/act/verify.sh all`, 1281 hooks): `rec7-a` identical, `rec7-d` identical; **`rec7-b` diverges at tick 2263** (state only, `g_stageObjs+0x3ea0`,
draw identical); `tools/bisect_hooks.sh rec7-b 2300` (MATCH='TICK: 2263') -> single culprit **StageObj_RunAll** (0x41ad60), reported, not fixed.
Columns `rec7-a`, `rec7-b`, `rec7-d` in `re/coverage.csv`; newly covered list `extract/tmp/rec7_todo.txt`: **59 todo fns / 11827 bytes**.
