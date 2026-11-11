/* VC2_PORT: WinMain / MainWndProc. The originals (0x40d5a0 / 0x40d950) are not ported to C for the hook build (clock keys on their return
 * addresses), so the port carries its own version written from the decompile: same start-up order, same fixed-step loop (33 ms tick,
 * frame skip) and the full window procedure (activate, paint, power, sysmenu, keys, menu commands, close/destroy with Config_SaveIni).
 * The window, message queue and timing are port-plat's (imports_user.c / plat_sdl.c): this file calls them through their Win32 names.
 * The game's own functions are reached by their original addresses (the `jmp re_X` entry stubs from port_install_stubs()); this file
 * deliberately does not include src/game headers so that plat_win32.h (the Win32 shim) can be used. */
#include "plat.h"      /* not port.h: its PortImport clashes with plat_imp.h */
#define PORT_IMG_BASE 0x400000u
void port_log(const char *fmt, ...);
int port_winmain(int argc, char **argv);
void port_replay_init(void); void port_replay_wrap_hgl(void); int port_replay_active(void); int port_replay_loop(void);   /* port-replay: core_replay.c */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <signal.h>
#ifdef VC2_WASM
#include <emscripten.h>
#endif

#define M32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define M8(va)   (*(volatile uint8_t *)(uintptr_t)(va))
/* Game functions are called through wrappers that save and restore ebx/esi/edi/ebp/esp: some naked game asm (and the original MSVC callers'
 * conventions) leave them modified, and this file's own locals live in them. */
static uint32_t g_sp_save;
#ifdef VC2_WASM
static uint32_t safe_call(uintptr_t fn, uint32_t arg, int nargs)   /* wasm: plain call through the function table (fn is an exe VA installed there) */
{
    return nargs ? ((uint32_t (*)(uint32_t))fn)(arg) : ((uint32_t (*)(void))fn)();
}
#else
static uint32_t safe_call(uintptr_t fn, uint32_t arg, int nargs)
{
    uint32_t r = (uint32_t)fn;
    __asm__ volatile(
        "pushl %%ebx\n\tpushl %%esi\n\tpushl %%edi\n\tpushl %%ebp\n\t"
        "movl %%esp, %[sv]\n\t"
        "testl %[n], %[n]\n\tjz 1f\n\tpushl %[arg]\n"
        "1:\tcall *%%eax\n\t"
        "movl %[sv], %%esp\n\t"
        "popl %%ebp\n\tpopl %%edi\n\tpopl %%esi\n\tpopl %%ebx"
        : "+a"(r), [sv] "=m"(g_sp_save)
        : [arg] "d"(arg), [n] "c"(nargs)
        : "memory", "cc");
    return r;
}
#endif
#define F0(R, va)        ((R)safe_call((uintptr_t)(va), 0, 0))
#define F1(R, va, T, a)  ((R)safe_call((uintptr_t)(va), (uint32_t)(uintptr_t)(a), 1))
#define SLOT0(slot)      ((int (PSTD *)(void))M32(slot))()
#define SLOT1(slot, a)   ((int (PSTD *)(uintptr_t))M32(slot))((uintptr_t)(a))

