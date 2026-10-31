# Our renderer plug-in: HGL_GL.DLL (milestone M2)

`HGL_GL.DLL` is a drop-in renderer plug-in for the **original** `PPJ2DD.EXE`. It implements all 15
HGL slots with OpenGL 3.3 core and renders at any internal resolution. It is verified frame by frame
against `HGL_D3D.DLL` under Wine with the M1 fixed-step replay.

```
tools/m2/m2.sh [OUTDIR] [INPUT.vc2i]   # build -> deploy -> replay with HGL_D3D, HGL_GL (and HGL_DD) -> compare
```

| Path | What it is |
|---|---|
| `src/render/hgl_abi.h` | The slot ABI: `HglInfo`, `HglTexEntry`, `HglPoly`, `HglSprite`, flag bits |
| `src/render/render.[ch]` | Backend-agnostic core. It turns slot calls into RGBA atlas pages and, each frame, a sorted, shaded, batched quad list (`RFrame`). It has no Windows or GL code |
| `src/render/rgl.[ch]`, `rgl_gl.h` | GL backend using only the GL 3.3 core ∩ GLES 3.0/WebGL2 subset: VAO/VBO/IBO, GLSL 330/300es, FBO + MSAA renderbuffer, sampler objects, `glBlitFramebuffer` |
| `src/hgl_gl/hgl_gl.c` | Thin Win32/WGL platform layer: the exports, the 15 slots, window and context, present, timing, screenshots, `hgl_gl.ini` |
| `src/hgl_gl/hgl_cap.c` | `HGL_CAP.DLL`, a test proxy. It wraps any HGL plug-in and grabs the window at chosen frames, so HGL_D3D and HGL_GL can be compared |
| `tools/m2/` | `env.sh` (prefix `/work/m2/prefix`, Xvfb `:97`), `deploy.sh`, `run.sh`, `compare.sh`, `m2.sh` |

Credits: the slot map and the `--kill-at` pitfall were first documented by NeuralF/Rea-Virtua-Cop-2-VR
`hgl_view.c` (MIT). See `NOTICE`. No code was copied; the semantics below come from our own reading of
HGL_D3D.DLL, HGL_DD.DLL and DDGL.DLL in Ghidra.

## 1. Using it

1. Copy `build/HGL_GL.DLL` next to `PPJ2DD.EXE`.
2. In `vcop2.ini [GraphicDevice]`, set `Dllname=OpenGL` and keep `Devicename=` empty. You can also
   pick *OpenGL* from the Device menu.
3. Optionally, add `hgl_gl.ini` next to the EXE:

```ini
[hgl_gl]
render_width=1920      ; internal resolution (0 = follow the window); the 640x480 scene is letterboxed 4:3
render_height=1440
window_width=640       ; client size in windowed mode (Mode=0)
window_height=480
msaa=0                 ; 2/4/8
filter=linear          ; 3D textures: linear | nearest
hud_filter=nearest     ; software-sprite layer (HUD, fonts): nearest like DDGL, or linear
present_filter=linear  ; scaling the internal image to the window
aspect=keep            ; keep | stretch
vsync=1
shading=d3d            ; d3d (like HGL_D3D) | additive (like HGL_DD/DDGL, the Saturn colour offset)
uv_inset=0.5           ; 0.5 = texel centres (DDGL); 1.0 = exactly HGL_D3D
pixel_offset=0.5       ; D3D integer pixel centres -> GL half-integer centres (verified, section 5)
flip3=h                ; flip mode 3: h (HGL_D3D) | hv (DDGL)
hud_snap=1             ; software-sprite layer: truncate rectangles to integers like HGL_D3D's __ftol
hud_offset_x=1.0       ; ... and its offset, measured against DDGL's rasteriser (section 5)
hud_offset_y=0.5
hud_phase=0            ; 1 = sample at pixel edges like DDGL's stepper (measured worse, off)
perspective=1          ; perspective-correct texturing from the w word
game_viewport=640x480  ; EXPERIMENTAL: viewport reported to the game (section 6)
stats=300              ; log timing every N frames to hgl_gl.log
timing_csv=0           ; per-frame timing to hgl_gl_timing.csv
dump_frames=           ; e.g. 300,600 or 100-2000/100: save the internal frame as gl_hi_<n>.bmp
grab_frames=           ; save the window (screen) as gl_win_<n>.bmp
dump_dir=
```

