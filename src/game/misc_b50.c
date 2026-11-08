/* Lane MISC batch misc-b50 (menus coverage): the device/key-config dialogs behind the settings menu command
 * (src/harness/wmcmd.c injects the WM_COMMAND), plus Snd_Shutdown and the DirectSound pause/resume toggle.
 *
 *  - 0x4336e0: runs the "device select" dialog (0x433a70) and then, by the chosen mode pair [0x48f8b8]/[0x48f8bc], the
 *    key-config (0x434350), pad-config (0x434780), 0x435510, 0x434b80, 0x435c00 / 0x436060 dialogs. Those procs that are
 *    not in this batch are passed as their original addresses.
 *  - 0x433a70 device dialog proc + helpers 0x4340b0 (mode -> radio ids), 0x4341b0 (CheckRadioButton x2), 0x4341f0 (radio
 *    ids -> mode), 0x433fa0 (enable/disable controls).
 *  - 0x434350 key-config proc (16 combo boxes 0x407.., each action must map to a distinct key) + helpers 0x434310,
 *    0x434640/0x4346b0 (key code <-> table index), 0x434670/0x434690 (load/store the 16 keys), 0x4346c0/0x434710
 *    (fill the combos), 0x434760 (is key already used).
 *  - 0x434780 two-combo proc (0x41e/0x41f) + 0x434a90 / 0x434ab0 / 0x434b40.
 *  - 0x437d70 Snd_Shutdown, 0x438ca0 DirectSound buffer pause/resume toggle (status flags: 1 playing, 4 looping;
 *    buffer table entries are 12 bytes, 40 of them, flag 0x80000000 = "was looping when paused").
 * All win32 calls go through the EXE's IAT slots (0x8072xx..0x8074xx), all clean C. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define M32(a)   MEM(uint32_t, a)
#define M8(a)    MEM(uint8_t, a)
#define IAT(a, T) ((T)(uintptr_t)M32(a))

typedef int   (__stdcall *EndDialog_t)(HWND, int);
typedef LONG  (__stdcall *SendMessage_t)(HWND, UINT, WPARAM, LPARAM);
typedef HWND  (__stdcall *GetDlgItem_t)(HWND, int);
typedef int   (__stdcall *DialogBoxParam_t)(HINSTANCE, const char *, HWND, void *, LPARAM);
typedef BOOL  (__stdcall *EnableWindow_t)(HWND, BOOL);
typedef BOOL  (__stdcall *CheckRadioButton_t)(HWND, int, int, int);
typedef BOOL  (__stdcall *DeviceIoControl_t)(HANDLE, DWORD, void *, DWORD, void *, DWORD, DWORD *, void *);
typedef HGLOBAL (__stdcall *GlobalHandle_t)(const void *);
typedef BOOL  (__stdcall *GlobalH_t)(HGLOBAL);
typedef HGLOBAL (__stdcall *GlobalFree_t)(HGLOBAL);
typedef uint32_t (__stdcall *com1_t)(void *);
typedef uint32_t (__stdcall *com2_t)(void *, void *);
typedef uint32_t (__stdcall *com4_t)(void *, int, int, int);

#define ENDDIALOG(h, r)     IAT(0x807420, EndDialog_t)((h), (r))
#define SENDMSG(h, m, w, l) IAT(0x807424, SendMessage_t)((h), (m), (w), (l))
#define GETDLGITEM(h, id)   IAT(0x807428, GetDlgItem_t)((h), (id))
#define ENABLE(h, e)        IAT(0x807464, EnableWindow_t)((h), (e))

/* ---- globals */
#define G_MODE_A   M32(0x48f8b8)   /* first device/mode selection */
#define G_MODE_B   M32(0x48f8bc)   /* second device/mode selection */
#define G_NDEV     M32(0x48f8d0)
#define G_RADIO_A  M32(0x4cee10)   /* checked radio of the 0x3fb..0x400 group */
#define G_RADIO_B  M32(0x4cee14)   /* checked radio of the 0x401..0x406 group */
#define G_KEYS     ((uint8_t *)0x4ced90)   /* 16 working key-table indices */
#define G_KEYCOUNT M32(0x4cee0c)

