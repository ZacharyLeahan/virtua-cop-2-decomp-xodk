/* Lane MISC batch misc-b52 (poke coverage: recordings menu8 and padhud): the options / sight / mirror pages of the mode 8/9 menu
 * (0x43add0..0x43bb50), the tiny cursor-position helpers they use, and the two pointer-device HUD gauges 0x40fbc0 / 0x40fd80.
 *
 * Text printing was compiled out of the PC build: 0x43add0 / 0x43adf0 / 0x43ae10 / 0x43ae30 take (x, y) plus pushed-and-ignored
 * string/number arguments and only set the sprite-cache cursor (0x429900) with layer 3 (0x43add0, 0x43adf0) or 2 (0x43ae10, 0x43ae30).
 * 0x43b0b0 reads g_tickCounter and a string table but only forwards (x, y) to 0x43add0. So the page drawers below reduce to cursor
 * positions; the dead string/number computations (and the dead table reads) are left out. 0x429900 only uses the low 16 bits of
 * each argument, so the garbage upper halves the original pushes do not matter.
 *
 * Menu state: 0x4cf120 page word, 0x4cfb8c cursor row word, 0x4cfb7c / 0x4cfb68 settings structs (pointers), 0x4cfb70 / 0x4cfb74 the
 * two per-side settings pointers, 0x4cfb8e a flag byte (two-player/free-play capable).
 * 0x43bb5b is not an entry: 0x43bb50 is `sub esp,8 / mov ecx,0x708 / sub edx,edx / nop` that falls straight into it (all four callers
 * call 0x43bb50), so the 280 bytes are the single function hooked at 0x43bb50.
 * Everything is plain C. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define G8(a)   MEM(uint8_t, a)
#define G16(a)  MEM(int16_t, a)
#define G32(a)  MEM(int32_t, a)

#define SND(c)            CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)                          /* Snd_PlayCode */
#define SET_CURSOR(x, y, l) CALL(void, __cdecl, 0x429900, (int, int, int))((x), (y), (l))       /* SprCache_SetCursor */
#define SPR_DRAW(t, i)    CALL(void, __cdecl, 0x429a20, (const void *, int))((const void *)(uintptr_t)(t), (i))
#define ADD0(x, y)        CALL(void, __cdecl, 0x43add0, (int, int))((x), (y))
#define ADF0(x, y)        CALL(void, __cdecl, 0x43adf0, (int, int))((x), (y))
#define TEXTCYC(x, y, k)  CALL(void, __cdecl, 0x43b0b0, (int, int, int, int))((x), (y), 0, (k))
#define CALL0(a)          CALL(void, __cdecl, a, (void))()
#define PADSTATE(a, b)    CALL(void, __cdecl, 0x4366a0, (int, int))((a), (b))
#define CB_SET(a, b, c, d) CALL(void, __cdecl, 0x43c1a0, (int, int, int, uint32_t))((a), (b), (c), (d))
#define CB_USE(a, b)      CALL(void, __cdecl, 0x43c0f0, (int, uint32_t))((a), (b))

#define PTR8(a) ((uint8_t *)(uintptr_t)(uint32_t)G32(a))

/* 0x4125f0: one-byte `ret` stub */
void __cdecl re_Nop_4125f0(void)
{
}

/* 0x43add0 / 0x43adf0 (layer 3) and 0x43ae10 / 0x43ae30 (layer 2): the compiled-out text printers, cursor only */
void __cdecl re_Mn_TextCur3A(int x, int y) { SET_CURSOR(x, y, 3); }
void __cdecl re_Mn_TextCur3B(int x, int y) { SET_CURSOR(x, y, 3); }
void __cdecl re_Mn_TextCur2A(int x, int y) { SET_CURSOR(x, y, 2); }
void __cdecl re_Mn_TextCur2B(int x, int y) { SET_CURSOR(x, y, 2); }

/* 0x43afa0: reset pad state of both sides (selectors 2 and 3), then the empty stub 0x418b30 */
void __cdecl re_Mn_ResetPadsAB(void)
{
    PADSTATE(1, 2);
    PADSTATE(1, 3);
    CALL0(0x418b30);
}

/* 0x43afc0: reset pad state of selector 0, then 0x43afa0 */
void __cdecl re_Mn_ResetPads0(void)
{
    PADSTATE(1, 0);
    CALL0(0x43afa0);
}

