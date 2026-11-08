/* Lane MISC batch misc-b42 (coverage-driven): the ini loader 0x406090, the player score / bonus HUD (0x413a10 - 0x414650),
 * the result-screen draw / clear helpers (0x4140c0 - 0x414590), boss-stage props 0x411f30 / 0x4137f0, 0x414b90.
 *
 *  - 0x406090 is the real entry of Config_LoadIni (names.csv has it at 0x40609f: Ghidra split the first 15 bytes off, the
 *    prologue "sub esp,0x210 / mov eax,[0x52b8d8] / add eax,0x41" is at 0x406090 and 0x40609f is mid-function, so it is not hooked).
 *  - HUD drawing goes through the sprite-cache API (0x429900 cursor x,y,layer; 0x429a20 show table[idx]; 0x429ac0 clear cell;
 *    0x429c30 print number; 0x436720 print chars; 0x4366a0 clear layer); like misc-b40 they only read the low 16 bits of the
 *    cursor arguments, so 16-bit values are passed zero-extended.
 *  - Player struct (0x4cf1c0 + n*0x44): +0 id, +1 state (2 = playing), +0xc -> per-player config (+0 pad index, +2 flag), +0x10 score,
 *    +0x14/+0x18 shots, +0x1c/+0x20 hits, +0x24/+0x26 / +0x32/+0x34 word counters, +0x28 multiplier, +0x2b/+0x30 HUD popup timers,
 *    +0x2c last award.
 */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))
#define PTR(a)     (MEM(uint8_t *, a))

#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))
#define C4(a, p, q, r, s) \
    CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r), (uint32_t)(s))

#define CURSOR(x, y, l)  C3(0x429900, (uint16_t)(x), (uint16_t)(y), (l))   /* SprCache_SetCursor */
#define SHOW(t, i)       C2(0x429a20, (t), (i))                            /* SprCache_Show */
#define CLEAR()          C0(0x429ac0)                                      /* SprCache_ClearCell */
#define NUMBER(t, v, f)  C3(0x429c30, (t), (v), (f))                       /* SprCache_PrintNumber */
#define CHARS(x, y, s, f) C4(0x436720, (uint16_t)(x), (uint16_t)(y), (s), (f))
#define SND(x)           C1(0x431ee0, (x))
#define MAT_PUSH()       C0(0x441a90)
#define MAT_POP()        C0(0x441a70)
#define MAT_TRANS(x, y, z) C3(0x441e70, (x), (y), (z))

/* ================================================================================================================== */
/* vcop2.ini loader                                                                                                   */
/* ================================================================================================================== */
#define S(a)             ((const char *)(uintptr_t)(a))
#define G8(a)            MEM(uint8_t, a)
#define INI_PATH         MEM(uint32_t, 0x786a48)                           /* g_iniPath */
#define INI(sec, key, d) GetPrivateProfileIntA(S(sec), S(key), (d), (LPCSTR)(uintptr_t)INI_PATH)

/* 0x406e40: read `count` byte values "<keyfmt>_i" style keys: dest[i] = GetPrivateProfileInt(section, wsprintf(fmt 0x455dc0, key, i)).
 * cdecl (dest, ini, section, key, count). */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Config_ReadBookKeep(uint8_t *dest, LPCSTR ini, LPCSTR section, uint32_t key, int32_t count)
{
    char buf[256];
    int i = 0;
    if (count > 0) {
        do {
            int n = i + 1;
            wsprintfA(buf, S(0x455dc0), key, i);
            dest[n - 1] = (uint8_t)GetPrivateProfileIntA(section, buf, 0, ini);
            i = n;
        } while (i < count);
    }
}
#endif

/* 0x406090 Config_LoadIni(): fills the configuration globals from vcop2.ini (window / graphic device, keyboard / mouse / pad
 * mappings, game settings pointed to by 0x786aa8 / 0x786aac / 0x7869f0 / 0x786aa0, book-keeping, VC1/VC2 tables).  Returns 1. */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