/* 0x4341b0 */
void __cdecl re_Dev_CheckRadios(HWND dlg)
{
    IAT(0x807468, CheckRadioButton_t)(dlg, 0x3fb, 0x400, G_RADIO_A);
    IAT(0x807468, CheckRadioButton_t)(dlg, 0x401, 0x406, G_RADIO_B);
}

/* 0x4340b0: mode values -> default radio ids */
void __cdecl re_Dev_ModeToRadio(void)
{
    switch (G_MODE_A) {
    case 0: G_RADIO_A = 0x3fb; break;
    case 1: case 2: G_RADIO_A = 0x3fc; break;
    case 3: case 4: G_RADIO_A = 0x3fe; break;
    case 5: case 6: G_RADIO_A = 0x3fd; break;
    case 7: G_RADIO_A = 0x3ff; break;
    case 8: G_RADIO_A = 0x400; break;
    }
    switch (G_MODE_B) {
    case 0: G_RADIO_B = 0x401; break;
    case 1: case 2: G_RADIO_B = 0x402; break;
    case 3: case 4: G_RADIO_B = 0x404; break;
    case 5: case 6: G_RADIO_B = 0x403; break;
    case 7: G_RADIO_B = 0x405; break;
    case 8: G_RADIO_B = 0x406; break;
    }
}

/* 0x4341f0: radio ids -> mode values */
void __cdecl re_Dev_RadioToMode(void)
{
    switch (G_RADIO_A) {
    case 0x3fb: G_MODE_A = 0; break;
    case 0x3fc: G_MODE_A = 1; break;
    case 0x3fd: G_MODE_A = 5; break;
    case 0x3fe: G_MODE_A = 3; break;
    case 0x3ff: G_MODE_A = 7; break;
    case 0x400: G_MODE_A = 8; break;
    }
    int pair = (G_MODE_A == 5 || G_MODE_A == 3);
    switch (G_RADIO_B) {
    case 0x401: G_MODE_B = 0; break;
    case 0x402: G_MODE_B = 2; break;
    case 0x403: G_MODE_B = pair ? 6 : 5; break;
    case 0x404: G_MODE_B = pair ? 4 : 3; break;
    case 0x405: G_MODE_B = 7; break;
    case 0x406: G_MODE_B = 8; break;
    }
}

/* 0x433fa0: enable the pad-dependent radios (device handle at 0x4cee88) and the two-player ones (0x4cee70/74) */
void __cdecl re_Dev_EnableCtrls(HWND dlg)
{
    BOOL en = M32(0x4cee88) != 0;
    ENABLE(GETDLGITEM(dlg, 0x3ff), en);
    ENABLE(GETDLGITEM(dlg, 0x400), en);
    ENABLE(GETDLGITEM(dlg, 0x405), en);
    ENABLE(GETDLGITEM(dlg, 0x406), en);
    BOOL en2 = (M32(0x4cee70) != 0) || (M32(0x4cee74) != 0);
    ENABLE(GETDLGITEM(dlg, 0x3fd), en2);
    ENABLE(GETDLGITEM(dlg, 0x403), en2);
    ENABLE(GETDLGITEM(dlg, 0x3fe), en2);
    ENABLE(GETDLGITEM(dlg, 0x404), en2);
}