/* 0x43afe0: reset everything, then put the sprite cursor back to the origin, layer 1 */
void __cdecl re_Mn_ResetPadsAll(void)
{
    CALL0(0x43afc0);
    CALL0(0x418b30);
    SET_CURSOR(0, 0, 1);
}

/* 0x43b080: three cursor positions (0x27..0x29, 3), layer 2 */
void __cdecl re_Mn_SetCurRow(void)
{
    SET_CURSOR(0x27, 3, 2);
    SET_CURSOR(0x28, 3, 2);
    SET_CURSOR(0x29, 3, 2);
}

/* 0x43b0b0: the animated text label; only its (x, y) survive (the string pick from the tick counter is dead) */
void __cdecl re_Mn_TextCycle(int x, int y, int p3, int p4)
{
    (void)p3; (void)p4;
    ADD0(x, y);
}

/* 0x43bb50: play-time line "nnn D hh H mm M ss S": the d/h/m/s split is dead, only the five cursor positions remain */
void __cdecl re_Mn_DrawPlayTime(uint8_t x, uint8_t y, uint32_t ticks)
{
    (void)ticks;
    ADD0(x, y);
    ADF0(x, y);
    ADF0(x + 5, y);
    ADF0(x + 9, y);
    ADF0(x + 13, y);
}

/* 0x43b100: options page (rows 0..10) */
void __cdecl re_Mn_DrawOptionsPage(void)
{
    if ((G8(0x52b8fc) & 8) && (G8(0x52b8fc) & 0x80)) {
        CALL(void, __cdecl, 0x4379c0, (uint32_t))(0x1d0002);
        Gfx_SetLight(0, 0, 0);
        return;
    }
    CALL(void, __cdecl, 0x4379c0, (uint32_t))(0x10000f);
    Gfx_SetLight(-48, -48, -48);
    SET_CURSOR(0xf, 3, 2);
    CALL0(0x43b080);
    uint16_t y = 6;
    for (uint16_t i = 0; i < 11; i++, y = (uint16_t)(y + 2)) {
        uint16_t x0 = (i == 10) ? 0x24 : 0;
        uint16_t flag = (i == 8 || i == 9);
        if (i != 10) ADD0((uint16_t)(x0 + 2), (uint16_t)(flag + y));
        switch (i) {
        case 0:
            ADD0(0x1c, y);
            break;
        case 1:
        case 2:
            ADD0(0x19, y);
            ADF0(0x1c, y);
            ADF0(0x23, y);
            break;
        case 3:
            ADD0(0x1b, y);
            if (PTR8(0x4cfb7c)[1] == 0xff) ADD0(0x1b, y);
            else ADF0(0x1d, y);
            break;
        case 4:
            ADD0(0x1b, y);
            break;
        case 7:
            ADD0(2, (uint16_t)(flag + y));
            break;
        case 10:
            TEXTCYC((uint16_t)(x0 + 2), y, 0);
            break;
        default:
            break;
        }
    }
    CB_SET(0, 0, 10, 0x43b3e0);
    CB_USE(10, 0x43b3e0);
}

/* 0x43b3e0: options page "fire" handler for player `who` (page row in 0x4cfb8c) */
void __cdecl re_Mn_OptionsSelect(uint32_t who)
{
    uint32_t idx = who & 0xffff;
    if (G16(0x4cfb8c) != 6 && G16(0x4cfb8c) != 7) SND(0xa01102ff);
    uint32_t row = (uint32_t)(int32_t)G16(0x4cfb8c);
    uint8_t *p;
    switch (row) {
    case 0:
        p = PTR8(0x4cfb7c);
        p[0]++;
        if ((int8_t)p[0] > 2) p[0] = 0;
        break;
    case 1:
        p = PTR8(0x4cfb70 + idx * 4);
        p[2]++;
        if (p[2] > 0x1e) p[2] = 0;
        break;
    case 2:
        p = PTR8(0x4cfb70 + idx * 4);
        p[1]++;
        if (p[1] > 9) p[1] = 1;
        break;
    case 3:
        p = PTR8(0x4cfb7c);
        p[1]++;
        if ((int8_t)p[1] > 9) p[1] = G8(0x4cfb8e) ? 0xff : 0;
        break;
    case 4:
        p = PTR8(0x4cfb7c);
        p[3]++;
        if ((int8_t)p[3] > 1) p[3] = 0;
        break;
    case 5:
        G16(0x4cf120) = 4;
        G16(0x4cfb8c) = 0;
        G8(0x4cfb86) = 0;
        CALL0(0x43afa0);
        break;
    case 6:
        if (G8(0x52b8f1 + idx * 0x50) != 0x25) {
            SND(0xa01102ff);
            G16(0x4cf120) = 10;
            CALL0(0x43afa0);
        }
        break;
    case 7:
        if (G8(0x52b8f1 + idx * 0x50) == 0x25) {
            SND(0xa01102ff);
            G8(0x4cfb92) = 0;
            CALL0(0x43afa0);
            G16(0x4cf120) = 3;
        }
        break;
    case 8:
        CALL0(0x43ca80);
        break;
    case 9:
        CALL0(0x43cbe0);
        break;
    case 10:
        G16(0x4cf120) = 1;
        G16(0x4cfb8c) = 7;
        PADSTATE(1, 3);
        break;
    default:
        break;
    }
}