uint32_t __cdecl re_Config_LoadIni(void)
{
    char buf[256];
    int32_t r;
    uint8_t *p1, *p2, *opt, *gs;

    wsprintfA((char *)(uintptr_t)0x455648, S(0x455db4), MEM(int32_t, 0x52b8d8) + 0x41);          /* g_cdRoot */
    INI_PATH = CALL(uint32_t, __cdecl, 0x405fc0, (uint32_t, uint32_t))(MEM(uint32_t, 0x52b8c0), 0x455da8);   /* Config_GetIniPath */
    MEM(int32_t, 0x459618) = INI(0x455d94, 0x455d9c, 1);                                           /* FrameSkip */
    MEM(int32_t, 0x459614) = INI(0x455d94, 0x455d8c, 0);                                           /* Shading */
    GetPrivateProfileStringA(S(0x455d74), S(0x455d7c), S(0x455d88), buf, 0x100, (LPCSTR)(uintptr_t)INI_PATH);
    MEM(int32_t, 0x459610) = (lstrcmpiA(buf, S(0x455d70)) == 0);                                    /* g_debugString */
    GetPrivateProfileStringA(S(0x455d4c), S(0x455d5c), S(0x455d64), (LPSTR)(uintptr_t)0x786a50, 0x40, (LPCSTR)(uintptr_t)INI_PATH);
    GetPrivateProfileStringA(S(0x455d4c), S(0x455d38), S(0x455d44), (LPSTR)(uintptr_t)0x786a00, 0x40, (LPCSTR)(uintptr_t)INI_PATH);
    MEM(int32_t, 0x786a44) = INI(0x455d4c, 0x455d30, 0);                                           /* width  */
    MEM(int32_t, 0x786a40) = INI(0x455d4c, 0x455d28, 0);                                           /* height */
    if (MEM(int32_t, 0x786a40) < 0xf0 || MEM(int32_t, 0x786a40) > 0x1e0 || MEM(int32_t, 0x786a44) < 0x140 || MEM(int32_t, 0x786a44) > 0x280) {
        MEM(int32_t, 0x786a44) = 0x280;
        MEM(int32_t, 0x786a40) = 0x1e0;
    }
    MEM(int32_t, 0x786a9c) = INI(0x455d4c, 0x455d20, 0x10);                                        /* colour bits */
    r = MEM(int32_t, 0x786a9c);
    if (r != 8 && r != 0x10 && r != 0x18 && r != 0x20) MEM(int32_t, 0x786a9c) = 0x10;
    MEM(int32_t, 0x786ab0) = INI(0x455d4c, 0x455d18, 1);                                           /* display mode */
    if (MEM(int32_t, 0x786ab0) == 0) {
        MEM(int32_t, 0x786a44) = 0x280;
        MEM(int32_t, 0x786a40) = 0x1e0;
        MEM(int32_t, 0x786a9c) = 0x10;
    }
    MEM(int32_t, 0x48f8b8) = INI(0x455d04, 0x455d14, 0);                                           /* g_padDevice[0] */
    MEM(int32_t, 0x48f8bc) = INI(0x455d04, 0x455d00, 2);                                           /* g_padDevice[1] */

    /* [KeyConfig] / [MouseConfig] / [PadConfig] / [StickConfig] / [SSMouseConfig] / [SSDeviceConfig] button maps (byte globals) */
    G8(0x4d4290) = (uint8_t)INI(0x455cec, 0x455cf8, 17);
    G8(0x4d4291) = (uint8_t)INI(0x455cec, 0x455ce4, 31);
    G8(0x4d4292) = (uint8_t)INI(0x455cec, 0x455cdc, 30);
    G8(0x4d4293) = (uint8_t)INI(0x455cec, 0x455cd4, 32);
    G8(0x4d4294) = (uint8_t)INI(0x455cec, 0x455ccc, 47);
    G8(0x4d4295) = (uint8_t)INI(0x455cec, 0x455cc0, 34);
    G8(0x4d4296) = (uint8_t)INI(0x455cec, 0x455cb4, 35);
    G8(0x4d4297) = (uint8_t)INI(0x455cec, 0x455cac, 57);
    G8(0x4d4298) = (uint8_t)INI(0x455cec, 0x455ca4, 200);
    G8(0x4d4299) = (uint8_t)INI(0x455cec, 0x455c9c, 208);
    G8(0x4d429a) = (uint8_t)INI(0x455cec, 0x455c94, 203);
    G8(0x4d429b) = (uint8_t)INI(0x455cec, 0x455c8c, 205);
    G8(0x4d429c) = (uint8_t)INI(0x455cec, 0x455c84, 82);
    G8(0x4d429d) = (uint8_t)INI(0x455cec, 0x455c78, 80);
    G8(0x4d429e) = (uint8_t)INI(0x455cec, 0x455c6c, 81);
    G8(0x4d429f) = (uint8_t)INI(0x455cec, 0x455c64, 28);
    G8(0x4d4268) = (uint8_t)INI(0x455c50, 0x455c5c, 0);
    G8(0x4d4269) = (uint8_t)INI(0x455c50, 0x455c48, 1);
    G8(0x4d426a) = (uint8_t)INI(0x455c50, 0x455c40, 2);
    G8(0x4d4278) = (uint8_t)INI(0x455c2c, 0x455c38, 0);
    G8(0x4d4279) = (uint8_t)INI(0x455c2c, 0x455cb4, 2);
    G8(0x4d427a) = (uint8_t)INI(0x455c2c, 0x455cc0, 1);
    G8(0x4d427b) = (uint8_t)INI(0x455c2c, 0x455cac, 8);
    G8(0x4d427c) = (uint8_t)INI(0x455c2c, 0x455c24, 0);
    G8(0x4d427d) = (uint8_t)INI(0x455c2c, 0x455c6c, 2);
    G8(0x4d427e) = (uint8_t)INI(0x455c2c, 0x455c78, 1);
    G8(0x4d427f) = (uint8_t)INI(0x455c2c, 0x455c64, 8);
    G8(0x4d4280) = (uint8_t)INI(0x455c18, 0x455c38, 0);
    G8(0x4d4281) = (uint8_t)INI(0x455c18, 0x455cb4, 1);
    G8(0x4d4282) = (uint8_t)INI(0x455c18, 0x455c10, 2);
    G8(0x4d4283) = (uint8_t)INI(0x455c18, 0x455cac, 8);
    G8(0x4d4284) = (uint8_t)INI(0x455c18, 0x455c24, 0);
    G8(0x4d4285) = (uint8_t)INI(0x455c18, 0x455c6c, 1);
    G8(0x4d4286) = (uint8_t)INI(0x455c18, 0x455c08, 2);
    G8(0x4d4287) = (uint8_t)INI(0x455c18, 0x455c64, 8);
    G8(0x4d4270) = (uint8_t)INI(0x455bf8, 0x455c38, 0);
    G8(0x4d4271) = (uint8_t)INI(0x455bf8, 0x455cb4, 1);
    G8(0x4d4272) = (uint8_t)INI(0x455bf8, 0x455c10, 2);
    G8(0x4d4273) = (uint8_t)INI(0x455bf8, 0x455c24, 0);
    G8(0x4d4274) = (uint8_t)INI(0x455bf8, 0x455c6c, 1);
    G8(0x4d4275) = (uint8_t)INI(0x455bf8, 0x455c08, 2);
    G8(0x4d4260) = (uint8_t)INI(0x455be8, 0x455c38, 0);
    G8(0x4d4261) = (uint8_t)INI(0x455be8, 0x455cb4, 2);
    G8(0x4d4262) = (uint8_t)INI(0x455be8, 0x455cc0, 1);
    G8(0x4d4263) = (uint8_t)INI(0x455be8, 0x455c10, 2);
    G8(0x4d4264) = (uint8_t)INI(0x455be8, 0x455c24, 0);
    G8(0x4d4265) = (uint8_t)INI(0x455be8, 0x455c6c, 2);
    G8(0x4d4266) = (uint8_t)INI(0x455be8, 0x455c78, 1);
    G8(0x4d4267) = (uint8_t)INI(0x455be8, 0x455c08, 2);
    /* [GameSetting] */
    p1 = PTR(0x786aa8);
    p2 = PTR(0x786aac);
    p1[2] = (uint8_t)INI(0x455bd0, 0x455bdc, 9);                                                   /* 1PGunExt */
    if (p1[2] > 0x1e) p1[2] = 9;
    p2[2] = (uint8_t)INI(0x455bd0, 0x455bc4, 9);                                                   /* 2PGunExt */
    if (p2[2] > 0x1e) p2[2] = 9;
    gs = PTR(0x7869f0);
    gs[0] = (uint8_t)INI(0x455bd0, 0x455bb8, 1);                                                   /* Difficulty 1..2 */
    if ((int8_t)gs[0] > 2 || (int8_t)gs[0] < 1) gs[0] = 1;
    gs[1] = (uint8_t)INI(0x455bd0, 0x455bac, 5);                                                   /* Continue 0..10 (10 = infinite = -1) */
    if ((int8_t)gs[1] > 10 || (int8_t)gs[1] < 0) gs[1] = 5;
    if (gs[1] == 10) gs[1] = 0xff;
    gs[2] = (uint8_t)INI(0x455bd0, 0x455ba0, 0);                                                   /* SightOff */
    if ((int8_t)gs[2] > 1) gs[2] = 0;
    gs[3] = 0;
    opt = PTR(0x786aa0);
    opt[1] = 1;
    opt[2] = 1;
    opt[0] = (uint8_t)INI(0x455bd0, 0x455b98, 0);                                                  /* Extra 0..2 */
    if ((int8_t)opt[0] < 0 || (int8_t)opt[0] > 2) opt[0] = 0;
    opt[4] = 0;
    opt[7] = (uint8_t)INI(0x455bd0, 0x455b90, 0);                                                  /* VC1Mode */
    if ((int8_t)opt[7] < 0 || (int8_t)opt[7] > 1) opt[7] = 0;
    opt[9] = (uint8_t)INI(0x455bd0, 0x455b84, 0);                                                  /* ClearCnt */
    if (opt[0] == 0) {
        opt[3] = 0;
        opt[8] = 0;
        MEM(uint8_t, 0x52b483) = 0;
        MEM(int32_t, 0x455758) = 0;
    } else {
        opt[3] = (uint8_t)INI(0x455928, 0x455b7c, 0);                                              /* [Special] Mirror */
        if ((int8_t)opt[3] < 0 || (int8_t)opt[3] > 1) opt[3] = 0;
        opt[8] = (uint8_t)INI(0x455928, 0x455b74, 0);                                              /* BigHead */
        if ((int8_t)opt[8] < 0 || (int8_t)opt[8] > 1) opt[8] = 0;
        MEM(uint8_t, 0x52b483) = (uint8_t)INI(0x455928, 0x455b6c, 0);                              /* Random */
        if (MEM(uint8_t, 0x52b483) > 1) MEM(uint8_t, 0x52b483) = 0;
        MEM(int32_t, 0x455758) = INI(0x455928, 0x455b64, 0);                                       /* Single */
        if (MEM(int32_t, 0x455758) < 0 || MEM(int32_t, 0x455758) > 1) MEM(int32_t, 0x455758) = 0;
    }
    if ((int8_t)opt[0] == 2) {                                                                     /* [Cheat] */
        MEM(int32_t, 0x455760) = INI(0x4558fc, 0x455b60, 1);
        if (MEM(int32_t, 0x455760) < 0 || MEM(int32_t, 0x455760) > 1) MEM(int32_t, 0x455760) = 1;
        MEM(int32_t, 0x455750) = INI(0x4558fc, 0x455b54, 0);                                       /* GunSelect */
        if (MEM(int32_t, 0x455750) < 0 || MEM(int32_t, 0x455750) > 1) MEM(int32_t, 0x455750) = 0;
        MEM(int32_t, 0x45574c) = INI(0x4558fc, 0x455b48, 0);                                       /* ReloadType */
        if (MEM(int32_t, 0x45574c) < 0 || MEM(int32_t, 0x45574c) > 1) MEM(int32_t, 0x45574c) = 0;
        MEM(int32_t, 0x455754) = INI(0x4558fc, 0x455b3c, 1);                                       /* GunSpecial */
        if (MEM(int32_t, 0x455754) < 0 || MEM(int32_t, 0x455754) > 1) MEM(int32_t, 0x455754) = 1;
    } else {
        MEM(int32_t, 0x455760) = 1;
        MEM(int32_t, 0x455750) = 0;
        MEM(int32_t, 0x45574c) = 0;
        MEM(int32_t, 0x455754) = 1;
    }
    if (MEM(int32_t, 0x455760) == 0) {
        opt[6] = (uint8_t)MEM(int32_t, 0x45574c) ^ 1;
        opt[5] = (uint8_t)MEM(int32_t, 0x455750) ^ 1;
        MEM(int32_t, 0x45575c) = MEM(int32_t, 0x455754);
    } else {
        opt[6] = 0;
        opt[5] = 0;
        MEM(int32_t, 0x45575c) = 1;
    }
    p1[1] = (uint8_t)INI(0x455bd0, 0x455b34, 4);                                                   /* 1PLife */
    if (p1[1] > 9) p1[1] = 4;
    p2[1] = (uint8_t)INI(0x455bd0, 0x455b2c, 4);                                                   /* 2PLife */
    if (p2[1] > 9) p2[1] = 4;
    /* defaults shared by both players */
    p2[3] = 3;           p1[3] = p2[3];
    U16(p2, 4) = 0x400;  U16(p1, 4) = U16(p2, 4);
    U16(p2, 8) = 0x100;  U16(p1, 8) = U16(p2, 8);
    U16(p2, 6) = 0x200;  U16(p1, 6) = U16(p2, 6);
    U16(p2, 10) = 0x2d;  U16(p1, 10) = U16(p2, 10);
    U16(p2, 12) = 7;     U16(p1, 12) = U16(p2, 12);

    /* [BookKeep] */
    re_Config_ReadBookKeep(PTR(0x786a98), (LPCSTR)(uintptr_t)INI_PATH, S(0x455b10), 0x455b1c, 4);        /* NumberOfGame */
    re_Config_ReadBookKeep(PTR(0x786a98) + 4, (LPCSTR)(uintptr_t)INI_PATH, S(0x455b10), 0x455b00, 4);    /* TotalGameTime */
    re_Config_ReadBookKeep(PTR(0x786a98) + 0xc, (LPCSTR)(uintptr_t)INI_PATH, S(0x455b10), 0x455af0, 4);  /* LongestGameTime */
    re_Config_ReadBookKeep(PTR(0x786a98) + 0x10, (LPCSTR)(uintptr_t)INI_PATH, S(0x455b10), 0x455adc, 4); /* ShortestGameTime */
    re_Config_ReadBookKeep(PTR(0x786a98) + 0x14, (LPCSTR)(uintptr_t)INI_PATH, S(0x455b10), 0x455ad4, 4); /* Games */
    U16(PTR(0x786a98), 0x18) = 0;
    U16(PTR(0x786a98), 0x1a) = 0;
    U32(PTR(0x786a98), 8) = 0;

    /* [VC1/VC2 tables]: 10 rows of 8 bytes for each of the two games; built-in defaults unless "VC10_4" is set */
    if ((INI(0x455ac4, 0x455acc, 0) & 0xff) == 0) {
        int off = 0;
        do {                                       /* two 8-byte copies per step: 0x455890 -> *0x786a90, 0x455840 -> *0x786a94 */
            memcpy(PTR(0x786a90) + off, (const void *)(uintptr_t)(0x455890 + off), 8);
            memcpy(PTR(0x786a94) + off, (const void *)(uintptr_t)(0x455840 + off), 8);
            off += 8;
        } while (off < 0x50);
    } else {
        int row = 0;
        do {
            uint8_t v1[8], v2[8];
            uint32_t col = 0;
            do {
                wsprintfA(buf, S(0x455ab8), row, col);                                             /* "VC1_%d_%d" */
                v1[col] = (uint8_t)GetPrivateProfileIntA(S(0x455ac4), buf, 0, (LPCSTR)(uintptr_t)INI_PATH);
                wsprintfA(buf, S(0x455aac), row, col);                                             /* "VC2_%d_%d" */
                v2[col] = (uint8_t)GetPrivateProfileIntA(S(0x455ac4), buf, 0, (LPCSTR)(uintptr_t)INI_PATH);
                col++;
            } while (col < 8);
            memcpy(PTR(0x786a94) + row * 8, v1, 8);
            memcpy(PTR(0x786a90) + row * 8, v2, 8);
            row++;
        } while (row < 10);
    }
    return 1;
}
#endif