/* 0x433a70: device dialog proc */
int __stdcall re_Dev_DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        re_Dev_ModeToRadio();
        re_Dev_EnableCtrls(dlg);
        re_Dev_CheckRadios(dlg);
        G_NDEV = (M32(0x4cee70) != 0);
        if (M32(0x4cee74) != 0) G_NDEV = G_NDEV + 1;
        return 1;
    case 0x111: {
        uint32_t id = wp & 0xffff;
        switch (id) {
        case 2:
            ENDDIALOG(dlg, 0);
            return 1;
        case 0x3fb:
            G_RADIO_A = 0x3fb;
            if (G_RADIO_B == 0x401) G_RADIO_B = 0x402;
            break;
        case 0x3fc:
            G_RADIO_A = 0x3fc;
            break;
        case 0x3fd:
        case 0x3fe:
            G_RADIO_A = id;
            if ((int32_t)G_NDEV < 2 && (G_RADIO_B == 0x403 || G_RADIO_B == 0x404)) G_RADIO_B = 0x401;
            break;
        case 0x3ff:
            G_RADIO_A = 0x3ff;
            if (G_RADIO_B == 0x405) G_RADIO_B = 0x406;
            break;
        case 0x400:
            G_RADIO_A = 0x400;
            if (G_RADIO_B == 0x406) G_RADIO_B = 0x405;
            break;
        case 0x401:
            G_RADIO_B = 0x401;
            if (G_RADIO_A == 0x3fb) G_RADIO_A = 0x3fc;
            break;
        case 0x402:
            G_RADIO_B = 0x402;
            break;
        case 0x403:
        case 0x404:
            G_RADIO_B = id;
            if ((int32_t)G_NDEV < 2 && (G_RADIO_A == 0x3fd || G_RADIO_A == 0x3fe)) G_RADIO_A = 0x3fb;
            break;
        case 0x405:
            G_RADIO_B = 0x405;
            if (G_RADIO_A == 0x3ff) G_RADIO_A = 0x400;
            break;
        case 0x406:
            G_RADIO_B = 0x406;
            if (G_RADIO_A == 0x400) G_RADIO_A = 0x3ff;
            break;
        case 0x46a:
            re_Dev_RadioToMode();
            ENDDIALOG(dlg, 1);
            return 1;
        default:
            return 1;
        }
        re_Dev_CheckRadios(dlg);
        return 1;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
}

/* 0x4336e0: run the device dialog, then the follow-up dialog(s) for the chosen modes */
static int dialog(const uint32_t *tab, void *proc)
{
    return IAT(0x807430, DialogBoxParam_t)((HINSTANCE)M32(0x52b8c0), (const char *)(uintptr_t)tab[M32(0x52b8dc)],
                                           (HWND)M32(0x52b87c), proc, 0);
}
#define T_DEV   ((const uint32_t *)0x48f678)
#define T_KEYS  ((const uint32_t *)0x48f690)
#define T_PAD   ((const uint32_t *)0x48f6a8)
#define T_P3    ((const uint32_t *)0x48f7e0)
#define T_P5    ((const uint32_t *)0x48f700)
#define T_SPC   ((const uint32_t *)0x48f850)
#define T_STD   ((const uint32_t *)0x48f838)
#define P_DEV   ((void *)0x433a70)
#define P_KEYS  ((void *)0x434350)
#define P_PAD   ((void *)0x434780)
#define P_P3    ((void *)0x435510)
#define P_P5    ((void *)0x434b80)
#define P_SPC   ((void *)0x435c00)
#define P_STD   ((void *)0x436060)

/* modes 7/8: tell the pad driver (0x1001, dword at 0x4ceda8) and run the special / standard dialog */
static void pad_mode(void)
{
    if (M32(0x4cee88) != 0)
        IAT(0x807320, DeviceIoControl_t)((HANDLE)M32(0x4cee88), 0x1001, (void *)0x4ceda8, 4, 0, 0, 0, 0);
    if (M32(0x4ceda8) != 0) {
        if ((M32(0x4cedac) == 3 && M32(0x4cedb0) == 0) || (M32(0x4cedac) == 5 && M32(0x4cedb0) == 0xe))
            dialog(T_SPC, P_SPC);
        else
            dialog(T_STD, P_STD);
    }
}

