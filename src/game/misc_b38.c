/* Lane MISC batch misc-b38 (coverage-driven): start-up / plug-in enumeration helpers (0x409de0, 0x409fd0, 0x40e420, 0x40e770, 0x40e7d0),
 * the small menu-item widgets 0x40cb20..0x40d090, tiny wrappers and x87 helpers 0x40e890..0x40e9a0, the cursor placer 0x40eb20 and the
 * blinking icon 0x40ee70.
 *
 *  - Win32 calls the originals make through their import table (LoadLibraryA / GetProcAddress / lstrcpyA / FindFirstFileA / menu calls ...)
 *    go through the same EXE IAT slots (the harness wraps GetProcAddress there).
 *  - Menu item record `o` (0x40cb20 / 0x40cbf0 / 0x40cd10 / 0x40cd50 / 0x40d030 / 0x40d090): +0 column, +1 kind, +2 redraw flag, +0xe pad bits,
 *    +0x28 s16 value, +0x2a hold counter, +0x2b / +0x2c / +0x2d / +0x2e per-frame state, +0x34 / +0x36 button masks, +0x3a option index.
 *  - Functions that call other code at a fixed frame depth or tail-jump (0x40cd50.., 0x40e890, 0x40e8b0, 0x40e920, 0x40e990, 0x40e9a0, 0x40ee70)
 *    are verbatim naked ports.
 *  - Not ported (parked): WinMain (0x40d5a0, the clock keys on its return addresses) and MainWndProc (0x40d950, too large for the time box). */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))

#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_FindFirstFileA IAT(HANDLE, (LPCSTR, LPWIN32_FIND_DATAA), 0x8072b8)
#define X_FindNextFileA  IAT(BOOL, (HANDLE, LPWIN32_FIND_DATAA), 0x8072bc)
#define X_FindClose      IAT(BOOL, (HANDLE), 0x8072cc)
#define X_LoadLibraryA   IAT(HMODULE, (LPCSTR), 0x8072c4)
#define X_GetProcAddress IAT(FARPROC, (HMODULE, LPCSTR), 0x8072c0)
#define X_FreeLibrary    IAT(BOOL, (HMODULE), 0x8072d0)
#define X_lstrcpyA       IAT(LPSTR, (LPSTR, LPCSTR), 0x8072c8)
#define X_lstrcatA       IAT(LPSTR, (LPSTR, LPCSTR), 0x80730c)
#define X_GetLogicalDrives IAT(DWORD, (void), 0x807310)
#define X_GetDriveTypeA  IAT(UINT, (LPCSTR), 0x807308)
#define X_lopen          IAT(HFILE, (LPCSTR, int), 0x807304)
#define X_lclose         IAT(HFILE, (HFILE), 0x807300)
#define X_CreateMenu     IAT(HMENU, (void), 0x807448)
#define X_AppendMenuA    IAT(BOOL, (HMENU, UINT, UINT_PTR, LPCSTR), 0x807440)
#define X_GetMenu        IAT(HMENU, (HWND), 0x80744c)
#define X_InsertMenuA    IAT(BOOL, (HMENU, UINT, UINT, UINT_PTR, LPCSTR), 0x807450)
#define X_sprintf        (*(int (__cdecl **)(char *, const char *, ...))(uintptr_t)0x807458)

#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))

/* "call X" with the call target in edx */
#define CALLA(a) "movl $" #a ",%edx\n\t" "call *%edx\n\t"

#define EVENT_POST(c)  C1(0x431ee0, c)
#define OBJ_REFRESH(o) C1(0x40d3e0, o)
#define UNK_410280(o, f) C2(0x410280, o, f)
#define STAGE_CTX      MEM(uint8_t *, 0x4cf164)
#define CTX_786AA0     MEM(uint8_t *, 0x786aa0)

/* ---------------------------------------------------------------------------------------------------------------------------------
 * Menu item widgets
 * ------------------------------------------------------------------------------------------------------------------------------- */

/* 0x40cb20 Menu_ItemRepeat(o): while the stage context is live, tick the delay counter (+0x2e); on the "left" button mask (+0x34) either
 * spend one unit of +0x28 (event +0x40, refresh) or, when empty, post the "denied" sound (kind 0x25 splits on the hold counter +0x2a). */
