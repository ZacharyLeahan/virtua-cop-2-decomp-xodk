/* USER32 / COMCTL32 / WINMM imports for the portable build: window + message queue on top of SDL (plat_sdl.c), timing, and
 * faithful stubs for menus, dialogs, joystick, MCI and MIDI. Window messages follow the original WinMain/MainWndProc contract:
 * RegisterClassA records the proc, CreateWindowExA sends WM_CREATE synchronously, PeekMessageA pumps SDL and delivers
 * WM_ACTIVATEAPP / WM_PAINT / WM_QUIT, DispatchMessageA calls the proc. */
/* stdcall + sibling-call: gcc turns `return g_proc(a,b,c,d)` into a jmp, so the 16 bytes popped by the 4-arg window proc replace the 4 of the
 * 1-arg DispatchMessageA and the stack drifts by 12 bytes per message (found in the port-wnd proof-of-play run). */
#pragma GCC optimize("no-optimize-sibling-calls")
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"

#define HWND_MAIN ((HWND)(uintptr_t)0x5000)
static WNDPROC g_proc;
static char    g_class[64];

/* ------------------------------------------------------------------ message queue */
#define QN 128
static MSG g_q[QN];
static int g_qh, g_qt;
static int g_quit_sent;

void plat_post_message(UINT msg, WPARAM w, LPARAM l)
{
    MSG *m = &g_q[g_qt];
    if (((g_qt + 1) % QN) == g_qh) return;      /* full: drop */
    m->hwnd = HWND_MAIN; m->message = msg; m->wParam = w; m->lParam = l; m->time = plat_ticks_ms(); m->pt.x = m->pt.y = 0;
    g_qt = (g_qt + 1) % QN;
}

void PSTD PostQuitMessage(int code) { (void)code; plat_input.quit = 1; }

BOOL PSTD PeekMessageA(MSG *m, HWND hwnd, UINT lo, UINT hi, UINT remove)
{
    (void)hwnd; (void)lo; (void)hi;
    plat_pump();
    if (g_qh != g_qt) {
        *m = g_q[g_qh];
        if (remove & PM_REMOVE) g_qh = (g_qh + 1) % QN;
        return TRUE;
    }
    if (plat_input.quit && !g_quit_sent) {
        memset(m, 0, sizeof *m);
        m->message = WM_QUIT;
        if (remove & PM_REMOVE) g_quit_sent = 1;
        return TRUE;
    }
    return FALSE;
}
BOOL PSTD TranslateMessage(const MSG *m) { (void)m; return FALSE; }
int  PSTD TranslateAcceleratorA(HWND w, HACCEL a, MSG *m) { (void)w; (void)a; (void)m; return 0; }
LRESULT PSTD DispatchMessageA(const MSG *m)
{
    if (m->message == WM_QUIT || !g_proc) return 0;
    return g_proc(m->hwnd, m->message, m->wParam, m->lParam);
}
LRESULT PSTD DefWindowProcA(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    (void)h; (void)w; (void)l;
    if (msg == WM_CLOSE) DestroyWindow(h);        /* default WM_CLOSE: destroy -> WM_DESTROY -> PostQuitMessage */
    return 0;
}
LRESULT PSTD SendMessageA(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    if (h == HWND_MAIN && g_proc) return g_proc(h, msg, w, l);
    return 0;                       /* dialog controls: no dialogs are shown */
}
BOOL PSTD PostMessageA(HWND h, UINT msg, WPARAM w, LPARAM l) { (void)h; plat_post_message(msg, w, l); return TRUE; }

/* ------------------------------------------------------------------ window */
ATOM PSTD RegisterClassA(const WNDCLASSA *wc)
{
    g_proc = wc->lpfnWndProc;
    snprintf(g_class, sizeof g_class, "%s", wc->lpszClassName ? wc->lpszClassName : "");
    return 1;
}
HICON   PSTD LoadIconA(HINSTANCE h, LPCSTR n) { (void)h; (void)n; return (HICON)(uintptr_t)0x6001; }
HCURSOR PSTD LoadCursorA(HINSTANCE h, LPCSTR n) { (void)h; (void)n; return (HCURSOR)(uintptr_t)0x6002; }
HACCEL  PSTD LoadAcceleratorsA(HINSTANCE h, LPCSTR n) { (void)h; (void)n; return (HACCEL)(uintptr_t)0x6003; }

