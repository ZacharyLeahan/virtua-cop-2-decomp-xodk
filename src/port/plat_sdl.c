/* SDL2 platform layer of the portable build: window + GL 3.3 core context, event pump (-> plat_input and the Win32-style message
 * queue), SDL audio device for the DirectSound mixer, ticks, and the built-in HGL plug-in ("HGL_GL.DLL" as the exe sees it).
 * The 15 HGL slot functions are the ones of src/hgl_gl/hgl_gl.c, with WGL/Win32 replaced by SDL. The renderer core is
 * src/render/render.c + rgl.c, unchanged. See docs/port-platform.md. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <SDL2/SDL.h>
#include "plat.h"
void plat_autoplay_step(void);
const char *plat_autoplay_shot_request(uint32_t frame);
int plat_write_png(const char *path, const uint8_t *rgba, int w, int h);
#include "../render/render.h"
#include "../render/rgl.h"
#include "interp.h"   /* m7-interp */
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
int port_replay_active(void);

PlatInput plat_input;

/* ------------------------------------------------------------------ log + time */
void plat_log(const char *fmt, ...)
{
    static int on = -1;
    va_list ap;
    if (on < 0) on = getenv("VC2_PLAT_LOG") != NULL;
    if (!on) return;
    fputs("[plat] ", stderr);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static uint32_t g_t0;
static int g_inited;
/* wasm-replay: VC2_HEADLESS=1 = null HGL backend: no SDL video/audio, no window, no GL; the HGL slot calls only update the renderer core's CPU state
 * (texture table, draw lists), Flip does not build/draw/present. The replay draw hash wraps the slots, so it is unaffected. Works natively and under node. */
static int g_hl = -1;
int plat_headless(void) { if (g_hl < 0) g_hl = getenv("VC2_HEADLESS") != NULL && atoi(getenv("VC2_HEADLESS")) != 0; return g_hl; }
uint32_t plat_ticks_ms(void) { return SDL_GetTicks() - g_t0; }
void plat_sleep_ms(uint32_t ms) { SDL_Delay(ms); }

int plat_init(void)
{
    if (g_inited) return 0;
    if (plat_headless()) { plat_game_dir(); g_t0 = 0; plat_input.active = 1; g_inited = 1; return 0; }   /* wasm-replay */
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
            /* audio may be unavailable (no device): retry video only, the game then runs silent */
            if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) { plat_log("SDL_Init: %s", SDL_GetError()); return 1; }
        }
    }
    plat_game_dir();
    g_t0 = SDL_GetTicks();
    plat_input.active = 1;
    g_inited = 1;
    return 0;
}

/* ------------------------------------------------------------------ window + GL */
static SDL_Window *g_win;
static SDL_GLContext g_ctx;
static int g_glok, g_fullscreen;
static int g_win_w = 640, g_win_h = 480;

void *plat_window_handle(void) { return g_win ? (void *)(uintptr_t)0x5000 : NULL; }
void *plat_sdl_window(void) { return g_win; }