void __cdecl re_Menu_ItemRepeat(uint8_t *o)
{
    uint8_t prev;

    if (STAGE_CTX[6] == 0) return;
    if (S16(o, 0x2e) != 0) S16(o, 0x2e)--;
    if ((U16(o, 0x34) & U16(o, 0xe)) == 0) return;
    prev = U8(o, 0x2d);
    U8(o, 0x2d) = 5;
    if (prev == 0) U8(o, 0x2d) = 1;
    if (S16(o, 0x2e) != 0) return;
    if (S16(o, 0x28) > 0) {
        EVENT_POST(U32(o, 0x40));
        S16(o, 0x28)--;
        S16(o, 0x2e) = 2;
        U8(o, 2) = 1;
        OBJ_REFRESH(o);
        if (S16(o, 0x28) == 0) U8(o, 0x2a) = 1;
        return;
    }
    if (U8(o, 1) == 0x25) {
        if (U8(o, 0x2a) < 0x3c) {
            S16(o, 0x2e) = 10;
            EVENT_POST(0xa01120ff);
            return;
        }
        S16(o, 0x2e) = 0x28;
        EVENT_POST(0xa0111dff);
        return;
    }
    S16(o, 0x2e) = 10;
    EVENT_POST(0xa01120ff);
}

/* 0x40cbf0 Menu_ItemCommit(o): hold counter (+0x2a) wraps to 1, the "confirm" mask (+0x36) arms +0x2c; once armed, post the confirm sound and
 * reload +0x28 from the option table 0x459500[+0x3a]. */
void __cdecl re_Menu_ItemCommit(uint8_t *o)
{
    if (U8(o, 0x2a) != 0) {
        U8(o, 0x2a) = (uint8_t)(U8(o, 0x2a) + 1);
        if (CTX_786AA0[6] != 1 || MEM(uint32_t, 0x455760) != 0) UNK_410280(o, 1);
        if (U8(o, 0x2a) == 0) U8(o, 0x2a) = 1;
    }
    if (U8(o, 1) == 0xe3 && MEM(uint32_t, 0x455758) != 0) {
        uint16_t pad = U16(o, 0xe);
        int8_t c;

        if ((U16(o, 0x36) & pad) != 0) {
            if ((int8_t)U8(o, 0x2b) <= 0) U8(o, 0x2b) = 0xf;
            else U8(o, 0x2c) = 1;
        }
        c = (int8_t)U8(o, 0x2b);
        if (c > 0) {
            c--;
            U8(o, 0x2b) = (uint8_t)c;
            if ((U16(o, 0x34) & pad) != 0) U8(o, 0x2b) = 0;
        }
    } else if ((U16(o, 0x36) & U16(o, 0xe)) != 0) {
        U8(o, 0x2c) = 1;
    }
    if (CTX_786AA0[6] == 1 && MEM(uint32_t, 0x455760) == 0 && U8(o, 0x2a) >= 0xf) U8(o, 0x2c) = 1;
    if (U8(o, 0x2c) != 0) {
        EVENT_POST(0xa01103ff);
        U8(o, 0x2d) = 3;
        if (S16(o, 0x28) != 6) U8(o, 0x2d) = 5;
        S16(o, 0x28) = (int16_t)(int8_t)MEM(int8_t, 0x459500 + (int8_t)U8(o, 0x3a));
        U8(o, 0x2b) = 0;
        if (U8(o, 0x2a) != 0 && (CTX_786AA0[6] != 1 || MEM(uint32_t, 0x455760) != 0)) UNK_410280(o, 0);
        U8(o, 0x2a) = 0;
        U8(o, 0x2c) = 0;
    }
}