/* 0x43b5d0: sight page (rows 0..8) */
void __cdecl re_Mn_DrawSightPage(void)
{
    SET_CURSOR(0xf, 3, 2);
    CALL0(0x43b080);
    uint16_t y = 6;
    for (uint16_t i = 0; i < 9; i++, y = (uint16_t)(y + 2)) {
        int16_t a = 0, b = 0;
        if (i == 7) { a = -6; }
        else if (i == 8) { a = 0x1e; b = -2; }
        if (i >= 5) b++;
        if (i != 8 && i != 7) ADD0((uint16_t)(a + 9), (uint16_t)(b + y));
        switch (i) {
        case 0: case 1: case 2: case 3:
            ADD0(0x1d, y);
            break;
        case 7:
            TEXTCYC((uint16_t)(a + 8), (uint16_t)(b + y), 1);
            break;
        case 8:
            if (G8(0x4cfb8e)) TEXTCYC((uint16_t)(a + 8), (uint16_t)(b + y), 0);
            break;
        default:
            break;
        }
    }
    uint32_t fn = 0;
    if (G8(0x4cfb8e)) {
        fn = 0x43b7e0;
        uint8_t c0 = CALL(uint8_t, __cdecl, 0x43c210, (int, int))(0, 7);
        uint8_t c1 = CALL(uint8_t, __cdecl, 0x43c210, (int, int))(1, 7);
        if (c0 == 1 || c1 == 1) return;
    }
    CB_SET(7, 0x43b7e0, 8, fn);
    CB_USE(8 - (G8(0x4cfb8e) == 0), 0x43b7e0);
}

/* 0x43b7e0: sight page "fire" handler */
void __cdecl re_Mn_SightSelect(void)
{
    SND(0xa01102ff);
    uint32_t row = (uint32_t)(int32_t)G16(0x4cfb8c);
    uint8_t *p;
    switch (row) {
    case 0:
        p = PTR8(0x4cfb7c) + 2;
        (*p)++;
        if ((int8_t)*p > 1) *p = 0;
        break;
    case 1:
        p = PTR8(0x4cfb68) + 6;
        (*p)++;
        if ((int8_t)*p > 1) *p = 0;
        break;
    case 2:
        p = PTR8(0x4cfb68) + 5;
        (*p)++;
        if ((int8_t)*p > 1) *p = 0;
        break;
    case 3:
        p = PTR8(0x4cfb68) + 7;
        (*p)++;
        if ((int8_t)*p > 1) *p = 0;
        break;
    case 4:
        G16(0x4cf120) = 8;
        G16(0x4cfb8c) = 0;
        G16(0x4cfb84) = 0;
        CALL0(0x43afa0);
        break;
    case 5:
        CALL0(0x43ca80);
        break;
    case 6:
        CALL0(0x43cbe0);
        break;
    case 7:
        G16(0x4cf120) = 0;
        G16(0x4cfb8c) = 10;
        PADSTATE(1, 3);
        break;
    case 8:
        G16(0x4cf120) = 2;
        G16(0x4cfb8c) = 4;
        SET_CURSOR(0x11, 3, 2);
        PADSTATE(1, 3);
        break;
    default:
        break;
    }
}