int plat_window_create(int w, int h, const char *title)
{
    if (g_win && plat_headless()) return 0;   /* wasm-replay */
#ifdef __EMSCRIPTEN__
    if (g_win) return 0;   /* web: fixed backing size, see below */
#else
    if (g_win) { SDL_SetWindowSize(g_win, w, h); return 0; }
#endif
    if (plat_init() != 0) return 1;
    if (plat_headless()) { g_win = (SDL_Window *)(uintptr_t)0x5000; g_win_w = w; g_win_h = h; return 0; }   /* wasm-replay: fake window, no SDL */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
#ifdef __EMSCRIPTEN__
    /* web: fixed backing store (VC2_WEB_SCALE x 640x480, default 2), NOT resizable: SDL's resizable canvas follows the CSS size, so fullscreen on a
     * big/HiDPI screen rendered at the full screen resolution (slow, laggy cursor). The page's CSS scales the canvas; the gun position comes from the page. */
    { int k = 2; const char *e = getenv("VC2_WEB_SCALE"); if (e && *e) k = atoi(e); if (k < 1) k = 1; if (k > 4) k = 4; w = 640 * k; h = 480 * k; }
    g_win = SDL_CreateWindow(title ? title : "", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
#else
    g_win = SDL_CreateWindow(title ? title : "", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
#endif
    if (!g_win) { plat_log("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    g_win_w = w; g_win_h = h;
    return 0;
}
void plat_window_destroy(void)
{
    plat_gl_destroy();
    if (g_win && plat_headless()) { g_win = NULL; return; }   /* wasm-replay */
    if (g_win) { SDL_DestroyWindow(g_win); g_win = NULL; }
}
void plat_set_title(const char *t) { if (g_win && !plat_headless()) SDL_SetWindowTitle(g_win, t ? t : ""); }
void plat_show(int visible) { if (g_win && !plat_headless()) { if (visible) SDL_ShowWindow(g_win); else SDL_HideWindow(g_win); } }

int plat_client_size(int *w, int *h)
{
    if (!g_win) return 0;
    if (plat_headless()) { *w = g_win_w; *h = g_win_h; return 1; }   /* wasm-replay */
    if (g_glok) SDL_GL_GetDrawableSize(g_win, w, h); else SDL_GetWindowSize(g_win, w, h);
    return *w > 0 && *h > 0;
}

/* ------------------------------------------------------------------ HGL config (hgl_gl.ini [hgl_gl] next to the exe, same keys as the Windows plug-in) */
typedef struct {
    int  render_w, render_h, window_w, window_h, msaa, filter3d, filter2d, present_filter, keep_aspect, vsync;
    char dump_frames[128];
    ROptions r;
} Cfg;
static Cfg g_cfg;

static int ini_int(const char *key, int def) { return (int)GetPrivateProfileIntA("hgl_gl", key, def, "hgl_gl.ini"); }
static void ini_str(const char *key, const char *def, char *out, int n) { GetPrivateProfileStringA("hgl_gl", key, def, out, (DWORD)n, "hgl_gl.ini"); }
static float ini_float(const char *key, float def)
{
    char b[64], d[64];
    snprintf(d, sizeof d, "%g", def);
    ini_str(key, d, b, sizeof b);
    return (float)atof(b);
}
static int env_int(const char *name, int def) { const char *e = getenv(name); return e && *e ? atoi(e) : def; }

static void load_config(void)
{
    char s[64];
    memset(&g_cfg, 0, sizeof g_cfg);
    r_default_options(&g_cfg.r);
    g_cfg.render_w = ini_int("render_width", 0);          /* 0 = follow the window */
    g_cfg.render_h = ini_int("render_height", 0);
    g_cfg.window_w = ini_int("window_width", 640);
    g_cfg.window_h = ini_int("window_height", 480);
    g_cfg.msaa = ini_int("msaa", 0);
    ini_str("filter", "linear", s, sizeof s);         g_cfg.filter3d = strcasecmp(s, "nearest") != 0;
    ini_str("hud_filter", "nearest", s, sizeof s);    g_cfg.filter2d = strcasecmp(s, "nearest") != 0;
    ini_str("present_filter", "linear", s, sizeof s); g_cfg.present_filter = strcasecmp(s, "nearest") != 0;
    ini_str("aspect", "keep", s, sizeof s);           g_cfg.keep_aspect = strcasecmp(s, "stretch") != 0;
    g_cfg.vsync = ini_int("vsync", 1);
    ini_str("shading", "d3d", s, sizeof s);           g_cfg.r.shade = strcasecmp(s, "additive") == 0 ? R_SHADE_ADDITIVE : R_SHADE_D3D;
    g_cfg.r.uv_inset = ini_float("uv_inset", g_cfg.r.uv_inset);
    g_cfg.r.pixel_offset = ini_float("pixel_offset", g_cfg.r.pixel_offset);
    ini_str("flip3", "h", s, sizeof s);               g_cfg.r.flip3_both = strcasecmp(s, "hv") == 0;
    g_cfg.r.perspective = ini_int("perspective", 1);
    g_cfg.r.hud_offset_x = ini_float("hud_offset_x", g_cfg.r.hud_offset_x);
    g_cfg.r.hud_offset_y = ini_float("hud_offset_y", g_cfg.r.hud_offset_y);
    g_cfg.r.hud_snap = ini_int("hud_snap", 1);
    g_cfg.r.hud_phase = ini_int("hud_phase", 0);
    g_cfg.r.dilate = ini_int("dilate", 1);
    g_cfg.r.page_size = ini_int("page_size", 1024);
    ini_str("game_viewport", "640x480", s, sizeof s);
    if (sscanf(s, "%dx%d", &g_cfg.r.view_w, &g_cfg.r.view_h) != 2) { g_cfg.r.view_w = 640; g_cfg.r.view_h = 480; }
    /* environment overrides (headless runs, tests) */
    g_cfg.window_w = env_int("VC2_WINDOW_W", g_cfg.window_w);
    g_cfg.window_h = env_int("VC2_WINDOW_H", g_cfg.window_h);
    g_cfg.render_w = env_int("VC2_RENDER_W", g_cfg.render_w);
    g_cfg.render_h = env_int("VC2_RENDER_H", g_cfg.render_h);
    g_cfg.vsync = env_int("VC2_VSYNC", g_cfg.vsync);
    {
        const char *e = getenv("VC2_DUMP_FRAME");
        snprintf(g_cfg.dump_frames, sizeof g_cfg.dump_frames, "%s", e ? e : "");
    }
}

int plat_gl_create(void)
{
    RglConfig rc;
    int cw = 640, ch = 480;
    if (!g_win) { plat_log("plat_gl_create: no window"); return 1; }
    if (plat_headless()) return 0;   /* wasm-replay: no GL context (g_glok stays 0) */
    if (g_glok) return 0;
    g_ctx = SDL_GL_CreateContext(g_win);
    if (!g_ctx) { plat_log("SDL_GL_CreateContext: %s", SDL_GetError()); return 1; }
    SDL_GL_MakeCurrent(g_win, g_ctx);
    rgl_log = (void (*)(const char *, ...))plat_log;
    if (rgl_load((RglGetProc)SDL_GL_GetProcAddress)) { plat_log("GL functions missing"); return 1; }
    SDL_GL_SetSwapInterval(g_cfg.vsync ? 1 : 0);
    g_glok = 1;
    plat_client_size(&cw, &ch);
    rc.width = g_cfg.render_w > 0 ? g_cfg.render_w : cw;
    rc.height = g_cfg.render_h > 0 ? g_cfg.render_h : ch;
    rc.msaa = g_cfg.msaa; rc.filter3d = g_cfg.filter3d; rc.filter2d = g_cfg.filter2d;
    rc.present_filter = g_cfg.present_filter; rc.keep_aspect = g_cfg.keep_aspect;
    if (rgl_init(&rc)) { g_glok = 0; return 1; }
    return 0;
}
void plat_gl_destroy(void)
{
    if (g_glok) { plat_ov_shutdown(); rgl_shutdown(); }
    if (g_ctx) SDL_GL_DeleteContext(g_ctx);
    g_ctx = NULL; g_glok = 0;
}

/* screenshot requested by the HGL Flip: written from the window's back buffer after the overlay, i.e. what the user sees */
static char g_shot_path[512];

static int g_splash_active;                          /* the PAUSE bitmap is up (window deactivated) */

static void shot_flush(int cw, int ch)
{
    uint8_t *px;
    if (!g_shot_path[0]) return;
    if (!plat_ov_read_back(&px, cw, ch)) {
        if (plat_write_png(g_shot_path, px, cw, ch)) plat_log("cannot write %s", g_shot_path); else plat_log("shot %s (%dx%d)", g_shot_path, cw, ch);
        free(px);
    }
    g_shot_path[0] = 0;
}

#ifdef __EMSCRIPTEN__
/* web Modern HUD: hand the page what the classic HUD showed in this picture (interp.c hud_collect) plus the players' numbers, read from
 * the game's records; the page draws its own HUD over the canvas (wasm_shell.html vc2hud). [40 + 8 * player]: state, lives, score,
 * ammo, last award; [56] credits; [60] flip number. Read-only. */
static void hud_to_page(void)
{
    static int32_t h[64];
    const int32_t *src = interp_hud();
    int i;
    if (!src) return;
    memcpy(h, src, sizeof h);
    for (i = 0; i < 2; i++) {
        const uint8_t *p = (const uint8_t *)(uintptr_t)(0x4cf1c0 + 0x44 * i);
        const uint8_t *port = *(const uint8_t *const *)(p + 0xc);
        int32_t *o = h + 40 + 8 * i;
        o[0] = p[1]; o[1] = (int8_t)p[2]; o[2] = (int32_t)*(const uint32_t *)(p + 0x10);
        o[3] = port ? *(const int16_t *)(port + 0x28) : 0; o[4] = (int32_t)*(const uint32_t *)(p + 0x2c);
    }
    { const uint8_t *c = *(const uint8_t *const *)0x4cf164; h[56] = c ? c[0xd] : 0; }
    h[60] = (int32_t)plat_frame_count();
    EM_ASM({ if (Module.vc2hud) Module.vc2hud(HEAP32.subarray($0 >> 2, ($0 >> 2) + 64)); }, h);
}
#endif

void plat_present(void)
{
    int cw, ch;
    if (!g_glok || !plat_client_size(&cw, &ch)) return;
    g_splash_active = 0;
    rgl_present(cw, ch);
#ifdef __EMSCRIPTEN__
    hud_to_page();
#endif
    plat_ov_text_draw(cw, ch);                      /* slot 7 debug text (FPS), when queued */
    shot_flush(cw, ch);
    SDL_GL_SwapWindow(g_win);
}

/* splash bitmap (0 = PAUSE, 1 = PLEASE WAIT) over the whole window */
static void splash_show(int which)
{
    int cw, ch;
    if (!g_glok || !plat_client_size(&cw, &ch)) return;
    if (!plat_ov_splash(which, cw, ch)) return;
    g_splash_active = which == 0;
    shot_flush(cw, ch);
    SDL_GL_SwapWindow(g_win);
}

/* ------------------------------------------------------------------ audio */
extern void dsound_mix(int16_t *out, int frames);
static SDL_AudioDeviceID g_adev;
static uint64_t g_mixed;

static void SDLCALL audio_cb(void *user, Uint8 *stream, int len)
{
    (void)user;
    dsound_mix((int16_t *)stream, len / 4);
    g_mixed += (uint64_t)(len / 4);
}
void plat_audio_lock(void) { if (g_adev) SDL_LockAudioDevice(g_adev); }
void plat_audio_unlock(void) { if (g_adev) SDL_UnlockAudioDevice(g_adev); }
uint64_t plat_audio_frames_mixed(void) { return g_mixed; }

int plat_audio_open(void)
{
    SDL_AudioSpec want, have;
    if (g_adev) return 0;
    if (plat_headless()) return 1;   /* wasm-replay */
    if (plat_init() != 0) return 1;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { plat_log("audio: %s", SDL_GetError()); return 1; }
    SDL_zero(want);
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = audio_cb;
    g_adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_adev) { plat_log("SDL_OpenAudioDevice: %s", SDL_GetError()); return 1; }
    SDL_PauseAudioDevice(g_adev, 0);
    plat_log("audio device open: %s", SDL_GetCurrentAudioDriver());
    return 0;
}
void plat_audio_close(void)
{
    if (g_adev) { SDL_CloseAudioDevice(g_adev); g_adev = 0; }
}

/* ------------------------------------------------------------------ input */
/* Absolute mouse (default): the gun crosshair follows the OS cursor position (and so the OS pointer speed). The game only reads relative
 * DInput deltas, so Cursor_UpdateMouse (input_decode.c, VC2_PORT) places the player-1 cursor from plat_abs_mouse() instead.
 * VC2_RELMOUSE=1 restores the original relative mouse (captured, game-side sensitivity). Never in replay/headless runs. */
int port_replay_active(void) __attribute__((weak));   /* core_replay.c; absent in plat_test */
int plat_abs_mouse(int *gx, int *gy)
{
    static int mode = -1;
    if (mode < 0) { const char *e = getenv("VC2_RELMOUSE"); mode = !(e && *e && *e != '0'); }
    if (!mode || !g_win || plat_headless() || (port_replay_active && port_replay_active())) return 0;
    *gx = plat_input.mouse_x; *gy = plat_input.mouse_y;
    return 1;
}

void plat_mouse_capture(int on)
{
    int gx, gy;
    if (!g_win || plat_headless()) return;
#ifdef __EMSCRIPTEN__
    if (plat_abs_mouse(&gx, &gy)) return;   /* web: the page owns the canvas cursor (hardware crosshair or none) */
#endif
    if (plat_abs_mouse(&gx, &gy)) { SDL_ShowCursor(on ? SDL_DISABLE : SDL_ENABLE); return; }
    SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE);   /* may fail on some headless servers: ignore */
}

/* SDL scancode -> DirectInput DIK_* (AT set 1 scancodes) */
static int sdl_to_dik(SDL_Scancode sc)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        static const uint8_t az[26] = { 30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50, 49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44 };
        return az[sc - SDL_SCANCODE_A];
    }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return 2 + (sc - SDL_SCANCODE_1);
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10) return 59 + (sc - SDL_SCANCODE_F1);
    switch (sc) {
    case SDL_SCANCODE_0: return 11;  case SDL_SCANCODE_ESCAPE: return 1;  case SDL_SCANCODE_MINUS: return 12;  case SDL_SCANCODE_EQUALS: return 13;
    case SDL_SCANCODE_BACKSPACE: return 14; case SDL_SCANCODE_TAB: return 15; case SDL_SCANCODE_LEFTBRACKET: return 26; case SDL_SCANCODE_RIGHTBRACKET: return 27;
    case SDL_SCANCODE_RETURN: return 28; case SDL_SCANCODE_LCTRL: return 29; case SDL_SCANCODE_SEMICOLON: return 39; case SDL_SCANCODE_APOSTROPHE: return 40;
    case SDL_SCANCODE_GRAVE: return 41; case SDL_SCANCODE_LSHIFT: return 42; case SDL_SCANCODE_BACKSLASH: return 43; case SDL_SCANCODE_COMMA: return 51;
    case SDL_SCANCODE_PERIOD: return 52; case SDL_SCANCODE_SLASH: return 53; case SDL_SCANCODE_RSHIFT: return 54; case SDL_SCANCODE_KP_MULTIPLY: return 55;
    case SDL_SCANCODE_LALT: return 56; case SDL_SCANCODE_SPACE: return 57; case SDL_SCANCODE_CAPSLOCK: return 58; case SDL_SCANCODE_NUMLOCKCLEAR: return 69;
    case SDL_SCANCODE_SCROLLLOCK: return 70; case SDL_SCANCODE_KP_7: return 71; case SDL_SCANCODE_KP_8: return 72; case SDL_SCANCODE_KP_9: return 73;
    case SDL_SCANCODE_KP_MINUS: return 74; case SDL_SCANCODE_KP_4: return 75; case SDL_SCANCODE_KP_5: return 76; case SDL_SCANCODE_KP_6: return 77;
    case SDL_SCANCODE_KP_PLUS: return 78; case SDL_SCANCODE_KP_1: return 79; case SDL_SCANCODE_KP_2: return 80; case SDL_SCANCODE_KP_3: return 81;
    case SDL_SCANCODE_KP_0: return 82; case SDL_SCANCODE_KP_PERIOD: return 83; case SDL_SCANCODE_F11: return 87; case SDL_SCANCODE_F12: return 88;
    case SDL_SCANCODE_KP_ENTER: return 156; case SDL_SCANCODE_RCTRL: return 157; case SDL_SCANCODE_KP_DIVIDE: return 181; case SDL_SCANCODE_RALT: return 184;
    case SDL_SCANCODE_HOME: return 199; case SDL_SCANCODE_UP: return 200; case SDL_SCANCODE_PAGEUP: return 201; case SDL_SCANCODE_LEFT: return 203;
    case SDL_SCANCODE_RIGHT: return 205; case SDL_SCANCODE_END: return 207; case SDL_SCANCODE_DOWN: return 208; case SDL_SCANCODE_PAGEDOWN: return 209;
    case SDL_SCANCODE_INSERT: return 210; case SDL_SCANCODE_DELETE: return 211;
    default: return 0;
    }
}

