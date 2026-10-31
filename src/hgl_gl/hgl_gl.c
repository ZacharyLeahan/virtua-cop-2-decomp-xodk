/* HGL_GL.DLL - an OpenGL renderer plug-in for the original PPJ2DD.EXE (Virtua Cop 2 PC).
 *
 * Drop it next to PPJ2DD.EXE and set vcop2.ini [GraphicDevice] Dllname=OpenGL (Devicename= empty), or
 * pick "OpenGL" from the Device menu. Settings: hgl_gl.ini [hgl_gl] next to the EXE (docs/renderer.md).
 *
 * This file is the thin Win32/WGL platform layer: exports, the 15 slot functions, window/context,
 * present, timing and screenshots. The slot semantics live in src/render/render.c and the drawing in
 * src/render/rgl.c, neither of which knows about Windows.
 *
 * The export names must be undecorated ("hFunc", "hGetDLLName": the EXE uses GetProcAddress by
 * name), so the DLL is linked with -Wl,--kill-at. Credit for documenting that pitfall and the slot
 * map: NeuralF/Rea-Virtua-Cop-2-VR, src/hgl_view.c (MIT), see NOTICE.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../render/render.h"
#include "../render/rgl.h"
#include "capture.h"

#define EXPORT __declspec(dllexport)

/* ---------------------------------------------------------------- config + log */
typedef struct Cfg {
    int  render_w, render_h;     /* internal resolution; 0 = follow the window */
    int  window_w, window_h;     /* windowed-mode client size */
    int  msaa, filter3d, filter2d, present_filter, keep_aspect, vsync;
    int  stats;                  /* log timing every N frames (0 = off) */
    int  timing_csv;             /* write hgl_gl_timing.csv (one line per frame) */
    int  finish;                 /* glFinish before taking the draw time (measures GPU time) */
    char dump_frames[512];       /* frames to save from the internal framebuffer */
    char grab_frames[512];       /* frames to grab from the screen (window client) */
    char dump_dir[MAX_PATH];
    ROptions r;
} Cfg;

static Cfg   g_cfg;
static char  g_dir[MAX_PATH];    /* directory of the EXE, with trailing backslash */
static FILE *g_log, *g_csv;