/* ================================================================================================================== */
/* HUD / player score                                                                                                 */
/* ================================================================================================================== */

/* 0x40eed0: clear sprite-cache layer 3 (the first argument is ignored by 0x4366a0). */
#if 0
void __cdecl re_Hud_ClearLayer3(void)
{
    C2(0x4366a0, MEM(uint8_t, 0x44f2d4), 3);
}
#endif
/* Verbatim naked port: the original pushes eax with stale upper bits and leaves its return address 0x40eedd in a dead
 * stack slot; later stale-stack readers see both (arcade game over diverged at t4032-4892 with the C version). */
__asm__(".data\n\t.align 4\n\tvc_b42_4366a0: .long 0x4366a0\n\t.text\n\t"
        ".globl _re_Hud_ClearLayer3\n_re_Hud_ClearLayer3:\n\t"
        "pushl $3\n\t"
        "movb 0x44f2d4,%al\n\t"
        "pushl %eax\n\t"
        "call *vc_b42_4366a0\n\t"
        "movl $0x40eedd,-4(%esp)\n\t"
        "addl $8,%esp\n\t"
        "ret\n\t");
void __cdecl re_Hud_ClearLayer3(void);

/* 0x413950: clear the flag byte at 0x52b468. */
void __cdecl re_Hud_ClearFlag52b468(void)
{
    MEM(uint8_t, 0x52b468) = 0;
}