## 2. Why `Dllname` in vcop2.ini seemed ignored

`Hgl_SelectByName` (`0x40a400`) only accepts an ini choice if **both** `Dllname` and `Devicename`
match an entry that `hGetDLLName` reported. The only exception is the pair `"Direct Draw"`/`"default"`.
HGL_D3D enumerates DirectDraw devices with 3D support. Under Wine it reports exactly one device,
**`display`** (`hgl_cap.log`). So `Dllname=Direct 3D` with `Devicename=` (empty), or with `default`,
matches nothing. `WM_CREATE` then silently falls back to Direct Draw. The fix is
`Dllname=Direct 3D` plus `Devicename=display`.

HGL_GL reports one device with an empty name, like HGL_DD. So `Dllname=OpenGL` works with the empty
`Devicename=` that the game itself writes. No harness patch is needed. Verified with
`WINEDEBUG=+loaddll`: every `HGL_*.dll` is loaded and unloaded once during enumeration, and then the
selected plug-in is loaded again (`/work/m2/runs/sel_gl-direct`, `sel_d3d-direct`).

## 3. The slot interface

`hFunc(void **slots, const char *device)` fills 15 pointers. `hGetDLLName(char buf[])` writes the
plug-in name at +0, a device count at +0x100 and device names at +0x104 + 0x100·i. A count of 0 hides
the plug-in. Every slot is `__stdcall` and returns 0 on success.

| # | Name | Called from | Semantics (HGL_D3D / HGL_DD) | HGL_GL |
|---|---|---|---|---|
| 0 | `Init(hInst, hWnd, bmpNames, info)` | `Hgl_SelectPlugin` | Keeps `info` [0..3] and [10] (ini path). Loads the NULL-terminated BMP list (`opening.bmp`, `please.bmp`) as DIB sections. Creates DirectDraw. Returns 1 on failure, and the EXE then falls back to DD | Same. Creates a GL 3.3 core context on the game window |
| 1 | `Shutdown()` | `Hgl_Unload` | Frees surfaces, textures, bitmaps | Same |
| 2 | `SetDisplayMode(full)` | after Init; Alt+Enter passes `!info[3]` | 0 = windowed: client sized to the mode, Blt to the window. 1 = exclusive full screen. `Mode=` in the ini; `Mode=0` forces 640×480×16 in the EXE | 0: client = `window_width×height`. 1: borderless popup over the screen |
| 3 | `Suspend(n)` | on deactivate | Leaves exclusive mode, then `Paint(n)` | `Paint(n)` |
| 4 | `Paint(n)` | `WM_PAINT` | n ≥ 1: StretchBlt bitmap n to the client. Else a black rectangle | n ≥ 1: bitmap. Else re-present the last frame |
| 5 | `ConfigDialog(1)` | Device > Settings | Device dialog; writes `D3D=` flags (1 perspective, 2 bilinear, 4 alpha blend, 0x10 debug) | Message box with the settings |
| 6 | `GetInfo(info)` | every tick (`Gfx_UpdateViewport`) | [0..3] mode, **[4],[5] = viewport w,h the game projects into**, [6] bpp, [7]=0, [8]=1, **[9] = pointer to the 16-byte texture entries indexed by texture id** (the EXE reads w/h from it to size billboards, `0x4453xx`) | Same. Viewport 640×480 unless `game_viewport` |
| 7 | `DrawText(str)` | WinMain (FPS) | Queues ≤ 32 lines of ≤ 255 chars (returns 1 beyond that). Drawn with a built-in font at Flip | Queued with the same limits, not drawn (TODO) |
| 8 | `BeginFrame()` | every tick, **also skipped frames** | Recreates lost surfaces / follows client resizes. Clears to the slot-13 colour. Resets the poly list, sprite layers and text queue | Resets the queue |
| 9 | `Flip(showText)` | after `Game_Frame` + `Sprite_FlushBuckets` | Sorts and draws all quads (D3D), the red-flash overlay, the 4 software-sprite layers (DDGL into the locked back buffer), debug text. Then Blt (windowed) or Flip | Builds the frame, renders into the FBO and presents (section 4) |
| 10 | `UploadTexture(pix, pal, table, firstId, count, bank)` | `Tex_LoadPack`, `Tex_UploadFromMemory`, after plug-in switch | Section 4.1. Returns 1 if `bank > 2` or `count == 0` | Same |
| 11 | `DrawPoly(poly*)` | `R3d_*` (8 sites) | Queues a screen-space quad. Returns 1 for a "dynamic" texture | Same |
| 12 | `DrawSprite(spr*)` | `Gfx_DrawSprite`, `0x444360`, `0x445820` | Dynamic texture: software-sprite layer `min(w0,3)`. Else a sorted quad like slot 11 | Same |
| 13 | `SetBackColor(int c[4])` | `Gfx_SetBackColor` | Clear colour (R, B, G order, 5 bits used) | Same |
| 14 | `SetLight(int c[4])` | `Gfx_SetLight` | Global colour offset (R, B, G). D3D special case: `(0x50,0,0)` = hit flash | Same (section 4.3) |

