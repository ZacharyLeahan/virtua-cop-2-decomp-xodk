/* Small helpers in 0x404000-0x408c00 that are not 3D: a 4096-entry float table lookup, a decimal
 * formatter, a mode predicate, and the option-dialog <-> config copy functions (r3d-b4).
 * Globals without a symbol are reached with MEM(). The dialog helpers call user32 through the
 * IAT cells 0x807424 (SendMessageA) and 0x807468 (CheckRadioButton). */
#include "r3d.h"

#define M8(a)  MEM(uint8_t, a)
#define M32(a) MEM(uint32_t, a)
#define P8(a)  MEM(uint8_t *, a)

/* 0x405110: float from a 4096-entry table (0x4a6a18), indexed by angle/16 (round toward zero),
 * wrapped to 12 bits. Returned in ST0. */
long double __cdecl re_Math_Table4096(short angle)
{
    int a = angle;
    uint32_t i = (uint32_t)(a + ((a >> 31) & 0xf)) >> 4 & 0xfff;
    return (long double)MEM(float, 0x4a6a18 + i * 4);
}

/* 0x407b00: 1 unless the mode is 7, 0xb or 0xc, or netplay is on. */
int __cdecl re_Game_ModeAllowsInput(void)
{
    int16_t m = MEM(int16_t, 0x4cf1b4);
    if (m == 7 || MEM(int32_t, 0x489d8c) != 0 || m == 0xb || m == 0xc) return 0;
    return 1;
}

/* 0x407a60: n as a decimal string without leading zeros for 0..999, in the static buffer 0x4ceac0. */
char *__cdecl re_Num_ToDecStr(int n)
{
    uint8_t *buf = (uint8_t *)0x4ceac0;
    int q = n / 100;
    if (q != 0) {
        int r = n % 100;
        buf[0] = (uint8_t)(q + '0');
        buf[3] = 0;
        buf[1] = (uint8_t)(r / 10 + '0');
        buf[2] = (uint8_t)(r % 10 + '0');
        return (char *)buf;
    }
    q = n / 10;
    if (q != 0) {
        buf[2] = 0;
        buf[0] = (uint8_t)(q + '0');
        buf[1] = (uint8_t)(n % 10 + '0');
        return (char *)buf;
    }
    buf[0] = (uint8_t)(n + '0');
    buf[1] = 0;
    return (char *)buf;
}

/* ---- option dialogs: saved settings (0x455xxx) <-> working copy (0x4ceaxx/0x4cebxx) <-> config ---- */

/* 0x405ea0: defaults block -> working copy. */
void __cdecl re_Opt_LoadPage1(void)
{
    uint32_t a = M32(0x45574c), c = M32(0x455750), d = M32(0x455754);
    M32(0x4ceb74) = a;
    uint32_t b = M32(0x455760);
    M32(0x4ceb64) = c;
    M32(0x4cead0) = d;
    M32(0x4ceacc) = b;
}

/* 0x405ed0: working copy -> saved block and config record (0x786aa0). */
void __cdecl re_Opt_StorePage1(void)
{
    uint32_t a = M32(0x4ceb74), c = M32(0x4ceb64), d = M32(0x4cead0);
    M32(0x45574c) = a;
    uint32_t b = M32(0x4ceacc);
    M32(0x455750) = c;
    M32(0x455754) = d;
    M32(0x455760) = b;
    if (b == 0) {
        P8(0x786aa0)[6] = (uint8_t)(M32(0x4ceb74) ^ 1);
        P8(0x786aa0)[5] = (uint8_t)(M32(0x455750) ^ 1);
        M32(0x45575c) = M32(0x455754);
    } else {
        P8(0x786aa0)[6] = 0;
        P8(0x786aa0)[5] = 0;
        M32(0x45575c) = 1;
    }
}

/* 0x405da0: config record -> working copy (page 2). */
void __cdecl re_Opt_LoadPage2(void)
{
    uint8_t *p = P8(0x786aa0);
    M32(0x4ceb60) = (int32_t)(int8_t)(p[8] ^ 1);
    M32(0x4ceb70) = (int32_t)(int8_t)(p[3] ^ 1);
    M32(0x4ceb58) = (uint32_t)(uint8_t)(M8(0x52b483) ^ 1);
    M32(0x4ceb68) = M32(0x455758);
}

/* 0x405df0: working copy -> config record (page 2). */
void __cdecl re_Opt_StorePage2(void)
{
    P8(0x786aa0)[8] = (uint8_t)(M32(0x4ceb60) ^ 1);
    P8(0x786aa0)[3] = (uint8_t)(M32(0x4ceb70) ^ 1);
    M8(0x52b483) = (uint8_t)(M32(0x4ceb58) ^ 1);
    M32(0x455758) = M32(0x4ceb68);
}

