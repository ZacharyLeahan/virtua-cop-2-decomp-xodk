/* HGL_CAP.DLL - capture proxy for any HGL renderer plug-in (test tool for M2).
 *
 * Appears in the game's Device menu as "Capture"; selected with vcop2.ini Dllname=Capture,
 * Devicename= (empty). It loads the real plug-in named in hgl_cap.ini, forwards all 15 slots, and
 * after the Flip (slot 9) of selected frames grabs the window client area from the screen into
 * <out>\<prefix>_<frame>.bmp. Under the M1 harness's fixed-step replay, frame N is the same game
 * tick for every renderer, so the grabs of HGL_D3D and HGL_GL can be compared directly.
 *
 * hgl_cap.ini [hgl_cap]: target=HGL_D3D.DLL  device=(empty: first device the target enumerates)
 *                        frames=300,600,900 (or 100-2400/100)  out=Z:\dir  prefix=d3d  delay=300 (ms)
 * It also logs the target's device list to hgl_cap.log: that is the Devicename the ini needs.
 */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "capture.h"

#define EXPORT __declspec(dllexport)

typedef int (__stdcall *PFN_hFunc)(void **, const char *);
typedef int (__stdcall *PFN_hGetDLLName)(char *);
typedef int (__stdcall *PFN_Init)(HINSTANCE, HWND, const char **, void *);
typedef int (__stdcall *PFN_Flip)(int);

static void *g_real[15];
static HWND  g_hwnd;
static unsigned g_frame;
static char  g_frames[512], g_out[MAX_PATH], g_prefix[32], g_device[256];
static int   g_delay;
static FILE *g_log;
static char  g_names[0x2104];
static LARGE_INTEGER g_qpf, g_last;

static void lg(const char *fmt, ...)
{
    va_list ap;
    if (!g_log) return;
    va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
}

static int __stdcall w_Init(HINSTANCE i, HWND h, const char **b, void *info)
{
    g_hwnd = h;
    QueryPerformanceFrequency(&g_qpf);
    return ((PFN_Init)g_real[0])(i, h, b, info);
}

static int __stdcall w_Flip(int a)
{
    LARGE_INTEGER t;
    int r = ((PFN_Flip)g_real[9])(a);
    g_frame++;
    QueryPerformanceCounter(&t);
    g_last = t;
    if (g_frames[0] && cap_in_list(g_frames, g_frame)) {
        char p[MAX_PATH];
        Sleep((DWORD)g_delay);   /* let the presenter (wined3d CS thread) catch up; game time is virtual */
        snprintf(p, sizeof p, "%s\\%s_%05u.bmp", g_out, g_prefix, g_frame);
        lg("frame %u -> %s (%s)", g_frame, p, cap_grab_window(g_hwnd, p) ? "FAILED" : "ok");
    }
    return r;
}

EXPORT int __stdcall hFunc(void **slots, const char *device)
{
    char dir[MAX_PATH], ini[MAX_PATH], target[MAX_PATH], *p;
    HMODULE m;
    PFN_hFunc hf;
    PFN_hGetDLLName gn;
    int i, n, r;
    const char *dev;
    (void)device;
    GetModuleFileNameA(NULL, dir, sizeof dir);
    p = strrchr(dir, '\\'); if (p) p[1] = 0;
    snprintf(ini, sizeof ini, "%shgl_cap.ini", dir);
    GetPrivateProfileStringA("hgl_cap", "target", "HGL_D3D.DLL", target, sizeof target, ini);
    GetPrivateProfileStringA("hgl_cap", "device", "", g_device, sizeof g_device, ini);
    GetPrivateProfileStringA("hgl_cap", "frames", "", g_frames, sizeof g_frames, ini);
    GetPrivateProfileStringA("hgl_cap", "out", dir, g_out, sizeof g_out, ini);
    GetPrivateProfileStringA("hgl_cap", "prefix", "cap", g_prefix, sizeof g_prefix, ini);
    g_delay = (int)GetPrivateProfileIntA("hgl_cap", "delay", 300, ini);
    if (!g_log) { char lp[MAX_PATH]; snprintf(lp, sizeof lp, "%shgl_cap.log", dir); g_log = fopen(lp, "w"); }
    m = LoadLibraryA(target);
    if (!m) { lg("cannot load %s", target); return 1; }
    hf = (PFN_hFunc)GetProcAddress(m, "hFunc");
    gn = (PFN_hGetDLLName)GetProcAddress(m, "hGetDLLName");
    if (!hf || !gn) { lg("%s: no hFunc/hGetDLLName", target); return 1; }
    memset(g_names, 0, sizeof g_names);
    gn(g_names);
    n = *(int *)(g_names + 0x100);
    lg("target %s: name \"%s\", %d device(s)", target, g_names, n);
    for (i = 0; i < n && i < 32; i++) lg("  device %d: \"%s\"", i, g_names + 0x104 + 0x100 * i);
    dev = g_device[0] ? g_device : (n > 0 ? g_names + 0x104 : "");
    r = hf(g_real, dev);
    lg("hFunc(\"%s\") = %d; frames \"%s\" -> %s\\%s_*.bmp", dev, r, g_frames, g_out, g_prefix);
    for (i = 0; i < 15; i++) slots[i] = g_real[i];
    slots[0] = (void *)w_Init;
    slots[9] = (void *)w_Flip;
    return r;
}

EXPORT int __stdcall hGetDLLName(char *buf)
{
    lstrcpyA(buf, "Capture");
    *(int *)(buf + 0x100) = 1;
    buf[0x104] = 0;
    return 0;
}