## 4. Textures and drawing semantics

### 4.1 Textures (slot 10)
- `pix`: 8-bit palette indices of all textures, packed back to back in table order.
- `pal`: dwords **0x00BBGGRR**. Byte 0 is red; confirmed by DDGL's palette LUT builder `FUN_10029ae0` and by colour-correct output.
- `table[count]`: `HglTexEntry {u16 w, h; u32 pal; u32 mask; u32 flags}`. A texture uses palette entries from
  `pal·16`. `mask == 0` means a 256-colour palette; otherwise it is the bit mask of the colours used in a
  16-colour one. Flag bit 1: index 0 is transparent (colour key). Flag bit 2: **dynamic**, meaning a
  2D-only texture that is never drawn as a 3D quad.
- Texture `firstId + i` gets entry i, out of 32768 global ids. `bank` 0..2: an upload replaces
  everything that bank held before (bank 0 = common, loaded at boot; bank 1 = stage/scene).
- HGL_D3D shelf-packs into 48 256×256 16-bit pages. Colour key: black is nudged to (0,0,1) so it stays opaque.
  UVs are `(x+1)/256 … (x+w-1)/256`, which drops one texel on each side. Dynamic textures keep a private
  copy of pixels and palette for DDGL.
- **HGL_GL** decodes to RGBA8 (key → alpha 0) into per-bank 1024² atlas pages. Each texture gets a
  1-texel replicated border, so filtering never bleeds. Keyed texels get their RGB dilated from
  neighbours (no dark fringes). Each page has a 4×4 white block so untextured quads batch with
  textured ones.

### 4.2 Quads (slots 11/12) and draw order
- `HglPoly`: `flags, tex, col555`, then 4 × `{float x, y; u32 extra; i32 w}` in perimeter order.
  Then `c[3]` at dword 0x13 and `g[4]` at 0x17. HGL_D3D draws the strip v0 v1 v3 v2, i.e. triangles
  (0 1 3)(1 2 3). We use the same split.
- **w word**: `(w & 0x3ffff)/8` is view depth and `w >> 18` is a priority layer. D3D: `rhw = 1/((w>>2)&0xffff)`, `sz = ((w>>4)&0xffff)/65536`.
  **There is no Z-buffer** (ZENABLE 0). Order comes only from a sort key per quad, chosen by
  `(flags >> 10) & 3`: 0 = min w, 1 = max w, 2 = mean w, 3 = previous key − 1 (draw right after the previous quad).
  Sort: stable 3×8-bit radix sort on the low 24 bits, **descending** (far first; higher layers first).
  We reproduce it exactly. Perspective: GL clip `w = (w>>2)&0xffff` gives the same perspective-correct
  interpolation as D3D's rhw.
