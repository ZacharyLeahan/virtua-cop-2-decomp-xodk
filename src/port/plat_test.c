/* Isolation test of the platform layer (no game code). Drives the imports the way the exe does: through the port_imports[] table
 * and the HGL slot table obtained with LoadLibrary("HGL_GL.DLL") + GetProcAddress("hFunc").
 *   usage: plat_test <VCOP2-or-PROJECT dir>      (set SDL_AUDIODRIVER=dummy under Xvfb; DISPLAY must point at it)
 * Exit status 0 = every check passed. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <SDL2/SDL.h>
#include "plat.h"
#include "../render/render.h"
#include "../render/rgl.h"

int dsound_peak(void);

static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } else { printf("ok   "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void *imp(const char *name)
{
    unsigned i;
    for (i = 0; i < port_imports_n; i++) if (!strcmp(port_imports[i].name, name)) return port_imports[i].fn;
    return NULL;
}
#define IMP(T, n) ((T)imp(n))

static int g_got_create, g_got_activate, g_got_paint;
static LRESULT PSTD wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)h; (void)w; (void)l;
    if (m == WM_CREATE) g_got_create = 1;
    if (m == WM_ACTIVATEAPP) g_got_activate = 1;
    if (m == WM_PAINT) g_got_paint = 1;
    return DefWindowProcA(h, m, w, l);
}

typedef int (PSTD *slot_Init)(void *, void *, const char **, HglInfo *);
typedef int (PSTD *slot_void)(void);
typedef int (PSTD *slot_int)(int);
typedef int (PSTD *slot_ptr)(void *);
typedef int (PSTD *slot_upload)(const uint8_t *, const uint32_t *, const HglTexEntry *, uint32_t, uint32_t, uint32_t);

static void test_files(const char *dir)
{
    HANDLE h;
    char buf[8] = { 0 };
    DWORD got = 0, sz;
    WIN32_FIND_DATAA fd;
    HANDLE f;
    int n;
    HANDLE (PSTD *CreateFile)(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE) = IMP(void *, "CreateFileA");
    plat_set_game_dir(dir);
    CHECK(strlen(plat_game_dir()) > 0, "game dir %s", plat_game_dir());
    h = CreateFile("ppj2dd.exe", GENERIC_READ, 1, NULL, OPEN_EXISTING, 0x80, NULL);          /* case-insensitive */
    CHECK(h != INVALID_HANDLE_VALUE, "CreateFileA(\"ppj2dd.exe\") case-insensitive");
    if (h != INVALID_HANDLE_VALUE) {
        IMP(BOOL (PSTD *)(HANDLE, LPVOID, DWORD, LPDWORD, void *), "ReadFile")(h, buf, 2, &got, NULL);
        sz = IMP(DWORD (PSTD *)(HANDLE, LPDWORD), "GetFileSize")(h, NULL);
        CHECK(got == 2 && buf[0] == 'M' && buf[1] == 'Z', "ReadFile gives MZ (%u bytes in file)", sz);
        CHECK(IMP(BOOL (PSTD *)(HANDLE), "CloseHandle")(h), "CloseHandle");
    }
    h = CreateFile("..\\bin\\", GENERIC_READ, 1, NULL, OPEN_EXISTING, 0x80, NULL);
    CHECK(h == INVALID_HANDLE_VALUE, "directory is not openable as a file");
    {   /* g_cdRoot style path: Z:\vcop2\SE\... -> install (SE dir exists in the user's install) */
        char p[300];
        struct stat st;
        plat_resolve_path("Z:\\vcop2\\PROJECT\\PPJ2DD.EXE", p, sizeof p);
        CHECK(stat(p, &st) == 0, "drive path Z:\\vcop2\\PROJECT\\PPJ2DD.EXE -> %s", p);
        plat_resolve_path("..\\SE\\", p, sizeof p);
        CHECK(stat(p, &st) == 0, "..\\SE\\ -> %s", p);
    }
    {   /* Cd_FindDrive logic */
        DWORD drives = IMP(DWORD (PSTD *)(void), "GetLogicalDrives")();
        int i, found = -1;
        for (i = 0; i < 32; i++)
            if ((drives & (1u << i))) {
                char path[64];
                snprintf(path, sizeof path, "%c:\\", i + 0x41);
                if (IMP(UINT (PSTD *)(LPCSTR), "GetDriveTypeA")(path) == 5) {
                    HFILE hf;
                    IMP(char *(PSTD *)(char *, const char *), "lstrcatA")(path, "VCOP2\\PROJECT\\PPJ2DD.EXE");
                    hf = IMP(HFILE (PSTD *)(LPCSTR, int), "_lopen")(path, 0);
                    if (hf != HFILE_ERROR) { IMP(HFILE (PSTD *)(HFILE), "_lclose")(hf); found = i; break; }
                }
            }
        CHECK(found == 25, "Cd_FindDrive logic finds the install as drive Z: (%d)", found);
    }
    f = IMP(HANDLE (PSTD *)(LPCSTR, WIN32_FIND_DATAA *), "FindFirstFileA")("PG_STG*.DLL", &fd);
    n = 0;
    if (f != INVALID_HANDLE_VALUE) {
        do { n++; } while (IMP(BOOL (PSTD *)(HANDLE, WIN32_FIND_DATAA *), "FindNextFileA")(f, &fd));
        IMP(BOOL (PSTD *)(HANDLE), "FindClose")(f);
    }
    CHECK(n >= 1, "FindFirstFileA(PG_STG*.DLL) -> %d files", n);
    f = IMP(HANDLE (PSTD *)(LPCSTR, WIN32_FIND_DATAA *), "FindFirstFileA")("HGL_*.dll", &fd);
    CHECK(f != INVALID_HANDLE_VALUE && !strcasecmp(fd.cFileName, "HGL_GL.DLL"), "HGL_*.dll -> %s (built-in only)", f != INVALID_HANDLE_VALUE ? fd.cFileName : "none");
    if (f != INVALID_HANDLE_VALUE) IMP(BOOL (PSTD *)(HANDLE), "FindClose")(f);
}