/* window pixel -> 640x480 game coordinates (letterboxed 4:3 inside the drawable) */
static void to_game(int x, int y, int *gx, int *gy)
{
    int w = 640, h = 480;
    float sc, ox, oy;
    plat_client_size(&w, &h);
    SDL_GetWindowSize(g_win, &w, &h);
    if (w <= 0 || h <= 0) { *gx = *gy = 0; return; }
    sc = (float)w / 640.f;
    if (480.f * sc > (float)h) sc = (float)h / 480.f;
    ox = ((float)w - 640.f * sc) * 0.5f; oy = ((float)h - 480.f * sc) * 0.5f;
    *gx = (int)(((float)x - ox) / sc); *gy = (int)(((float)y - oy) / sc);
    if (*gx < 0) *gx = 0; if (*gx > 639) *gx = 639;
    if (*gy < 0) *gy = 0; if (*gy > 479) *gy = 479;
}

extern void music_pump(void);
extern void plat_ov_set_bmps(const char **names);
extern int  plat_ov_splash(int which, int ww, int wh);
extern void plat_ov_text_add(const char *s);
extern void plat_ov_text_draw(int ww, int wh);
extern int  plat_ov_read_back(uint8_t **rgba, int ww, int wh);
extern void plat_ov_shutdown(void);
extern int  plat_write_png(const char *path, const uint8_t *rgba, int w, int h);
extern void music_report(void);
int plat_pump(void)
{
    SDL_Event e;
    if (!g_inited) return plat_input.quit;
    if (plat_headless()) return plat_input.quit;   /* wasm-replay */
    plat_autoplay_step();
    music_pump();
    if (g_splash_active) {                          /* no frames are flipped while the PAUSE bitmap is up: serve scripted screenshots here */
        const char *sh = plat_autoplay_shot_request(plat_frame_count());
        if (sh) { snprintf(g_shot_path, sizeof g_shot_path, "%s", sh); splash_show(0); }
    }
    {
        static int fps_done;
        if (!fps_done) { fps_done = 1; if (getenv("VC2_SHOWFPS")) plat_post_message(0x0111 /* WM_COMMAND */, 0x9c52 /* toggle FPS */, 0); }
    }
    SDL_PumpEvents();
#ifdef __EMSCRIPTEN__
    /* web: the page tracks the pointer over the canvas in 640x480 game units (Module.vc2mx/vc2my, from getBoundingClientRect), independent of
     * SDL's canvas/CSS scaling. Used instead of the SDL motion coordinates below. */
    { int jx = EM_ASM_INT({ return (Module.vc2mx === undefined) ? -1 : Module.vc2mx; }), jy = EM_ASM_INT({ return (Module.vc2my === undefined) ? -1 : Module.vc2my; });
      if (jx >= 0 && jy >= 0) { plat_input.mouse_x = jx; plat_input.mouse_y = jy; } }
#endif
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: plat_request_close(); break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_CLOSE) plat_request_close();
            else if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) { plat_input.active = 1; plat_post_message(WM_ACTIVATE, 1, 0); plat_post_message(WM_ACTIVATEAPP, 1, 0); }
            else if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { plat_input.active = 0; memset(plat_input.keys, 0, sizeof plat_input.keys); plat_post_message(WM_ACTIVATE, 0, 0); plat_post_message(WM_ACTIVATEAPP, 0, 0); }
            else if (e.window.event == SDL_WINDOWEVENT_EXPOSED) plat_post_message(WM_PAINT, 0, 0);
            break;
        case SDL_KEYDOWN: case SDL_KEYUP: {
            int dik = sdl_to_dik(e.key.keysym.scancode), down = e.type == SDL_KEYDOWN;
            if (dik) plat_input.keys[dik] = down ? 0x80 : 0;
            if (down && !e.key.repeat && e.key.keysym.sym == SDLK_F3) plat_post_message(0x0111 /* WM_COMMAND */, 0x9c52 /* toggle FPS text */, 0);
            if (down && !e.key.repeat && e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))
                plat_post_message(0x0104 /* WM_SYSKEYDOWN */, 0x0d, 1 << 29);     /* Alt+Enter: MainWndProc toggles the display mode */
            break;
        }
        case SDL_MOUSEMOTION:
            plat_input.mouse_dx += e.motion.xrel; plat_input.mouse_dy += e.motion.yrel;
