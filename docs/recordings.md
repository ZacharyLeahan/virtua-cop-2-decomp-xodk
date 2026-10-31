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