/* game functions (re/symbols/names.csv) */
#define Config_LoadIni_Entry 0x406090
#define Config_SaveIni 0x406eb0
#define PgStg_LoadAll 0x409cb0
#define PgStg_FreeAll 0x409d50
#define Hgl_EnumPlugins 0x409de0
#define Hgl_SelectPlugin 0x40a0e0
#define Hgl_SelectByName 0x40a400
#define Hgl_Shutdown 0x40a500
#define Menu_CheckHglItems 0x40a580
#define Gfx_UpdateViewport 0x40a5d0
#define Ime_Disable 0x40e770
#define Gfx_SetSuspend 0x40e7b0
#define Locale_InitDefault 0x40e7d0
#define Cd_CheckDisc 0x40e4b0
#define Music_Pause 0x412710
#define Music_Stop 0x412a40
#define Music_Resume 0x412b10
#define Cd_Play 0x412c60
#define Sprite_FlushBuckets 0x429bc0
#define Net_Unload 0x42c730
#define Net_StartLobby 0x42c860
#define Net_CallIfSession 0x42cdb0
#define Net_SuspendGfxIfSession 0x42cdd0
#define Net_PollDisconnect 0x42cdf0
#define Net_CheckLobby 0x42d340
#define DInput_Acquire 0x4335f0
#define DInput_Shutdown 0x433660
#define Dev_Run 0x4336e0
#define Snd_Shutdown 0x437d70
#define Snd_PauseToggle 0x438ca0
#define Game_Init 0x4461b0
#define Game_Frame 0x446210
#define Scene_Kick446390 0x446390
#define Cfg_UpdateMenu 0x407b30
#define Game_ModeAllowsInput 0x407b00
#define Cfg_RunSettingsDlg 0x405130
#define Dlg_StatsShow 0x407c50
#define Dlg_ScoreShow 0x408090
/* game data */
#define V_dbgString 0x459610
#define V_cfgShading 0x459614
#define V_cfgFrameSkip 0x459618
#define V_appActive 0x45961c
#define V_redraw620 0x459620
#define V_pause624 0x459624
#define V_hglSuspend 0x459634
#define V_mutex 0x459638
#define V_cdFound 0x459640
#define V_lobbyFlag 0x459644
#define V_showFps 0x45963c
#define V_gunLock 0x4dcdb9
#define V_netMode 0x489d8c
#define V_netGfx 0x4d44c0
#define V_cfgMenuInit 0x4cebc0
#define V_skipped 0x4cebb4
#define V_tickStart 0x4cebb8
#define V_nextTick 0x4cebbc
#define V_subMode 0x4cf120
#define V_gameMode 0x4cf1b4
#define V_hglInfo 0x52b880
#define V_dispMode 0x52b88c
#define V_hWnd 0x52b87c
#define V_hInst 0x52b8c0
#define V_mainMs 0x52b8b0
#define V_fpsCount 0x52b8c8
#define V_skipDraw 0x52b8e0
#define V_langIdx 0x52b8dc
#define V_buf470c1c 0x470c1c
#define V_cfgWidth 0x786a44
#define V_cfgHeight 0x786a40
#define V_cfgDllName 0x786a50
#define V_cfgDevName 0x786a00
#define V_cfgBits 0x786a9c
#define V_cfgMode 0x786ab0
#define S_directDraw 0x455d64
#define S_default 0x455d44

#define SLOT_Shutdown 0x52b844
#define SLOT_SetDisplayMode 0x52b848
#define SLOT_Paint 0x52b850
#define SLOT_ConfigDialog 0x52b854
#define SLOT_GetInfo 0x52b858
#define SLOT_DrawText 0x52b85c
#define SLOT_BeginFrame 0x52b860
#define SLOT_Flip 0x52b864

/* Win32 names provided by imports_user.c / imports_core.c (declared in plat_win32.h, or here when it does not) */
HMENU PSTD GetMenu(HWND);
DWORD PSTD CheckMenuItem(HMENU, UINT, UINT);
BOOL  PSTD DrawMenuBar(HWND);
BOOL  PSTD WinHelpA(HWND, LPCSTR, UINT, DWORD);
void  PSTD PostQuitMessage(int);

/* profiling (VC2_PORT_PROF=1): milliseconds spent per phase, printed every 120 frames */
static int g_prof;
static double prof_acc[6];
static uint64_t now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }

static void music_and_sound_pause(void)
{
    F0(void, Music_Pause);
    if (M8(V_gunLock) == 0) F0(void, Snd_PauseToggle);
}
static void music_and_sound_resume(void)
{
    F0(void, Ime_Disable);
    F0(void, Music_Resume);
    if (M8(V_gunLock) == 0) F0(void, Snd_PauseToggle);
}
static void net_end_session_if(void) { if (M32(V_netMode) == 1) F1(void, Net_CallIfSession, int, 0xc351); }
static int in_menu_less_mode(void) { return M32(V_gameMode) == 7 && M32(V_subMode) == 0x11; }

/* run one of the game's modal dialogs/menus exactly as the original does: pause music+sound, end a net session, call, resume */
static void modal(uintptr_t fn)
{
    music_and_sound_pause();
    net_end_session_if();
    F0(void, fn);
    music_and_sound_resume();
}