/* 0x413d50 Player_AddScore(player, points): only while playing (state 2); score += points (capped to 99999999), remembers the award. */
void __cdecl re_Player_AddScore(uint8_t *p, int32_t points)
{
    if (U8(p, 1) == 2) {
        uint32_t sc = U32(p, 0x10) + (uint32_t)points;
        U32(p, 0x2c) = (uint32_t)points;
        U32(p, 0x10) = sc;
        if (sc > 99999999u) U32(p, 0x10) = 99999999;
    }
}

/* 0x413a10 Player_ScoreUpdate(player): per-tick scoring for a player whose gun fired this tick.  cfg = *(p+0xc); the shot flag
 * of the live player entry 0x52b460 (+0x553) selects the player.  VC1 mode (0x786aa0[7] == 1) awards chained bonuses
 * (5000 / 100*N), original mode awards the table values 0x46cbb8.. scaled by the camera ratio.  Float maths keeps the original
 * unrounded x87 intermediates (long double) and the __ftol truncation. */
void __cdecl re_Player_ScoreUpdate(uint8_t *p)
{
    uint8_t *cfg = *(uint8_t **)(p + 0xc);                 /* edx */
    uint8_t *e;                                            /* edi */
    uint8_t flags;
    int32_t score = 0;                                     /* ebx (VC1) / ecx (original) */
    uint8_t b;

    if (cfg[2] != 0) {
        U32(p, 0x14)++;
        U32(p, 0x18)++;
    }
    e = PTR(0x52b460);
    if (e == NULL) return;
    if (((int32_t)S8(e, 0x553) & ((int32_t)S8(cfg, 0) << 4)) == 0) return;
    flags = U8(e, 0x4ce);
    if (flags & 0xc0) {
        U16(p, 0x24)++;
        U16(p, 0x26)++;
        return;
    }
    if (flags & 0x38) return;
    U32(p, 0x1c)++;
    U32(p, 0x20)++;

    if (U8(PTR(0x786aa0), 7) == 1) {
        uint16_t lc = 0;
        float l4 = 0;
        uint8_t cl = U8(p, 0x28);
        if (cl != 9) {
            U8(p, 7) = 1;
            S8(p, 0x2a) = (int8_t)(S8(p, 0x2a) + 1);
            if (S8(p, 0x2a) >= 0x32) {
                U8(p, 0x2b) = 0x14;
                U8(p, 0x2a) = 0;
                U8(p, 0x28) = (uint8_t)(cl + 1);
            }
        }
        b = U8(e, 0x590 + S8(cfg, 0));
        if (b == 0) {
            uint8_t cam4d7;
            U16(p, 0x32)++;
            U16(p, 0x34)++;
            cam4d7 = U8(e, 0x4d7);
            if (cam4d7 != 0 && MEM(uint8_t, 0x4db8b0) == 1) {
                uint16_t a = U8(e, 0xa1);
                lc = (uint16_t)(a - MEM(uint16_t, 0x4db8cc) + MEM(uint16_t, 0x4db8ce));
                l4 = (float)((long double)a * KF(0x44d380));
            }
            if (U8(p, 0x29) == 0x14) {
                score = 5000;
            } else {
                if (MEM(uint8_t, 0x4db8b0) == 1 && cam4d7 != 0) {
                    float ratio = (float)((long double)lc / (long double)l4);
                    int32_t n = CALL(int32_t, __cdecl, 0x40e990, (float))(ratio);
                    score = 10 - n;
                    if (score == 0) score = 1;
                } else {
                    score = 5;
                }
                score *= 100;
                U16(e, 0x510) = (uint16_t)score;
            }
        } else if (b < 3) {
            score = (int32_t)(b + 1) * S16(e, 0x510);
            if (b == 2) U16(p, 0x3a)++;
        } else {
            score = 100;
        }
        if (score != 0) {
            CALL(void, __cdecl, 0x413d50, (uint8_t *, int32_t))(p, S8(p, 0x28) * score);
            U32(p, 0x2c) = (uint32_t)score;
            U8(p, 0x30) = 0x14;
        }
        return;
    }

    b = U8(e, 0x590 + S8(cfg, 0));
    if (b == 0) {
        uint8_t big;
        U16(p, 0x32)++;
        U16(p, 0x34)++;
        big = MEM(uint8_t, 0x4cf1a5 + S8(p, 0) * 0x44) == 0x14;
        if (MEM(uint8_t, 0x4db8b0) != 0 && U8(e, 0x4d7) != 0) {
            int32_t w1 = MEM(int16_t, 0x4db8cc), w2 = MEM(int16_t, 0x4db8ce);
            float ratio = (float)((long double)(w1 - w2) / (long double)w1);
            if (big) {
                uint32_t t = (uint32_t)(int64_t)((long double)MEM(uint16_t, 0x46cbc2) * (long double)ratio);
                score = (int32_t)(MEM(uint16_t, 0x46cbc0) + (t & 0xffff));
            } else {
                uint32_t t = (uint32_t)(int64_t)((long double)MEM(uint16_t, 0x46cbba) * (long double)ratio);
                score = (int32_t)(MEM(uint16_t, 0x46cbb8) + (t & 0xffff));
            }
        } else if (big) {
            score = MEM(uint16_t, 0x46cbc0) + MEM(uint16_t, 0x46cbc4);
        } else {
            score = MEM(uint16_t, 0x46cbb8) + MEM(uint16_t, 0x46cbbc);
        }
    } else if (b == 1) {
        score = 0;
    } else if (b == 2) {
        U16(p, 0x3a)++;
        score = (int32_t)U32(p, 0x2c);
        U8(p, 0x2b) = 0x14;
        U32(p, 0x10) += (uint32_t)score;
    }
    if (score != 0) {
        uint32_t old = U32(p, 0x10);
        uint32_t sum = old + (uint32_t)score;
        U32(p, 0x2c) = (uint32_t)score;
        U8(p, 0x30) = 0x14;
        U32(p, 0x10) = sum;
        if (sum > 99999999u) U32(p, 0x10) = 99999999;
    }
}