static void logf_(const char *fmt, ...)
{
    va_list ap;
    if (!g_log) return;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

static int ini_int(const char *ini, const char *key, int def) { return (int)GetPrivateProfileIntA("hgl_gl", key, def, ini); }
static void ini_str(const char *ini, const char *key, const char *def, char *out, int n) { GetPrivateProfileStringA("hgl_gl", key, def, out, n, ini); }
static float ini_float(const char *ini, const char *key, float def)
{
    char b[64], d[64];
    snprintf(d, sizeof d, "%g", def);
    ini_str(ini, key, d, b, sizeof b);
    return (float)atof(b);
}

static void load_config(void)
{
    char ini[MAX_PATH], s[64];
    char *p;
    GetModuleFileNameA(NULL, g_dir, sizeof g_dir);
    p = strrchr(g_dir, '\\');
    if (p) p[1] = 0; else g_dir[0] = 0;
    snprintf(ini, sizeof ini, "%shgl_gl.ini", g_dir);
    memset(&g_cfg, 0, sizeof g_cfg);
    r_default_options(&g_cfg.r);
    g_cfg.render_w = ini_int(ini, "render_width", 1920);
    g_cfg.render_h = ini_int(ini, "render_height", 1440);
    g_cfg.window_w = ini_int(ini, "window_width", 640);
    g_cfg.window_h = ini_int(ini, "window_height", 480);
    g_cfg.msaa = ini_int(ini, "msaa", 0);
    ini_str(ini, "filter", "linear", s, sizeof s);         g_cfg.filter3d = _stricmp(s, "nearest") != 0;
    ini_str(ini, "hud_filter", "nearest", s, sizeof s);    g_cfg.filter2d = _stricmp(s, "nearest") != 0;
    ini_str(ini, "present_filter", "linear", s, sizeof s); g_cfg.present_filter = _stricmp(s, "nearest") != 0;
    ini_str(ini, "aspect", "keep", s, sizeof s);           g_cfg.keep_aspect = _stricmp(s, "stretch") != 0;
    g_cfg.vsync = ini_int(ini, "vsync", 1);
    g_cfg.stats = ini_int(ini, "stats", 300);
    g_cfg.timing_csv = ini_int(ini, "timing_csv", 0);
    g_cfg.finish = ini_int(ini, "finish", 0);
    ini_str(ini, "dump_frames", "", g_cfg.dump_frames, sizeof g_cfg.dump_frames);
    ini_str(ini, "grab_frames", "", g_cfg.grab_frames, sizeof g_cfg.grab_frames);
    ini_str(ini, "dump_dir", g_dir, g_cfg.dump_dir, sizeof g_cfg.dump_dir);
    ini_str(ini, "shading", "d3d", s, sizeof s);           g_cfg.r.shade = _stricmp(s, "additive") == 0 ? R_SHADE_ADDITIVE : R_SHADE_D3D;
    g_cfg.r.uv_inset = ini_float(ini, "uv_inset", g_cfg.r.uv_inset);
    g_cfg.r.pixel_offset = ini_float(ini, "pixel_offset", g_cfg.r.pixel_offset);
    ini_str(ini, "flip3", "h", s, sizeof s);               g_cfg.r.flip3_both = _stricmp(s, "hv") == 0;
    g_cfg.r.perspective = ini_int(ini, "perspective", 1);
    g_cfg.r.hud_offset_x = ini_float(ini, "hud_offset_x", g_cfg.r.hud_offset_x);
    g_cfg.r.hud_offset_y = ini_float(ini, "hud_offset_y", g_cfg.r.hud_offset_y);
    g_cfg.r.hud_snap = ini_int(ini, "hud_snap", 1);
    g_cfg.r.hud_phase = ini_int(ini, "hud_phase", 0);
    g_cfg.r.dilate = ini_int(ini, "dilate", 1);
    g_cfg.r.page_size = ini_int(ini, "page_size", 1024);
    ini_str(ini, "game_viewport", "640x480", s, sizeof s);  /* experimental: let the game project at hi-res */
    if (sscanf(s, "%dx%d", &g_cfg.r.view_w, &g_cfg.r.view_h) != 2) { g_cfg.r.view_w = 640; g_cfg.r.view_h = 480; }

    if (!g_log) {
        char lp[MAX_PATH];
        snprintf(lp, sizeof lp, "%shgl_gl.log", g_dir);
        g_log = fopen(lp, "w");
    }
    logf_("HGL_GL: config %s: render %dx%d window %dx%d msaa %d filter %d/%d vsync %d shading %s uv_inset %.2f",
          ini, g_cfg.render_w, g_cfg.render_h, g_cfg.window_w, g_cfg.window_h, g_cfg.msaa, g_cfg.filter3d,
          g_cfg.filter2d, g_cfg.vsync, g_cfg.r.shade ? "additive" : "d3d", g_cfg.r.uv_inset);
}

/* ---------------------------------------------------------------- WGL */
static HWND  g_hwnd;
static HDC   g_hdc;
static HGLRC g_rc;
static HMODULE g_gl32;
static int   g_fullscreen, g_glok;
static LONG  g_savedStyle;
static RECT  g_savedRect;
static HBITMAP g_bmp[8];
static int   g_nbmp;
static char  g_text[32][256];
static int   g_ntext;

typedef HGLRC (WINAPI *PFN_wglCreateContextAttribsARB)(HDC, HGLRC, const int *);
typedef BOOL (WINAPI *PFN_wglSwapIntervalEXT)(int);
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB  0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

static void *gl_get(const char *name)
{
    void *p = (void *)wglGetProcAddress(name);
    if (!p || p == (void *)1 || p == (void *)2 || p == (void *)3 || p == (void *)-1)
        p = (void *)GetProcAddress(g_gl32, name);
    return p;
}

static int client_size(int *w, int *h)
{
    RECT rc;
    if (!g_hwnd || !GetClientRect(g_hwnd, &rc)) return 0;
    *w = rc.right; *h = rc.bottom;
    return *w > 0 && *h > 0;
}

static int gl_create(void)
{
    PIXELFORMATDESCRIPTOR pfd;
    PFN_wglCreateContextAttribsARB cca;
    PFN_wglSwapIntervalEXT swi;
    HGLRC tmp;
    int pf, cw = 640, ch = 480;
    RglConfig rc;

    g_gl32 = LoadLibraryA("opengl32.dll");
    g_hdc = GetDC(g_hwnd);
    memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cAlphaBits = 8; pfd.iLayerType = PFD_MAIN_PLANE;
    pf = ChoosePixelFormat(g_hdc, &pfd);
    if (!pf || !SetPixelFormat(g_hdc, pf, &pfd)) { logf_("HGL_GL: pixel format failed (%lu)", GetLastError()); return 1; }
    tmp = wglCreateContext(g_hdc);
    if (!tmp || !wglMakeCurrent(g_hdc, tmp)) { logf_("HGL_GL: wglCreateContext failed"); return 1; }
    cca = (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
    if (cca) {
        static const int attr[] = { WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                                    WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0 };
        g_rc = cca(g_hdc, NULL, attr);
    }
    if (g_rc) { wglMakeCurrent(g_hdc, g_rc); wglDeleteContext(tmp); }
    else { logf_("HGL_GL: no 3.3 core context, using the legacy one"); g_rc = tmp; }
    rgl_log = logf_;
    if (rgl_load(gl_get)) { logf_("HGL_GL: GL functions missing"); return 1; }
    swi = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
    if (swi) swi(g_cfg.vsync ? 1 : 0);
    logf_("HGL_GL: vsync %d (%s)", g_cfg.vsync, swi ? "wglSwapIntervalEXT" : "no swap control");
    client_size(&cw, &ch);
    rc.width = g_cfg.render_w > 0 ? g_cfg.render_w : cw;
    rc.height = g_cfg.render_h > 0 ? g_cfg.render_h : ch;
    rc.msaa = g_cfg.msaa; rc.filter3d = g_cfg.filter3d; rc.filter2d = g_cfg.filter2d;
    rc.present_filter = g_cfg.present_filter; rc.keep_aspect = g_cfg.keep_aspect;
    if (rgl_init(&rc)) return 1;
    g_glok = 1;
    return 0;
}

static void gl_destroy(void)
{
    if (g_rc) {
        if (g_glok) rgl_shutdown();
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_rc);
    }
    if (g_hdc) ReleaseDC(g_hwnd, g_hdc);
    g_rc = NULL; g_hdc = NULL; g_glok = 0;
}

/* ---------------------------------------------------------------- timing */
static LARGE_INTEGER g_qpf, g_lastFlip;
static unsigned g_frame;
static double g_sumInt, g_maxInt, g_minInt = 1e9, g_sumBuild, g_sumDraw, g_sumSwap, g_maxSwap;
static unsigned g_nstat;

static double ms_since(LARGE_INTEGER a, LARGE_INTEGER b) { return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)g_qpf.QuadPart; }