- Type `flags & 7` (HGL_D3D dispatch tables `0x10010188` and, if `flags & 0x1000000`, `0x100101a8`):
  1 = flat (sprites are forced to 1), 2 = textured with optional gouraud (`0x40000`, per-vertex `g[i]`),
  4 = Saturn BGR555 base colour `col555` (R in bits 0-4) plus offset. 0/3/5/6/7 are not drawn.
  `0x1000000` = translucent: alpha 0x80 with SRCALPHA/INVSRCALPHA, for types 2 and 4 only (type 1 translucent is not drawn).
  `flags & 4` = no texture.
- Colour offset: `c = in*2 - 0x20` for polys (`in/2` when untextured), raw for sprites. The channel
  order is **R, B, G** for `c`, light and back colour. This is consistent across D3D's vertex colour
  packing, DDGL's LUT and the Saturn-format clear colour.
  - **d3d shading**: `diffuse = clamp(c + g + light + 255)`, texture × diffuse. SPECULARENABLE is 0, so
    positive offsets do nothing. Type 4: `diffuse = clamp(rgb555·8 + c + g + light)`.
  - **additive shading**: `texture + c + g + light`, clamped. This is what DDGL does (`FUN_10029ae0` adds the offset
    to every palette entry) and what the Saturn's gouraud/colour offset hardware does.
- UV flips `(flags >> 4) & 3`: 1 = h, 2 = v, 3 = h in HGL_D3D (a switch fall-through) but h+v in DDGL. Option `flip3`.
- Other D3D render states: perspective (`D3D` bit 0), bilinear (bit 1), alpha blend (bit 2), colour key on,
  culling off, dithering off, texture address clamp, MODULATE.

### 4.3 Light, clear colour, software sprites
- Light `(0x50,0,0)`: HGL_D3D cannot add colour. It treats this value (the player-hit flash) as "light off"
  and draws a translucent red (0x80FF0000) full-screen quad after the 3D pass. HGL_DD adds +0x50 red
  to everything. Our `d3d` mode does the former and `additive` the latter.
- Clear: `(back & 0xf8) + light`, per channel in R, B, G order.
- **Software-sprite layers** (dynamic textures): HGL_D3D draws them after the 3D scene and the flash, with
  DDGL into the locked back buffer, layers 3, 2, 1, 0 (0 = front). Colour = palette + `c` (additive),
  plus the light for layers ≥ 2. Nearest sampling with edge-to-edge UVs (`0x10 … w·65536−0x10`).
  Index 0 is transparent unless `flags & 0x400000`. HGL_GL draws them as a second pass with a nearest sampler (`hud_filter`).

## 5. Verification against HGL_D3D (Wine, llvmpipe)

Method: `tools/m2/m2.sh` replays `/work/m1/runs/rec_play/input.vc2i` (2476 ticks: boot, attract
demo, title, Proving Ground with shooting) in M1 fixed-step mode (`REALTIME=0`), so render *n* is game tick *n*
for every renderer. `HGL_CAP.DLL` wraps the target plug-in and, after Flip of frames
300, 420, 700, 900, 1200, 1500, 1800, 2100, sleeps 400 ms and grabs the window client area from the
screen. HGL_GL also saves its 1920×1440 internal frame. Both use `Mode=0` (windowed 640×480).
Outputs: `extract/screens/m2/final/` (`sbs_*` = HGL_D3D | HGL_GL, `diff_*`, `hires_*`, `hicrop_*`), and on the droplet `/work/m2/runs/final/`.

