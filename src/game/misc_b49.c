/* Lane MISC batch misc-b49 (menus coverage): Win32 dialog procs / menu command handlers reached by the 'menus' recording
 * (window-message injection, see src/harness/wmcmd.c), plus the small helpers they pull in.
 *
 *  - 0x407c50..0x407ee0: the statistics dialog (Show -> DialogBoxParamA, proc, WM_INITDIALOG fill, h:m:s formatter).
 *  - 0x408090..0x4081f0: the high-score dialog (Show, 10-row fill, proc with a tab control: VC2 mode / VC1 mode).
 *  - 0x40a500 Hgl_Shutdown, 0x40e7b0 Gfx_SetSuspend, 0x40ec60 marker box, 0x412c60 CD-audio play (MCI + timer).
 *  - 0x42c860 Net_StartLobby: the DirectPlay lobby session start (message exchange through the DPCtrl function table
 *    at 0x4d4450..0x4d4464).
 *  - 0x4335f0 / 0x433660 DInput_Acquire / DInput_Shutdown (COM vtable calls: Acquire +0x1c, Unacquire +0x20, Release +0x8).
 * All win32 calls go through the EXE's IAT slots (0x8072xx..0x8074xx), all clean C.
 * Not hooked (Ghidra split them off as separate "functions" but they are mid-function bodies, not entries):
 *   0x4080dd is the body of 0x4080d0 (after the prologue's flag test), 0x42c86c the body of 0x42c860 (after sub esp / cmp). */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define M32(a)   MEM(uint32_t, a)
#define IAT(a, T) ((T)(uintptr_t)M32(a))
#define PB(a, o) (*(uint8_t *)(uintptr_t)(M32(a) + (o)))   /* byte at (pointer global a) + o */

typedef int   (__cdecl   *wsprintf_t)(char *, const char *, ...);
typedef int   (__stdcall *SetDlgItemText_t)(HWND, int, const char *);
typedef int   (__stdcall *EndDialog_t)(HWND, int);
typedef LONG  (__stdcall *SendMessage_t)(HWND, UINT, WPARAM, LPARAM);
typedef HWND  (__stdcall *GetDlgItem_t)(HWND, int);
typedef int   (__stdcall *DialogBoxParam_t)(HINSTANCE, const char *, HWND, void *, LPARAM);
typedef DWORD (__stdcall *u32_v_t)(void);
typedef DWORD (__stdcall *u32_p_t)(uintptr_t);
typedef void  (__cdecl   *fn_v)(void);

#define WSPRINTF       IAT(0x807458, wsprintf_t)
#define SETTEXT(h, id, s) IAT(0x807454, SetDlgItemText_t)((h), (id), (s))

/* wsprintf(buf, "%8d", v) with the blanks turned into '0' */
static void fmt8(char *buf, int v)
{
    WSPRINTF(buf, (const char *)0x455df4, v);
    for (int i = 0; buf[i]; i++)
        if (buf[i] == ' ') buf[i] = '0';
}

/* 0x407c90: frame count (30/s) -> "DDDdHHHhMMMmSSSs" (days capped at 999), with the leading blank of the h/m/s fields
 * forced to ' ' afterwards */
void __cdecl re_Dlg_FmtTime(uint32_t t, char *out)
{
    uint32_t secs = (t % 1800u) / 30u;
    uint32_t mins = (t % 108000u) / 1800u;
    uint32_t hrs  = (t % 2592000u) / 108000u;
    uint32_t days = t / 2592000u;
    if (days > 999) { mins = 59; hrs = 23; secs = 59; days = 999; }
    WSPRINTF(out, (const char *)0x455de0, days, hrs, mins, secs);
    for (int i = 0; out[i]; i++)
        if (out[i] == ' ') out[i] = '0';
    out[0xc] = out[8] = out[4] = ' ';
}

/* 0x407c50: suspend, run the statistics dialog (template id by language) */
int __cdecl re_Dlg_StatsShow(void)
{
    Gfx_SetSuspend(1);
    return IAT(0x807430, DialogBoxParam_t)((HINSTANCE)M32(0x52b8c0), (const char *)(uintptr_t)((uint32_t *)0x455318)[M32(0x52b8dc)],
                                           (HWND)M32(0x52b87c), (void *)0x407d50, 0);
}