static int wm_create(HWND hw)
{
    int rc;
    /* Ordinal_17 (InitCommonControls) is a no-op here */
    F0(void, Config_LoadIni_Entry);
    if (F1(int, Hgl_EnumPlugins, HWND, hw) != 0) { port_log("port: Hgl_EnumPlugins failed"); return -1; }
    rc = ((int (*)(HWND, const char *, const char *))(uintptr_t)Hgl_SelectByName)(hw, (const char *)V_cfgDllName, (const char *)V_cfgDevName);
    if (rc != 0) {
        port_log("port: configured HGL plug-in not available, falling back to 'Direct Draw'");
        M32(V_cfgWidth) = 0x280; M32(V_cfgHeight) = 0x1e0; M32(V_cfgBits) = 0x10; M32(V_cfgMode) = 1;
        rc = ((int (*)(HWND, const char *, const char *))(uintptr_t)Hgl_SelectByName)(hw, (const char *)S_directDraw, (const char *)S_default);
        if (rc != 0) { port_log("port: no HGL renderer plug-in loadable"); return -1; }
    }
    port_replay_wrap_hgl();   /* port-replay */
    if (F0(int, PgStg_LoadAll) != 0) { port_log("port: PgStg_LoadAll failed (stage DLLs)"); return -1; }
    M32(V_cfgMenuInit) = 1;
    return 0;
}

static void wm_destroy(void)
{
    F0(void, Hgl_Shutdown);
    F0(void, DInput_Shutdown);
    F0(void, Snd_Shutdown);
    F0(void, Music_Stop);
    F0(void, Config_SaveIni);
    F0(void, PgStg_FreeAll);
    if (M32(V_mutex)) { M32(V_mutex) = 0; }
    if (M32(V_buf470c1c)) {
        HANDLE h = GlobalHandle((LPCVOID)(uintptr_t)M32(V_buf470c1c));
        GlobalUnlock(h);
        h = GlobalHandle((LPCVOID)(uintptr_t)M32(V_buf470c1c));
        GlobalFree(h);
    }
    PostQuitMessage(0);
}

/* WM_COMMAND (0x111). Returns 1 when the original returns directly (skipping DefWindowProc), 0 to fall through to it. */
static int wm_command(HWND hw, uint32_t id)
{
    switch (id) {
    case 0xc351: F0(void, Net_SuspendGfxIfSession); return 0;
    case 0x9c41:                                   /* graphics configuration dialog (HGL slot 5) */
        music_and_sound_pause(); net_end_session_if();
        M32(V_hglSuspend) = 1;
        SLOT1(SLOT_ConfigDialog, 1);
        music_and_sound_resume();
        return 0;
    case 0x9c42: if (M32(V_gameMode) != 3 && M32(V_gameMode) != 4) M32(V_pause624) = 1; return 0;
    case 0x9c44: F0(void, Net_Unload); DestroyWindow(hw); return 0;
    case 0x9c46: modal(Dev_Run); return 0;
    case 0x9c48:
        if (F0(int, Game_ModeAllowsInput) != 0) modal(Cfg_RunSettingsDlg);
        return 0;
    case 0x9c49:
        if (in_menu_less_mode()) return 1;
        music_and_sound_pause();
        WinHelpA(hw, "vc2.hlp", 0xb, 0);
        M32(V_appActive) = 0;
        F1(void, Gfx_SetSuspend, int, 1);
        net_end_session_if();
        return 1;
    case 0x9c4c:
        CheckMenuItem(GetMenu(hw), 0x9c4c, M32(V_cfgFrameSkip) == 0 ? 8 : 0);
        M32(V_cfgFrameSkip) = M32(V_cfgFrameSkip) == 0;
        return 0;
    case 0x9c4e: if (in_menu_less_mode()) return 1; modal(Dlg_StatsShow); return 0;
    case 0x9c4f: if (in_menu_less_mode()) return 1; modal(Dlg_ScoreShow); return 0;
    case 0x9c50:                                   /* Net_StartLobby */
        if (in_menu_less_mode()) return 1;
        music_and_sound_pause();
        F1(void, Gfx_SetSuspend, int, 1);
        F0(void, Net_StartLobby);
        music_and_sound_resume();
        return 0;
    case 0x9c51: if (M32(V_gameMode) == 7 || M32(V_gameMode) == 0xc) M32(V_redraw620) = 1; return 0;
    case 0x9c52: M32(V_showFps) ^= 1; return 0;
    case 0x9c53:
        CheckMenuItem(GetMenu(hw), 0x9c53, M32(V_cfgShading) == 0 ? 8 : 0);
        M32(V_cfgShading) = M32(V_cfgShading) == 0;
        return 0;
    case 0x9c54:
        if (M32(V_netMode) == 1) {
            music_and_sound_pause();
            if (M32(V_netGfx) != 0) { F1(void, Gfx_SetSuspend, int, 1); F0(void, Net_PollDisconnect); }
            music_and_sound_resume();
        }
        return 0;
    default:                                       /* 0x9c43 and everything else: select HGL plug-in `id` from the menu */
        music_and_sound_pause();
        M32(V_cfgWidth) = M32(V_hglInfo); M32(V_cfgHeight) = M32(V_hglInfo + 4);
        M32(V_cfgBits) = M32(V_hglInfo + 8); M32(V_cfgMode) = M32(V_dispMode);
        ((int (*)(HWND, uint32_t))(uintptr_t)Hgl_SelectPlugin)(hw, id);
        music_and_sound_resume();
        return 0;
    }
}