/* 0x413d80 Hud_PlayerScoreDraw(player): flashes the multiplier / lock-on marker (+0x2b timer) and the last award popup (+0x30 timer). */
void __cdecl re_Hud_PlayerScoreDraw(uint8_t *p)
{
    uint8_t vc1 = U8(PTR(0x786aa0), 7);                    /* cl */
    uint8_t bl = (uint8_t)(vc1 * 3);
    uint8_t t = U8(p, 0x2b);
    int flag = t & 1;
    int8_t id = S8(p, 0);
    uint8_t c;

    if (vc1 == 1) flag = (flag == 0);
    if (t != 0) {
        uint32_t y = bl + 2;
        if (flag == 0) {
            if (vc1 == 0) {
                CURSOR(id * 0x1d - 0x1b, 4, 1);
                SHOW(0x4578a8, 0);
            }
            CURSOR(id * 0x21 - 0x1b, y, 1);
            SHOW(0x4578a4, 0);
            CURSOR(id * 0x21 - 0x19, y, 1);
            NUMBER(0x457920, U8(PTR(0x786aa0), 7) == 0 ? 3 : (uint32_t)(int32_t)S8(p, 0x28), 0x46cbe0);
        } else {
            if (vc1 == 0) {
                CURSOR(id * 0x1d - 0x1b, 4, 1);
                CLEAR();
            }
            CURSOR(id * 0x21 - 0x1b, y, 1);
            CLEAR();
            CURSOR(id * 0x21 - 0x19, y, 1);
            CHARS(id * 0x21 - 0x19, y, 0x46cbe4, 1);
        }
        U8(p, 0x2b)--;
    }
    c = U8(p, 0x30);
    if (c != 0) {
        if (c == 0x14) {
            uint32_t y = bl + 2;
            CURSOR((int16_t)(id + 0x7c1) * 0x21, y, 1);
            NUMBER(0x457920, U32(p, 0x2c), 0x46cbdc);
        } else if (c == 1) {
            uint32_t y = bl + 2;
            CURSOR((int16_t)(id + 0x7c1) * 0x21, y, 1);
            CHARS((int16_t)(id + 0x7c1) * 0x21, y, 0x46cbd4, 1);
        }
        U8(p, 0x30)--;
    }
}

