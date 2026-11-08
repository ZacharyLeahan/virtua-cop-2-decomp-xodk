/* Lane MISC batch misc-b48 (menus coverage): the settings dialog and the menu-command helpers, reached only by the
 * `menus` recording (WM_COMMAND injection through src/harness/wmcmd.c).
 *
 *  - 0x405130 opens the settings dialog (modal, template picked by language), 0x405250 is its dialog proc (__stdcall).
 *    Tab 0/1/2 show different control groups (0x405170: id lists at 0x455768 / 0x4557c0 / 0x4557f8, 0 terminated).
 *    The dialog edits the config globals at 0x4cea.. / 0x4ceb.. (all dwords) through the radio/combo helpers
 *    0x4059f0 / 0x405e30 / 0x405f50 (CheckRadioButton), 0x405bc0 + 0x405ca0 (fill the combos from string tables)
 *    and 0x405cf0 (select the current values).
 *  - 0x406eb0 Config_SaveIni writes vcop2.ini with WritePrivateProfileStringA (every value goes through the
 *    static-buffer itoa at 0x407a60); 0x4079e0 writes a run of bytes as "<key>_<index>" keys.
 *  - 0x407b30 refreshes the check marks / enabled states of the main menu.
 * Win32 calls go through the EXE's IAT slots. Every function is clean C. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include <string.h>
#include "sys.h"

#define MEM32(a)  MEM(int32_t, a)
#define I32(a)    MEM(int32_t, a)
#define U8(a)     (*(uint8_t *)(uintptr_t)(a))
#define S8(a)     (*(int8_t *)(uintptr_t)(a))
#define IAT(a, T) ((T)(uintptr_t)MEM32(a))
#define STR(a)    ((const char *)(uintptr_t)(a))

typedef LRESULT (__stdcall *t_SendMessageA)(HWND, UINT, WPARAM, LPARAM);
typedef HWND    (__stdcall *t_GetDlgItem)(HWND, int);
typedef BOOL    (__stdcall *t_ShowWindow)(HWND, int);
typedef BOOL    (__stdcall *t_CheckRadio)(HWND, int, int, int);
typedef BOOL    (__stdcall *t_PostMessageA)(HWND, UINT, WPARAM, LPARAM);
typedef BOOL    (__stdcall *t_EndDialog)(HWND, INT_PTR);
typedef INT_PTR (__stdcall *t_DialogBoxParamA)(HINSTANCE, const char *, HWND, void *, LPARAM);
typedef HMENU   (__stdcall *t_GetMenu)(HWND);
typedef DWORD   (__stdcall *t_CheckMenuItem)(HMENU, UINT, UINT);
typedef BOOL    (__stdcall *t_EnableMenuItem)(HMENU, UINT, UINT);
typedef BOOL    (__stdcall *t_WritePPS)(const char *, const char *, const char *, const char *);
typedef int     (__cdecl   *t_wsprintfA)(char *, const char *, ...);

#define SendMessageA_(h, m, w, l)  IAT(0x807424, t_SendMessageA)(h, m, w, l)
#define GetDlgItem_(h, id)         IAT(0x807428, t_GetDlgItem)(h, id)
#define ShowWindow_(h, n)          IAT(0x80742c, t_ShowWindow)(h, n)
#define CheckRadio_(h, a, b, c)    IAT(0x807468, t_CheckRadio)(h, a, b, c)
#define WPP(s, k, v, f)            IAT(0x8072fc, t_WritePPS)(s, k, v, f)

#define G_HWND     ((HWND)(uintptr_t)MEM32(0x52b87c))
#define G_HINST    ((HINSTANCE)(uintptr_t)MEM32(0x52b8c0))
#define LANGIDX    MEM32(0x52b8dc)
#define CFG()      MEM32(0x786aa0)       /* config block: byte 0 = extra mode, 1 = language, 3 = mirror, 7 = VC1 mode, 8 = big head, 9 = clear count */
#define P_DIFF     MEM32(0x7869f0)       /* bytes: difficulty, continues, sight off */
#define P1()       MEM32(0x786aa8)       /* player 1 / 2 blocks: byte 1 = life, 2 = gun extension */
#define P2()       MEM32(0x786aac)

typedef void (__cdecl *fn_v)(void);
typedef void (__cdecl *fn_h)(HWND);
typedef int  (__cdecl *fn_hp)(HWND, const int *);
typedef const char *(__cdecl *fn_itoa)(int);