/* 0x407ee0: WM_INITDIALOG fill from the stats block at [0x786a98] */
void __cdecl re_Dlg_StatsFill(HWND dlg)
{
    char buf[0x100];
    uint32_t *c = (uint32_t *)(uintptr_t)M32(0x786a98);
    fmt8(buf, (int)c[0]);
    SETTEXT(dlg, 0x443, buf);
    c = (uint32_t *)(uintptr_t)M32(0x786a98);
    fmt8(buf, *(uint16_t *)((uint8_t *)c + 0x14));
    SETTEXT(dlg, 0x444, buf);
    c = (uint32_t *)(uintptr_t)M32(0x786a98);
    fmt8(buf, *(uint16_t *)((uint8_t *)c + 0x16));
    SETTEXT(dlg, 0x445, buf);
    CALL(void, __cdecl, 0x407c90, (uint32_t, char *))(((uint32_t *)(uintptr_t)M32(0x786a98))[1], buf);
    SETTEXT(dlg, 0x446, buf);
    c = (uint32_t *)(uintptr_t)M32(0x786a98);
    uint32_t avg = 0;
    if (c[0] != 0) avg = ((uint32_t *)(uintptr_t)M32(0x786a98))[1] / c[0];
    CALL(void, __cdecl, 0x407c90, (uint32_t, char *))(avg, buf);
    SETTEXT(dlg, 0x447, buf);
    CALL(void, __cdecl, 0x407c90, (uint32_t, char *))(((uint32_t *)(uintptr_t)M32(0x786a98))[3], buf);
    SETTEXT(dlg, 0x448, buf);
    CALL(void, __cdecl, 0x407c90, (uint32_t, char *))(((uint32_t *)(uintptr_t)M32(0x786a98))[4], buf);
    SETTEXT(dlg, 0x449, buf);
}

/* 0x407d50: statistics dialog proc (message table: 0x48, 0x110 init, 0x111 command, 0x112 syscommand) */
int __stdcall re_Dlg_StatsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        CALL(void, __cdecl, 0x407ee0, (HWND))(dlg);
        return 1;
    case 0x111:
        if ((wp & 0xffff) == 1) IAT(0x807420, EndDialog_t)(dlg, 1);
        else if ((wp & 0xffff) == 2) IAT(0x807420, EndDialog_t)(dlg, 0);
        return 1;
    case 0x112:
        return 1;
    default:
        return 0;
    }
}

/* 0x408090: suspend, run the high-score dialog */
int __cdecl re_Dlg_ScoreShow(void)
{
    Gfx_SetSuspend(1);
    return IAT(0x807430, DialogBoxParam_t)((HINSTANCE)M32(0x52b8c0), (const char *)(uintptr_t)((uint32_t *)0x455330)[M32(0x52b8dc)],
                                           (HWND)M32(0x52b87c), (void *)0x4081f0, 0);
}

/* 0x4080d0: fill the 10 rows (rank, 3-char name, 8-digit score) from the table at [0x786a90] (flag != 0) or [0x786a94]; the
 * table has 8-byte entries: u32 score, 3 name chars, rank byte. (0x4080dd is the body of this function.) */
void __cdecl re_Dlg_ScoreFill(HWND dlg, int flag)
{
    char buf[0x100];
    const uint8_t *e = (const uint8_t *)(uintptr_t)(flag == 0 ? M32(0x786a94) : M32(0x786a90));
    for (int i = 0; i < 10; i++, e += 8) {
        WSPRINTF(buf, (const char *)(uintptr_t)((uint32_t *)0x455348)[M32(0x52b8dc)], e[7] + 1);
        SETTEXT(dlg, 0x44c + i, buf);
        buf[0] = (char)e[4]; buf[1] = (char)e[5]; buf[2] = (char)e[6]; buf[3] = 0;
        for (int k = 0; buf[k]; k++) {
            if (buf[k] == ':') buf[k] = ' ';
            else if (buf[k] == '[') buf[k] = '.';
        }
        SETTEXT(dlg, 0x456 + i, buf);
        fmt8(buf, (int)*(const uint32_t *)e);
        SETTEXT(dlg, 0x460 + i, buf);
    }
}

typedef struct { UINT mask, state, stateMask; const char *text; int cch, image; LPARAM lparam; } TcItem;