int PSTD GetSystemMetrics(int idx)
{
    switch (idx) {
    case 0:  return 1024;                  /* SM_CXSCREEN */
    case 1:  return 768;                   /* SM_CYSCREEN */
    default: return 0;                     /* frame/caption/menu sizes: the window is exactly the client area */
    }
}

HWND PSTD CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    CREATESTRUCTA cs;
    if (plat_init() != 0) return NULL;
    if (w <= 0 || w > 4096) w = 640;
    if (h <= 0 || h > 4096) h = 480;
    if (plat_window_create(w, h, title ? title : "") != 0) return NULL;
    memset(&cs, 0, sizeof cs);
    cs.lpCreateParams = param; cs.hInstance = inst; cs.hMenu = menu; cs.hwndParent = parent;
    cs.cx = w; cs.cy = h; cs.x = x; cs.y = y; cs.style = (LONG)style; cs.lpszName = title; cs.lpszClass = cls; cs.dwExStyle = ex;
    if (g_proc && g_proc(HWND_MAIN, WM_CREATE, 0, (LPARAM)(intptr_t)&cs) == -1) return NULL;
    return HWND_MAIN;
}
BOOL PSTD DestroyWindow(HWND h)
{
    static int destroyed;
    (void)h;
    if (destroyed) return TRUE;
    destroyed = 1;
    if (g_proc) g_proc(HWND_MAIN, WM_DESTROY, 0, 0);
    plat_window_destroy();
    return TRUE;
}
/* SDL window close / SDL_QUIT: behave like the title-bar close button (WM_CLOSE -> window proc), or quit directly without a window proc */
void plat_request_close(void)
{
    if (g_proc) plat_post_message(WM_CLOSE, 0, 0); else plat_input.quit = 1;
}
BOOL PSTD ShowWindow(HWND h, int cmd) { (void)h; plat_show(cmd != 0); return TRUE; }
BOOL PSTD UpdateWindow(HWND h) { (void)h; return TRUE; }
BOOL PSTD SetWindowTextA(HWND h, LPCSTR t) { (void)h; plat_set_title(t); return TRUE; }
BOOL PSTD SetForegroundWindow(HWND h) { (void)h; return TRUE; }
HWND PSTD SetFocus(HWND h) { return h; }
BOOL PSTD GetClientRect(HWND h, RECT *r)
{
    int w = 640, ht = 480;
    (void)h;
    plat_client_size(&w, &ht);
    r->left = r->top = 0; r->right = w; r->bottom = ht;
    return TRUE;
}
int PSTD ShowCursor(BOOL show)
{
    static int count;
    count += show ? 1 : -1;
    return count;
}
UINT PSTD SetTimer(HWND h, UINT id, UINT ms, void *proc) { (void)h; (void)ms; (void)proc; return id ? id : 1; }
BOOL PSTD KillTimer(HWND h, UINT id) { (void)h; (void)id; return TRUE; }
BOOL PSTD WinHelpA(HWND h, LPCSTR f, UINT c, DWORD d) { (void)h; (void)f; (void)c; (void)d; return TRUE; }

int PSTD MessageBoxA(HWND h, LPCSTR text, LPCSTR cap, UINT type)
{
    (void)h; (void)type;
    fprintf(stderr, "[MessageBox] %s: %s\n", cap ? cap : "", text ? text : "");
    return 1;                       /* IDOK */
}