static LRESULT PSTD port_wndproc(HWND hw, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case 1:       /* WM_CREATE */ return wm_create(hw);
    case 2:       /* WM_DESTROY */ wm_destroy(); return 0;
    case 6:       /* WM_ACTIVATE */ if ((uint16_t)wp == 0) F1(void, DInput_Acquire, int, 0); return 0;
    case 0xf:     /* WM_PAINT: HGL slot 4 with the "suspended" flag */ SLOT1(SLOT_Paint, M32(V_hglSuspend)); break;
    case 0x10:    /* WM_CLOSE */ F0(void, Net_Unload); M32(V_cfgMenuInit) = 0; break;       /* DefWindowProc then destroys the window */
    case 0x1c:    /* WM_ACTIVATEAPP */
        if (M32(V_netMode) == 1 && wp == 0) F1(void, Net_CallIfSession, int, 0xc351);
        if (wp == 0) {
            if (M32(V_appActive) != 0) F0(void, Music_Pause);
            M32(V_appActive) = 0;
            if (M32(V_dispMode) == 0) F1(void, Gfx_SetSuspend, int, 1);
        } else {
            if (M32(V_appActive) == 0) F0(void, Music_Resume);
            M32(V_appActive) = 1;
        }
        break;
    case 0x46:    /* WM_WINDOWPOSCHANGING (original: clamp the window to 640x480 + borders when the screen is large enough; the SDL window is exactly the client area) */
        return 0;
    case 0x48:    /* WM_POWER */ if (wp == 1) return (LRESULT)-1; break;
    case 0x104:   /* WM_SYSKEYDOWN: Alt+Enter toggles windowed/full screen, Alt+F4 closes */
        if (wp == 0xd) {
            SLOT1(0x52b858, V_hglInfo);                            /* GetInfo(&g_hglInfo) */
            SLOT1(SLOT_SetDisplayMode, M32(V_dispMode) == 0);
        }
        if (wp == 0x73) F0(void, Net_Unload);
        break;
    case 0x111:   /* WM_COMMAND */ if (wm_command(hw, (uint32_t)wp & 0xffff)) return 0; break;
    case 0x112:   /* WM_SYSCOMMAND */
        if (wp == 0xf140) return 1;                                /* no screen saver */
        if (M32(V_dispMode) != 0 && (((uint32_t)wp & 0xfff0) == 0xf010 || ((uint32_t)wp & 0xfff0) == 0xf000)) return 0;   /* no move/size in full screen */
        break;
    case 0x113:   /* WM_TIMER: CD audio poll */ if (wp == 1) F0(void, Cd_Play); break;
    case 0x116:   /* WM_INITMENU */ F0(void, Cfg_UpdateMenu); F1(void, Menu_CheckHglItems, HWND, hw); return 0;
    case 0x11f:   /* WM_MENUSELECT: menu closed */
        if ((int16_t)(wp >> 16) == -1 && lp == 0) { F0(void, Music_Resume); if (M8(V_gunLock) == 0) F0(void, Snd_PauseToggle); }
        break;
    case 0x211:   /* WM_ENTERMENULOOP */
        F1(void, Gfx_SetSuspend, int, 1);
        DrawMenuBar(hw);
        F1(void, DInput_Acquire, int, 0);
        music_and_sound_pause();
        net_end_session_if();
        break;
    default: break;
    }
    return DefWindowProcA(hw, msg, wp, lp);
}

static void flush_prof(uint32_t frames)
{
    plat_prof_report(frames);
    plat_interp_report();
    fprintf(stderr, "port-prof: %u frames: Game_Frame %.2f ms, Sprite_Flush %.2f ms, Flip(build+draw) %.2f ms, present(swap) %.2f ms, sleep %.2f ms, pump %.2f ms (per frame)\n",
            frames, prof_acc[0] / frames, prof_acc[1] / frames, prof_acc[2] / frames, prof_acc[3] / frames, prof_acc[4] / frames, prof_acc[5] / frames);
}