/* 0x4081f0: high-score dialog proc (0x48, 0x4e WM_NOTIFY tab change, 0x110 init with the two tabs, 0x111, 0x112) */
int __stdcall re_Dlg_ScoreProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    SendMessage_t send = IAT(0x807424, SendMessage_t);
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x4e: {
        const int *nm = (const int *)lp;          /* NMHDR: hwndFrom, idFrom, code */
        if (nm[2] == -551) {                      /* TCN_SELCHANGE */
            int sel = send((HWND)nm[0], 0x130b, 0, 0);   /* TCM_GETCURSEL */
            CALL(void, __cdecl, 0x4080d0, (HWND, int))(dlg, sel ^ 1);
        }
        return 1;
    }
    case 0x110: {
        TcItem it = {0};
        HWND tab = IAT(0x807428, GetDlgItem_t)(dlg, 0x418);
        send(tab, 0x1309, 0, 0);                  /* TCM_DELETEALLITEMS */
        it.mask = 1; it.text = "VC2 mode";
        tab = IAT(0x807428, GetDlgItem_t)(dlg, 0x418);
        send(tab, 0x1307, 0, (LPARAM)&it);        /* TCM_INSERTITEM 0 */
        it.text = "VC1 mode";
        tab = IAT(0x807428, GetDlgItem_t)(dlg, 0x418);
        send(tab, 0x1307, 2, (LPARAM)&it);        /* TCM_INSERTITEM, index 2 as in the original */
        CALL(void, __cdecl, 0x4080d0, (HWND, int))(dlg, 1);
        return 1;
    }
    case 0x111:
        if ((wp & 0xffff) == 1) IAT(0x807420, EndDialog_t)(dlg, 1);
        else if ((wp & 0xffff) == 2) IAT(0x807420, EndDialog_t)(dlg, 0);
        return 1;
    case 0x112:
        return 1;
    default:
        return 0;
    }
}

/* 0x40a500: tear down the Hgl state: window/context at 0x52b8c4, one handle at 0x456b84, and 3 pairs of handles at
 * 0x52f610 (32-byte stride) */
uint32_t __cdecl re_Hgl_Shutdown(void)
{
    if (M32(0x52b8c4) != 0) {
        IAT(0x52b844, fn_v)();
        IAT(0x8072d0, u32_p_t)(M32(0x52b8c4));
    }
    M32(0x52b8c4) = 0;
    if (M32(0x456b84) != 0) IAT(0x807434, u32_p_t)(M32(0x456b84));
    for (uint32_t *p = (uint32_t *)0x52f610; p < (uint32_t *)0x52f670; p += 8) {
        if (p[0] != 0) { IAT(0x8072f4, u32_p_t)(p[0]); p[0] = 0; }
        if (p[1] != 0) { IAT(0x8072f4, u32_p_t)(p[1]); p[1] = 0; }
    }
    return 0;
}

/* 0x40e7b0: remember the suspend state and tell the gfx layer */
uint32_t __cdecl re_Gfx_SetSuspend(uint32_t v)
{
    M32(0x459634) = v;
    return IAT(0x52b84c, u32_p_t)(v);
}

/* 0x40ec60: 16x16 marker box at (x+2, y+2) drawn with the blink sprite (tick % 8) */
void __cdecl re_Gfx_DrawMarkBox(int16_t x, int16_t y)
{
    float r[4];
    r[0] = (float)(x + 2);
    r[1] = (float)(y + 2);
    r[2] = (float)(x + 0x12);
    r[3] = (float)(y + 0x12);
    int idx = (int32_t)M32(0x4cf168) % 8;
    CALL(void, __cdecl, 0x445820, (const float *, uint32_t, int))(r, ((uint32_t *)0x4618f0)[idx], 0);
}

typedef DWORD (__stdcall *mci_t)(UINT, UINT, DWORD, void *);
typedef UINT  (__stdcall *settimer_t)(HWND, UINT, UINT, void *);

/* 0x412c60: CD audio: play track [0x46c418] (low byte) to [0x46c41c] with MCI_PLAY (MCI_FROM|MCI_TO); if the timer mode is on,
 * (re)start the poll timer and stamp the time. Always returns 0. */
int __cdecl re_Cd_Play(void)
{
    if (M32(0x46c414) == 0) return 0;
    int16_t trk = *(int16_t *)0x46c418;
    if (trk < 2) return 0;
    uint32_t parms[3];                            /* MCI_PLAY_PARMS: dwCallback (unused, no NOTIFY), dwFrom, dwTo */
    parms[0] = 0;
    parms[1] = (uint8_t)trk;
    parms[2] = M32(0x46c41c);
    IAT(0x8074a8, mci_t)(M32(0x52b47c), 0x806, 0xc, parms);
    if (M32(0x52b478) == 1) {
        *(uint16_t *)0x46c420 = (uint16_t)IAT(0x8073e4, settimer_t)((HWND)M32(0x52b87c), 1, M32(0x52b474), 0);
        uint32_t now = IAT(0x8074ac, u32_v_t)();
        M32(0x52b470) = 0;
        M32(0x52b46c) = now;
    }
    return 0;
}