/* 0x40cd10 Menu_ItemUpdate(o): normal mode runs repeat + commit + the kind-specific updater 0x40f770; otherwise only 0x40f870. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Menu_ItemUpdate(uint8_t *o)
{
    if (MEM(uint8_t, 0x4dcdb9) == 0) {
        C1(0x40cb20, o);
        C1(0x40cbf0, o);
        C1(0x40f770, o);
    } else {
        C1(0x40f870, o);
    }
}
#else
__attribute__((naked)) void __cdecl re_Menu_ItemUpdate(void)
{
    __asm__ volatile("pushl %esi\n\t"
                     "movb 0x4dcdb9, %al\n\t"
                     "movl 8(%esp), %esi\n\t"
                     "testb %al, %al\n\t"
                     "pushl %esi\n\t"
                     "jne 1f\n\t"
                     CALLA(0x40cb20)
                     "addl $4, %esp\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cbf0)
                     "addl $4, %esp\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40f770)
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "ret\n"
                     "1:\t"
                     CALLA(0x40f870)
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "ret");
}
#endif

/* 0x40cd50 Menu_DrawVolume(o): the item with a number (digits at 0x457808): HUD sprite pieces, then repeat + commit (normal mode) and 0x40f970. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Menu_DrawVolume(uint8_t *o)
{
    int16_t col = (int8_t)U8(o, 0);
    C3(0x429900, (uint16_t)(int16_t)(col * 0x1b - 0x16), 0x18, 1);
    C2(0x429a20, 0x4577f0, 0);
    C3(0x429900, (uint16_t)(int16_t)(col * 0x1e - 0x19), 0x15, 1);
    C3(0x429c30, 0x457808, (int32_t)S16(o, 0x28), 0x459598);
    if (MEM(uint8_t, 0x4dcdb9) == 0) {
        C1(0x40cb20, o);
        C1(0x40cbf0, o);
    }
    C1(0x40f970, o);
}
#else
__attribute__((naked)) void __cdecl re_Menu_DrawVolume(void)
{
    __asm__ volatile("pushl %esi\n\t"
                     "pushl $1\n\t"
                     "movl 12(%esp), %esi\n\t"
                     "pushl $0x18\n\t"
                     "movsbw (%esi), %ax\n\t"
                     "imulw $0x1b, %ax, %ax\n\t"
                     "subw $0x16, %ax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x429900)
                     "addl $12, %esp\n\t"
                     "pushl $0\n\t"
                     "pushl $0x4577f0\n\t"
                     CALLA(0x429a20)
                     "movsbw (%esi), %ax\n\t"
                     "imulw $0x1e, %ax, %ax\n\t"
                     "subw $0x19, %ax\n\t"
                     "addl $8, %esp\n\t"
                     "pushl $1\n\t"
                     "pushl $0x15\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x429900)
                     "addl $12, %esp\n\t"
                     "movswl 0x28(%esi), %ecx\n\t"
                     "pushl $0x459598\n\t"
                     "pushl %ecx\n\t"
                     "pushl $0x457808\n\t"
                     CALLA(0x429c30)
                     "addl $12, %esp\n\t"
                     "movb 0x4dcdb9, %cl\n\t"
                     "testb %cl, %cl\n\t"
                     "jne 1f\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cb20)
                     "addl $4, %esp\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cbf0)
                     "addl $4, %esp\n"
                     "1:\tpushl %esi\n\t"
                     CALLA(0x40f970)
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "ret");
}
#endif

/* 0x40d030 / 0x40d090: same shape without the number (sprite frame 4 / 3, scale 0x1c / 0x1b, updater 0x410070 / 0x40ff40). */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Menu_DrawItemFrame4(uint8_t *o)
{
    int16_t col = (int8_t)U8(o, 0);
    C3(0x429900, (uint16_t)(int16_t)(col * 0x1c - 0x17), 0x18, 1);
    C2(0x429a20, 0x4577f0, 4);
    if (MEM(uint8_t, 0x4dcdb9) == 0) {
        C1(0x40cb20, o);
        C1(0x40cbf0, o);
    }
    C1(0x410070, o);
}
#else
__attribute__((naked)) void __cdecl re_Menu_DrawItemFrame4(void)
{
    __asm__ volatile("pushl %esi\n\t"
                     "pushl $1\n\t"
                     "movl 12(%esp), %esi\n\t"
                     "pushl $0x18\n\t"
                     "movsbw (%esi), %ax\n\t"
                     "imulw $0x1c, %ax, %ax\n\t"
                     "subw $0x17, %ax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x429900)
                     "addl $12, %esp\n\t"
                     "pushl $4\n\t"
                     "pushl $0x4577f0\n\t"
                     CALLA(0x429a20)
                     "addl $8, %esp\n\t"
                     "movb 0x4dcdb9, %cl\n\t"
                     "testb %cl, %cl\n\t"
                     "jne 1f\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cb20)
                     "addl $4, %esp\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cbf0)
                     "addl $4, %esp\n"
                     "1:\tpushl %esi\n\t"
                     CALLA(0x410070)
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "ret");
}
#endif