static void test_ini(void)
{
    char tmp[] = "/tmp/vc2plat_XXXXXX", p[400], out[128];
    DWORD (PSTD *geti)(LPCSTR, LPCSTR, int, LPCSTR) = IMP(void *, "GetPrivateProfileIntA");
    DWORD (PSTD *gets)(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR) = IMP(void *, "GetPrivateProfileStringA");
    BOOL (PSTD *puts_)(LPCSTR, LPCSTR, LPCSTR, LPCSTR) = IMP(void *, "WritePrivateProfileStringA");
    char *dir;
    const char *saved = strdup(plat_game_dir());
    dir = mkdtemp(tmp);
    snprintf(p, sizeof p, "%s/PROJECT", dir);
    mkdir(p, 0755);
    plat_set_game_dir(p);
    CHECK(puts_("System", "FrameSkip", "1", "vcop2.ini"), "WritePrivateProfileString creates vcop2.ini");
    puts_("GraphicDevice", "Dllname", "Direct Draw", "vcop2.ini");
    puts_("System", "Mode", "2", "vcop2.ini");
    puts_("System", "FrameSkip", "0", "vcop2.ini");
    CHECK(geti("system", "frameskip", 7, "VCOP2.INI") == 0, "GetPrivateProfileInt FrameSkip=0 (case-insensitive, rewritten in place)");
    CHECK(geti("System", "Mode", 7, "vcop2.ini") == 2, "Mode=2");
    CHECK(geti("System", "Missing", 7, "vcop2.ini") == 7, "default value");
    gets("GraphicDevice", "Dllname", "x", out, sizeof out, "vcop2.ini");
    CHECK(!strcmp(out, "OpenGL"), "[GraphicDevice] Dllname forced to OpenGL (file says Direct Draw): %s", out);
    gets("Other", "Name", "dflt", out, sizeof out, "nofile.ini");
    CHECK(!strcmp(out, "dflt"), "string default for a missing file");
    plat_set_game_dir(saved);
    snprintf(p, sizeof p, "rm -rf %s", dir);
    if (system(p)) { }
}

static void test_pe(void)
{
    HMODULE m = IMP(HMODULE (PSTD *)(LPCSTR), "LoadLibraryA")("PG_STG1.DLL");
    CHECK(m != NULL, "LoadLibraryA(PG_STG1.DLL)");
    if (m) {
        FARPROC fn = IMP(FARPROC (PSTD *)(HMODULE, LPCSTR), "GetProcAddress")(m, "GetPGDLLInfo");
        CHECK(fn != NULL, "GetProcAddress(GetPGDLLInfo)");
        if (fn) {
            static uint32_t rec[256];
            ((void (__attribute__((cdecl)) *)(void *))fn)(rec);
            CHECK(rec[0] != 0 || rec[1] != 0 || rec[2] != 0, "GetPGDLLInfo ran natively and filled the record (%08x %08x %08x %08x)", rec[0], rec[1], rec[2], rec[3]);
        }
        IMP(BOOL (PSTD *)(HMODULE), "FreeLibrary")(m);
    }
    CHECK(IMP(HMODULE (PSTD *)(LPCSTR), "LoadLibraryA")("DPCTRL.DLL") == NULL, "DPCTRL.DLL is refused (netplay unavailable)");
}

