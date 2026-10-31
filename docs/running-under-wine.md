# Running Virtua Squad 2 (PPJ2DD.EXE) under Wine, headless

Reference runtime for differential testing (milestone M0). Verified on the DO droplet: Ubuntu 24.04, wine 9.0 (win32 prefix), Xvfb.

## Quick start
```
GAME=/work/game tools/wine/setup-droplet.sh     # prefix /work/wine/prefix, D: = CD (label VS2), copy to C:\vcop2
/work/wine/run.sh dd /work/wine/shot.png 20      # renderer: dd | d3d ; screenshot after 20 s
/work/wine/play.sh d3d /work/wine/out            # drive into gameplay with xdotool, screenshots + fps
```
Helpers: `click.sh X Y [png wait]` (mouse click), `keys.sh KEY...` (focus window + keys), `fps.sh [s]` (unique frames/s via ffmpeg x11grab).

## What the setup does
- Install = copy `VCOP2/{PROJECT,BIN,SE}` to `C:\vcop2\` (the loader wants `BIN` next to `PROJECT`; the CD already has this layout, so
  the MOTCMN.BIN error from the VC2VR README does not occur). SETUP.EXE was not on the extracted data track and is not needed.
- CD check: the exe looks for `VCOP2\PROJECT\PPJ2DD.EXE` on a CD drive ("Please insert the VIRTUA SQUAD2 CD."). `dosdevices/d:` -> game dir, `d::` -> /dev/null,
  `HKCU\Software\Wine\Drives d: = cdrom`, `.windows-label` = `VS2`. Works.
- **Must run in a Wine virtual desktop**: `wine explorer /desktop=vc,640x480 PPJ2DD.EXE`. Native full-screen fails on Xvfb with a
  "Set DisplayMode" message box (no RandR 640x480x16 mode). Windowed mode uses a 640x480 client plus the menu bar.
- `vcop2.ini` lives next to the exe (`C:\vcop2\PROJECT\vcop2.ini`); the game creates it with defaults. Keys found: `[GraphicDevice] Dllname/Devicename/Mode/Width/Height/Color`,
  `[System] FrameSkip=1|0` (menu: Settings > Skip Frames), `[System] Shading`, `[DeviceSelect] 1P/2P`, `[KeyConfig]`, `[MouseConfig]`.
  The FPS string path is gated by `[Secret] DebugString=ON` (read at 0x406125, flag at 0x459610; sprintf of "%2d FPS  Main %4dms" at 0x40d876 in the main loop,
  drawn through a renderer function slot) plus a second toggle flag at 0x45963c flipped by menu command id 0x9c52. With DebugString=ON no FPS text was visible in
  either renderer, so I did not get the on-screen FPS; fps below is measured externally.

## Observed behaviour
- Boots, attract demo, title ("PRESS START BUTTON" then "Arcade Game / Proving Ground"), how-to pages, field select, in-game with
  enemies, crosshair, rush-point selection, "CONTINUE?" screens all work. Screenshots in `extract/screens/` (gitignored).
- Input: player 1 defaults to **mouse** (Device Settings F7). DirectInput mouse needs real motion events before a button press, so xdotool does
  `mousemove` a few times then `mousedown`/`sleep 0.4`/`mouseup` (click.sh). Middle button = start/pause. Pressing Alt opens the menu and pauses the game.
- Renderers: **HGL_DD (software, DirectDraw) works and is the default.** **HGL_D3D works too** (wined3d on llvmpipe; smoother bilinear-filtered textures),
  but only when selected from the menu at runtime (Device > Direct 3D: `alt+d`, `Return`); the ini `Dllname=Direct 3D` was ignored at startup in my tests
  (always loaded HGL_DD). Selecting it writes `D3D=7` to the ini.
- Speed: ~13-15 unique frames/s in the attract demo / title scenes and up to ~27-30 in busy scenes by x11grab frame counting (software GL, 1 vCPU used at ~110-120%).
  This measurement is crude (static scenes undercount). The main loop is paced by timeGetTime against a deadline (0x4cebbc), not unlimited. FrameSkip on/off made no measurable difference.
  Replays were deterministic (identical frames across runs with the same input script).
- Wine output: only ALSA "cannot find card" errors (no sound device on the droplet) and `MIDIMAP_drvOpen No software synthesizer midi port`. No crashes.
- CD audio: the game uses MCI `cdaudio`. No audio device on the droplet and Wine's mcicda needs a real/loop CD device, so playback was **not verified**. The tracks are ripped separately (below).

## Audio rip
`tools/rip_audio.py VirtuaSquad2.cue outdir` writes track02.ogg..track36.ogg (Vorbis q5, 44.1 kHz stereo, ~34 MB total). INDEX 01 times are used as sector offsets
into the .bin (PREGAP on track 2 is not in the file); each track ends at the next track's INDEX 01 (last one at EOF). Durations: track02 13.2 s, track03 64.7 s, track17 201.3 s, track36 8.0 s.
Tracks 04-09 and 25-35 are ~10 s each (probably stingers/voice). Output is at `extract/audio/` (gitignored).