/* 0x405a50: config records (0x786aa0/0x7869f0/0x786aa8/0x786aac) -> working copy (page 3). */
void __cdecl re_Opt_LoadPage3(void)
{
    int32_t v = (int8_t)P8(0x786aa0)[1];
    M32(0x4ceb6c) = (uint32_t)v ^ 1;
    int32_t t = (int8_t)P8(0x7869f0)[0] - 1;
    M32(0x4cead4) = (uint32_t)t;
    if (t < 0) M32(0x4cead4) = 0;
    M32(0x4ceab0) = P8(0x786aa8)[2];
    M32(0x4ceab4) = P8(0x786aac)[2];
    M32(0x4ceaa8) = (uint32_t)P8(0x786aa8)[1] - 1;
    M32(0x4ceaac) = (uint32_t)P8(0x786aac)[1] - 1;
    uint8_t k = P8(0x7869f0)[1];
    if (k == 0xff) M32(0x4ceb5c) = 10;
    else M32(0x4ceb5c) = (uint32_t)(int32_t)(int8_t)k;
    M32(0x4ceb78) = (uint32_t)(int32_t)(int8_t)P8(0x7869f0)[2];
    M32(0x4ceab8) = (uint32_t)(int32_t)(int8_t)P8(0x786aa0)[7] ^ 1;
}

/* 0x405b20: working copy -> config records (page 3). */
void __cdecl re_Opt_StorePage3(void)
{
    P8(0x786aa0)[1] = 1;
    P8(0x7869f0)[0] = (uint8_t)(M32(0x4cead4) + 1);
    P8(0x786aa8)[2] = M8(0x4ceab0);
    P8(0x786aac)[2] = M8(0x4ceab4);
    P8(0x786aa8)[1] = (uint8_t)(M32(0x4ceaa8) + 1);
    P8(0x786aac)[1] = (uint8_t)(M32(0x4ceaac) + 1);
    if (M32(0x4ceb5c) == 10) P8(0x7869f0)[1] = 0xff;
    else P8(0x7869f0)[1] = M8(0x4ceb5c);
    P8(0x7869f0)[2] = M8(0x4ceb78);
    P8(0x786aa0)[7] = (uint8_t)(M32(0x4ceab8) ^ 1);
}

typedef int (__stdcall *CheckRadioFn)(void *, int, int, int);
#define CHECK_RADIO(h, first, last, sel) ((CheckRadioFn)(uintptr_t)M32(0x807468))((h), (first), (last), (int)(sel))

/* 0x4059f0 */
void __cdecl re_Opt_InitRadios3(void *dlg)
{
    CHECK_RADIO(dlg, 0x438, 0x439, M32(0x4ceb78) + 0x438);
    CHECK_RADIO(dlg, 0x434, 0x435, M32(0x4ceb6c) + 0x434);
    CHECK_RADIO(dlg, 0x436, 0x437, M32(0x4ceab8) + 0x436);
}

/* 0x405e30 */
void __cdecl re_Opt_InitRadios2(void *dlg)
{
    CHECK_RADIO(dlg, 0x42f, 0x430, M32(0x4ceb60) + 0x42f);
    CHECK_RADIO(dlg, 0x43e, 0x43f, M32(0x4ceb70) + 0x43e);
    CHECK_RADIO(dlg, 0x43c, 0x43d, M32(0x4ceb58) + 0x43c);
    CHECK_RADIO(dlg, 0x43a, 0x43b, M32(0x4ceb68) + 0x43a);
}

/* 0x405f50 */
void __cdecl re_Opt_InitRadios1(void *dlg)
{
    CHECK_RADIO(dlg, 0x429, 0x42a, M32(0x4ceb74) + 0x429);
    CHECK_RADIO(dlg, 0x42b, 0x42c, M32(0x4ceb64) + 0x42b);
    CHECK_RADIO(dlg, 0x42d, 0x42e, M32(0x4cead0) + 0x42d);
    CHECK_RADIO(dlg, 0x431, 0x432, M32(0x4ceacc) + 0x431);
}

/* 0x405ca0: reset a combo box and add every string of a NULL-terminated pointer array; returns the count. */
int __cdecl re_Dlg_FillCombo(void *hwnd, const char **list)
{
    typedef long (__stdcall *SendMsgFn)(void *, unsigned, unsigned, long);
    SendMsgFn send = (SendMsgFn)(uintptr_t)M32(0x807424);
    int n = 0;
    send(hwnd, 0x14b, 0, 0);
    while (*list != 0) {
        send(hwnd, 0x143, 0, (long)*list++);
        n++;
    }
    return n;
}

/* 0x408b80: run 0x408ba0 for side 0, and again for side 1 when 0x4cf120 is non-zero. */
void __cdecl re_Opt_Refresh(void)
{
    CALL(void, __cdecl, 0x408ba0, (int))(0);
    if (MEM(int16_t, 0x4cf120) != 0) CALL(void, __cdecl, 0x408ba0, (int))(1);
}

/* 0x408b10: set the four pad button codes from the table at 0x456a30 via 0x429900, then reset
 * the screen state. Returns 0. */
int __cdecl re_Opt_ResetPads(void)
{
    for (uint8_t i = 0; i < 4; i++)
        CALL(void, __cdecl, 0x429900, (uint16_t, uint16_t, uint16_t))(MEM(uint8_t, 0x456a30 + i), (uint16_t)(i * 2 + 3), 2);
    MEM(uint16_t, 0x4ceb8e) = 3;
    MEM(uint16_t, 0x4cf120) = 0xb;
    MEM(uint16_t, 0x4ceb8c) = 3;
    M8(0x4ceb89) = 0;
    M8(0x4ceb88) = 0;
    M8(0x4ceb85) = 0;
    M8(0x4ceb84) = 0;
    return 0;
}