static void test_window_render(void)
{
    WNDCLASSA wc;
    HWND w;
    MSG msg;
    HMODULE hgl;
    void *slots[15];
    HglInfo info;
    int (PSTD *hFunc)(void **, const char *);
    const RFrame *dummy;
    uint8_t *px;
    int fw, fh, i, red = 0, ok;
    uint8_t pix[64];
    uint32_t pal[256];
    HglTexEntry tex;
    HglPoly poly;
    HglSprite spr;
    int32_t col[4] = { 0, 0, 0, 0 };
    (void)dummy;

    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wndproc; wc.lpszClassName = "NvTut";
    IMP(ATOM (PSTD *)(const WNDCLASSA *), "RegisterClassA")(&wc);
    w = IMP(HWND (PSTD *)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID), "CreateWindowExA")(0, "NvTut", "VC2 plat test", 0, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    CHECK(w != NULL && g_got_create, "CreateWindowExA sent WM_CREATE");
    IMP(BOOL (PSTD *)(HWND, int), "ShowWindow")(w, 1);
    for (i = 0; i < 20; i++) { while (IMP(BOOL (PSTD *)(MSG *, HWND, UINT, UINT, UINT), "PeekMessageA")(&msg, NULL, 0, 0, PM_REMOVE)) IMP(LRESULT (PSTD *)(const MSG *), "DispatchMessageA")(&msg); SDL_Delay(10); }
    printf("     (WM_ACTIVATEAPP %d, WM_PAINT %d delivered; depends on the window manager)\n", g_got_activate, g_got_paint);

    hgl = IMP(HMODULE (PSTD *)(LPCSTR), "LoadLibraryA")("HGL_GL.DLL");
    CHECK(hgl != NULL, "LoadLibraryA(HGL_GL.DLL) built-in");
    hFunc = (void *)IMP(FARPROC (PSTD *)(HMODULE, LPCSTR), "GetProcAddress")(hgl, "hFunc");
    CHECK(hFunc != NULL, "GetProcAddress(hFunc)");
    CHECK(hFunc(slots, "") == 0, "hFunc fills the slot table");
    for (i = 0; i < 15; i++) if (!slots[i]) break;
    CHECK(i == 15, "all 15 slots non-NULL");
    memset(&info, 0, sizeof info);
    info.width = 640; info.height = 480; info.bpp = 16;
    ok = ((slot_Init)slots[0])(NULL, w, NULL, &info);
    CHECK(ok == 0, "slot 0 Init (GL context: %s)", ok == 0 ? rgl_info() : "failed");
    if (ok) return;
    CHECK(((slot_int)slots[2])(0) == 0, "slot 2 SetDisplayMode(windowed)");
    CHECK(((slot_ptr)slots[6])(&info) == 0 && info.view_w == 640 && info.view_h == 480 && info.tex_table != 0, "slot 6 GetInfo viewport %dx%d, tex table %08x", info.view_w, info.view_h, info.tex_table);

    memset(pix, 1, sizeof pix);
    memset(pal, 0, sizeof pal);
    pal[1] = 0x000000ff;               /* 0x00BBGGRR: red */
    memset(&tex, 0, sizeof tex);
    tex.w = 8; tex.h = 8; tex.pal = 0; tex.mask = 0; tex.flags = 0;
    CHECK(((slot_upload)slots[10])(pix, pal, &tex, 5, 1, 0) == 0, "slot 10 UploadTexture(id 5, 8x8 red)");
    CHECK(((slot_ptr)slots[13])(col) == 0, "slot 13 SetBackColor black");
    for (i = 0; i < 3; i++) {
        memset(&poly, 0, sizeof poly);
        poly.flags = 2; poly.tex = 5;
        poly.v[0].x = 200; poly.v[0].y = 120; poly.v[1].x = 440; poly.v[1].y = 120;
        poly.v[2].x = 440; poly.v[2].y = 360; poly.v[3].x = 200; poly.v[3].y = 360;
        for (ok = 0; ok < 4; ok++) poly.v[ok].w = 8 * 100 * 4;
        poly.c[0] = poly.c[1] = poly.c[2] = 16;
        memset(&spr, 0, sizeof spr);
        spr.flags = 2; spr.tex = 5; spr.x0 = 20; spr.y0 = 20; spr.x1 = 100; spr.y1 = 100; spr.w0 = spr.w1 = 8 * 50 * 4;
        spr.c[0] = spr.c[1] = spr.c[2] = 0;
        ((slot_void)slots[8])();
        ((slot_ptr)slots[11])(&poly);
        ((slot_ptr)slots[12])(&spr);
        ((slot_int)slots[9])(0);
    }
    px = NULL;
    if (rgl_read(&px, &fw, &fh) == 0) {
        int total = 0;
        for (i = 0; i < fw * fh; i++) {
            if (px[i * 4] > 200 && px[i * 4 + 1] < 40 && px[i * 4 + 2] < 40) red++;
            total++;
        }
        CHECK(red > total / 6 && red < total, "slot 9 Flip rendered the textured quad: %d/%d red pixels (%dx%d)", red, total, fw, fh);
        free(px);
    } else CHECK(0, "rgl_read failed");
    ((slot_void)slots[1])();
}

