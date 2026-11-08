/* Lane MISC fix-b3 / asm2c-b2: clean C ports of Config_LoadIni, Config_ReadBookKeep, Result_*, Hud_AllUpdate, Obj_ClampPos_A, Obj_Init41f090/1e0
 * (Config_*, Obj_ClampPos_A, Obj_Init41f1e0 are C; Obj_Init41f090 stays naked (C diverged freeplay-all t27311); Result_DrawPlayerStats414160, Result_Update and Hud_AllUpdate stay verbatim naked because they feed stack residue to the number printer 0x429c30; formerly all naked; the older C versions stay under #if 0 in misc_b42.c / misc_b25.c / act_obj.c). */
#include <windows.h>
#include <string.h>
#include "sys.h"
#include "act.h"

#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)      (*(float *)(uintptr_t)(a))
#define LEAF  __attribute__((optimize("omit-frame-pointer", "optimize-sibling-calls")))
#define C0(a)      CALL(void, __cdecl, a, (void))()
#define C1(a, x)   CALL(void, __cdecl, a, (uint32_t))(x)

/* absolute call targets in the EXE (indirect calls keep every register untouched) */
__asm__(".data\n\t"
    ".align 4\n\tfx3_404560: .long 0x404560\n\t"
    ".align 4\n\tfx3_405fc0: .long 0x405fc0\n\t"
    ".align 4\n\tfx3_406e40: .long 0x406e40\n\t"
    ".align 4\n\tfx3_410230: .long 0x410230\n\t"
    ".align 4\n\tfx3_413960: .long 0x413960\n\t"
    ".align 4\n\tfx3_4140c0: .long 0x4140c0\n\t"
    ".align 4\n\tfx3_414160: .long 0x414160\n\t"
    ".align 4\n\tfx3_4142d0: .long 0x4142d0\n\t"
    ".align 4\n\tfx3_414370: .long 0x414370\n\t"
    ".align 4\n\tfx3_414540: .long 0x414540\n\t"
    ".align 4\n\tfx3_41ef80: .long 0x41ef80\n\t"
    ".align 4\n\tfx3_429900: .long 0x429900\n\t"
    ".align 4\n\tfx3_429a20: .long 0x429a20\n\t"
    ".align 4\n\tfx3_429ac0: .long 0x429ac0\n\t"
    ".align 4\n\tfx3_429c30: .long 0x429c30\n\t"
    ".align 4\n\tfx3_4366a0: .long 0x4366a0\n\t"
    ".align 4\n\tfx3_436720: .long 0x436720\n\t"
    ".align 4\n\tfx3_437bc0: .long 0x437bc0\n\t"
    ".text\n\t");

#define PTR(a)     (MEM(uint8_t *, a))
#define S(a)             ((const char *)(uintptr_t)(a))
#define G8(a)            MEM(uint8_t, a)
#define INI_PATH         MEM(uint32_t, 0x786a48)                           /* g_iniPath */
#define INI(sec, key, d) GetPrivateProfileIntA(S(sec), S(key), (d), (LPCSTR)(uintptr_t)INI_PATH)
/* 0x406090 Config_LoadIni(): fills the configuration globals from vcop2.ini (window, keyboard / mouse / pad
 * mappings, game settings pointed to by 0x786aa8 / 0x786aac / 0x7869f0 / 0x786aa0, book-keeping, VC1/VC2 tables).  Returns 1. */
void __cdecl re_Config_ReadBookKeep(uint8_t *dest, LPCSTR ini, LPCSTR section, uint32_t key, int32_t count);
LEAF uint32_t __cdecl re_Config_LoadIni(void)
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

/* 0x406e40 Config_ReadBookKeep(dest, ini, section, key, count): dest[i] = GetPrivateProfileInt(section, wsprintf(fmt 0x455dc0, key, i), 0, ini). */
LEAF void __cdecl re_Config_ReadBookKeep(uint8_t *dest, LPCSTR ini, LPCSTR section, uint32_t key, int32_t count)
{
    char buf[0x100];
    for (int32_t i = 0; i < count; i++) {
        wsprintfA(buf, (LPCSTR)0x455dc0, key, i);
        dest[i] = (uint8_t)GetPrivateProfileIntA(section, buf, 0, ini);
    }
}