void __cdecl re_Dev_Run(void)
{
    Gfx_SetSuspend(1);
    if (dialog(T_DEV, P_DEV) == 0) return;
    if (G_MODE_B == 2 && G_MODE_A == 1) {
        M32(0x4cebec) = 3;
        dialog(T_KEYS, P_KEYS);
        return;
    }
    M32(0x4cee58) = 0;
    M32(0x4ceda8) = 1;
    switch (G_MODE_A) {
    case 0: dialog(T_PAD, P_PAD); break;
    case 1: M32(0x4cebec) = 1; dialog(T_KEYS, P_KEYS); break;
    case 3: dialog(T_P3, P_P3); break;
    case 5: dialog(T_P5, P_P5); break;
    case 7: M32(0x4ceda8) = 0; pad_mode(); break;
    case 8: pad_mode(); break;
    }
    M32(0x4cee58) = 1;
    M32(0x4ceda8) = 1;
    switch (G_MODE_B) {
    case 0: dialog(T_PAD, P_PAD); return;
    case 2: M32(0x4cebec) = 2; dialog(T_KEYS, P_KEYS); return;
    case 3: case 4: dialog(T_P3, P_P3); return;
    case 5: case 6: dialog(T_P5, P_P5); return;
    case 7: M32(0x4ceda8) = 0; pad_mode(); return;
    case 8: pad_mode(); return;
    }
}

/* ---- key-config dialog helpers */

/* 0x434310: disable the 8 controls of player idx (id table at 0x48fad8, 8 dwords per player) */
void __cdecl re_Key_DisablePlayer(HWND dlg, int idx)
{
    const int *ids = (const int *)(0x48fad8 + idx * 0x20);
    for (int i = 0; i < 8; i++) ENABLE(GETDLGITEM(dlg, ids[i]), 0);
}

/* 0x434640: index of the key-name entry whose code (dword, stride 8 from 0x48f8dc) equals k (no bound, as the original) */
int __cdecl re_Key_Index(uint8_t k)
{
    const uint32_t *p = (const uint32_t *)0x48f8dc;
    int i = 0;
    while (*p != k) { p += 2; i++; }
    return i;
}

/* 0x4346b0: key code of table index k */
uint8_t __cdecl re_Key_Code(uint8_t k)
{
    return *(uint8_t *)(0x48f8dc + (uint32_t)k * 8);
}

/* 0x434670: load the 16 working indices from the saved codes at 0x4d4290 */
void __cdecl re_Key_Load(void)
{
    for (uint32_t i = 0; i < 16; i++) G_KEYS[i] = (uint8_t)re_Key_Index(((uint8_t *)0x4d4290)[i]);
}

/* 0x434690: store the 16 working indices back as codes */
void __cdecl re_Key_Store(void)
{
    for (uint32_t i = 0; i < 16; i++) ((uint8_t *)0x4d4290)[i] = re_Key_Code(G_KEYS[i]);
}

/* 0x434760: is index k already used by one of the 16 actions */
int __cdecl re_Key_Used(char k)
{
    for (uint32_t i = 0; i < 16; i++)
        if ((char)G_KEYS[i] == k) return 1;
    return 0;
}

/* 0x434710: reset the combo and add the names (pointer at 0x48f8d8, stride 8, 0-terminated); remember the count */
void __cdecl re_Key_FillCombo(HWND cb)
{
    int n = 0;
    SENDMSG(cb, 0x14b, 0, 0);
    if (M32(0x48f8d8) != 0) {
        const uint32_t *p = (const uint32_t *)0x48f8d8;
        do {
            uint32_t s = *p;
            p += 2;
            n++;
            SENDMSG(cb, 0x143, 0, (LPARAM)s);
        } while (*p != 0);
    }
    G_KEYCOUNT = n;
}

/* 0x4346c0: fill the 16 combos with their current selection */
void __cdecl re_Key_FillAll(HWND dlg)
{
    for (int i = 0; i < 16; i++) {
        HWND cb = GETDLGITEM(dlg, i + 0x407);
        re_Key_FillCombo(cb);
        SENDMSG(cb, 0x14e, G_KEYS[i], 0);
    }
}