static void test_input(void)
{
    SDL_Event e;
    void *di = NULL, *kb = NULL, *ms = NULL;
    uint8_t keys[256];
    int32_t mst[4];
    static const uint32_t guid_kb[4] = { 0x6f1d2b61, 0, 0, 0 }, guid_ms[4] = { 0x6f1d2b60, 0, 0, 0 };
    typedef HRESULT (PSTD *f2)(void *, const void *, void **, void *);
    HRESULT (PSTD *create)(HINSTANCE, DWORD, void **, void *) = IMP(void *, "DirectInputCreateA");
    HRESULT (PSTD *state)(void *, DWORD, void *);
    void **vt;
    memset(&e, 0, sizeof e);
    CHECK(create(NULL, 0x500, &di, NULL) == 0 && di, "DirectInputCreateA");
    vt = *(void ***)di;
    CHECK(((f2)vt[3])(di, guid_kb, &kb, NULL) == 0 && ((f2)vt[3])(di, guid_ms, &ms, NULL) == 0, "CreateDevice keyboard + mouse");
    CHECK(((HRESULT (PSTD *)(void *))(*(void ***)kb)[7])(kb) == 0, "keyboard Acquire (vtbl +0x1c)");
    ((HRESULT (PSTD *)(void *))(*(void ***)ms)[7])(ms);
    plat_mouse_capture(0);
    e.type = SDL_KEYDOWN; e.key.keysym.scancode = SDL_SCANCODE_A; e.key.keysym.sym = SDLK_a; e.key.state = SDL_PRESSED;
    SDL_PushEvent(&e);
    e.type = SDL_KEYDOWN; e.key.keysym.scancode = SDL_SCANCODE_RETURN; e.key.keysym.sym = SDLK_RETURN;
    SDL_PushEvent(&e);
    memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEMOTION; e.motion.xrel = 7; e.motion.yrel = -3; e.motion.x = 320; e.motion.y = 240;
    SDL_PushEvent(&e);
    memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEBUTTONDOWN; e.button.button = SDL_BUTTON_LEFT; e.button.state = SDL_PRESSED;
    SDL_PushEvent(&e);
    plat_pump();
    state = (void *)(*(void ***)kb)[9];
    memset(keys, 0, sizeof keys);
    CHECK(state(kb, 256, keys) == 0 && keys[30] == 0x80 && keys[28] == 0x80, "keyboard GetDeviceState: DIK_A (30) and DIK_RETURN (28) down");
    state = (void *)(*(void ***)ms)[9];
    memset(mst, 0, sizeof mst);
    CHECK(state(ms, 16, mst) == 0 && mst[0] == 7 && mst[1] == -3 && ((uint8_t *)mst)[12] == 0x80, "mouse GetDeviceState: dx 7, dy -3, left button (%d %d %02x)", mst[0], mst[1], ((uint8_t *)mst)[12]);
    memset(mst, 0, sizeof mst);
    state(ms, 16, mst);
    CHECK(mst[0] == 0 && mst[1] == 0, "mouse deltas are consumed");
    CHECK(plat_input.mouse_x == 320 && plat_input.mouse_y == 240, "absolute gun position mapped to 640x480: %d,%d", plat_input.mouse_x, plat_input.mouse_y);
    {
        MSG msg;
        int saw_l = 0, saw_alt = 0, k;
        for (k = 0; k < 20; k++)
            while (IMP(BOOL (PSTD *)(MSG *, HWND, UINT, UINT, UINT), "PeekMessageA")(&msg, NULL, 0, 0, PM_REMOVE)) { if (msg.message == WM_LBUTTONDOWN) saw_l = 1; if (msg.message == 0x104) saw_alt = 1; }
        CHECK(saw_l, "WM_LBUTTONDOWN reached the message queue");
        (void)saw_alt;
    }
    ((ULONG (PSTD *)(void *))(*(void ***)kb)[2])(kb);
    ((ULONG (PSTD *)(void *))(*(void ***)ms)[2])(ms);
    ((ULONG (PSTD *)(void *))(*(void ***)di)[2])(di);
}