/* 0x4140c0 Result_DrawPlayerFrame(n): the result screen frame cells for player n (1/2): x = n*0x16 - 8 / -0xf. */
void __cdecl re_Result_DrawPlayerFrame(int8_t n)
{
    int16_t x = (int16_t)(n * 0x16);
    CURSOR(0x11, 9, 1);
    SHOW(0x4578c8, 5);
    CURSOR(x - 8, 0x13, 1);
    SHOW(0x4578c8, 9);
    CURSOR(x - 0xf, 7, 1);
    SHOW(0x4578c8, 6);
    CURSOR(x - 8, 7, 1);
    SHOW(0x4578c8, (uint16_t)(n + 6));
}

/* 0x414160 Result_DrawPlayerStats(player): score, kills (+0x34), word +0x26, shots, hits and the accuracy pct = hits*1000/shots/10
 * (C equivalent: x = id*0x16 - 0x10; rows y = 9, 0xb, 0xd, 0xf, 0x11 print +0x10, u16 +0x34, s16 +0x26, +0x18, +0x20 with
 * SprCache_PrintNumber(0x4578f0, v, 0x46cbf0); then 0x436720 prints 0x46cbe4 at (x, 0x13) and row 0x13 prints the percentage).
 * Verbatim naked port: the number printer 0x429c30 reads an uninitialised stack byte ([esp+0x10] of its frame) so the stack depth
 * of this function must equal the original's (3 saved registers, args pushed in place); GCC's frame is 0x24 bytes deeper and
 * diverged on freeplay-all at tick 72458.  The saved-register values must match too: 0x436720's prologue pushes ebx/esi/edi/ebp
 * and the printer's uninitialised slot then reads those stale bytes, hence the calls go through memory, not through a register. */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
/* call targets for the naked port below: indirect through memory so that no register (ebx!) is disturbed */
uint32_t re_b42_tbl[3] = { 0x429900, 0x429c30, 0x436720 };

__attribute__((naked)) void __cdecl re_Result_DrawPlayerStats(uint8_t *p)
{
    __asm__ volatile (
        ".intel_syntax noprefix\n"
        "push ebx\n"
        "push esi\n"
        "mov esi,[esp+0xc]\n"
        "push edi\n"
        "mov edi,0\n"
        "mov ecx,[esi+0x18]\n"
        "test ecx,ecx\n"
        "je 1f\n"
        "mov eax,[esi+0x20]\n"
        "lea edx,[eax+eax*4]\n"
        "lea ebx,[edx+edx*4]\n"
        "sub edx,edx\n"
        "lea eax,[ebx+ebx*4]\n"
        "shl eax,3\n"
        "div ecx\n"
        "mov ecx,0xa\n"
        "sub edx,edx\n"
        "div ecx\n"
        "mov edi,eax\n"
        "1:\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0x9\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "mov ecx,[esi+0x10]\n"
        "push 0x46cbf0\n"
        "push ecx\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0xb\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "xor eax,eax\n"
        "mov ax,[esi+0x34]\n"
        "push 0x46cbf0\n"
        "push eax\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0xd\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "movsx ecx,word ptr [esi+0x26]\n"
        "push 0x46cbf0\n"
        "push ecx\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0xf\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "mov ecx,[esi+0x18]\n"
        "push 0x46cbf0\n"
        "push ecx\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0x11\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "mov ecx,[esi+0x20]\n"
        "push 0x46cbf0\n"
        "push ecx\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0x46cbe4\n"
        "push 0x13\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl+8]\n"
        "add esp,0x10\n"
        "movsx ax,byte ptr [esi]\n"
        "imul ax,ax,0x16\n"
        "sub ax,0x10\n"
        "push 1\n"
        "push 0x13\n"
        "push eax\n"
        "call dword ptr [_re_b42_tbl]\n"
        "add esp,0xc\n"
        "push 0x46cbf0\n"
        "push edi\n"
        "push 0x4578f0\n"
        "call dword ptr [_re_b42_tbl+4]\n"
        "add esp,0xc\n"
        "pop edi\n"
        "pop esi\n"
        "pop ebx\n"
        "ret\n"
        ".att_syntax\n"
    );
}
#endif