/* ------------------------------------------------------------------ menus + dialogs: nothing is shown; the settings UI is Win32-only */
HMENU PSTD CreateMenu(void) { return (HMENU)(uintptr_t)0x7001; }
HMENU PSTD GetMenu(HWND h) { (void)h; return (HMENU)(uintptr_t)0x7001; }
BOOL  PSTD DestroyMenu(HMENU m) { (void)m; return TRUE; }
BOOL  PSTD AppendMenuA(HMENU m, UINT f, UINT id, LPCSTR s) { (void)m; (void)f; (void)id; (void)s; return TRUE; }
BOOL  PSTD InsertMenuA(HMENU m, UINT p, UINT f, UINT id, LPCSTR s) { (void)m; (void)p; (void)f; (void)id; (void)s; return TRUE; }
DWORD PSTD CheckMenuItem(HMENU m, UINT id, UINT f) { (void)m; (void)id; (void)f; return 0; }
BOOL  PSTD EnableMenuItem(HMENU m, UINT id, UINT f) { (void)m; (void)id; (void)f; return 0; }
BOOL  PSTD DrawMenuBar(HWND h) { (void)h; return TRUE; }
BOOL  PSTD EnableWindow(HWND h, BOOL e) { (void)h; (void)e; return TRUE; }
HWND  PSTD GetDlgItem(HWND d, int id) { (void)d; return (HWND)(uintptr_t)(0x8000 + id); }
BOOL  PSTD SetDlgItemTextA(HWND d, int id, LPCSTR s) { (void)d; (void)id; (void)s; return TRUE; }
BOOL  PSTD CheckRadioButton(HWND d, int a, int b, int c) { (void)d; (void)a; (void)b; (void)c; return TRUE; }
BOOL  PSTD EndDialog(HWND d, INT_PTR r) { (void)d; (void)r; return TRUE; }
/* A dialog box is never shown: report "cancelled" (0). Callers (Cd_CheckDisc, the settings dialog) are not reached on the normal path. */
INT_PTR PSTD DialogBoxParamA(HINSTANCE i, LPCSTR t, HWND p, DLGPROC proc, LPARAM l)
{
    (void)i; (void)t; (void)p; (void)proc; (void)l;
    plat_log("DialogBoxParamA ignored");
    return 0;
}

/* ------------------------------------------------------------------ WINMM */
DWORD PSTD timeGetTime(void) { return plat_ticks_ms(); }

/* MIDI streaming and MCI CD audio are not implemented: the game treats an error from midiStreamOpen / mciSendCommand as "no music device".
 * TODO(audio): MIDS songs via a software synth, CD tracks via ripped files. */
#define MMSYSERR_NODRIVER 6
#define MCIERR_DEVICE_NOT_INSTALLED 0x113
#define JOYERR_UNPLUGGED 167
#define JOYERR_NODEVICE 165
UINT PSTD midiStreamOpen(void *ph, UINT *pid, DWORD n, DWORD cb, DWORD inst, DWORD fl) { (void)ph; (void)pid; (void)n; (void)cb; (void)inst; (void)fl; return MMSYSERR_NODRIVER; }
UINT PSTD midiStreamClose(void *h) { (void)h; return 0; }
UINT PSTD midiStreamPause(void *h) { (void)h; return 0; }
UINT PSTD midiStreamRestart(void *h) { (void)h; return 0; }
UINT PSTD midiStreamOut(void *h, void *hdr, UINT n) { (void)h; (void)hdr; (void)n; return MMSYSERR_NODRIVER; }
UINT PSTD midiStreamProperty(void *h, uint8_t *p, DWORD f) { (void)h; (void)p; (void)f; return MMSYSERR_NODRIVER; }
UINT PSTD midiOutPrepareHeader(void *h, void *hdr, UINT n) { (void)h; (void)hdr; (void)n; return MMSYSERR_NODRIVER; }
UINT PSTD midiOutUnprepareHeader(void *h, void *hdr, UINT n) { (void)h; (void)hdr; (void)n; return 0; }
UINT PSTD midiOutReset(void *h) { (void)h; return 0; }
DWORD PSTD mciSendCommandA(UINT dev, UINT msg, DWORD flags, DWORD parm) { (void)dev; (void)msg; (void)flags; (void)parm; return MCIERR_DEVICE_NOT_INSTALLED; }
UINT PSTD joyGetDevCapsA(UINT id, void *caps, UINT n) { (void)id; (void)caps; (void)n; return JOYERR_NODEVICE; }
UINT PSTD joyGetPosEx(UINT id, void *info) { (void)id; (void)info; return JOYERR_UNPLUGGED; }