static const char *itoa_(int v) { return ((fn_itoa)(uintptr_t)0x407a60)(v); }   /* static-buffer decimal string */
#define PUT(sec, key, val)  WPP(STR(sec), STR(key), itoa_((int)(val)), ini)

#define RADIO_A(h)   ((fn_h)(uintptr_t)0x4059f0)(h)
#define FILL_ALL(h)  ((fn_h)(uintptr_t)0x405bc0)(h)
#define FILL_ONE(h, t) ((fn_hp)(uintptr_t)0x405ca0)(h, t)
#define SEL_ALL(h)   ((fn_h)(uintptr_t)0x405cf0)(h)
#define RADIO_B(h)   ((fn_h)(uintptr_t)0x405e30)(h)
#define RADIO_C(h)   ((fn_h)(uintptr_t)0x405f50)(h)
#define SHOW_TAB(h, n) ((void (__cdecl *)(HWND, int))(uintptr_t)0x405170)(h, n)

/* 0x405130: suspend the renderer and run the settings dialog (template string chosen by language) */
void __cdecl re_Cfg_RunSettingsDlg(void)
{
    Gfx_SetSuspend(1);
    IAT(0x807430, t_DialogBoxParamA)(G_HINST, (const char *)(uintptr_t)MEM32(0x455630 + LANGIDX * 4), G_HWND,
                                     (void *)0x405250, 0);
}

/* 0x405170: show the controls of tab n (ids in the three 0-terminated lists), hide the others; button 0x417 is hidden on tab 2 */
void __cdecl re_Cfg_ShowTabControls(HWND dlg, int tab)
{
    static const uint32_t lists[3] = { 0x455768, 0x4557c0, 0x4557f8 };
    for (int t = 0; t < 3; t++) {
        const int *id = (const int *)(uintptr_t)lists[t];
        int show = (tab == t) ? 5 : 0;
        if (*id != 0) {
            do {
                ShowWindow_(GetDlgItem_(dlg, *id), show);
                id++;
            } while (*id != 0);
        }
    }
    ShowWindow_(GetDlgItem_(dlg, 0x417), (tab == 2) ? 0 : 5);
}

/* 0x4059f0: radio groups 0x438/0x439, 0x434/0x435, 0x436/0x437 */
void __cdecl re_Cfg_CheckRadiosA(HWND dlg)
{
    CheckRadio_(dlg, 0x438, 0x439, MEM32(0x4ceb78) + 0x438);
    CheckRadio_(dlg, 0x434, 0x435, MEM32(0x4ceb6c) + 0x434);
    CheckRadio_(dlg, 0x436, 0x437, MEM32(0x4ceab8) + 0x436);
}

/* 0x405e30: radio groups 0x42f/0x430, 0x43e/0x43f, 0x43c/0x43d, 0x43a/0x43b */
void __cdecl re_Cfg_CheckRadiosB(HWND dlg)
{
    CheckRadio_(dlg, 0x42f, 0x430, MEM32(0x4ceb60) + 0x42f);
    CheckRadio_(dlg, 0x43e, 0x43f, MEM32(0x4ceb70) + 0x43e);
    CheckRadio_(dlg, 0x43c, 0x43d, MEM32(0x4ceb58) + 0x43c);
    CheckRadio_(dlg, 0x43a, 0x43b, MEM32(0x4ceb68) + 0x43a);
}

/* 0x405f50: radio groups 0x429/0x42a, 0x42b/0x42c, 0x42d/0x42e, 0x431/0x432 */
void __cdecl re_Cfg_CheckRadiosC(HWND dlg)
{
    CheckRadio_(dlg, 0x429, 0x42a, MEM32(0x4ceb74) + 0x429);
    CheckRadio_(dlg, 0x42b, 0x42c, MEM32(0x4ceb64) + 0x42b);
    CheckRadio_(dlg, 0x42d, 0x42e, MEM32(0x4cead0) + 0x42d);
    CheckRadio_(dlg, 0x431, 0x432, MEM32(0x4ceacc) + 0x431);
}