#ifndef __EMSCRIPTEN__
            to_game(e.motion.x, e.motion.y, &plat_input.mouse_x, &plat_input.mouse_y);
#endif
            break;
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            int down = e.type == SDL_MOUSEBUTTONDOWN, b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : e.button.button == SDL_BUTTON_MIDDLE ? 2 : 3;
            plat_input.buttons[b] = down ? 0x80 : 0;
            if (b == 0) plat_post_message(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, 0, 0);
            break;
        }
        case SDL_MOUSEWHEEL: plat_input.mouse_dz += e.wheel.y * 120; break;
        default: break;
        }
    }
    return plat_input.quit;
}

void plat_shutdown(void)
{
    music_report();
    plat_audio_close();
    plat_window_destroy();
    if (g_inited) { if (!plat_headless()) SDL_Quit(); g_inited = 0; }
}

/* ================================================================== HGL slots (built-in plug-in) */
static HglInfo *g_info;
static HglInfo  g_initInfo;
static unsigned g_frame;
static double g_prof[3];     /* SDL perf-counter ticks: r_build_frame+resize, rgl_draw, present(swap) */
uint32_t plat_frame_count(void) { return g_frame; }
void plat_prof_report(uint32_t frames)
{
    double k = 1000.0 / (double)SDL_GetPerformanceFrequency() / (frames ? frames : 1);
    fprintf(stderr, "port-prof: Flip split per frame: r_build_frame %.2f ms, rgl_draw %.2f ms, present+swap %.2f ms\n", g_prof[0] * k, g_prof[1] * k, g_prof[2] * k);
    memset(g_prof, 0, sizeof g_prof);
}
#define HG_LOG(...) plat_log("HGL_GL: " __VA_ARGS__)