/* 0x434350: key-config dialog proc */
int __stdcall re_Key_DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        re_Key_Load();
        re_Key_FillAll(dlg);
        if ((M32(0x4cebec) & 1) == 0) re_Key_DisablePlayer(dlg, 0);
        if ((M32(0x4cebec) & 2) == 0) re_Key_DisablePlayer(dlg, 1);
        return 1;
    case 0x111: {
        uint32_t id = wp & 0xffff;
        if (id < 0x417) {
            if (id < 0x407) {
                if (id == 1) { ENDDIALOG(dlg, 1); re_Key_Store(); }
                else if (id == 2) ENDDIALOG(dlg, 0);
            } else if ((wp >> 16) == 8 || (wp >> 16) == 10) {
                uint32_t sel = (uint32_t)SENDMSG((HWND)lp, 0x147, 0, 0);
                uint8_t sb = (uint8_t)sel;
                /* every other action that holds the picked key gets the next free one */
                for (uint16_t i = 0; i < 16; i++) {
                    if (G_KEYS[i] == sb && i != (uint16_t)sel) {
                        uint8_t nb = sb;
                        do {
                            nb++;
                            if ((int32_t)nb >= (int32_t)G_KEYCOUNT) nb = 0;
                        } while (re_Key_Used((char)nb));
                        G_KEYS[i] = nb;
                        SENDMSG(GETDLGITEM(dlg, i + 0x407), 0x14e, nb, 0);
                    }
                }
                G_KEYS[id - 0x407] = sb;
                SENDMSG((HWND)lp, 0x14e, sel & 0xffff, 0);
            }
        } else if (id == 0x417) {
            for (uint32_t i = 0; i < 16; i++) G_KEYS[i] = (uint8_t)re_Key_Index(((uint8_t *)0x48f8c0)[i]);
            re_Key_FillAll(dlg);
        }
        return 1;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
}

/* ---- two-combo dialog (0x434780) */

/* 0x434b40: reset a combo and add the 0-terminated string pointer list */
void __cdecl re_Pad_FillCombo(HWND cb, const uint32_t *list)
{
    SENDMSG(cb, 0x14b, 0, 0);
    while (*list != 0) {
        uint32_t s = *list++;
        SENDMSG(cb, 0x143, 0, (LPARAM)s);
    }
}

/* 0x434a90 */
void __cdecl re_Pad_Load(void)
{
    M8(0x4ced90) = M8(0x4d4268);
    M8(0x4ced91) = M8(0x4d4269);
}

/* 0x434ab0: fill both combos from the per-language lists (12 bytes per language at 0x48f6c0) and select */
void __cdecl re_Pad_FillBoth(HWND dlg)
{
    const uint32_t *list = (const uint32_t *)(0x48f6c0 + M32(0x52b8dc) * 12);
    HWND cb = GETDLGITEM(dlg, 0x41e);
    re_Pad_FillCombo(cb, list);
    SENDMSG(cb, 0x14e, M8(0x4ced90), 0);
    cb = GETDLGITEM(dlg, 0x41f);
    list = (const uint32_t *)(0x48f6c0 + M32(0x52b8dc) * 12);
    re_Pad_FillCombo(cb, list);
    SENDMSG(cb, 0x14e, M8(0x4ced91), 0);
}

/* 0x434780: pad-config dialog proc */
int __stdcall re_Pad_DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110: {
        re_Pad_Load();
        HWND h = GETDLGITEM(dlg, 0x46d);
        SENDMSG(h, 0x406, 1, 0x40000);
        SENDMSG(h, 0x405, 1, M8(0x4d426a));
        break;
    }
    case 0x111: {
        uint32_t id = wp & 0xffff;
        if (id > 0x417) {
            if (id < 0x41e || id > 0x41f) return 1;
            if ((wp >> 16) != 8 && (wp >> 16) != 10) return 1;
            uint32_t sel = (uint32_t)SENDMSG((HWND)lp, 0x147, 0, 0);
            uint8_t sb = (uint8_t)(sel & 0xffff);
            int other;
            uint8_t oval;
            if ((uint16_t)wp == 0x41e) {
                if (sb == M8(0x4ced91)) M8(0x4ced91) ^= 1;
                other = 0x41f;
                M8(0x4ced90) = sb;
                oval = M8(0x4ced91);
            } else {
                if (sb == M8(0x4ced90)) M8(0x4ced90) ^= 1;
                other = 0x41e;
                M8(0x4ced91) = sb;
                oval = M8(0x4ced90);
            }
            SENDMSG(GETDLGITEM(dlg, other), 0x14e, oval, 0);
            SENDMSG((HWND)lp, 0x14e, sel & 0xffff, 0);
            return 1;
        }
        if (id != 0x417) {
            if (id == 1) {
                M8(0x4d4268) = M8(0x4ced90);
                M8(0x4d4269) = M8(0x4ced91);
                LONG r = SENDMSG(GETDLGITEM(dlg, 0x46d), 0x400, 0, 0);
                M8(0x4d426a) = (uint8_t)r;
                ENDDIALOG(dlg, 1);
            } else if (id == 2) {
                ENDDIALOG(dlg, 0);
            }
            return 1;
        }
        M8(0x4ced90) = 0;
        M8(0x4ced91) = 1;
        SENDMSG(GETDLGITEM(dlg, 0x46d), 0x405, 1, 2);
        break;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
    re_Pad_FillBoth(dlg);
    return 1;
}