| frame (scene) | HGL_GL defaults vs HGL_D3D (PSNR, pixels > 10 % off) | HGL_GL `uv_inset=1.0` | HGL_DD vs HGL_D3D |
|---|---|---|---|
| 300 (attract demo) | 25.2 dB, 3.17 % | 25.6 dB, 2.70 % | 22.0 dB, 10.43 % |
| 420 (attract demo) | 26.2 dB, 1.91 % | 26.8 dB, 1.37 % | 23.4 dB, 8.70 % |
| 700 (title logo) | 27.5 dB, 0.97 % | 27.5 dB, 0.97 % | 25.6 dB, 1.07 % |
| 900 (Proving Ground) | 25.0 dB, 3.28 % | 25.9 dB, 1.58 % | 23.2 dB, 8.49 % |
| 1200 | 30.2 dB, 0.78 % | 31.6 dB, 0.38 % | 21.9 dB, 9.94 % |
| 1500 (CONTINUE? screen) | 24.1 dB, 3.34 % | 24.6 dB, 3.01 % | 23.1 dB, 5.90 % |
| 1800 | 25.0 dB, 2.81 % | 25.5 dB, 2.52 % | 23.4 dB, 5.67 % |
| 2100 (in-game, shooting) | 27.5 dB, 2.52 % | 28.6 dB, 2.15 % | 23.1 dB, 5.84 % |
| 2390 (in-game) | 27.6 dB, 2.34 % | 28.8 dB, 1.97 % | 23.1 dB, 5.63 % |

- Visually, every frame matches: geometry, textures, colours, sort order, HUD, sprites, translucency.
  The remaining differences are 16-bit vs 8-bit colour, bilinear/colour-key behaviour at edges, and the
  defaults below. HGL_GL is closer to HGL_D3D than the original software renderer (HGL_DD) on all 9 frames.
- The software-sprite layer (title logo, fonts, HUD) is drawn by DDGL in both HGL_D3D and HGL_DD. Its
  placement was measured on frame 700: unsnapped float coordinates at +0.5 gave 11.6 % of pixels off.
  `__ftol` truncation with offset x +1.0, y +0.5 gives 0.97 %. Sampling at pixel edges (`hud_phase=1`)
  measured worse, so it is off.