static int PSTD s_Init(void *inst, void *hwnd, const char **bmpNames, HglInfo *info)
{
    (void)inst; (void)hwnd;
    g_info = info;
    if (info) g_initInfo = *info;
    g_fullscreen = info ? info->fullscreen : 0;      /* logical mode the game sees via GetInfo (hashed game state); the window itself opens windowed, see s_SetDisplayMode */
    if (!g_win && plat_window_create(g_cfg.window_w, g_cfg.window_h, "Virtua Cop 2") != 0) return 1;
    if (!plat_headless() && plat_gl_create()) { HG_LOG("GL init failed"); plat_gl_destroy(); return 1; }
    if (plat_headless()) return 0;   /* wasm-replay: GL-less */
    HG_LOG("Init %s", rgl_info());
    plat_ov_set_bmps(bmpNames);
    splash_show(1);                   /* PLEASE WAIT while the game loads */
    return 0;
}
static int PSTD s_Shutdown(void)
{
    HG_LOG("Shutdown after %u frames", g_frame);
    plat_gl_destroy();
    r_shutdown();
    return 0;
}
/* The initial call (before the first Flip) carries the ini's mode: the game keeps seeing that value through GetInfo, but the window opens windowed
 * (640x480, resizable) unless VC2_FULLSCREEN=1. Later calls come from Alt+Enter: they toggle the real window state and the logical mode follows it. */