static volatile uint32_t fps_t, fps_n, frames, maxticks;
static HWND volatile hw;
static MSG msg;
#ifdef VC2_WASM
static uint32_t g_wait_until;   /* wasm: the pacing "sleep" becomes a gate: no game step before this plat_ticks_ms() value */
#endif
static int port_loop_step(void);
#ifdef VC2_WASM
static void port_wasm_cb(void)
{
    if (port_loop_step()) { port_log("port: left main loop after %u frames, g_gameMode=%d", frames, (int)M32(V_gameMode)); emscripten_cancel_main_loop(); }
}
#endif

static int port_loop_step(void)
{
    {
        static volatile uint64_t t0;
#ifdef VC2_WASM
        if (g_wait_until && plat_ticks_ms() < g_wait_until) { plat_interp_frame(); return 0; }   /* ahead of schedule: m7-interp draws the in-between picture, else let the browser come back */
        g_wait_until = 0;
#endif
        BOOL pk;
        t0 = g_prof ? now_us() : 0;
        for (;;) {
            pk = PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE);
            if (!pk) break;
            if (msg.message == WM_QUIT) return 1;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
           
        }
        if (g_prof) prof_acc[5] += (now_us() - t0) / 1000.0;
        if (M32(V_appActive) != 0) {
            static volatile uint64_t a, b;
            M32(V_tickStart) = plat_ticks_ms();
            if (M32(V_cfgFrameSkip) == 0) M32(V_nextTick) = M32(V_tickStart) + 0x21;
            if (plat_ticks_ms() < M32(V_nextTick)) {
                SLOT0(SLOT_BeginFrame);
                F0(void, Gfx_UpdateViewport);
                M32(V_skipDraw) = 0;
                a = g_prof ? now_us() : 0;
                F0(void, Game_Frame);
                b = g_prof ? now_us() : 0;
                F0(void, Sprite_FlushBuckets);
                if (g_prof) { prof_acc[0] += (b - a) / 1000.0; prof_acc[1] += (now_us() - b) / 1000.0; }
                M32(V_mainMs) = plat_ticks_ms() - M32(V_tickStart);
                int dbg = 0;
                if (M32(V_showFps)) {
                    char buf[80];
                    if (M32(V_fpsCount) > 0x1e) M32(V_fpsCount) = 0x1e;
                    if (M32(V_dbgString) == 0) snprintf(buf, sizeof buf, "%2d FPS", (int)M32(V_fpsCount));
                    else snprintf(buf, sizeof buf, "%2d FPS Main:%4dms", (int)M32(V_fpsCount), (int)M32(V_mainMs));
                    SLOT1(SLOT_DrawText, buf);
                    dbg = (int)M32(V_dbgString) + 1;
                }
                fps_n++;
                a = g_prof ? now_us() : 0;
                SLOT1(SLOT_Flip, dbg);                   /* build + draw + present (plat_present inside the slot) */
                if (g_prof) prof_acc[2] += (now_us() - a) / 1000.0;
                /* original busy-waits on timeGetTime; sleep instead */
                {
                    uint32_t n = plat_ticks_ms(), want = M32(V_nextTick);
                    a = g_prof ? now_us() : 0;
                    if (n < want && want - n > 200) { port_log("port: pacing clamp: nextTick %u now %u (skip %d, frameskip cfg %d)", want, n, (int)M32(V_skipped), (int)M32(V_cfgFrameSkip)); M32(V_nextTick) = n; want = n; }   /* the game rewrote g_nextTickTime (e.g. a stage load): never sleep more than a tick */
#ifdef VC2_WASM
                    if (n < want) g_wait_until = want;
#else
                    if (n < want) plat_interp_wait(want);   /* m7-interp: presents at the display rate until the next tick is due (= plat_sleep_ms when VC2_INTERP is off) */
#endif
                    if (g_prof) prof_acc[4] += (now_us() - a) / 1000.0;
                }
            } else {
                SLOT0(SLOT_BeginFrame);
                F0(void, Gfx_UpdateViewport);
                M32(V_skipDraw) = 1;
                F0(void, Game_Frame);
                uint32_t sk = M32(V_skipped);
                M32(V_skipped) = sk + 1;
                if (4 < (int32_t)sk) { M32(V_nextTick) = plat_ticks_ms(); M32(V_skipped) = 0; }
            }
            M32(V_nextTick) += 0x21;
            frames++;
            if (getenv("VC2_PORT_MODELOG") && frames % 60 == 0) port_log("port: frame %u g_gameMode=%d", frames, (int)M32(V_gameMode));
            if (g_prof && frames % 120 == 0) { flush_prof(120); memset(prof_acc, 0, sizeof prof_acc); }
            if (maxticks && frames >= maxticks) { port_log("port: VC2_MAXTICKS reached"); DestroyWindow(hw); return 1; }
        } else {
#ifndef VC2_WASM
            plat_sleep_ms(5);                            /* inactive: the original spins on PeekMessage; yield instead */
#endif
        }
        if (fps_t + 1000 < plat_ticks_ms()) { M32(V_fpsCount) = fps_n; fps_t = plat_ticks_ms(); fps_n = 0; }
        }
    return 0;
}