/* 0x4142d0 Result_ClearPlayer(n): clears the frame cells drawn by Result_DrawPlayerFrame and blanks the stats column (rows 9..19). */
void __cdecl re_Result_ClearPlayer(uint32_t n)
{
    int16_t x = (int16_t)((int16_t)n * 0x16);
    uint16_t row;
    CURSOR(0x11, 9, 1);
    CLEAR();
    CURSOR(x - 8, 0x13, 1);
    CLEAR();
    CURSOR(x - 0xf, 7, 1);
    CLEAR();
    CURSOR(x - 8, 7, 1);
    CLEAR();
    row = 0;
    do {
        uint32_t y = (uint32_t)row + 9;
        row++;
        CURSOR(x - 0x10, y, 1);
        CHARS(x - 0x10, y, 0x46cbe4, 1);
    } while (row < 0xb);
}

/* 0x414370 Result_Update(): while the result overlay timer 0x4dcdb2 runs (<= 0x96 shows it) draws the player cells; at the end
 * clears the player counters 0x4cf1d8.. and blanks everything. */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Result_Update(void)
{
    int16_t t = MEM(int16_t, 0x4dcdb2);
    if (t == 0) return;
    if (t <= 0x96) {
        int32_t idx;
        if (MEM(int16_t, 0x4cf14a) == 2) {
            if (t == 0x96) C2(0x4366a0, 2, 0);
            CURSOR(0xf, 4, 1);
            SHOW(0x4578c8, 0);
            CURSOR(0x1b, 4, 1);
            idx = MEM(int16_t, 0x4cf148);
        } else {
            CURSOR(0x11, 4, 1);
            SHOW(0x4578c8, 1);
            CURSOR(0x1a, 4, 1);
            idx = MEM(int16_t, 0x4cf14a);
        }
        SHOW(0x4578c8, idx + 2);
        if (MEM(uint8_t, 0x4cf1c1) == 2) {
            C1(0x410230, 1);
            C1(0x414160, 0x4cf1c0);
            C1(0x4140c0, 1);
        }
        if (MEM(uint8_t, 0x4cf205) == 2) {
            C1(0x410230, 2);
            C1(0x414160, 0x4cf204);
            C1(0x4140c0, 2);
        }
        C3(0x437bc0, 0xffffffd0, 0xffffffd0, 0xffffffd0);               /* Gfx_SetLight */
    }
    t = (int16_t)(MEM(int16_t, 0x4dcdb2) - 1);
    MEM(int16_t, 0x4dcdb2) = t;
    if (t <= 0) {
        MEM(uint16_t, 0x4cf1f4) = 0;
        MEM(uint32_t, 0x4cf1d8) = 0;
        MEM(uint16_t, 0x4cf1e6) = 0;
        MEM(uint32_t, 0x4cf1e0) = 0;
        MEM(uint16_t, 0x4cf238) = 0;
        MEM(uint16_t, 0x4cf22a) = 0;
        MEM(uint32_t, 0x4cf21c) = 0;
        MEM(uint32_t, 0x4cf224) = 0;
        C3(0x437bc0, 0, 0, 0);
        CURSOR(0xf, 4, 1);
        CLEAR();
        CURSOR(0x11, 4, 1);
        CLEAR();
        CURSOR(0x1b, 4, 1);
        CLEAR();
        CURSOR(0x1a, 4, 1);
        CLEAR();
        C1(0x4142d0, 1);
        C1(0x4142d0, 2);
    }
}
#endif

/* 0x414540 Hud_PlayerUpdate(player): score, 0x410560, (VC1 mode: 0x413fa0 + 0x414080) and the popup draw. */
void __cdecl re_Hud_PlayerUpdate(uint8_t *p)
{
    C1(0x413a10, p);
    C1(0x410560, p);
    if (U8(PTR(0x786aa0), 7) == 1) {
        C1(0x413fa0, p);
        C1(0x414080, p);
    }
    C1(0x413d80, p);
}

/* 0x414590 Hud_AllUpdate(): per-tick HUD for both players that are playing, then the result overlay. */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Hud_AllUpdate(void)
{
    C0(0x413960);
    if (MEM(uint8_t, 0x4cf1c1) == 2) C1(0x414540, 0x4cf1c0);
    if (MEM(uint8_t, 0x4cf205) == 2) C1(0x414540, 0x4cf204);
    C0(0x414370);
}
#endif

/* 0x4145d0 Hud_ClearBonusText(): blank the two bonus text rows at (0x14, 2) and (0x14, 3). */
void __cdecl re_Hud_ClearBonusText(void)
{
    CHARS(0x14, 2, 0x46cbd4, 1);
    CHARS(0x14, 3, 0x46cbd4, 1);
}

/* 0x414600 Hud_BonusTextUpdate(): the bonus number (0x4cf910) blinks while its timer 0x4cf913 counts down. */
void __cdecl re_Hud_BonusTextUpdate(void)
{
    uint8_t t = MEM(uint8_t, 0x4cf913);
    if (t == 0) {
        C0(0x4145d0);
        return;
    }
    if ((t & 7) < 3) {
        CURSOR(0x14, 2, 1);
        NUMBER(0x457920, MEM(uint16_t, 0x4cf910), 0x46cbdc);
        MEM(uint8_t, 0x4cf913)--;
        return;
    }
    C0(0x4145d0);
    MEM(uint8_t, 0x4cf913)--;
}

/* 0x414650 Player_AwardBonus(points): gives every playing player points * multiplier and starts the bonus popup (30 ticks). */
void __cdecl re_Player_AwardBonus(uint16_t points)
{
    uint8_t *p = (uint8_t *)(uintptr_t)0x4cf1c0;
    int i;
    for (i = 0; i < 2; i++, p += 0x44) {
        if (U8(p, 1) == 2) {
            uint32_t v = points;
            CALL(void, __cdecl, 0x413d50, (uint8_t *, int32_t))(p, S8(p, 0x28) * (int32_t)v);
            U32(p, 0x2c) = v;
            U8(p, 0x30) = 0x14;
        }
    }
    MEM(uint8_t, 0x4cf913) = 0x1e;
    MEM(uint16_t, 0x4cf910) = points;
}