/* 0x405ca0: reset a combo box (CB_RESETCONTENT) and add the 0-terminated string pointers (CB_ADDSTRING); returns the count */
int __cdecl re_Cfg_FillCombo(HWND combo, const int *strs)
{
    int n = 0;
    SendMessageA_(combo, 0x14b, 0, 0);
    while (*strs != 0) {
        LPARAM s = *strs;
        strs++;
        n++;
        SendMessageA_(combo, 0x143, 0, s);
    }
    return n;
}

/* 0x405bc0: fill the six combos from the string tables (language / mode dependent) */
void __cdecl re_Cfg_FillCombos(HWND dlg)
{
    FILL_ONE(GetDlgItem_(dlg, 0x420), (const int *)(uintptr_t)(0x455360 + LANGIDX * 12));
    FILL_ONE(GetDlgItem_(dlg, 0x422), (const int *)(uintptr_t)0x455520);
    FILL_ONE(GetDlgItem_(dlg, 0x421), (const int *)(uintptr_t)0x455520);
    FILL_ONE(GetDlgItem_(dlg, 0x41f), (const int *)(uintptr_t)0x4555a0);
    FILL_ONE(GetDlgItem_(dlg, 0x423), (const int *)(uintptr_t)0x4555a0);
    if (S8(CFG()) == 2)
        FILL_ONE(GetDlgItem_(dlg, 0x424), (const int *)(uintptr_t)(0x455430 + LANGIDX * 48));
    else
        FILL_ONE(GetDlgItem_(dlg, 0x424), (const int *)(uintptr_t)(0x4553a0 + LANGIDX * 28));
}

/* 0x405cf0: CB_SETCURSEL each combo to its config value */
void __cdecl re_Cfg_SelectCombos(HWND dlg)
{
    SendMessageA_(GetDlgItem_(dlg, 0x420), 0x14e, MEM32(0x4cead4), 0);
    SendMessageA_(GetDlgItem_(dlg, 0x422), 0x14e, MEM32(0x4ceab0), 0);
    SendMessageA_(GetDlgItem_(dlg, 0x421), 0x14e, MEM32(0x4ceab4), 0);
    SendMessageA_(GetDlgItem_(dlg, 0x41f), 0x14e, MEM32(0x4ceaa8), 0);
    SendMessageA_(GetDlgItem_(dlg, 0x423), 0x14e, MEM32(0x4ceaac), 0);
    SendMessageA_(GetDlgItem_(dlg, 0x424), 0x14e, MEM32(0x4ceb5c), 0);
}

/* 0x405250: settings dialog proc. WM_NOTIFY (tab changed) switches the control group, WM_INITDIALOG loads the config
 * pointers and fills the tab/combos/radios, WM_COMMAND edits the config globals. */