int port_winmain(int argc, char **argv)
{
    /* static volatile: naked game asm does not preserve ebx/esi/edi (the MSVC original never kept state in them across calls) */
    WNDCLASSA wc;
    fps_t = fps_n = frames = 0;
    maxticks = getenv("VC2_MAXTICKS") ? (uint32_t)atoi(getenv("VC2_MAXTICKS")) : 0;
    (void)argc; (void)argv;
    g_prof = getenv("VC2_PORT_PROF") != NULL;
    if (getenv("VC2_PORT_CORE")) signal(SIGSEGV, SIG_DFL);      /* let a crash produce a core file (ulimit -c unlimited) for gdb */

    port_replay_init();   /* port-replay */
    M8(0x401c90) = 0xc3;                                 /* port-wnd: 5-byte thunk to a ret stub (thunk_FUN_00401c70), called by Scene_Switch; core.c port_resolve accepts a ret byte */
    M32(V_hInst) = PORT_IMG_BASE;
    F0(void, Locale_InitDefault);
    M32(V_lobbyFlag) = F0(uint32_t, Net_CheckLobby);
    M32(V_cdFound) = F0(uint32_t, Cd_CheckDisc);                 /* the real check: plat reports drive Z: as the CD holding the install */
    if ((int32_t)M32(V_cdFound) == -1) { port_log("port: Cd_CheckDisc failed (game disc / install not found)"); return 1; }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = port_wndproc;
    wc.hInstance = (HINSTANCE)PORT_IMG_BASE;
    wc.lpszClassName = "NvTut";
    if (RegisterClassA(&wc) == 0) return 1;
    port_log("port: CreateWindow (WM_CREATE)");
    hw = CreateWindowExA(0, "NvTut", "VirtuaSquad 2", 0xce0000, (int)0x80000000, (int)0x80000000, 640, 480, NULL, NULL, (HINSTANCE)PORT_IMG_BASE, NULL);
    M32(V_hWnd) = (uint32_t)(uintptr_t)hw;
    if (!hw) { MessageBoxA(NULL, "Can't create main window.", "VirtuaSquad 2", 0); return 1; }
    ShowWindow(hw, 1);
    UpdateWindow(hw);
    F0(void, Ime_Disable);
#ifdef VC2_WASM
    if (getenv("VC2_PORT_LOG")) {   /* diagnostics: what the game sees when it enumerates HGL plug-ins */
        WIN32_FIND_DATAA fd; HANDLE fh = FindFirstFileA("HGL_*.DLL", &fd);
        port_log("port: FindFirstFileA(HGL_*.DLL) -> %p %s", fh, fh != INVALID_HANDLE_VALUE ? fd.cFileName : "(none)");
    }
#endif
    port_log("port: Game_Init");
    F0(void, Game_Init);
    if (M32(V_cdFound) == 0 || M32(V_lobbyFlag) != 0) PostMessageA(hw, 0x111, 0x9c50, 0);
    F0(void, Scene_Kick446390);                          /* Ghidra shows it as switchD_00436e44::caseD_0 */
    port_log("port: main loop");
    if (port_replay_active()) return port_replay_loop();   /* port-replay: fixed-step replay loop (core_replay.c) */
#ifdef VC2_WASM
    emscripten_set_main_loop(port_wasm_cb, 0, 1);   /* rAF-driven (setTimeout under node); simulate_infinite_loop: does not return */
#else
    while (!port_loop_step()) {}
#endif
done:
    port_log("port: left main loop after %u frames, g_gameMode=%d", frames, (int)M32(V_gameMode));
    return 0;
}