/* 0x43b920: mirror page (rows 0..4) */
void __cdecl re_Mn_DrawMirrorPage(void)
{
    SET_CURSOR(10, 3, 2);
    SET_CURSOR(0x19, 3, 2);
    CALL0(0x43b080);
    uint16_t y = 6;
    for (uint16_t i = 0; i < 5; i++, y = (uint16_t)(y + 2)) {
        uint16_t x0 = (i == 4) ? (uint16_t)-6 : 0;
        uint16_t flag = (i == 3 || i == 4);
        if (i != 4) ADD0((uint16_t)(x0 + 10), (uint16_t)(flag + y));
        if (i == 0) {
            ADD0(0x1d, y);
        } else if (i == 2) {
            if ((int8_t)PTR8(0x4cfb68)[0] >= 2) ADD0((uint16_t)(x0 + 10), y);
            ADD0(0x1d, y);
        } else if (i == 4) {
            TEXTCYC((uint16_t)(x0 + 8), y, 1);
        }
    }
    CB_SET(4, 0x43ba90, 0, 0);
    CB_USE(4, 0x43ba90);
}

/* 0x43ba90: mirror page "fire" handler */
void __cdecl re_Mn_MirrorSelect(void)
{
    SND(0xa01102ff);
    uint32_t row = (uint32_t)(int32_t)G16(0x4cfb8c);
    uint8_t *p;
    switch (row) {
    case 0:
        p = PTR8(0x4cfb68) + 3;
        (*p)++;
        if ((int8_t)*p > 1) *p = 0;
        break;
    case 1:
        G16(0x4cf120) = 7;
        G16(0x4cfb8c) = 1;
        CALL0(0x43afa0);
        break;
    case 2:
        p = PTR8(0x4cfb68);
        if ((int8_t)p[0] >= 2) {
            p[8]++;
            if ((int8_t)p[8] > 1) p[8] = 0;
        }
        break;
    case 3:
        CALL0(0x43ca80);
        break;
    case 4:
        G16(0x4cf120) = 1;
        G16(0x4cfb8c) = 8;
        SET_CURSOR(0xf, 3, 2);
        CALL0(0x43afa0);
        break;
    default:
        break;
    }
}

/* 0x40fbc0 / 0x40fd80: pointer-device score gauge for the side `p[0]` (1 or 2): a clip rectangle, then if the pending flag p[0x2d]
 * is set, the value p+0x28 drawn as rows of 6-segment cells (full rows, a partial row, then empty cells up to `rows`) */
static void hud_gauge(uint8_t *p, float xl, float xr, float width, float top, int xmul, int ybase, uint32_t tbl, uint16_t rows)
{
    float r[4];
    r[0] = (p[0] == 1) ? xl : xr;
    r[1] = top;
    r[2] = r[0] + width;
    r[3] = 448.0f;
    CALL(void, __cdecl, 0x445ab0, (float *, const void *, int))(r, (const void *)(uintptr_t)0x44f3c8, 0);
    if (!p[0x2d]) return;
    int16_t v = *(int16_t *)(p + 0x28);
    uint8_t side = (uint8_t)(p[0] - 1);
    p[0x2d] = 0;
    uint16_t full = (uint16_t)(int16_t)(v / 6);
    uint16_t rem = (uint16_t)(int16_t)(v % 6);
    uint16_t x = (uint16_t)(side * xmul + 1);
    uint16_t row = 0;
    if (full) {
        row = full;
        uint16_t y = (uint16_t)ybase, n = full;
        do {
            SET_CURSOR(x, y, 1);
            SPR_DRAW(tbl, side * 7 + 6);
            y = (uint16_t)(y + 2);
        } while (--n);
    }
    if (rem) {
        SET_CURSOR(x, (uint16_t)(row * 2 + ybase), 1);
        SPR_DRAW(tbl, side * 7 + rem);
        row++;
    }
    if (row < rows) {
        uint16_t y = (uint16_t)(row * 2 + ybase), n = (uint16_t)(rows - row);
        do {
            SET_CURSOR(x, y, 1);
            SPR_DRAW(tbl, side * 7);
            y = (uint16_t)(y + 2);
        } while (--n);
    }
}

void __cdecl re_Hud_GaugeA(uint8_t *p)
{
    hud_gauge(p, 21.0f, 567.0f, 52.0f, 320.0f, 0x26, 0x14, 0x457778, 4);
}

void __cdecl re_Hud_GaugeB(uint8_t *p)
{
    hud_gauge(p, 15.0f, 582.0f, 42.0f, 288.0f, 0x27, 0x12, 0x4577b0, 5);
}