/* ================================================================================================================== */
/* stage props                                                                                                        */
/* ================================================================================================================== */

/* 0x411f30 StageObj_State411f30(obj): 4-state prop - waits for stage timer 0x1b56, then starts the model, slides it in
 * (0x41b160) until it reaches its target x, spawns the effect 0x412de0 and finally hides itself (flags &= ~0x80). */
void __cdecl re_StageObj_State411f30(uint8_t *p)
{
    uint8_t st = U8(p, 8);
    switch (st) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0x1b56) {
            U32(p, 0x3c) = 0x656e70;
            U8(p, 8) = (uint8_t)(st + 1);
            StageObj_Draw(p);
            return;
        }
        break;
    case 1:
        C4(0x41b0e0, p, 0x48afe8 + S8(p, 7) * 0x14, 0, 0);
        if (U8(p, 7) == 0) SND(0xa01108ff);
        U8(p, 8) = (uint8_t)(U8(p, 8) + 1);
        StageObj_Draw(p);
        return;
    case 2:
        C4(0x41b160, p, U32(p, 0x24), 0, 0);
        if (!(F32(p, 0x24) < F32(p, 0x90)) && !(F32(p, 0x24) > F32(p, 0x90))) {
            CALL(void, __cdecl, 0x412de0, (float, uint32_t, uint32_t, uint32_t))
                ((float)(F32(p, 0x8c) - KF(0x44d2dc)), U32(p, 0x90), U32(p, 0x94), 0x40800000);
            if (U8(p, 7) == 0) SND(0xa01107ff);
            U32(p, 0x18) = 0;
            U8(p, 8) = (uint8_t)(U8(p, 8) + 1);
            StageObj_Draw(p);
            return;
        }
        break;
    case 3:
        U32(p, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }
    StageObj_Draw(p);
}

/* 0x4137f0 StageObj_Anim4137f0(task): pop-up effect model: (state word +2) 1 = grow (+0.1 per tick for 10 ticks), 2 = shrink
 * (-0.05 per tick for 14), 3 = finish (clears the effect, task state = 2).  Draws the model (frame +0x38, 16 frames,
 * tables 0x46c580 / 0x46c5c0) at the owner's position unless the owner is hidden (flags & 0x40). */
void __cdecl re_StageObj_Anim4137f0(uint8_t *task)
{
    uint8_t *o = *(uint8_t **)(task + 4);
    uint32_t ang = U32(o, 0x2c);                           /* edi */
    uint8_t *owner = *(uint8_t **)(o + 0x28);              /* ebx */
    uint8_t bl;
    uint32_t model;

    if (MEM(uint8_t, 0x4dcdae) != 1) {
        uint16_t s = U16(o, 2);
        if (s == 1) {
            F32(o, 8) = F32(o, 8) + KF(0x44d35c);
            F32(o, 0x10) = F32(o, 0x10) + KF(0x44d35c);
            F32(o, 0x14) = F32(o, 0x14) + KF(0x44d35c);
            F32(o, 0x18) = F32(o, 0x18) + KF(0x44d35c);
            if (U16(o, 0x34) >= 10) U16(o, 2) = 2;
            U16(o, 0x34)++;
        } else if (s == 2) {
            F32(o, 8) = F32(o, 8) - KF(0x44d354);
            if (U16(o, 0x34) >= 0xe) U16(o, 2) = 3;
            U16(o, 0x34)++;
        } else if (s == 3) {
            U16(o, 0) = 0;
            U8(task, 0) = 2;
        }
    }
    if (U32(owner, 0) & 0x40) return;
    MAT_PUSH();
    MAT_TRANS(U32(owner, 0x8c), U32(owner, 0x90), U32(owner, 0x94));
    C1(0x4418a0, ang);
    MAT_TRANS(U32(o, 4), U32(o, 8), U32(o, 0xc));
    C0(0x40e9e0);
    C3(0x441e00, U32(o, 0x10), U32(o, 0x14), U32(o, 0x18));
    bl = U8(o, 0x38);
    if (bl & 0x10) {
        bl &= 0xf;
        model = MEM(uint32_t, 0x46c5c0 + bl * 4);
    } else {
        model = MEM(uint32_t, 0x46c580 + bl * 4);
    }
    C1(0x4421c0, model);
    if (MEM(uint8_t, 0x4dcdae) != 1) {
        bl = (uint8_t)((bl + 1) & 0xf);
        U32(o, 0x38) = (uint32_t)bl | (U32(o, 0x38) & 0xf0);
    }
    MAT_POP();
}

/* 0x414b90 StageObj_ReleaseTarget(obj): if the object is not in a lock-on mode (flags & 0xe) copy its position +0x70 to +0x7c;
 * otherwise, when it has a slot (+0x500 != 0xff) and the stage context is in state 2, drop to 1 and unlink the object. */
void __cdecl re_StageObj_ReleaseTarget(uint8_t *obj)
{
    if ((U32(obj, 0xc) & 0xe) == 0) {
        uint32_t a = U32(obj, 0x70), b = U32(obj, 0x74), c = U32(obj, 0x78);
        U32(obj, 0x7c) = a;
        U32(obj, 0x80) = b;
        U32(obj, 0x84) = c;
        return;
    }
    if (U8(obj, 0x500) != 0xff && U8(PTR(0x4cf164), 1) == 2) {
        U8(PTR(0x4cf164), 1) = 1;
        if (U32(PTR(0x4cf164), 0x2c) == (uint32_t)(uintptr_t)obj) U32(PTR(0x4cf164), 0x2c) = U32(PTR(0x4cf164), 0x30);
        U32(PTR(0x4cf164), 0x30) = 0;
    }
}