static int g_real_fs;
static int PSTD s_SetDisplayMode(int fullscreen)
{
    if (!g_win) return 1;
    if (plat_headless()) { if (g_frame == 0) g_fullscreen = fullscreen != 0; return 0; }   /* wasm-replay */
    if (g_frame == 0) { g_fullscreen = fullscreen != 0; g_real_fs = env_int("VC2_FULLSCREEN", 0) != 0; }
    else { g_real_fs = !g_real_fs; g_fullscreen = g_real_fs; }
#ifdef __EMSCRIPTEN__
    (void)0;   /* web: the page owns fullscreen (F11 / button); the canvas keeps its fixed backing size */
#else
    if (g_real_fs) SDL_SetWindowFullscreen(g_win, SDL_WINDOW_FULLSCREEN_DESKTOP);
    else { SDL_SetWindowFullscreen(g_win, 0); SDL_SetWindowSize(g_win, g_cfg.window_w, g_cfg.window_h); }
#endif
    return 0;
}
/* Suspend(1) (window deactivated) and Paint(1) show opening.bmp ("PAUSE..."); Paint(0) repaints the last frame. */
static int PSTD s_Suspend(int n) { if (n) splash_show(0); return 0; }
static int PSTD s_Paint(int n) { if (n) splash_show(0); else if (g_frame) plat_present(); return 0; }
static int PSTD s_ConfigDialog(int x) { (void)x; return 0; }
static int PSTD s_GetInfo(HglInfo *info)
{
    info->width = g_initInfo.width; info->height = g_initInfo.height; info->bpp = g_initInfo.bpp;
    info->fullscreen = g_fullscreen;
    info->view_w = g_cfg.r.view_w; info->view_h = g_cfg.r.view_h;
    info->display_bpp = 32;
    info->zero7 = 0; info->one8 = 1;
    info->tex_table = (uint32_t)(uintptr_t)r_tex_table();
    return 0;
}
static int PSTD s_DrawText(const char *s) { plat_ov_text_add(s); return 0; }      /* debug text (FPS): drawn by plat_present */
static int PSTD s_BeginFrame(void) { r_begin_frame(); return 0; }
/* ---- m7-interp: presentation at the display rate between two ticks ---- */
#define INTERP_TICK_MS 33.0     /* the game's tick (0x21 ms, core_main.c) */
static uint64_t g_flip_pc;      /* perf counter at the newest tick's Flip */
static int g_ip_live;           /* a blended frame exists for the current tick */
static double g_ip_acc[4];      /* blend, rgl_draw, present, frames (VC2_PORT_PROF / VC2_INTERP_STATS) */
static int plat_interp_live(void)
{
    static int rp = -1;   /* VC2_INTERP_REPLAY=1: also during replay (debugging the blend on recorded runs; drawing only, game state and hashes untouched) */
    int m = interp_on();
    if (rp < 0) rp = env_int("VC2_INTERP_REPLAY", 0);
    return !plat_headless() && g_glok && (m == 1 || m == 3) && (rp || !port_replay_active());
}
/* live gun sight: the player-1 sight quads are drawn where the game put them this tick (r_sight_xy: cursor units, misc_b38.c re_Cursor_Place); move
 * them to where the pointer is NOW, with the same mapping the cursor uses (input_decode.c port_pointer_cell; Saturn units, 640/352 px across, 2 down).
 * Display only: shots still use the tick's position. */