/* ---- 0x42c860 Net_StartLobby ---- */
typedef int  (__stdcall *dp_start_t)(void *);
typedef void (__stdcall *dp_send_t)(void *, int);
typedef int  (__stdcall *dp_recv_t)(HWND, void *);
typedef void (__stdcall *dp_stop_t)(HWND);
#define DP_START IAT(0x4d4460, dp_start_t)
#define DP_SEND  IAT(0x4d446c, dp_send_t)
#define DP_RECV  IAT(0x4d4450, dp_recv_t)
#define DP_STOP  IAT(0x4d44b4, dp_stop_t)
#define TICKS()  IAT(0x8074ac, u32_v_t)()

/* Start (or leave) the lobby session. Host (0x489d88 == 1) sends a 0x34-byte settings message (type 0x20) and waits up to
 * 5 s for the 0x26 reply; the guest waits for the 0x20 message, applies it and answers 0x26 (0x10 bytes). On timeout the
 * session is dropped. (0x42c86c is the body of this function.) */
void __cdecl re_Net_StartLobby(void)
{
    if (M32(0x489d8c) == 1) {                     /* already in a session: leave it */
        Net_Unload();
        IAT(0x807444, u32_p_t)(M32(0x52b87c));    /* SetFocus */
        CALL(void, __cdecl, 0x436ec0, (void))();
        if (M32(0x459640) == 0 || M32(0x459644) != 0) IAT(0x8073e8, u32_p_t)(0);   /* PostQuitMessage */
        return;
    }
    M32(0x489d94) = M32(0x489da4);
    if (Net_LoadDpCtrl() != 0)
        IAT(0x807430, DialogBoxParam_t)((HINSTANCE)M32(0x52b8c0), (const char *)0x9d, (HWND)M32(0x52b87c), (void *)0x42d0c0, 0);
    M32(0x4d44e0) = M32(0x52b87c);
    M32(0x4d44e4) = M32(0x52b8c0);
    M32(0x4d44f0) = M32(0x489d7c);
    M32(0x4d44e8) = 0x18;
    M32(0x4d44ec) = 0x489d88;
    M32(0x4d44f4) = M32(0x489d94) != 0 ? M32(0x489d80) : M32(0x489d84);
    M32(0x4d44f8) = M32(0x489d94);
    M32(0x4d4504) = M32(0x459640);
    M32(0x4d44fc) = 5;
    M32(0x4d4500) = 0x489d90;
    M32(0x489d8c) = DP_START((void *)0x4d44e0);
    if (M32(0x489d8c) == 1) {
        M32(0x489d98) = 1;
        M32(0x4d44b8) = M32(0x786ab4);
        *(uint8_t *)0x4d4508 = PB(0x7869f0, 0);
        *(uint8_t *)0x4d4475 = PB(0x7869f0, 1);
        *(uint8_t *)0x4d444c = PB(0x7869f0, 2);
        *(uint8_t *)0x4d4474 = PB(0x786aa0, 7);
        *(uint8_t *)0x4d44cc = PB(0x786aa0, 8);
        *(uint8_t *)0x4d44bc = PB(0x786aa0, 3);
        *(uint8_t *)0x4d44a8 = PB(0x786aa8, 2);
        *(uint8_t *)0x4d44a9 = PB(0x786aac, 2);
        *(uint8_t *)0x4d4458 = PB(0x786aa8, 1);
        *(uint8_t *)0x4d4459 = PB(0x786aac, 1);
        M32(0x4d44ac) = M32(0x4cf168);
        M32(0x4d4470) = M32(0x455758);
        M32(0x4d4448) = M32(0x455760);
        *(uint8_t *)0x4d4468 = *(uint8_t *)0x52b483;
        uint32_t msg[13];
        HWND hwnd;
        uint32_t deadline;
        int timeout = 0;
        if (M32(0x489d88) == 1) {                 /* host */
            msg[0] = 0x20; msg[1] = 0x34;
            msg[2] = M32(0x786ab4);
            msg[3] = (int32_t)(int8_t)PB(0x7869f0, 0);
            msg[4] = (int32_t)(int8_t)PB(0x7869f0, 1);
            msg[5] = (int32_t)(int8_t)PB(0x7869f0, 2);
            msg[6] = (int32_t)(int8_t)PB(0x786aa0, 7);
            msg[7] = (int32_t)(int8_t)PB(0x786aa0, 8);
            msg[8] = (int32_t)(int8_t)PB(0x786aa0, 3);
            msg[9]  = PB(0x786aa8, 2);
            msg[10] = PB(0x786aac, 2);
            msg[11] = PB(0x786aa8, 1);
            msg[12] = PB(0x786aac, 1);
            DP_SEND(msg, 0x34);
            deadline = TICKS() + 5000;
            for (;;) {
                hwnd = (HWND)M32(0x52b87c);
                if (DP_RECV(hwnd, msg) != 0) {
                    if (msg[0] != 0x26) continue;
                    M32(0x459640) = msg[2];
                    CALL(void, __cdecl, 0x436ec0, (void))();
                    break;
                }
                if (TICKS() >= deadline) { timeout = 1; break; }
            }
        } else {                                  /* guest */
            deadline = TICKS() + 5000;
            for (;;) {
                hwnd = (HWND)M32(0x52b87c);
                if (DP_RECV(hwnd, msg) != 0) {
                    if (msg[0] != 0x20) continue;
                    M32(0x786ab4) = msg[2];
                    PB(0x7869f0, 0) = (uint8_t)msg[3];
                    PB(0x7869f0, 1) = (uint8_t)msg[4];
                    PB(0x7869f0, 2) = (uint8_t)msg[5];
                    PB(0x786aa0, 7) = (uint8_t)msg[6];
                    PB(0x786aa0, 8) = (uint8_t)msg[7];
                    PB(0x786aa0, 3) = (uint8_t)msg[8];
                    PB(0x786aa8, 2) = (uint8_t)msg[9];
                    PB(0x786aac, 2) = (uint8_t)msg[10];
                    PB(0x786aa8, 1) = (uint8_t)msg[11];
                    PB(0x786aac, 1) = (uint8_t)msg[12];
                    msg[0] = 0x26; msg[1] = 0x10;
                    msg[2] = M32(0x459640);
                    DP_SEND(msg, 0x10);
                    CALL(void, __cdecl, 0x436ec0, (void))();
                    break;
                }
                if (TICKS() >= deadline) { timeout = 1; break; }
            }
        }
        if (timeout) {
            DP_STOP((HWND)M32(0x52b87c));
            M32(0x489d8c) = 0;
            CALL(void, __cdecl, 0x42d2c0, (void))();
        }
        M32(0x455760) = 1;
        M32(0x4cf168) = 0;
        M32(0x455758) = 0;
        *(uint8_t *)0x52b483 = 0;
    } else if (M32(0x459640) == 0 || M32(0x459644) != 0) {
        IAT(0x8073e8, u32_p_t)(0);                /* PostQuitMessage */
    }
    IAT(0x807444, u32_p_t)(M32(0x52b87c));        /* SetFocus */
}