int __stdcall re_Cfg_SettingsDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case 0x48:                                   /* WM_COPYGLOBALDATA-range message: answered with -1 for wParam 1 */
        if (wp == 1) return -1;
        break;
    default:
        return 0;
    case 0x4e:                                   /* WM_NOTIFY: TCN_SELCHANGE (-551) */
        if (((int *)lp)[2] == -0x227) {
            MEM32(0x455838) = (int)SendMessageA_((HWND)(uintptr_t)((int *)lp)[0], 0x130b, 0, 0);   /* TCM_GETCURSEL */
            SHOW_TAB(dlg, MEM32(0x455838));
        }
        break;
    case 0x110: {                                /* WM_INITDIALOG */
        int tci[7];
        MEM32(0x7869f0) = 0x4cf944;
        MEM32(0x786aa0) = 0x4cfa04;
        MEM32(0x786aa8) = 0x4cf948;
        MEM32(0x786aac) = 0x4cf956;
        MEM32(0x786a98) = 0x4cfa10;
        MEM32(0x786a90) = 0x4cf964;
        MEM32(0x786a94) = 0x4cf9b4;
        MEM32(0x455838) = 0;
        SendMessageA_(GetDlgItem_(dlg, 0x418), 0x1309, 0, 0);          /* TCM_DELETEALLITEMS */
        for (int i = 0; i < 7; i++) tci[i] = 0;
        tci[0] = 1;                                                      /* TCIF_TEXT */
        tci[3] = MEM32(0x4555c8 + LANGIDX * 4);                          /* pszText */
        SendMessageA_(GetDlgItem_(dlg, 0x418), 0x1307, 0, (LPARAM)tci);  /* TCM_INSERTITEM */
        if (S8(CFG()) != 0) {
            tci[3] = MEM32(0x4555e0 + LANGIDX * 4);
            SendMessageA_(GetDlgItem_(dlg, 0x418), 0x1307, 1, (LPARAM)tci);
            if (S8(CFG()) > 1) {
                tci[3] = MEM32(0x4555f8 + LANGIDX * 4);
                SendMessageA_(GetDlgItem_(dlg, 0x418), 0x1307, 2, (LPARAM)tci);
            }
        }
        SHOW_TAB(dlg, MEM32(0x455838));
        ((fn_v)(uintptr_t)0x405a50)();
        RADIO_A(dlg);
        FILL_ALL(dlg);
        SEL_ALL(dlg);
        ((fn_v)(uintptr_t)0x405da0)();
        RADIO_B(dlg);
        ((fn_v)(uintptr_t)0x405ea0)();
        RADIO_C(dlg);
        break;
    }
    case 0x111: {                                /* WM_COMMAND */
        unsigned id = wp & 0xffff;
        if (id < 0x418) {
            if (id == 0x417) {                   /* "defaults" button: tab 0 or the others */
                if (MEM32(0x455838) == 0) {
                    MEM32(0x4ceb6c) = 0;
                    MEM32(0x4cead4) = 0;
                    MEM32(0x4ceb5c) = 5;
                    MEM32(0x4ceb78) = 0;
                    MEM32(0x4ceaa8) = 3;
                    MEM32(0x4ceaac) = 3;
                    MEM32(0x4ceab8) = 1;
                    MEM32(0x4ceab0) = 9;
                    MEM32(0x4ceab4) = 9;
                    RADIO_A(dlg);
                    SEL_ALL(dlg);
                } else {
                    MEM32(0x4ceb60) = 1;
                    MEM32(0x4ceb58) = 1;
                    MEM32(0x4ceb70) = 1;
                    MEM32(0x4ceb68) = 0;
                    RADIO_B(dlg);
                }
            } else if (id == 1) {                /* OK: store, save, ask the main window to refresh, close */
                ((fn_v)(uintptr_t)0x405b20)();
                ((fn_v)(uintptr_t)0x405df0)();
                ((fn_v)(uintptr_t)0x405ed0)();
                IAT(0x80741c, t_PostMessageA)(G_HWND, 0x111, 0x9c42, 0);
                IAT(0x807420, t_EndDialog)(dlg, 1);
            } else if (id == 2) {
                IAT(0x807420, t_EndDialog)(dlg, 0);
            }
        } else {
            switch (id) {
            case 0x41f: case 0x420: case 0x421: case 0x422: case 0x423: case 0x424: {
                unsigned code = wp >> 16;
                if (code == 8 || code == 10) {   /* CBN_CLOSEUP / CBN_SELENDCANCEL: take the combo's selection */
                    HWND cb = (HWND)lp;
                    WPARAM sel = (WPARAM)SendMessageA_(cb, 0x147, 0, 0);   /* CB_GETCURSEL */
                    SendMessageA_(cb, 0x14e, sel, 0);                       /* CB_SETCURSEL */
                    switch (id) {
                    case 0x41f: MEM32(0x4ceaa8) = (int)sel; break;
                    case 0x420: MEM32(0x4cead4) = (int)sel; break;
                    case 0x421: MEM32(0x4ceab4) = (int)sel; break;
                    case 0x422: MEM32(0x4ceab0) = (int)sel; break;
                    case 0x423: MEM32(0x4ceaac) = (int)sel; break;
                    case 0x424: MEM32(0x4ceb5c) = (int)sel; break;
                    }
                }
                break;
            }
            /* radio buttons: id -> (variable, value, refresh group) */
            case 0x429: MEM32(0x4ceb74) = 0; RADIO_C(dlg); break;
            case 0x42a: MEM32(0x4ceb74) = 1; RADIO_C(dlg); break;
            case 0x42b: MEM32(0x4ceb64) = 0; RADIO_C(dlg); break;
            case 0x42c: MEM32(0x4ceb64) = 1; RADIO_C(dlg); break;
            case 0x42d: MEM32(0x4cead0) = 0; RADIO_C(dlg); break;
            case 0x42e: MEM32(0x4cead0) = 1; RADIO_C(dlg); break;
            case 0x42f: MEM32(0x4ceb60) = 0; RADIO_B(dlg); break;
            case 0x430: MEM32(0x4ceb60) = 1; RADIO_B(dlg); break;
            case 0x431: MEM32(0x4ceacc) = 0; RADIO_C(dlg); break;
            case 0x432: MEM32(0x4ceacc) = 1; RADIO_C(dlg); break;
            case 0x434: MEM32(0x4ceb6c) = 0; RADIO_A(dlg); break;
            case 0x435: MEM32(0x4ceb6c) = 1; RADIO_A(dlg); break;
            case 0x436: MEM32(0x4ceab8) = 0; RADIO_A(dlg); break;
            case 0x437: MEM32(0x4ceab8) = 1; RADIO_A(dlg); break;
            case 0x438: MEM32(0x4ceb78) = 0; RADIO_A(dlg); break;
            case 0x439: MEM32(0x4ceb78) = 1; RADIO_A(dlg); break;
            case 0x43a: MEM32(0x4ceb68) = 0; RADIO_B(dlg); break;
            case 0x43b: MEM32(0x4ceb68) = 1; RADIO_B(dlg); break;
            case 0x43c: MEM32(0x4ceb58) = 0; RADIO_B(dlg); break;
            case 0x43d: MEM32(0x4ceb58) = 1; RADIO_B(dlg); break;
            case 0x43e: MEM32(0x4ceb70) = 0; RADIO_B(dlg); break;
            case 0x43f: MEM32(0x4ceb70) = 1; RADIO_B(dlg); break;
            }
        }
        break;
    }
    case 0x112:                                  /* WM_SYSCOMMAND (0xf140 = screensaver): handled, same result */
        break;
    }
    return 1;
}