void port_pointer_cell(int gx, int gy, int *ux, int *uy);
static int live_pointer(int *gx, int *gy)
{
#ifdef __EMSCRIPTEN__
    *gx = EM_ASM_INT({ return (Module.vc2mx === undefined) ? -1 : Module.vc2mx; }); *gy = EM_ASM_INT({ return (Module.vc2my === undefined) ? -1 : Module.vc2my; });
    return *gx >= 0 && *gy >= 0;
#else
    int x, y; SDL_GetMouseState(&x, &y); to_game(x, y, gx, gy); return 1;
#endif
}
static void sight_offset(void)
{
    float dx = 0, dy = 0;
    int gx, gy, ax, ay;
    if (plat_abs_mouse(&ax, &ay) && live_pointer(&gx, &gy)) {   /* (no tagged quads in the frame when the sight is not drawn: the offset is unused) */
        int ux, uy;
        port_pointer_cell(gx, gy, &ux, &uy);
        dx = (float)(ux - r_sight_xy[0]); dy = (float)(uy - r_sight_xy[1]);   /* Saturn units: interp_blend scales them to the frame */
    }
    interp_set_cursor_offset(dx, dy);
}
static double pc_ms(uint64_t a, uint64_t b) { return (double)(b - a) * 1000.0 / (double)SDL_GetPerformanceFrequency(); }
/* draw + present the picture `alpha` of the way from the previous tick's frame to the newest */
static void interp_draw(float alpha)
{
    uint64_t t0 = SDL_GetPerformanceCounter(), t1, t2, t3;
    const RFrame *b;
    int cw, ch;
    sight_offset();
    b = interp_blend(alpha);
    if (!b) return;
    t1 = SDL_GetPerformanceCounter();
    if (g_cfg.render_w <= 0 && plat_client_size(&cw, &ch)) rgl_resize(cw, ch);
    rgl_draw(b);
    t2 = SDL_GetPerformanceCounter();
    plat_present();
    t3 = SDL_GetPerformanceCounter();
    g_ip_acc[0] += pc_ms(t0, t1); g_ip_acc[1] += pc_ms(t1, t2); g_ip_acc[2] += pc_ms(t2, t3); g_ip_acc[3] += 1;
}
int plat_interp_active(void) { return plat_interp_live() && g_ip_live; }
/* one more frame for the current tick (wasm: called from every requestAnimationFrame that does not run a tick); 0 = nothing drawn */
int plat_interp_frame(void)
{
    double a;
    if (!plat_interp_active()) return 0;
    a = pc_ms(g_flip_pc, SDL_GetPerformanceCounter()) / INTERP_TICK_MS;
    interp_draw((float)a);
    return 1;
}
/* native: instead of sleeping until the next tick is due, keep presenting (vsync paces; without vsync a sleep caps the rate at the display's) */
static double g_ip_minframe = -1;
void plat_interp_wait(uint32_t until_ms)
{
    if (!plat_interp_active()) { uint32_t n = plat_ticks_ms(); if (n < until_ms) plat_sleep_ms(until_ms - n); return; }
    if (g_ip_minframe < 0) {
        SDL_DisplayMode dm; double hz = env_int("VC2_INTERP_HZ", 0);
        if (hz <= 0) hz = (g_win && SDL_GetWindowDisplayMode(g_win, &dm) == 0 && dm.refresh_rate > 0) ? dm.refresh_rate : 60;
        g_ip_minframe = 1000.0 / hz;
        HG_LOG("interp: presenting at <= %.0f Hz (vsync %d)", hz, g_cfg.vsync);
    }
    while (plat_ticks_ms() < until_ms) {
        uint64_t t0 = SDL_GetPerformanceCounter();
        double el;
        interp_draw((float)(pc_ms(g_flip_pc, t0) / INTERP_TICK_MS));
        el = pc_ms(t0, SDL_GetPerformanceCounter());
        if (el < g_ip_minframe - 0.5) {     /* the swap did not block (no vsync): cap the rate */
            uint32_t ms = (uint32_t)(g_ip_minframe - el);
            uint32_t left = until_ms - plat_ticks_ms();
            if (ms > left) ms = left;
            if (ms) plat_sleep_ms(ms);
        }
    }
}
void plat_interp_enable(int on) { interp_set(on); if (!on) g_ip_live = 0; }   /* 1 smooth, 3 display-rate redraw without blending (web: smooth motion off) */
void plat_interp_report(void)
{
    if (g_ip_acc[3] > 0) fprintf(stderr, "port-prof: interp %.0f blended frames: blend %.3f ms, rgl_draw %.2f ms, present %.2f ms (mean per frame)\n", g_ip_acc[3], g_ip_acc[0] / g_ip_acc[3], g_ip_acc[1] / g_ip_acc[3], g_ip_acc[2] / g_ip_acc[3]);
    memset(g_ip_acc, 0, sizeof g_ip_acc);
}