#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Menu_DrawItemFrame3(uint8_t *o)
{
    int16_t col = (int8_t)U8(o, 0);
    C3(0x429900, (uint16_t)(int16_t)(col * 0x1b - 0x16), 0x18, 1);
    C2(0x429a20, 0x4577f0, 3);
    if (MEM(uint8_t, 0x4dcdb9) == 0) {
        C1(0x40cb20, o);
        C1(0x40cbf0, o);
    }
    C1(0x40ff40, o);
}
#else
__attribute__((naked)) void __cdecl re_Menu_DrawItemFrame3(void)
{
    __asm__ volatile("pushl %esi\n\t"
                     "pushl $1\n\t"
                     "movl 12(%esp), %esi\n\t"
                     "pushl $0x18\n\t"
                     "movsbw (%esi), %ax\n\t"
                     "imulw $0x1b, %ax, %ax\n\t"
                     "subw $0x16, %ax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x429900)
                     "addl $12, %esp\n\t"
                     "pushl $3\n\t"
                     "pushl $0x4577f0\n\t"
                     CALLA(0x429a20)
                     "addl $8, %esp\n\t"
                     "movb 0x4dcdb9, %cl\n\t"
                     "testb %cl, %cl\n\t"
                     "jne 1f\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cb20)
                     "addl $4, %esp\n\t"
                     "pushl %esi\n\t"
                     CALLA(0x40cbf0)
                     "addl $4, %esp\n"
                     "1:\tpushl %esi\n\t"
                     CALLA(0x40ff40)
                     "addl $4, %esp\n\t"
                     "popl %esi\n\t"
                     "ret");
}
#endif

/* ---------------------------------------------------------------------------------------------------------------------------------
 * Start-up helpers
 * ------------------------------------------------------------------------------------------------------------------------------- */

/* 0x409fd0 Hgl_QueryPlugin(file, out): load a plug-in DLL, ask it for its name and device list (hGetDLLName(buf): name[0x100], count,
 * devices[count][0x100]) and append one 0x304-byte record per device to `out` (file name, DLL name, device name). Returns the device count. */
int __cdecl re_Hgl_QueryPlugin(const char *file, uint8_t *out)
{
    uint8_t buf[0x20f4];
    HMODULE h;
    FARPROC pFunc, pName;
    int n;
    const uint8_t *dev;

    h = X_LoadLibraryA(file);
    if (h == NULL) return 0;
    pFunc = X_GetProcAddress(h, (LPCSTR)0x456bf8);              /* "hFunc" */
    MEM(FARPROC, 0x52b8d4) = pFunc;
    if (pFunc == NULL) {
        X_FreeLibrary(h);
        return 0;
    }
    pName = X_GetProcAddress(h, (LPCSTR)0x456bec);              /* "hGetDLLName" */
    if (pName == NULL) {
        X_FreeLibrary(h);
        return 0;
    }
    ((void (WINAPI *)(void *))pName)(buf);
    n = *(int *)(buf + 0x100);
    if (n == 0) {
        X_FreeLibrary(h);
        return 0;
    }
    dev = buf + 0x104;
    do {
        n--;
        X_lstrcpyA((LPSTR)out, file);
        X_lstrcpyA((LPSTR)(out + 0x100), (LPCSTR)buf);
        X_lstrcpyA((LPSTR)(out + 0x200), (LPCSTR)dev);
        dev += 0x100;
        out += 0x304;
    } while (n != 0);
    X_FreeLibrary(h);
    return *(int *)(buf + 0x100);
}

/* 0x409de0 Hgl_EnumPlugins(hwnd): query every HGL_*.dll next to the exe into the table at 0x52f670 (count at 0x5356f4), number the entries
 * 0xff00+i and, when there is more than one, build the "Device" popup menu. Returns 1 when none were found. */