/* ---------------------------------------------------------------- slots */
static HglInfo *g_info;
static HglInfo  g_initInfo;

static void paint_bitmap(int n)
{
    HDC dc, mem;
    RECT rc;
    BITMAP bm;
    if (n < 1 || n > g_nbmp || !g_bmp[n - 1]) return;
    dc = GetDC(g_hwnd);
    mem = CreateCompatibleDC(dc);
    SelectObject(mem, g_bmp[n - 1]);
    GetObject(g_bmp[n - 1], sizeof bm, &bm);
    GetClientRect(g_hwnd, &rc);
    SetStretchBltMode(dc, HALFTONE);
    StretchBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
    DeleteDC(mem);
    ReleaseDC(g_hwnd, dc);
}

static void present(void)
{
    int cw, ch;
    if (!g_glok || !client_size(&cw, &ch)) return;
    rgl_present(cw, ch);
    SwapBuffers(g_hdc);
}

/* slot 0 */
static int __stdcall s_Init(HINSTANCE inst, HWND hwnd, const char **bmpNames, HglInfo *info)
{
    (void)inst;
    g_hwnd = hwnd; g_info = info;
    if (info) g_initInfo = *info;
    g_fullscreen = info ? info->fullscreen : 0;
    g_nbmp = 0;
    while (bmpNames && bmpNames[g_nbmp] && g_nbmp < 8) {
        g_bmp[g_nbmp] = (HBITMAP)LoadImageA(NULL, bmpNames[g_nbmp], IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        g_nbmp++;
    }
    logf_("HGL_GL: Init hwnd %p, %d bitmaps, info %dx%dx%d mode %d", (void *)hwnd, g_nbmp,
          info ? info->width : 0, info ? info->height : 0, info ? info->bpp : 0, g_fullscreen);
    if (gl_create()) { logf_("HGL_GL: GL init failed"); gl_destroy(); return 1; }
    QueryPerformanceFrequency(&g_qpf);
    return 0;
}

/* slot 1 */
static int __stdcall s_Shutdown(void)
{
    int i;
    logf_("HGL_GL: Shutdown after %u frames", g_frame);
    gl_destroy();
    r_shutdown();
    for (i = 0; i < g_nbmp; i++) if (g_bmp[i]) DeleteObject(g_bmp[i]);
    g_nbmp = 0;
    if (g_csv) { fclose(g_csv); g_csv = NULL; }
    return 0;
}

/* slot 2: 0 = windowed (client = window_width x window_height), else full screen (borderless) */
static int __stdcall s_SetDisplayMode(int fullscreen)
{
    RECT r;
    if (!g_hwnd) return 1;
    if (fullscreen) {
        if (!g_fullscreen) { g_savedStyle = GetWindowLongA(g_hwnd, GWL_STYLE); GetWindowRect(g_hwnd, &g_savedRect); }
        SetWindowLongA(g_hwnd, GWL_STYLE, (g_savedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE);
        SetWindowPos(g_hwnd, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_FRAMECHANGED);
    } else {
        LONG st = GetWindowLongA(g_hwnd, GWL_STYLE);
        if (g_fullscreen && g_savedStyle) { st = g_savedStyle; SetWindowLongA(g_hwnd, GWL_STYLE, st); }
        r.left = 0; r.top = 0; r.right = g_cfg.window_w; r.bottom = g_cfg.window_h;
        AdjustWindowRectEx(&r, (DWORD)st, GetMenu(g_hwnd) != NULL, (DWORD)GetWindowLongA(g_hwnd, GWL_EXSTYLE));
        SetWindowPos(g_hwnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    g_fullscreen = fullscreen != 0;
    logf_("HGL_GL: SetDisplayMode(%d)", fullscreen);
    return 0;
}

/* slot 3: focus lost/regained; HGL_D3D leaves exclusive mode and paints the bitmap */
static int __stdcall s_Suspend(int n) { paint_bitmap(n); return 0; }

/* slot 4: WM_PAINT. n >= 1 shows bitmap n (opening.bmp, ...), else re-present the last frame */
static int __stdcall s_Paint(int n)
{
    if (n >= 1 && n <= g_nbmp) paint_bitmap(n); else present();
    return 0;
}

/* slot 5: Device > Settings */
static int __stdcall s_ConfigDialog(int x)
{
    char b[512];
    (void)x;
    snprintf(b, sizeof b, "HGL_GL (OpenGL renderer)\n\n%s\n\nInternal resolution %dx%d, MSAA %d, vsync %d.\n"
             "Edit %shgl_gl.ini [hgl_gl] and restart.", g_glok ? rgl_info() : "GL not initialised",
             g_cfg.render_w, g_cfg.render_h, g_cfg.msaa, g_cfg.vsync, g_dir);
    MessageBoxA(g_hwnd, b, "OpenGL settings", MB_OK);
    return 0;
}

/* slot 6: called every tick by Gfx_UpdateViewport. [4],[5] is the viewport the game projects into:
 * by default we keep the game in its native 640x480 space and scale on the GPU (game_viewport). */
static int __stdcall s_GetInfo(HglInfo *info)
{
    info->width = g_initInfo.width; info->height = g_initInfo.height; info->bpp = g_initInfo.bpp;
    info->fullscreen = g_fullscreen;
    info->view_w = g_cfg.r.view_w; info->view_h = g_cfg.r.view_h;
    info->display_bpp = 32;
    info->zero7 = 0; info->one8 = 1;
    info->tex_table = (uint32_t)(uintptr_t)r_tex_table();
    return 0;
}

/* slot 7: debug text lines (FPS), at most 32 per frame */
static int __stdcall s_DrawText(const char *s)
{
    if (lstrlenA(s) > 255 || g_ntext >= 32) return 1;
    lstrcpynA(g_text[g_ntext++], s, 256);
    return 0;
}

/* slot 8: every tick, also when the frame is skipped */
static int __stdcall s_BeginFrame(void)
{
    r_begin_frame();
    g_ntext = 0;
    return 0;
}

/* slot 9: draw everything queued since BeginFrame and present */
static int __stdcall s_Flip(int showText)
{
    LARGE_INTEGER t0, t1, t2, t3;
    const RFrame *f;
    double interval = 0;
    int cw, ch;
    (void)showText;
    if (!g_glok) return 1;
    QueryPerformanceCounter(&t0);
    g_frame++;
    if (g_lastFlip.QuadPart) interval = ms_since(g_lastFlip, t0);
    g_lastFlip = t0;
    f = r_build_frame();
    QueryPerformanceCounter(&t1);
    if (g_cfg.render_w <= 0 && client_size(&cw, &ch)) rgl_resize(cw, ch);
    rgl_draw(f);
    if (g_cfg.finish) rgl_finish();
    QueryPerformanceCounter(&t2);
    if (g_cfg.dump_frames[0] && cap_in_list(g_cfg.dump_frames, g_frame)) {
        uint8_t *px; int w, h; char p[MAX_PATH];
        if (!rgl_read(&px, &w, &h)) {
            snprintf(p, sizeof p, "%s\\gl_hi_%05u.bmp", g_cfg.dump_dir, g_frame);
            cap_write_bmp(p, px, w, h);
            free(px);
            logf_("HGL_GL: frame %u: %d quads (%d poly, %d sprite, %d overlay, %d skipped), %d batches -> %s",
                  g_frame, f->nquads, f->n_poly, f->n_sprite, f->n_overlay, f->n_skipped, f->nbatches, p);
        }
    }
    present();
    QueryPerformanceCounter(&t3);
    if (g_cfg.grab_frames[0] && cap_in_list(g_cfg.grab_frames, g_frame)) {
        char p[MAX_PATH];
        snprintf(p, sizeof p, "%s\\gl_win_%05u.bmp", g_cfg.dump_dir, g_frame);
        Sleep(100);
        cap_grab_window(g_hwnd, p);
    }
    {   /* stats */
        double b = ms_since(t0, t1), d = ms_since(t1, t2), s = ms_since(t2, t3);
        if (g_csv == NULL && g_cfg.timing_csv) {
            char p[MAX_PATH];
            snprintf(p, sizeof p, "%shgl_gl_timing.csv", g_dir);
            g_csv = fopen(p, "w");
            if (g_csv) fprintf(g_csv, "frame,interval_ms,build_ms,draw_ms,present_ms,quads,batches\n");
        }
        if (g_csv) fprintf(g_csv, "%u,%.3f,%.3f,%.3f,%.3f,%d,%d\n", g_frame, interval, b, d, s, f->nquads, f->nbatches);
        if (interval > 0) {
            g_sumInt += interval;
            if (interval > g_maxInt) g_maxInt = interval;
            if (interval < g_minInt) g_minInt = interval;
        }
        g_sumBuild += b; g_sumDraw += d; g_sumSwap += s;
        if (s > g_maxSwap) g_maxSwap = s;
        g_nstat++;
        if (g_cfg.stats > 0 && g_nstat >= (unsigned)g_cfg.stats) {
            logf_("HGL_GL: frames %u: flip interval avg %.2f min %.2f max %.2f ms (%.1f fps); build %.2f draw %.2f present %.2f (max %.2f) ms; %d quads %d batches",
                  g_frame, g_sumInt / g_nstat, g_minInt, g_maxInt, g_sumInt > 0 ? 1000.0 * g_nstat / g_sumInt : 0.0,
                  g_sumBuild / g_nstat, g_sumDraw / g_nstat, g_sumSwap / g_nstat, g_maxSwap, f->nquads, f->nbatches);
            g_sumInt = g_maxInt = g_sumBuild = g_sumDraw = g_sumSwap = g_maxSwap = 0; g_minInt = 1e9; g_nstat = 0;
        }
    }
    return 0;
}

/* slot 10 */
static int __stdcall s_UploadTexture(const uint8_t *pixels, const uint32_t *palette, const HglTexEntry *table,
                                     uint32_t firstId, uint32_t count, uint32_t bank)
{
    int r = r_upload_textures(pixels, palette, table, firstId, count, bank);
    logf_("HGL_GL: upload bank %u ids %u..%u -> %d", bank, firstId, firstId + count - 1, r);
    return r;
}

static int __stdcall s_DrawPoly(const HglPoly *p) { return r_draw_poly(p); }          /* slot 11 */
static int __stdcall s_DrawSprite(const HglSprite *s) { return r_draw_sprite(s); }    /* slot 12 */
static int __stdcall s_SetBackColor(const int32_t *c) { r_set_back_color(c); return 0; } /* slot 13 */
static int __stdcall s_SetLight(const int32_t *c) { r_set_light(c); return 0; }       /* slot 14 */

/* ---------------------------------------------------------------- exports */
EXPORT int __stdcall hFunc(void **slots, const char *device)
{
    load_config();
    logf_("HGL_GL: hFunc(device \"%s\")", device ? device : "");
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

/* name at +0, device count at +0x100, device names at +0x104 + 0x100*i. One device with an empty
 * name, like HGL_DD, so "Dllname=OpenGL" with the "Devicename=" the game already wrote selects us. */
EXPORT int __stdcall hGetDLLName(char *buf)
{
    lstrcpyA(buf, "OpenGL");
    *(int32_t *)(buf + 0x100) = 1;
    buf[0x104] = 0;
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_DETACH && g_log) { fclose(g_log); g_log = NULL; }
    return TRUE;
}