/* VC2_INTERP_DUMP=<flip>[,<flip>...]: at those Flips write off.ppm (the frame as without interpolation) and a0..a4.ppm (alpha 0, .25, .5, .75, 1) to VC2_INTERP_DUMP_DIR (default .) */
static void ppm_write(const char *name)
{
    uint8_t *px; int w, h;
    if (rgl_read(&px, &w, &h)) return;
    const char *dir = getenv("VC2_INTERP_DUMP_DIR");
    char path[600]; snprintf(path, sizeof path, "%s/%s", dir && *dir ? dir : ".", name);
    FILE *o = fopen(path, "wb");
    if (o) {
        int y, x;
        fprintf(o, "P6\n%d %d\n255\n", w, h);
        for (y = h - 1; y >= 0; y--) for (x = 0; x < w; x++) fwrite(px + ((size_t)y * w + x) * 4, 1, 3, o);
        fclose(o);
    }
    free(px);
}
static void interp_dump(const RFrame *f)
{
    const char *e = getenv("VC2_INTERP_DUMP");
    char name[64]; int i, m, t, r;
    if (!e || !*e) return;
    for (const char *p = e; p && *p; p = strpbrk(p, ",:") ? strpbrk(p, ",:") + 1 : NULL)   /* ',' or ':' (the web page's env list is comma separated) */ if ((unsigned)atoi(p) == g_frame) goto hit;
    return;
hit:
    rgl_draw(f); snprintf(name, sizeof name, "f%u_off.ppm", g_frame); ppm_write(name);
    if (getenv("VC2_DUMP_NOHUD")) { rgl_draw(interp_strip_hud(f)); snprintf(name, sizeof name, "f%u_nohud.ppm", g_frame); ppm_write(name); }
    for (i = 0; i < 5; i++) { rgl_draw(interp_blend(i / 4.0f)); snprintf(name, sizeof name, "f%u_a%d.ppm", g_frame, i); ppm_write(name); }
    interp_stats(&m, &t, &r);
    HG_LOG("interp dump flip %u: %d of %d 3D quads paired (%d rejected by the delta bound)", g_frame, m, t, r);
    (void)r;
}
static int PSTD s_Flip(int showText)
{
    const RFrame *f;
    int cw, ch;
    (void)showText;
    {   /* debug probe (VC2_HUD_PROBE): player records, ports and the stage context at those frames */
        extern int r_probe_on(void);
        if (r_probe_on()) {
            static const struct { const char *n; uintptr_t a; int len; } R[] = { { "P1", 0x4cf1c0, 0x44 }, { "P2", 0x4cf204, 0x44 }, { "port0", 0x52b8f0, 0x50 }, { "port1", 0x52b940, 0x50 } };
            for (int k = 0; k < 4; k++) { fprintf(stderr, "probe f%u %s:", g_frame, R[k].n); for (int i = 0; i < R[k].len; i++) fprintf(stderr, " %02x", ((const uint8_t *)R[k].a)[i]); fprintf(stderr, "\n"); }
            { const uint8_t *c = *(const uint8_t *const *)0x4cf164; fprintf(stderr, "probe f%u ctx:", g_frame); for (int i = 0; i < 0x40; i++) fprintf(stderr, " %02x", c[i]); fprintf(stderr, "\n"); }
        }
    }
    if (plat_headless()) { g_frame++; return 0; }   /* wasm-replay: nothing is built or drawn */
    if (!g_glok) return 1;
    uint64_t t0 = SDL_GetPerformanceCounter(), t1, t2;
    const char *shot;
    g_frame++;
    f = r_build_frame();
    if (g_cfg.render_w <= 0 && plat_client_size(&cw, &ch)) rgl_resize(cw, ch);
    t1 = SDL_GetPerformanceCounter();
    if (interp_on() && !plat_headless()) {   /* m7-interp: remember this tick's frame; the picture shown is the previous tick's (alpha 0), later frames move toward this one */
        static uint64_t last_pc;
        double dt = last_pc ? pc_ms(last_pc, t1) : 1000.0;
        last_pc = t1;
        interp_push(f, dt);
        if (plat_interp_live()) { g_flip_pc = t1; g_ip_live = 1; sight_offset(); rgl_draw(interp_blend(0.f)); }
        else { rgl_draw(interp_blend(0.5f)); rgl_draw(f); }   /* VC2_INTERP=2 (replay/proof): exercise the blend, then draw the real frame as without it */
        interp_dump(f);
    } else rgl_draw(f);
    t2 = SDL_GetPerformanceCounter();
    if ((shot = plat_autoplay_shot_request(g_frame)) != NULL) snprintf(g_shot_path, sizeof g_shot_path, "%s", shot);   /* taken in plat_present */
    if (g_cfg.dump_frames[0] && (unsigned)atoi(g_cfg.dump_frames) == g_frame) {
        uint8_t *px; int w, h;
        if (!rgl_read(&px, &w, &h)) {
            FILE *o = fopen("vc2_frame.ppm", "wb");
            if (o) {
                int y, x;
                fprintf(o, "P6\n%d %d\n255\n", w, h);
                for (y = h - 1; y >= 0; y--) for (x = 0; x < w; x++) fwrite(px + ((size_t)y * w + x) * 4, 1, 3, o);
                fclose(o);
            }
            HG_LOG("frame %u: %d quads (%d poly, %d sprite, %d overlay) -> vc2_frame.ppm", g_frame, f->nquads, f->n_poly, f->n_sprite, f->n_overlay);
            free(px);
        }
    }
    {
        uint64_t t3;
        plat_present();
        t3 = SDL_GetPerformanceCounter();
        g_prof[0] += (double)(t1 - t0); g_prof[1] += (double)(t2 - t1); g_prof[2] += (double)(t3 - t2);
    }
    return 0;
}
static int PSTD s_UploadTexture(const uint8_t *pixels, const uint32_t *palette, const HglTexEntry *table, uint32_t firstId, uint32_t count, uint32_t bank)
{
    return r_upload_textures(pixels, palette, table, firstId, count, bank);
}
static int PSTD s_DrawPoly(const HglPoly *p) { return r_draw_poly(p); }
static int PSTD s_DrawSprite(const HglSprite *s) { return r_draw_sprite(s); }
static int PSTD s_SetBackColor(const int32_t *c) { r_set_back_color(c); return 0; }
static int PSTD s_SetLight(const int32_t *c) { r_set_light(c); return 0; }

/* exports looked up by the exe through GetProcAddress("hFunc") / ("hGetDLLName") */
int PSTD plat_hFunc(void **slots, const char *device)
{
    (void)device;
    plat_init();
    load_config();
    slots[0] = (void *)s_Init;          slots[1] = (void *)s_Shutdown;    slots[2] = (void *)s_SetDisplayMode;
    slots[3] = (void *)s_Suspend;       slots[4] = (void *)s_Paint;       slots[5] = (void *)s_ConfigDialog;
    slots[6] = (void *)s_GetInfo;       slots[7] = (void *)s_DrawText;    slots[8] = (void *)s_BeginFrame;
    slots[9] = (void *)s_Flip;          slots[10] = (void *)s_UploadTexture;
    slots[11] = (void *)s_DrawPoly;     slots[12] = (void *)s_DrawSprite;
    slots[13] = (void *)s_SetBackColor; slots[14] = (void *)s_SetLight;
    r_init(&g_cfg.r);
    g_frame = 0;
    return 0;
}
int PSTD plat_hGetDLLName(char *buf)
{
    strcpy(buf, "OpenGL");
    *(int32_t *)(buf + 0x100) = 1;
    buf[0x104] = 0;
    return 0;
}