int __cdecl re_Hgl_EnumPlugins(HWND hwnd)
{
    WIN32_FIND_DATAA fd;
    char text[256];
    HANDLE hf;
    uint32_t n, i;
    uint8_t *e;

    MEM(uint32_t, 0x5356f4) = 0;
    hf = X_FindFirstFileA((LPCSTR)0x456be0, &fd);               /* "HGL_*.dll" */
    if (hf == INVALID_HANDLE_VALUE) return 1;
    MEM(uint32_t, 0x5356f4) += CALL(int, __cdecl, 0x409fd0, (const char *, uint8_t *))(fd.cFileName, (uint8_t *)0x52f670);
    while (X_FindNextFileA(hf, &fd) != 0) {
        MEM(uint32_t, 0x5356f4) += CALL(int, __cdecl, 0x409fd0, (const char *, uint8_t *))(fd.cFileName,
                                                                                         (uint8_t *)0x52f670 + MEM(uint32_t, 0x5356f4) * 0x304);
    }
    X_FindClose(hf);
    n = MEM(uint32_t, 0x5356f4);
    if (n == 0) return 1;
    for (i = 0; i < n; i++) *(uint32_t *)((uint8_t *)0x52f970 + i * 0x304) = 0xff00 + i;
    if (n == 1) return 0;
    MEM(HMENU, 0x456b84) = X_CreateMenu();
    e = (uint8_t *)0x52f870;
    for (i = 0; i < MEM(uint32_t, 0x5356f4); i++) {
        if (e[0] == 0) X_sprintf(text, (const char *)0x456bdc, (char *)(e - 0x100));          /* "%s" */
        else X_sprintf(text, (const char *)0x456bd4, (char *)(e - 0x100), (char *)e);         /* "%s (%s)" */
        X_AppendMenuA(MEM(HMENU, 0x456b84), 0, *(uint32_t *)(e + 0x100), text);
        e += 0x304;
    }
    X_InsertMenuA(X_GetMenu(hwnd), 1, 0x410, (UINT_PTR)MEM(HMENU, 0x456b84), MEM(LPCSTR, 0x456b70 + MEM(uint32_t, 0x52b8dc) * 4));
    MEM(uint32_t, 0x52b8c4) = 0;
    memset((void *)0x52f610, 0, 0x60);
    return 0;
}

/* 0x40e420 Cd_FindDrive: first logical CD-ROM drive (type 5) that holds VCOP2\PROJECT\PPJ2DD.EXE, or -1. */
int __cdecl re_Cd_FindDrive(void)
{
    char path[80];
    DWORD drives = X_GetLogicalDrives();
    int i = 0;

    do {
        if (drives & (1u << (i & 31))) {
            X_sprintf(path, (const char *)0x45977c, i + 0x41);                 /* "%c:\" */
            if (X_GetDriveTypeA(path) == 5) {
                HFILE hf;
                X_lstrcatA(path, (LPCSTR)0x459760);                             /* "VCOP2\PROJECT\PPJ2DD.EXE" */
                hf = X_lopen(path, 0);
                if (hf != HFILE_ERROR) {
                    X_lclose(hf);
                    break;
                }
            }
        }
        i++;
    } while (i < 0x20);
    return i == 0x20 ? -1 : i;
}

/* 0x40e770 Ime_Disable: call USER32!WINNLSEnableIME(0, 0) when present. */
void __cdecl re_Ime_Disable(void)
{
    HMODULE h = X_LoadLibraryA((LPCSTR)0x4597a4);                      /* "USER32.DLL" */
    if (h != NULL) {
        FARPROC p = X_GetProcAddress(h, (LPCSTR)0x459794);             /* "WINNLSEnableIME" */
        if (p != NULL) ((void (WINAPI *)(int, int))p)(0, 0);
        X_FreeLibrary(h);
    }
}

/* 0x40e7d0 Locale_InitDefault: language index 1. */
void __cdecl re_Locale_InitDefault(void)
{
    MEM(uint32_t, 0x52b8dc) = 1;
}

/* ---------------------------------------------------------------------------------------------------------------------------------
 * Wrappers and small helpers
 * ------------------------------------------------------------------------------------------------------------------------------- */