/* ---- sound */

/* 0x437d70: free the sound bank, close the player, release DirectSound */
uint32_t __cdecl re_Snd_Shutdown(void)
{
    void *bank = (void *)M32(0x4b40f8);
    if (bank != 0) {
        CALL(void, __cdecl, 0x438bc0, (void))();
        HGLOBAL h = IAT(0x807340, GlobalHandle_t)((void *)M32(0x4b40f8));
        IAT(0x807348, GlobalH_t)(h);
        h = IAT(0x807340, GlobalHandle_t)((void *)M32(0x4b40f8));
        IAT(0x8072f4, GlobalFree_t)(h);
    }
    M32(0x4b40f8) = 0;
    CALL(void, __cdecl, 0x438450, (int))(1);
    if (M32(0x4b40f0) != 0) {
        void **ds = (void **)M32(0x4b40f0);
        ((com1_t)((void **)*ds)[2])(ds);            /* Release */
    }
    M32(0x4b40f0) = 0;
    M32(0x4b4104) = 0;
    return 0;
}

/* 0x438ca0: pause (0 -> 1) / resume (1 -> 0) all playing sound buffers */
void __cdecl re_Snd_PauseToggle(void)
{
    if (M32(0x4b40f0) == 0) return;
    if (M32(0x4b4104) == 0) {
        for (int off = 0; off < 0x1e0; off += 12) {
            uint32_t *e = (uint32_t *)(M32(0x4b40f8) + off);
            void **buf = (void **)e[0];
            if (buf == 0) continue;
            uint32_t st = 0;
            ((com2_t)((void **)*buf)[9])(buf, &st);               /* GetStatus */
            if (!(st & 1)) {
                buf = (void **)((uint32_t *)(M32(0x4b40f8) + off))[0];
                ((com1_t)((void **)*buf)[2])(buf);                /* Release */
                ((uint32_t *)(M32(0x4b40f8) + off))[0] = 0;
            } else if (!(st & 4)) {
                buf = (void **)((uint32_t *)(M32(0x4b40f8) + off))[0];
                ((com1_t)((void **)*buf)[0x12])(buf);             /* Stop */
            } else {
                buf = (void **)((uint32_t *)(M32(0x4b40f8) + off))[0];
                ((com1_t)((void **)*buf)[0x12])(buf);             /* Stop */
                ((uint32_t *)(M32(0x4b40f8) + off))[1] |= 0x80000000u;
            }
        }
        M32(0x4b4104) = 1;
        return;
    }
    for (int off = 0; off < 0x1e0; off += 12) {
        uint32_t *e = (uint32_t *)(M32(0x4b40f8) + off);
        void **buf = (void **)e[0];
        if (buf == 0) continue;
        if (e[1] & 0x80000000u) {
            e[1] &= 0x7fffffffu;
            buf = (void **)((uint32_t *)(M32(0x4b40f8) + off))[0];
            ((com4_t)((void **)*buf)[0xc])(buf, 0, 0, 1);         /* Play, looping */
        } else {
            ((com4_t)((void **)*buf)[0xc])(buf, 0, 0, 0);         /* Play */
        }
    }
    M32(0x4b4104) = 0;
}