#define CURSOR(x, y, c)  CALL(void, __cdecl, 0x429900, (int32_t, int32_t, int32_t))(x, y, c)
#define SHOW(a, n)       CALL(void, __cdecl, 0x429a20, (uint32_t, int32_t))(a, n)
#define CLEAR()          C0(0x429ac0)
#define PRINT(v)         CALL(void, __cdecl, 0x429c30, (uint32_t, uint32_t, uint32_t))(0x4578f0, (uint32_t)(v), 0x46cbf0)

/* verbatim port of the original at 0x00414160 */
__attribute__((naked)) void re_Result_DrawPlayerStats414160(void)
{
    __asm__ volatile(
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "mov    0xc(%esp),%esi\n\t"
        "push   %edi\n\t"
        "mov    $0x0,%edi\n\t"
        "mov    0x18(%esi),%ecx\n\t"
        "test   %ecx,%ecx\n\t"
        "je .L414191\n\t"
        "mov    0x20(%esi),%eax\n\t"
        "lea    (%eax,%eax,4),%edx\n\t"
        "lea    (%edx,%edx,4),%ebx\n\t"
        "sub    %edx,%edx\n\t"
        "lea    (%ebx,%ebx,4),%eax\n\t"
        "shl    $0x3,%eax\n\t"
        "div    %ecx\n\t"
        "mov    $0xa,%ecx\n\t"
        "sub    %edx,%edx\n\t"
        "div    %ecx\n\t"
        "mov    %eax,%edi\n\t"
        ".L414191:\n\tmovsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "push   $0x1\n\t"
        "push   $0x9\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4141a7,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    0x10(%esi),%ecx\n\t"
        "push   $0x46cbf0\n\t"
        "push   %ecx\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x4141bd,-4(%esp)\n\t"
        "movsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0xb\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4141d6,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "xor    %eax,%eax\n\t"
        "mov    0x34(%esi),%ax\n\t"
        "push   $0x46cbf0\n\t"
        "push   %eax\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x4141ef,-4(%esp)\n\t"
        "movsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0xd\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x414208,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "movswl 0x26(%esi),%ecx\n\t"
        "push   $0x46cbf0\n\t"
        "push   %ecx\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x41421f,-4(%esp)\n\t"
        "movsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0xf\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x414238,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    0x18(%esi),%ecx\n\t"
        "push   $0x46cbf0\n\t"
        "push   %ecx\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x41424e,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "movsbw (%esi),%ax\n\t"
        "push   $0x1\n\t"
        "push   $0x11\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x414267,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    0x20(%esi),%ecx\n\t"
        "push   $0x46cbf0\n\t"
        "push   %ecx\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x41427d,-4(%esp)\n\t"
        "movsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x46cbe4\n\t"
        "push   $0x13\n\t"
        "push   %eax\n\t"
        "call *fx3_436720\n\t"
        "movl $0x41429b,-4(%esp)\n\t"
        "movsbw (%esi),%ax\n\t"
        "imul   $0x16,%ax,%ax\n\t"
        "sub    $0x10,%ax\n\t"
        "add    $0x10,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x13\n\t"
        "push   %eax\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4142b4,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x46cbf0\n\t"
        "push   %edi\n\t"
        "push   $0x4578f0\n\t"
        "call *fx3_429c30\n\t"
        "movl $0x4142c7,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x00414370 */
__attribute__((naked)) void re_Result_Update(void)
{
    __asm__ volatile(
        "mov    0x4dcdb2,%ax\n\t"
        "test   %ax,%ax\n\t"
        "je .L414536\n\t"
        "cmp    $0x96,%ax\n\t"
        "jg .L414484\n\t"
        "cmpw   $0x2,0x4cf14a\n\t"
        "je .L4143c7\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x11\n\t"
        "call *fx3_429900\n\t"
        "movl $0x41439e,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x4578c8\n\t"
        "call *fx3_429a20\n\t"
        "movl $0x4143ad,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x1a\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4143bb,-4(%esp)\n\t"
        "movswl 0x4cf14a,%eax\n\t"
        "add    $0xc,%esp\n\t"
        "jmp .L41440b\n\t"
        ".L4143c7:\n\tcmp    $0x96,%ax\n\t"
        "jne .L4143d9\n\t"
        "push   $0x0\n\t"
        "push   $0x2\n\t"
        "call *fx3_4366a0\n\t"
        "movl $0x4143d6,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        ".L4143d9:\n\tpush   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0xf\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4143e4,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x0\n\t"
        "push   $0x4578c8\n\t"
        "call *fx3_429a20\n\t"
        "movl $0x4143f3,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x1b\n\t"
        "call *fx3_429900\n\t"
        "movl $0x414401,-4(%esp)\n\t"
        "movswl 0x4cf148,%eax\n\t"
        "add    $0xc,%esp\n\t"
        ".L41440b:\n\tadd    $0x2,%eax\n\t"
        "push   %eax\n\t"
        "push   $0x4578c8\n\t"
        "call *fx3_429a20\n\t"
        "movl $0x414419,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "mov    0x4cf1c1,%al\n\t"
        "cmp    $0x2,%al\n\t"
        "jne .L414446\n\t"
        "push   $0x1\n\t"
        "call *fx3_410230\n\t"
        "movl $0x41442c,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x4cf1c0\n\t"
        "call *fx3_414160\n\t"
        "movl $0x414439,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x1\n\t"
        "call *fx3_4140c0\n\t"
        "movl $0x414443,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L414446:\n\tmov    0x4cf205,%al\n\t"
        "cmp    $0x2,%al\n\t"
        "jne .L414470\n\t"
        "push   $0x2\n\t"
        "call *fx3_410230\n\t"
        "movl $0x414456,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x4cf204\n\t"
        "call *fx3_414160\n\t"
        "movl $0x414463,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x2\n\t"
        "call *fx3_4140c0\n\t"
        "movl $0x41446d,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L414470:\n\tpush   $0xffffffd0\n\t"
        "push   $0xffffffd0\n\t"
        "push   $0xffffffd0\n\t"
        "call *fx3_437bc0\n\t"
        "movl $0x41447b,-4(%esp)\n\t"
        "mov    0x4dcdb2,%ax\n\t"
        "add    $0xc,%esp\n\t"
        ".L414484:\n\tdec    %ax\n\t"
        "xor    %ecx,%ecx\n\t"
        "mov    %ax,0x4dcdb2\n\t"
        "test   %ax,%ax\n\t"
        "jg .L414536\n\t"
        "mov    %cx,0x4cf1f4\n\t"
        "mov    %ecx,0x4cf1d8\n\t"
        "mov    %cx,0x4cf1e6\n\t"
        "mov    %ecx,0x4cf1e0\n\t"
        "mov    %cx,0x4cf238\n\t"
        "push   %ecx\n\t"
        "mov    %cx,0x4cf22a\n\t"
        "push   %ecx\n\t"
        "push   %ecx\n\t"
        "mov    %ecx,0x4cf21c\n\t"
        "mov    %ecx,0x4cf224\n\t"
        "call *fx3_437bc0\n\t"
        "movl $0x4144d3,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0xf\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4144e1,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *fx3_429ac0\n\t"
        "movl $0x4144e9,-4(%esp)\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x11\n\t"
        "call *fx3_429900\n\t"
        "movl $0x4144f4,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *fx3_429ac0\n\t"
        "movl $0x4144fc,-4(%esp)\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x1b\n\t"
        "call *fx3_429900\n\t"
        "movl $0x414507,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *fx3_429ac0\n\t"
        "movl $0x41450f,-4(%esp)\n\t"
        "push   $0x1\n\t"
        "push   $0x4\n\t"
        "push   $0x1a\n\t"
        "call *fx3_429900\n\t"
        "movl $0x41451a,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *fx3_429ac0\n\t"
        "movl $0x414522,-4(%esp)\n\t"
        "push   $0x1\n\t"
        "call *fx3_4142d0\n\t"
        "movl $0x414529,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x2\n\t"
        "call *fx3_4142d0\n\t"
        "movl $0x414533,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L414536:\n\tret\n\t"
    );
}

/* verbatim port of the original at 0x00414590 */
__attribute__((naked)) void re_Hud_AllUpdate(void)
{
    __asm__ volatile(
        "call *fx3_413960\n\t"
        "movl $0x414595,-4(%esp)\n\t"
        "mov    0x4cf1c1,%al\n\t"
        "cmp    $0x2,%al\n\t"
        "jne .L4145ab\n\t"
        "push   $0x4cf1c0\n\t"
        "call *fx3_414540\n\t"
        "movl $0x4145a8,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L4145ab:\n\tmov    0x4cf205,%al\n\t"
        "cmp    $0x2,%al\n\t"
        "jne .L4145c1\n\t"
        "push   $0x4cf204\n\t"
        "call *fx3_414540\n\t"
        "movl $0x4145be,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L4145c1:\n\tjmp *fx3_414370\n\t"
    );
}

/* 0x421a10 Obj_ClampPos_A(e): keep the object's x/z near its anchor.  Stage 7: x clamped to anchor(+0x98) +- K608 and z to
 * anchor(+0xa0) +- K608 (compares in extended precision, stores rounded).  Otherwise x is clamped by raw float bits to
 * [0x4059999a, 0x40933333], and +0x24 is set to -2.67 when t = z + K688 (negated when t <= K604, as a float) has bits > 2.0f. */
LEAF void __cdecl re_Obj_ClampPos_A(uint8_t *e)
{
    if (U16(MEM(uint8_t *, 0x4cf164), 0x18) == 7) {
        long double t, k = KF(0x44d608);
        t = (long double)F32(e, 0x98) + k;
        if (t < (long double)F32(e, 0x8c)) F32(e, 0x8c) = (float)t;
        t = (long double)F32(e, 0x98) - k;
        if (t > (long double)F32(e, 0x8c)) F32(e, 0x8c) = (float)t;
        t = (long double)F32(e, 0xa0) + k;
        if (t < (long double)F32(e, 0x94)) F32(e, 0x94) = (float)t;
        t = (long double)F32(e, 0xa0) - k;
        if (t > (long double)F32(e, 0x94)) F32(e, 0x94) = (float)t;
    } else {
        if ((int32_t)U32(e, 0x8c) < 0x4059999a) U32(e, 0x8c) = 0x4059999a;
        if ((int32_t)U32(e, 0x8c) > 0x40933333) U32(e, 0x8c) = 0x40933333;
        long double t = (long double)F32(e, 0x94) + (long double)KF(0x44d688);
        float r = (float)t;
        if (t <= (long double)KF(0x44d604)) r = -r;
        union { float f; int32_t i; } u = { r };
        if (u.i > 0x40000000) U32(e, 0x24) = 0xc02ae148;
    }
}

/* verbatim port of the original at 0x0041f090 */
__attribute__((naked)) void re_Obj_Init41f090(void)
{
    __asm__ volatile(
        "push   %esi\n\t"
        "push   $0x46a128\n\t"
        "mov    0xc(%esp),%esi\n\t"
        "lea    0x730(%esi),%eax\n\t"
        "push   %eax\n\t"
        "push   %esi\n\t"
        "call *fx3_404560\n\t"
        "movl $0x41f0a7,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "movl   $0x41ef80,0x38(%esi)\n\t"
        "push   %esi\n\t"
        "call *fx3_41ef80\n\t"
        "movl $0x41f0b7,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "pop    %esi\n\t"
        "ret\n\t"
    );
}

/* 0x41f1e0: body 0x46a2e8 -> state 0x41f210. */
LEAF void __cdecl re_Obj_Init41f1e0(uint8_t *o)
{
    CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, o + 0x730, 0x46a2e8);
    U32(o, 0x38) = 0x41f210;
}