/* 0x40e890 / 0x40e8b0: Fade/Scene start with fixed parameters via 0x424140(a, b, c, d, e). */
#ifdef VC2_WASM
void __cdecl re_Scene_KickA(void)
{
    CALL(void, __cdecl, 0x424140, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(0, 0, 0, 0, 0xffffffe0);
}
#else
__attribute__((naked)) void __cdecl re_Scene_KickA(void)
{
    __asm__ volatile("pushl $0xffffffe0\n\t"
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     CALLA(0x424140)
                     "addl $0x14, %esp\n\t"
                     "ret");
}
#endif

#ifdef VC2_WASM
void __cdecl re_Scene_KickB(void)
{
    CALL(void, __cdecl, 0x424140, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(0, 0, 0xbc83126f, 0, 0);
}
#else
__attribute__((naked)) void __cdecl re_Scene_KickB(void)
{
    __asm__ volatile("pushl $0\n\t"
                     "pushl $0\n\t"
                     "pushl $0xbc83126f\n\t"
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     CALLA(0x424140)
                     "addl $0x14, %esp\n\t"
                     "ret");
}
#endif

/* 0x40e920 Stage_OutroStep: drift the camera target (x += 0.3f, y16 -= 5), at stage clock 0x80 start the fade 0x40edb0(0x40) and when the
 * scene step 0x424380 reports done tear down (0x418b50, 0x437bc0(0,0,0), 0x437bb0(0x57), 0x412710) and switch the mode word to 0x18. */
#ifdef VC2_WASM
void __cdecl re_Stage_OutroStep(void)
{
    *(float *)(uintptr_t)0x4db8b8 = (float)((long double)*(float *)(uintptr_t)0x4db8b8 + *(float *)(uintptr_t)0x44d240);
    *(uint16_t *)(uintptr_t)0x4db8b2 -= 5;
    if (*(int32_t *)(uintptr_t)0x4db984 == 0x80) CALL(void, __cdecl, 0x40edb0, (uint32_t))(0x40);
    if (CALL(int, __cdecl, 0x424380, (void))() != 0) {
        CALL(void, __cdecl, 0x418b50, (void))();
        CALL(void, __cdecl, 0x437bc0, (uint32_t, uint32_t, uint32_t))(0, 0, 0);
        CALL(void, __cdecl, 0x437bb0, (uint32_t))(0x57);
        CALL(void, __cdecl, 0x412710, (void))();
        *(uint16_t *)(uintptr_t)0x4cf120 = 0x18;
    }
}
#else
__attribute__((naked)) void __cdecl re_Stage_OutroStep(void)
{
    __asm__ volatile("flds 0x4db8b8\n\t"
                     "fadds 0x44d240\n\t"
                     "subw $5, 0x4db8b2\n\t"
                     "fstps 0x4db8b8\n\t"
                     "movl 0x4db984, %eax\n\t"
                     "cmpl $0x80, %eax\n\t"
                     "jne 1f\n\t"
                     "pushl $0x40\n\t"
                     CALLA(0x40edb0)
                     "addl $4, %esp\n"
                     "1:\t"
                     CALLA(0x424380)
                     "testl %eax, %eax\n\t"
                     "je 2f\n\t"
                     CALLA(0x418b50)
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     "pushl $0\n\t"
                     CALLA(0x437bc0)
                     "addl $12, %esp\n\t"
                     "pushl $0x57\n\t"
                     CALLA(0x437bb0)
                     "addl $4, %esp\n\t"
                     CALLA(0x412710)
                     "movw $0x18, 0x4cf120\n"
                     "2:\tret");
}
#endif

/* 0x40e990 Math_FloatToInt(f): __ftol of a float argument (the original is fld + tail jump to __ftol 0x448808).
 * __ftol truncates through a 64-bit fistp and keeps the low dword. */
int32_t __cdecl re_Math_FloatToInt(float f)
{
    return (int32_t)(int64_t)(long double)f;
}

/* 0x40e9a0 Math_MulFtol(a, b): (int)(a * b) via __ftol; the arguments are float bit patterns (callers pass them as dwords).
 * The product of two floats is exact in extended precision, as in the original fld/fmul. */
int32_t __cdecl re_Math_MulFtol(uint32_t a, uint32_t b)
{
    float fa, fb;
    memcpy(&fa, &a, 4); memcpy(&fb, &b, 4);
    return (int32_t)(int64_t)((long double)fb * (long double)fa);
}

/* 0x40eb20 Cursor_Place(c): a cell cursor record (+0 kind 1/2, +0x10 column 0..41, +0x12 row 0..26, +0x18 / +0x1a pixel offsets) is converted
 * to pixels (cell * 8 + offset) and handed to the kind's rectangle drawer (0x40ebe0 / 0x40ec60); the cell is remembered at 0x786ac8 / ace
 * (kind 1) or 0x786aca / acc (kind 2). The drawers read only the low 16 bits of their arguments. */
void __cdecl re_Cursor_Place(uint8_t *c)
{
    int16_t col = S16(c, 0x10);
    int16_t row;

    if (col < 0 || col > 0x29) return;
    row = S16(c, 0x12);
    if (row < 0 || row > 0x1a) return;
#ifdef VC2_PORT
    {   /* port: tag the sight quads (1 = port 0, the mouse player) so the presentation can move them to the live pointer or hide them (render.h r_quad_tag) */
        extern int r_quad_tag, r_sight_xy[3];
        r_quad_tag = c == (uint8_t *)(uintptr_t)0x52b8f0u ? 1 : 2;
        if (r_quad_tag == 1) { r_sight_xy[0] = S16(c, 0x18) + col * 8; r_sight_xy[1] = S16(c, 0x1a) + row * 8; r_sight_xy[2]++; }
    }
#endif
    if (U8(c, 0) == 1) {
        C2(0x40ebe0, (uint16_t)(S16(c, 0x18) + col * 8), (uint16_t)(S16(c, 0x1a) + row * 8));
        MEM(int16_t, 0x786ac8) = S16(c, 0x10);
        MEM(int16_t, 0x786ace) = S16(c, 0x12);
    }
    if (U8(c, 0) == 2) {
        C2(0x40ec60, (uint16_t)((int16_t)(S16(c, 0x10) << 3) + S16(c, 0x18)), (uint16_t)((int16_t)(S16(c, 0x12) << 3) + S16(c, 0x1a)));
        MEM(int16_t, 0x786aca) = S16(c, 0x10);
        MEM(int16_t, 0x786acc) = S16(c, 0x12);
    }
#ifdef VC2_PORT
    { extern int r_quad_tag; r_quad_tag = 0; }
#endif
}

/* 0x40ee70 Hud_BlinkIcon: set the colour-cycle entry (0x4518f0[tick % 31], quotient kept in the high half) via 0x4125c0, put the sprite
 * cursor at (10, 0x17) and either draw it (first 2 ticks of every 20, tail jump to 0x429ac0) or show animation frame 1 of 0x486788. */
#ifdef VC2_WASM
void __cdecl re_Hud_BlinkIcon(void)
{
    int32_t tick = *(int32_t *)(uintptr_t)0x4cf168;
    uint32_t arg = ((uint32_t)(tick / 31) & 0xffff0000u) | *(uint8_t *)(uintptr_t)(0x4518f0 + tick % 31);
    CALL(void, __cdecl, 0x4125c0, (uint32_t, uint32_t))(2, arg);
    CALL(void, __cdecl, 0x429900, (uint32_t, uint32_t, uint32_t))(0xa, 0x17, 0);
    if (tick % 20 < 2) { CALL(void, __cdecl, 0x429ac0, (void))(); return; }
    CALL(void, __cdecl, 0x429a20, (uint32_t, uint32_t))(0x486788, 1);
}
#else
__attribute__((naked)) void __cdecl re_Hud_BlinkIcon(void)
{
    __asm__ volatile("movl $0x1f, %ecx\n\t"
                     "movl 0x4cf168, %eax\n\t"
                     "cltd\n\t"
                     "idivl %ecx\n\t"
                     "movb 0x4518f0(%edx), %al\n\t"
                     "andl $0xffff00ff, %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl $2\n\t"
                     CALLA(0x4125c0)
                     "addl $8, %esp\n\t"
                     "pushl $0\n\t"
                     "pushl $0x17\n\t"
                     "pushl $0xa\n\t"
                     CALLA(0x429900)
                     "addl $12, %esp\n\t"
                     "movl $0x14, %ecx\n\t"
                     "movl 0x4cf168, %eax\n\t"
                     "cltd\n\t"
                     "idivl %ecx\n\t"
                     "cmpl $2, %edx\n\t"
                     "jge 1f\n\t"
                     "movl $0x429ac0, %ecx\n\t"
                     "jmp *%ecx\n"
                     "1:\tpushl $1\n\t"
                     "pushl $0x486788\n\t"
                     CALLA(0x429a20)
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif
