/* VC2_PORT: WinMain / MainWndProc equivalent. The original (0x40d5a0 / 0x40d950) is not ported to C for the hook build (clock keys on
 * its return addresses), so the port carries its own version, written from the decompile: same start-up order, same fixed-step loop
 * (33 ms tick, frame skip), window/message pump replaced by plat_pump(). Everything it calls is the game's C via CALL(). */
#include "port.h"
#include "../game/game.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define G32(va)  MEM(uint32_t, va)
#define HGL0(slot)        ((int (__stdcall *)(void))G32(slot))
#define HGL1(slot, a)     ((int (__stdcall *)(uintptr_t))G32(slot))((uintptr_t)(a))
#define C0(R, va)         CALL(R, __cdecl, va, (void))()
#define C1(R, va, T, a)   CALL(R, __cdecl, va, (T))(a)

static void ime_and_resume(void)
{
    C0(void, 0x40e770);                 /* Ime_Disable */
    C0(void, 0x412b10);                 /* Music_Resume */
    if (MEM(uint8_t, 0x4dcdb9) == 0) C0(void, 0x438ca0);   /* Snd_PauseToggle */
}

/* WM_CREATE of MainWndProc */
static int wm_create(void)
{
    int rc;
    C0(void, 0x406090);                                                    /* Config_LoadIni_Entry */
    if (CALL(int, __cdecl, 0x409de0, (HWND))(MEM(HWND, VA_g_hWnd)) != 0) { port_log("port: Hgl_EnumPlugins failed"); return -1; }
    rc = CALL(int, __cdecl, 0x40a400, (HWND, const char *, const char *))(MEM(HWND, VA_g_hWnd), (const char *)VA_g_cfgDllName, (const char *)VA_g_cfgDeviceName);
    if (rc != 0) {
        port_log("port: configured HGL plug-in not available, falling back to 'Direct Draw'");
        G32(0x786a30) = 0;   /* (cfg width/height/bpp/mode defaults are set by the original here; see docs/port.md) */
        rc = CALL(int, __cdecl, 0x40a400, (HWND, const char *, const char *))(MEM(HWND, VA_g_hWnd), (const char *)0x455d64, (const char *)0x455d44);
        if (rc != 0) { port_log("port: no HGL renderer plug-in loadable: needs the port-plat built-in renderer (LoadLibrary/hFunc)"); return -1; }
    }
    if (C0(int, 0x409cb0) != 0) { port_log("port: PgStg_LoadAll failed (stage DLLs)"); return -1; }   /* PgStg_LoadAll */
    G32(0x4cebc0) = 1;
    return 0;
}

int port_winmain(int argc, char **argv)
{
    uint32_t fps_t = 0, fps_n = 0, frames = 0;
    uint32_t maxticks = getenv("VC2_MAXTICKS") ? (uint32_t)atoi(getenv("VC2_MAXTICKS")) : 0;

    G32(VA_g_hInstance) = PORT_IMG_BASE;
    C0(void, 0x40e7d0);                                  /* Locale_InitDefault */
    G32(0x459644) = C0(uint32_t, 0x42d340);              /* Net_CheckLobby */
    G32(0x459640) = 1;                                   /* Cd_CheckDisc: pretend a drive was found (0 would start the DirectPlay lobby path, 0x42c860) */
    G32(VA_g_hWnd) = 1;                                  /* fake non-zero window handle until port-plat gives a real one */
    port_log("port: WM_CREATE");
    if (wm_create()) return 1;
    C0(void, 0x40e770);                                  /* Ime_Disable */
    G32(VA_g_appActive) = 1;                             /* WM_ACTIVATEAPP */
    port_log("port: Game_Init");
    C0(void, VA_Game_Init);
    /* the posted WM_COMMAND 0x9c50 (Net_StartLobby / lobby start) is delivered by the first message-loop turn */
    if (G32(0x459640) == 0 || G32(0x459644) != 0) {
        if (!(G32(VA_g_gameMode) == 7 && G32(0x4cf120) == 0x11)) {
            C0(void, 0x412710);                          /* Music_Pause */
            if (MEM(uint8_t, 0x4dcdb9) == 0) C0(void, 0x438ca0);
            C1(void, VA_Gfx_SetSuspend, int, 1);
            C0(void, 0x42c860);
            ime_and_resume();
        }
    }
    C0(void, 0x446390);                                  /* call after the post, Ghidra shows it as switchD_00436e44::caseD_0 */
    port_log("port: main loop");
    for (;;) {
        if (plat_pump()) break;
        if (G32(VA_g_appActive) != 0) {
            G32(VA_g_tickStartTime) = plat_ticks_ms();
            if (G32(VA_g_cfgFrameSkip) == 0) G32(VA_g_nextTickTime) = G32(VA_g_tickStartTime) + 0x21;
            if (plat_ticks_ms() < G32(VA_g_nextTickTime)) {
                HGL0(VA_g_hgl_BeginFrame);
                C0(void, VA_Gfx_UpdateViewport);
                G32(VA_g_skipDraw) = 0;
                C0(void, VA_Game_Frame);
                C0(void, VA_Sprite_FlushBuckets);
                G32(VA_g_mainMs) = plat_ticks_ms() - G32(VA_g_tickStartTime);
                int dbg = 0;
                if (G32(VA_g_showFps)) {
                    char buf[80];
                    if (G32(VA_g_fpsCount) > 0x1e) G32(VA_g_fpsCount) = 0x1e;
                    if (G32(VA_g_debugString) == 0) snprintf(buf, sizeof buf, "%2d FPS", G32(VA_g_fpsCount));
                    else snprintf(buf, sizeof buf, "%2d FPS Main:%4dms", G32(VA_g_fpsCount), G32(VA_g_mainMs));
                    HGL1(VA_g_hgl_DrawText, buf);
                    dbg = G32(VA_g_debugString) + 1;
                }
                fps_n++;
                HGL1(VA_g_hgl_Flip, dbg);
                plat_present();
                while (plat_ticks_ms() < G32(VA_g_nextTickTime)) { }   /* original busy-waits; plat may sleep instead */
            } else {
                HGL0(VA_g_hgl_BeginFrame);
                C0(void, VA_Gfx_UpdateViewport);
                G32(VA_g_skipDraw) = 1;
                C0(void, VA_Game_Frame);
                uint32_t sk = G32(VA_g_skippedFrames);
                G32(VA_g_skippedFrames) = sk + 1;
                if (4 < (int32_t)sk) { G32(VA_g_nextTickTime) = plat_ticks_ms(); G32(VA_g_skippedFrames) = 0; }
            }
            G32(VA_g_nextTickTime) += 0x21;
            frames++;
            if (getenv("VC2_PORT_MODELOG") && frames % 60 == 0) port_log("port: frame %u g_gameMode=%d", frames, (int)G32(VA_g_gameMode));
            if (maxticks && frames >= maxticks) { port_log("port: VC2_MAXTICKS reached"); break; }
        }
        if (fps_t + 1000 < plat_ticks_ms()) { G32(VA_g_fpsCount) = fps_n; fps_t = plat_ticks_ms(); fps_n = 0; }
    }
    port_log("port: left main loop after %u frames, g_gameMode=%d", frames, (int)G32(VA_g_gameMode));
    return 0;
}