/* 0x4079e0: write `count` bytes at base as "<key>_<i>" values into [section] of the ini file */
void __cdecl re_Cfg_SaveBytes(const uint8_t *base, const char *ini, const char *section, const char *key, int count)
{
    char buf[256];
    for (int i = 0; i < count; i++) {
        IAT(0x807458, t_wsprintfA)(buf, STR(0x455dc0), key, i);          /* "%s_%d" */
        WPP(section, buf, itoa_(base[i]), ini);
    }
}
#define SaveBytes(base, f, sec, key, n) ((void (__cdecl *)(int, const char *, int, int, int))(uintptr_t)0x4079e0)(base, f, sec, key, n)

/* 0x406eb0: write vcop2.ini; returns 1 */
int __cdecl re_Config_SaveIni(void)
{
    char buf[256];
    uint8_t vc1[8], vc2[8];
    const char *ini = ((const char *(__cdecl *)(HINSTANCE, const char *))(uintptr_t)0x405fc0)(G_HINST, STR(0x455da8));
    int i, j;
    PUT(0x455d94, 0x455d9c, I32(0x459618));
    PUT(0x455d94, 0x455d8c, I32(0x459614));
    PUT(0x455d04, 0x455d14, I32(0x48f8b8));
    PUT(0x455d04, 0x455d00, I32(0x48f8bc));
    PUT(0x455cec, 0x455cf8, U8(0x4d4290));
    PUT(0x455cec, 0x455ce4, U8(0x4d4291));
    PUT(0x455cec, 0x455cdc, U8(0x4d4292));
    PUT(0x455cec, 0x455cd4, U8(0x4d4293));
    PUT(0x455cec, 0x455ccc, U8(0x4d4294));
    PUT(0x455cec, 0x455cc0, U8(0x4d4295));
    PUT(0x455cec, 0x455cb4, U8(0x4d4296));
    PUT(0x455cec, 0x455cac, U8(0x4d4297));
    PUT(0x455cec, 0x455ca4, U8(0x4d4298));
    PUT(0x455cec, 0x455c9c, U8(0x4d4299));
    PUT(0x455cec, 0x455c94, U8(0x4d429a));
    PUT(0x455cec, 0x455c8c, U8(0x4d429b));
    PUT(0x455cec, 0x455c84, U8(0x4d429c));
    PUT(0x455cec, 0x455c78, U8(0x4d429d));
    PUT(0x455cec, 0x455c6c, U8(0x4d429e));
    PUT(0x455cec, 0x455c64, U8(0x4d429f));
    PUT(0x455c50, 0x455c5c, U8(0x4d4268));
    PUT(0x455c50, 0x455c48, U8(0x4d4269));
    PUT(0x455c50, 0x455c40, U8(0x4d426a));
    PUT(0x455c2c, 0x455c38, U8(0x4d4278));
    PUT(0x455c2c, 0x455cb4, U8(0x4d4279));
    PUT(0x455c2c, 0x455cc0, U8(0x4d427a));
    PUT(0x455c2c, 0x455cac, U8(0x4d427b));
    PUT(0x455c2c, 0x455c24, U8(0x4d427c));
    PUT(0x455c2c, 0x455c6c, U8(0x4d427d));
    PUT(0x455c2c, 0x455c78, U8(0x4d427e));
    PUT(0x455c2c, 0x455c64, U8(0x4d427f));
    PUT(0x455c18, 0x455c38, U8(0x4d4280));
    PUT(0x455c18, 0x455cb4, U8(0x4d4281));
    PUT(0x455c18, 0x455c10, U8(0x4d4282));
    PUT(0x455c18, 0x455cac, U8(0x4d4283));
    PUT(0x455c18, 0x455c24, U8(0x4d4284));
    PUT(0x455c18, 0x455c6c, U8(0x4d4285));
    PUT(0x455c18, 0x455c08, U8(0x4d4286));
    PUT(0x455c18, 0x455c64, U8(0x4d4287));
    PUT(0x455bf8, 0x455c38, U8(0x4d4270));
    PUT(0x455bf8, 0x455cb4, U8(0x4d4271));
    PUT(0x455bf8, 0x455c10, U8(0x4d4272));
    PUT(0x455bf8, 0x455c24, U8(0x4d4273));
    PUT(0x455bf8, 0x455c6c, U8(0x4d4274));
    PUT(0x455bf8, 0x455c08, U8(0x4d4275));
    PUT(0x455be8, 0x455c38, U8(0x4d4260));
    PUT(0x455be8, 0x455cb4, U8(0x4d4261));
    PUT(0x455be8, 0x455cc0, U8(0x4d4262));
    PUT(0x455be8, 0x455c10, U8(0x4d4263));
    PUT(0x455be8, 0x455c24, U8(0x4d4264));
    PUT(0x455be8, 0x455c6c, U8(0x4d4265));
    PUT(0x455be8, 0x455c78, U8(0x4d4266));
    PUT(0x455be8, 0x455c08, U8(0x4d4267));
    PUT(0x455bd0, 0x455bb8, S8(P_DIFF));
    if (S8(P_DIFF + 1) == -1) S8(P_DIFF + 1) = 10;
    PUT(0x455bd0, 0x455bac, S8(P_DIFF + 1));
    PUT(0x455bd0, 0x455ba0, S8(P_DIFF + 2));
    PUT(0x455bd0, 0x455dd4, S8(CFG() + 1));
    PUT(0x455bd0, 0x455b90, S8(CFG() + 7));
    PUT(0x455bd0, 0x455b84, S8(CFG() + 9));
    PUT(0x455bd0, 0x455b34, U8(P1() + 1));
    PUT(0x455bd0, 0x455b2c, U8(P2() + 1));
    PUT(0x455bd0, 0x455bdc, U8(P1() + 2));
    PUT(0x455bd0, 0x455bc4, U8(P2() + 2));
    SaveBytes(MEM32(0x786a98) + 0, ini, 0x455b10, 0x455b1c, 4);   /* BookKeep NumberOfGame */
    SaveBytes(MEM32(0x786a98) + 4, ini, 0x455b10, 0x455b00, 4);   /* TotalGameTime */
    SaveBytes(MEM32(0x786a98) + 0xc, ini, 0x455b10, 0x455af0, 4); /* LongestGameTime */
    SaveBytes(MEM32(0x786a98) + 0x10, ini, 0x455b10, 0x455adc, 4); /* ShortestGameTime */
    SaveBytes(MEM32(0x786a98) + 0x14, ini, 0x455b10, 0x455ad4, 4); /* Games */
    if (S8(CFG()) != 0) {
        PUT(0x455bd0, 0x455b98, S8(CFG()));
        PUT(0x455928, 0x455b7c, S8(CFG() + 3));
        PUT(0x455928, 0x455b74, S8(CFG() + 8));
        PUT(0x455928, 0x455b6c, U8(0x52b483));
        PUT(0x455928, 0x455b64, I32(0x455758));
        if (S8(CFG()) == 2) {
            PUT(0x4558fc, 0x455b60, I32(0x455760));
            PUT(0x4558fc, 0x455b54, I32(0x455750));
            PUT(0x4558fc, 0x455b48, I32(0x45574c));
            PUT(0x4558fc, 0x455b3c, I32(0x455754));
        }
    }
    WPP(STR(0x455d4c), STR(0x455d5c), STR(MEM32(0x52f604)), ini);   /* GraphicDevice: Dllname */
    WPP(STR(0x455d4c), STR(0x455d38), STR(MEM32(0x52f600)), ini);   /* Devicename */
    IAT(0x807458, t_wsprintfA)(buf, STR(0x455dd0), MEM32(0x52b88c));
    WPP(STR(0x455d4c), STR(0x455d18), buf, ini);
    if (MEM32(0x52b88c) == 0) {
        WPP(STR(0x455d4c), STR(0x455d30), STR(0x455dcc), ini);       /* Width */
        WPP(STR(0x455d4c), STR(0x455d28), STR(0x455dc8), ini);       /* Height */
        WPP(STR(0x455d4c), STR(0x455d20), STR(0x455978), ini);       /* Color */
    } else {
        IAT(0x807458, t_wsprintfA)(buf, STR(0x455dd0), MEM32(0x52b880));
        WPP(STR(0x455d4c), STR(0x455d30), buf, ini);
        IAT(0x807458, t_wsprintfA)(buf, STR(0x455dd0), MEM32(0x52b884));
        WPP(STR(0x455d4c), STR(0x455d28), buf, ini);
        IAT(0x807458, t_wsprintfA)(buf, STR(0x455dd0), MEM32(0x52b888));
        WPP(STR(0x455d4c), STR(0x455d20), buf, ini);
    }
    for (i = 0; i < 10; i++) {                   /* per-stage VC1_i_j / VC2_i_j flags */
        memcpy(vc1, (const void *)(uintptr_t)(MEM32(0x786a94) + i * 8), 8);
        memcpy(vc2, (const void *)(uintptr_t)(MEM32(0x786a90) + i * 8), 8);
        for (j = 0; j < 8; j++) {
            IAT(0x807458, t_wsprintfA)(buf, STR(0x455ab8), i, j);    /* "VC1_%d_%d" */
            WPP(STR(0x455ac4), buf, itoa_(vc1[j]), ini);
            IAT(0x807458, t_wsprintfA)(buf, STR(0x455aac), i, j);    /* "VC2_%d_%d" */
            WPP(STR(0x455ac4), buf, itoa_(vc2[j]), ini);
        }
    }
    return 1;
}