- Conventions were measured, not guessed. `pixel_offset=0` gives 20.3/21.0 dB and `0.5` gives 23.3/24.0 dB on
  frames 300/420, so D3D's integer pixel centres map to +0.5 in GL. `uv_inset=1.0` (D3D's exact UVs)
  gives a further +0.3 dB. The default stays at 0.5 (DDGL's centre-to-centre mapping); see the
  `uv_inset=1.0` column.
- **The renderer does not perturb the game.** The M1 state hashes of the D3D and GL runs differ only on 3 pages from tick 1
  onwards. A byte diff of full state dumps at tick 1000 shows the differing bytes are exactly
  `g_hgl_*` (slot pointers), `g_hglInfo+0x24` (the texture-table pointer from GetInfo [9]), `g_diMouse`/
  `g_diKeyboard` (COM pointers) and `g_pgStgInfo`/`g_pgStgModules` (PG_STG DLLs relocated because
  HGL_D3D occupies their 0x10000000 base). The state heap and everything else are byte-identical.

## 6. Hi-res

- The game hands over screen-space floats (not integers) in the viewport it got from GetInfo [4],[5].
  HGL_GL keeps the game at 640×480 and scales on the GPU, so precision is the same as native hi-res.
  Internal resolution is free (`render_width/height`, default 1920×1440, or 0 = window size), with
  MSAA, a 4:3 letterbox inside the FBO, and an aspect-correct present to any window size.
- **Finding:** the EXE honours a larger viewport from GetInfo. `Gfx_UpdateProjection` derives
  `fx = (w/2)/tan(fov/2)`, `fy = 1.5·(h/2)/tan(fov/2)` and the screen centre from it, and
  `Gfx_DrawSprite` scales 2D by `w/640`, `h/480`. With `game_viewport=1920x1440` the game projects
  natively at 1920×1440 and everything renders correctly (`extract/screens/m2/vp.png`). The state dump at tick 2000
  differs from a 640×480 run only in `g_renderCamera+0xc` (fx/fy), `+0x5d8` (centre), `g_hglInfo`
  (viewport) and two float copies of the viewport. **All gameplay state, including shooting and
  hits, is identical.** We keep 640×480 as the default because it leaves the EXE state bit-identical to the
  reference renderers (needed for differential testing), and because other screens (stage 1 arcade, name entry)
  are not yet covered by a recording. Widescreen would use the same lever: report a 16:9 viewport and
  fix the 4:3 assumption in `fy = 1.5·…`.

## 7. Present rate, vsync, timing ("uncapped")

Measured with `stats`/`timing_csv` in `hgl_gl.log`/`hgl_gl_timing.csv`:

| run | Flip interval | build (CPU) | draw submit | present (SwapBuffers) |
|---|---|---|---|---|
| unpaced replay (`REALTIME=0`), 1920×1440, llvmpipe | median 26.4 ms, p95 35.7 ms; 89–91 fps in light scenes | 0.04 ms | 1.3 ms | 23.3 ms median (llvmpipe rasterising 1920×1440 at SwapBuffers) |
| real-time pacing (`REALTIME=1`), 1280×960, vsync 1 | avg **33.00 ms** (30.3 fps) | 0.03 | 0.5–1.2 | 6–10 ms |
| same, vsync 0 | avg **33.00 ms** (30.3 fps) | 0.03 | 0.5–1.2 | 7–11 ms |

- The EXE calls BeginFrame/Flip exactly once per 33 ms logic tick (`docs/re-notes.md` §3.2) and then
  busy-waits *inside the EXE* until the next deadline. The plug-in gets no call during that wait. So
  through the slot interface **the present rate is at most the tick rate (30.3 Hz)**, whatever we do.
  What the plug-in controls:
  - **vsync on/off** (`vsync`, `wglSwapIntervalEXT`). With vsync off, Flip never blocks the game thread on the display.
    With vsync on, a 60 Hz display shows every tick for exactly 2 refreshes. Xvfb has no vblank, so the two
    measure the same here; it needs checking on real hardware.
  - **independence from renderer cost**. Build plus submit is about 1.5 ms at 1920×1440 with ~400–900 quads in
    70–160 batches. GPU time is the only variable, which is negligible on real hardware. On llvmpipe at 1920×1440 it
    is about 25 ms, which is why the unpaced replay runs at ~30–90 fps.
- What is **not** possible without decompiling the T&L: more distinct frames than ticks. Repeating the last
  frame from a presenter thread adds nothing visible. Interpolating screen-space quads between ticks
  fails because quads carry no identity: the counts change, and order and clipping differ per frame. True
  60/120/144 Hz needs world-space transforms from `R3d_*` (`0x441000–0x446200`) and the camera copy
  `FUN_00441840`, with previous and current state interpolated at render time (M7). The render core is
  already split so that an M7 build can feed it interpolated quads several times per tick.

## 8. Path to WebGL2 (M6)

- `src/render/render.c` is plain C99 with no OS or GL calls, so it compiles unchanged with Emscripten.
- `src/render/rgl.c` uses only calls that exist in WebGL2. With `RGL_GLES` (automatic under
  `__EMSCRIPTEN__`) it includes `<GLES3/gl3.h>`, uses `#version 300 es`, and calls GL directly instead
  of through loaded pointers. Things to watch:
  32-bit indices (fine in WebGL2), `glBlitFramebuffer` with a multisampled source of the same size (fine),
  and `GL_TEXTURE_MAX_LEVEL` (fine).
- The platform layer to write for M6 replaces `hgl_gl.c`: canvas/context via SDL2 or emscripten
  HTML5, `rgl_present(canvas w,h)`, and the 15 "slots" become plain function calls from the
  decompiled game instead of a DLL table. The slot structs in `hgl_abi.h` are 32-bit-clean already.

## 9. Known gaps

- Slot 7 debug text is queued but not drawn. The FPS overlay needs a font (D3D uses a built-in 8×8 one).
- Software-sprite transparency: we key index 0 unless `flags & 0x400000`. DDGL's mode selection also looks
  at bit 0 of the texture `mask` field (`FUN_10003db0`), and the two blit modes were not decoded. No visible
  difference in the recorded scenes.
- Full-screen mode (`Mode=1`) is a borderless popup, untested beyond Wine's virtual desktop. Nothing has been tested on real Windows.
- The recording covers boot, attract, title and Proving Ground only, not arcade stages.