static void test_audio(void)
{
    typedef struct { uint32_t size, flags, bytes, reserved; const void *wfx; } Desc;
    struct { uint16_t tag, ch; uint32_t rate, avg; uint16_t align, bits, cb; } wfx = { 1, 1, 22050, 44100, 2, 16, 0 };
    Desc d = { 0x14, 0xea, 22050 / 5 * 2, 0, &wfx };      /* 0.2 s */
    void *ds = NULL, *sb = NULL, *p1, *p2, *dup = NULL;
    uint32_t l1, l2, st = 0, i;
    void **v;
    uint64_t m0;
    int tries;
    HRESULT (PSTD *create)(const void *, void **, void *) = IMP(void *, "DirectSoundCreate");
    CHECK(create(NULL, &ds, NULL) == 0 && ds, "DirectSoundCreate (driver %s)", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "?");
    if (!ds) return;
    v = *(void ***)ds;
    CHECK(((HRESULT (PSTD *)(void *, HWND, DWORD))v[6])(ds, NULL, 1) == 0, "SetCooperativeLevel");
    CHECK(((HRESULT (PSTD *)(void *, const void *, void **, void *))v[3])(ds, &d, &sb, NULL) == 0, "CreateSoundBuffer (static, 22050 Hz mono s16)");
    CHECK(((HRESULT (PSTD *)(void *, uint32_t, uint32_t, void **, uint32_t *, void **, uint32_t *, uint32_t))(*(void ***)sb)[11])(sb, 0, d.bytes, &p1, &l1, &p2, &l2, 0) == 0 && l1 == d.bytes, "Lock whole buffer");
    for (i = 0; i < l1 / 2; i++) ((int16_t *)p1)[i] = (int16_t)(12000 * sin(2 * 3.14159265 * 440.0 * i / 22050.0));
    ((HRESULT (PSTD *)(void *, void *, uint32_t, void *, uint32_t))(*(void ***)sb)[19])(sb, p1, l1, NULL, 0);
    CHECK(((HRESULT (PSTD *)(void *, void *, void **))v[5])(ds, sb, &dup) == 0 && dup, "DuplicateSoundBuffer");
    m0 = plat_audio_frames_mixed();
    ((HRESULT (PSTD *)(void *, uint32_t, uint32_t, uint32_t))(*(void ***)dup)[12])(dup, 0, 0, 0);
    ((HRESULT (PSTD *)(void *, uint32_t *))(*(void ***)dup)[9])(dup, &st);
    CHECK(st & 1, "GetStatus: playing");
    for (tries = 0; tries < 100; tries++) {
        SDL_Delay(10);
        ((HRESULT (PSTD *)(void *, uint32_t *))(*(void ***)dup)[9])(dup, &st);
        if (!(st & 1)) break;
    }
    CHECK(!(st & 1), "non-looping buffer stopped by itself after %d ms", tries * 10);
    CHECK(plat_audio_frames_mixed() > m0, "SDL audio callback mixed %llu frames", (unsigned long long)(plat_audio_frames_mixed() - m0));
    CHECK(dsound_peak() > 3000, "mixer output peak %d (tone present)", dsound_peak());
    ((ULONG (PSTD *)(void *))(*(void ***)dup)[2])(dup);
    ((ULONG (PSTD *)(void *))(*(void ***)sb)[2])(sb);
    ((ULONG (PSTD *)(void *))v[2])(ds);
}

int main(int argc, char **argv)
{
    DWORD t0, t1;
    if (argc < 2) { fprintf(stderr, "usage: %s <VCOP2 dir>\n", argv[0]); return 2; }
    printf("port_imports: %u slots\n", port_imports_n);
    CHECK(plat_init() == 0, "plat_init");
    t0 = IMP(DWORD (PSTD *)(void), "timeGetTime")();
    test_files(argv[1]);
    test_ini();
    test_pe();
    test_window_render();
    test_input();
    test_audio();
    t1 = IMP(DWORD (PSTD *)(void), "timeGetTime")();
    CHECK(t1 > t0, "timeGetTime advances (%u ms)", t1 - t0);
    plat_shutdown();
    printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