/* 0x407b30: refresh the main menu: check marks (frame skip 0x9c4c, shading 0x9c53) and enabled states per game mode
 * (word at 0x4cf1b4). Returns 0 when the helper at 0x407b00 says 0, else 1. */
int __cdecl re_Cfg_UpdateMenu(void)
{
    HMENU menu = IAT(0x80744c, t_GetMenu)(G_HWND);
    uint16_t mode;
    int r;
    IAT(0x80745c, t_CheckMenuItem)(IAT(0x80744c, t_GetMenu)(G_HWND), 0x9c4c, I32(0x459618) ? 8 : 0);
    IAT(0x80745c, t_CheckMenuItem)(IAT(0x80744c, t_GetMenu)(G_HWND), 0x9c53, I32(0x459614) ? 8 : 0);
    mode = MEM(uint16_t, 0x4cf1b4);
    IAT(0x807460, t_EnableMenuItem)(menu, 0x9c42, (mode == 3 || mode == 4) ? 1 : 0);
    if (mode == 7 && MEM(uint16_t, 0x4cf120) == 0x11) {
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c4e, 1);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c4f, 1);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c50, 1);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c46, 1);
    } else {
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c4e, 0);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c4f, 0);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c50, 0);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c46, 0);
    }
    r = ((int (__cdecl *)(void))(uintptr_t)0x407b00)();
    if (r == 0) {
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c48, 1);
        IAT(0x807460, t_EnableMenuItem)(menu, 0x9c51, 0);
        return 0;
    }
    IAT(0x807460, t_EnableMenuItem)(menu, 0x9c48, 0);
    IAT(0x807460, t_EnableMenuItem)(menu, 0x9c51, 1);
    return 1;
}