typedef HRESULT (__stdcall *com_t)(void *);
#define VT(o, slot) ((com_t)(uintptr_t)(*(void ***)(o))[slot])

/* 0x4335f0: acquire (flag != 0) or unacquire the two DirectInput devices at 0x4ced84 / 0x4cee54. Always returns 1. */
int __cdecl re_DInput_Acquire(int flag)
{
    void *dev = (void *)M32(0x4ced84);
    if (flag != 0) {
        if (dev != 0) M32(0x4cee18) = VT(dev, 7)(dev);        /* Acquire */
        dev = (void *)M32(0x4cee54);
        if (dev != 0) M32(0x4cee18) = VT(dev, 7)(dev);
    } else {
        if (dev != 0) {
            VT(dev, 8)(dev);                                  /* Unacquire */
            M32(0x4cee18) = 0x8007001e;
        }
        dev = (void *)M32(0x4cee54);
        if (dev != 0) {
            VT(dev, 8)(dev);
            M32(0x4cebe8) = 0x8007001e;
        }
    }
    return 1;
}

/* 0x433660: unacquire and release both devices, release the object at 0x4cee5c, close the handle at 0x4cee88 */
void __cdecl re_DInput_Shutdown(void)
{
    void *dev = (void *)M32(0x4ced84);
    if (dev != 0) {
        VT(dev, 8)(dev);
        dev = (void *)M32(0x4ced84);
        VT(dev, 2)(dev);                                      /* Release */
        M32(0x4ced84) = 0;
    }
    dev = (void *)M32(0x4cee54);
    if (dev != 0) {
        VT(dev, 8)(dev);
        dev = (void *)M32(0x4cee54);
        VT(dev, 2)(dev);
        M32(0x4cee54) = 0;
    }
    dev = (void *)M32(0x4cee5c);
    if (dev != 0) {
        VT(dev, 2)(dev);
        M32(0x4cee5c) = 0;
    }
    if (M32(0x4cee88) != 0) {
        IAT(0x8072d8, u32_p_t)(M32(0x4cee88));
        M32(0x4cee88) = 0;
    }
}
