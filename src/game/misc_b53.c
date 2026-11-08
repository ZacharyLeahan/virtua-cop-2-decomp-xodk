/* Lane MISC batch misc-b53 (poke coverage: recordings menu8 and padhud): the rest of the mode 8/9 front-end menu
 * (0x43bc70..0x43cb40): stats page, page-8 header, sub-page entry, list page, scroll page and the option pages 5/6/7,
 * plus the shared pad-navigation helpers (0x43c0f0 step cursor, 0x43c1a0 pad-action dispatch, 0x43c210 click row).
 *
 * As in misc-b52 the text printers (0x43add0 / 0x43adf0 / 0x43ae10 / 0x43ae30 / 0x43b0b0 / 0x43bb50) only set the sprite-cache
 * cursor; the string/number arguments (and the table reads and strncpy that build them) are dead and left out. Only the low 16
 * bits of the (x, y) arguments reach 0x429900, so the stale upper register halves of the original do not matter.
 * Menu state: 0x4cf120 page word, 0x4cfb8c cursor word, 0x4cfb84 previous cursor, 0x4cfb86 sub-menu index byte,
 * 0x4cfb88 / 0x4cf930 scroll target / current (floats, compared as raw ints), 0x4cfb78 busy byte, 0x4cfb79 / 0x4cf934 / 0x4cfb90
 * last-played-entry cache. Pad state: 0x52b8f0 + 0x50*i ports, 0x52b489.. 4-byte records (+0 dx, +1 dy, +2 press).
 * 0x43be20 is a one-byte `ret` (queued as a deferred task by 0x43be30). 0x43c4f0 / 0x43c6b0 / 0x43c6d0 are outside this batch.
 * Everything is plain C. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define G8(a)   MEM(uint8_t, a)
#define S8(a)   MEM(int8_t, a)
#define G16(a)  MEM(int16_t, a)
#define G32(a)  MEM(int32_t, a)
#define GF(a)   MEM(float, a)

#define CURSOR  0x4cfb8c
#define PAGE    0x4cf120
#define SUBMENU 0x4cfb86
#define SCR_CUR 0x4cf930
#define SCR_TGT 0x4cfb88
#define PORT(i) (0x52b8f0u + 0x50u * (uint32_t)(i))
#define PADREC(i, o) (0x52b489u + 4u * (uint32_t)(i) + (o))

#define SND(c)            CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)                          /* Snd_PlayCode */
#define SND_OK()          SND(0xa01102ff)
#define SND_MOVE()        SND(0xa01103ff)
#define SET_CURSOR(x, y, l) CALL(void, __cdecl, 0x429900, (int, int, int))((x), (y), (l))       /* SprCache_SetCursor */
#define ADD0(x, y)        CALL(void, __cdecl, 0x43add0, (int, int))((x), (y))
#define ADF0(x, y)        CALL(void, __cdecl, 0x43adf0, (int, int))((x), (y))
#define CUR2A(x, y)       CALL(void, __cdecl, 0x43ae10, (int, int))((x), (y))
#define CUR2B(x, y)       CALL(void, __cdecl, 0x43ae30, (int, int))((x), (y))
#define TEXTCYC(x, y, f, k) CALL(void, __cdecl, 0x43b0b0, (int, int, int, int))((x), (y), (f), (k))
#define PLAYTIME(x, y, v) CALL(void, __cdecl, 0x43bb50, (int, int, uint32_t))((x), (y), (v))
#define DECPORT(a)        CALL(void, __cdecl, 0x410ce0, (uint32_t))(a)
#define CALL0(a)          CALL(void, __cdecl, a, (void))()
#define FRAME_END()       CALL0(0x418ad0)
#define SND_RECT(a, b, c, d) CALL(void, __cdecl, 0x437a70, (int, int, int, int))((a), (b), (c), (d))
#define GFX_437A30(a, b)  CALL(void, __cdecl, 0x437a30, (int, int))((a), (b))
#define MUSIC_REQ(a, b)   CALL(void, __cdecl, 0x412690, (int, int))((a), (b))
#define CB_SET(a, b, c, d) CALL(void, __cdecl, 0x43c1a0, (int, uint32_t, int, uint32_t))((a), (b), (c), (d))
#define CB_USE(a, b)      CALL(void, __cdecl, 0x43c0f0, (int, uint32_t))((a), (b))
#define ROW_LABEL(y, f, i) CALL(void, __cdecl, 0x43c530, (int, int, int))((y), (f), (i))
#define CLICK_ROW(a, b)   CALL(char, __cdecl, 0x43c210, (int, int))((a), (b))

typedef void (__cdecl *padcb_t)(uint32_t);
#define PTR32(a) ((uint32_t)G32(a))

/* tick-counter folding as the original compiles it: ((abs(t) & m) ^ s) - s with s = t >> 31 */
static int tick_fold(int mask)
{
    int t = G32(0x4cf168);
    int s = t >> 31;
    return ((((t ^ s) - s) & mask) ^ s) - s;
}

/* 0x43bc70: statistics page (page 1). Only cursor positions survive. */
void __cdecl re_Mn_StatsPage(void)
{
    if (G16(CURSOR) == 1) {
        uint8_t second = 0;
        uint16_t i;
        uint32_t games, avg = 0;
        uint8_t *st;
        G16(CURSOR) = 0;
        SET_CURSOR(0xc, 3, 2);
        for (i = 0; i < 7; i++) {
            if (i == 3)
                second = 1;
            ADD0(2, second + 8 + i * 2);
        }
        st = (uint8_t *)(uintptr_t)PTR32(0x786a98);
        games = *(uint32_t *)st;
        if (games != 0)
            avg = *(uint32_t *)(st + 4) / games;
        ADF0(0x20, 8);
        ADF0(0x20, 10);
        ADF0(0x20, 0xc);
        PLAYTIME(0x18, 0xf, *(uint32_t *)(st + 4));
        PLAYTIME(0x18, 0x11, avg);
        PLAYTIME(0x18, 0x13, *(uint32_t *)(st + 0xc));
        PLAYTIME(0x18, 0x15, *(uint32_t *)(st + 0x10));
    }
    ADD0(0x14, 0x18);
    DECPORT(PORT(0));
    DECPORT(PORT(1));
    if (G8(0x52b48b) == 1 || G8(0x52b48f) == 1) {
        SND_OK();
        G16(PAGE) = 2;
        G16(CURSOR) = 1;
        CALL0(0x43afa0);
    }
}

/* 0x43be20: one-byte `ret` (deferred-task target) */
void __cdecl re_Nop_43be20(void)
{
}

/* 0x43be30: page-8 header: fixed cursor positions, a deferred no-op task, both pads, the highlight marker */
void __cdecl re_Mn_Page8Head(void)
{
    int16_t prev;
    SET_CURSOR(0xe, 3, 2);
    SET_CURSOR(3, 0xb, 0);
    SET_CURSOR(0x10, 0xb, 0);
    SET_CURSOR(0x1d, 0xb, 2);
    CALL(int, __cdecl, 0x446300, (uint32_t))(0x43be20);
    CALL(void, __cdecl, 0x43c2a0, (uint32_t))(0);
    CALL(void, __cdecl, 0x43c2a0, (uint32_t))(1);
    prev = G16(0x4cfb84);
    SET_CURSOR((int16_t)(prev * 0xd + 2), 10, 3);
    if (prev != G16(CURSOR) || G16(PAGE) != 8) {
        SET_CURSOR((int16_t)(prev * 0xd + 2), 10, 3);
        G16(0x4cfb84) = G16(CURSOR);
    }
}

/* 0x43bef0: enter a sub-page of page 8 according to the cursor row (0, 1 = list pages, 2 = back) */
void __cdecl re_Mn_EnterSub(void)
{
    int16_t row = G16(CURSOR);
    G32(SCR_CUR) = 0;
    G32(SCR_TGT) = 0;
    if (row == 0) {
        SND_RECT(0x28, 0x30, 0x138, 200);
        G8(0x4cf92c) = 6;
        G16(PAGE) = 9;
    } else if (row == 1) {
        SND_RECT(0x28, 0x30, 0x138, 200);
        G8(0x4cf92c) = 5;
        G16(PAGE) = 9;
    } else if (row == 2) {
        G16(PAGE) = 1;
        G16(CURSOR) = 4;
    }
    CALL0(0x43afc0);
    CALL0(0x43cb40);
    if (G16(PAGE) == 9)
        CALL0(0x43bfa0);
}

/* 0x43bfa0: ten-row list (names / scores): rank, name and score cursors, then a layer-2 marker per row */
void __cdecl re_Mn_DrawList(void)
{
    uint16_t i;
    int16_t y = 6;
    SET_CURSOR(9, 3, 3);
    for (i = 0; i < 10; i++, y += 4) {
        CUR2B(0x17, y);
        CUR2B(9, y);
        CUR2A(0xf, y);
        SET_CURSOR(5, y, 2);
    }
}

/* 0x43c060: scroll bar of the list page: end markers, blink, prompt, then both pads' scroll input */
void __cdecl re_Mn_ScrollDraw(void)
{
    if ((G32(SCR_CUR) & 0x7fffffff) != 0)
        SET_CURSOR(0x27, 5, 3);
    if (G32(SCR_CUR) != 0x43200000)
        SET_CURSOR(0x27, 0x19, 3);
    if (tick_fold(7) < 4) {
        SET_CURSOR(0x27, 5, 3);
        SET_CURSOR(0x27, 0x19, 3);
    }
    ADD0(0xc, 0x1a);
    CALL(void, __cdecl, 0x43c380, (uint32_t))(0);
    CALL(void, __cdecl, 0x43c380, (uint32_t))(1);
}

/* 0x43c0f0: step the cursor row by each pad's dy (wrapping 0..max), calling cb(pad) when that pad presses OK */
void __cdecl re_Mn_StepCursor(uint16_t max, uint32_t cb)
{
    uint8_t i;
    for (i = 0; i < 2; i++) {
        int8_t dy;
        DECPORT(PORT(i));
        dy = S8(PADREC(i, 0));
        if (dy != 0) {
            int16_t c = (int16_t)(G16(CURSOR) + dy);
            G16(CURSOR) = c;
            if (c < 0)
                c = (int16_t)max;
            G16(CURSOR) = c;
            if ((int)c > (int)max)
                G16(CURSOR) = 0;
            SND_MOVE();
        }
        if (G8(PADREC(i, 2)) == 1)
            ((padcb_t)(uintptr_t)cb)(i);
    }
}

/* 0x43c1a0: per pad, state 8 -> cursor = a, call fa(pad); state 0x80 -> cursor = b, call fb(pad) (null callbacks skip) */
void __cdecl re_Mn_PadAction(uint16_t a, uint32_t fa, uint16_t b, uint32_t fb)
{
    uint8_t i;
    for (i = 0; i < 2; i++) {
        uint16_t st = (uint16_t)G16(0x52b8fe + 0x50u * i);
        if (st == 8 && fa != 0) {
            G16(CURSOR) = (int16_t)a;
            ((padcb_t)(uintptr_t)fa)(i);
            return;
        }
        if (st == 0x80 && fb != 0) {
            G16(CURSOR) = (int16_t)b;
            ((padcb_t)(uintptr_t)fb)(i);
            return;
        }
    }
}

/* 0x43c210: pad `pad` pushed left/right (0x8000 = next, 0x4000 = previous) onto row `row` of the cursor; returns 1 if it moved */
char __cdecl re_Mn_ClickRow(uint8_t pad, uint8_t row)
{
    char moved = 0;
    uint16_t st = (uint16_t)G16(0x52b8fe + 0x50u * pad);
    int16_t nv = 0;
    if (st == 0x8000 && (int)row == (int)G16(CURSOR)) {
        nv = (int16_t)(row + 1);
        moved = 1;
    } else if (st == 0x4000 && (int)row - (int)G16(CURSOR) == -1) {
        nv = (int16_t)row;
        moved = 1;
    }
    if (moved == 1) {
        G16(CURSOR) = nv;
        SND_MOVE();
    }
    return moved;
}

/* 0x43c2a0: page-8 pad input: move the 3-row cursor (dy, or dx when the port is the 0x25 kind), OK enters the sub-page */
void __cdecl re_Mn_Page8Input(uint8_t pad)
{
    uint32_t p = pad;
    int8_t a, b;
    DECPORT(PORT(p));
    a = S8(PADREC(p, 0));
    b = S8(PADREC(p, 1));
    if (a != 0 || b != 0) {
        int16_t c;
        if (G8(PORT(p) + 1) == 0x25) {
            G16(CURSOR) = (int16_t)(G16(CURSOR) + a);
            SND_MOVE();
            c = G16(CURSOR);
        } else {
            c = (int16_t)(G16(CURSOR) + b);
            G16(CURSOR) = c;
            if (b != 0) {
                SND_MOVE();
                c = G16(CURSOR);
            }
        }
        G16(CURSOR) = c;
        if (c < 0)
            c = 2;
        G16(CURSOR) = c;
        if (c > 2)
            G16(CURSOR) = 0;
    }
    if (G8(PADREC(p, 2)) == 1) {
        SND_OK();
        CALL0(0x43bef0);
    }
}

/* 0x43c380: list-page scroll input of pad `pad`: dy moves the scroll target by 32, OK leaves to page 8 */
void __cdecl re_Mn_ScrollInput(uint32_t pad)
{
    uint32_t p = pad & 0xff;
    DECPORT(PORT(p));
    if (S8(PADREC(p, 0)) != 0) {
        SND_MOVE();
        if (S8(PADREC(p, 0)) == 1) {
            if (G32(SCR_CUR) < 0x43200000 && G32(SCR_TGT) < 0x43200000)
                GF(SCR_TGT) = GF(SCR_TGT) + 32.0f;
        } else if (G32(SCR_CUR) > 0 && G32(SCR_TGT) > 0) {
            GF(SCR_TGT) = GF(SCR_TGT) - 32.0f;
        }
        G16(PAGE) = 0xc;
    }
    if (S8(PADREC(p, 2)) == 1) {
        SND_OK();
        GFX_437A30(0, 0);
        SND_RECT(0, 0, 0x160, 0xf0);
        FRAME_END();
        FRAME_END();
        G16(PAGE) = 8;
        CALL0(0x43afa0);
    }
}

/* 0x43c470: animate the scroll position toward the target in steps of 4, then redraw; page 9 once it arrives */
void __cdecl re_Mn_ScrollAnimate(void)
{
    float tgt = GF(SCR_TGT);
    float cur = GF(SCR_CUR);
    if (!(tgt < cur) && !(tgt > cur)) {
        G16(PAGE) = 9;
        return;
    }
    if (tgt < cur)
        GF(SCR_CUR) = GF(SCR_CUR) - 4.0f;
    else
        GF(SCR_CUR) = GF(SCR_CUR) + 4.0f;
    GFX_437A30(0, G32(SCR_CUR));
    CALL0(0x43c060);
}

/* 0x43c4d0: the two fixed layer-2 markers of the option pages */
void __cdecl re_Mn_OptMarkers(void)
{
    SET_CURSOR(0x27, 3, 2);
    SET_CURSOR(0x28, 3, 2);
}

/* 0x43c530: one option row label: both the blinking and the plain variant reduce to the same cursor position */
void __cdecl re_Mn_RowLabel(int y, int sel, uint8_t idx)
{
    uint8_t sub = G8(SUBMENU);
    (void)sel; (void)idx;
    ADD0(G8(0x4b6418 + sub), y);
}

/* 0x43c5e0: option page 5 (11 rows, row 10 is the special "back" label) */
void __cdecl re_Mn_OptPage5(void)
{
    uint16_t i;
    SET_CURSOR(0xb, 3, 2);
    re_Mn_OptMarkers();
    for (i = 0; i < 11; i++) {
        int sel = ((int)i == (int)G16(CURSOR));
        if (i == 10)
            TEXTCYC(0x26, i * 2 + 6, sel, 0);
        else
            ROW_LABEL((i == 9) + 6 + i * 2, sel, i);
    }
    if (S8(0x4cfb78) <= 0) {
        uint32_t fp = PTR32(0x4b6400 + 4u * G8(SUBMENU));
        CB_SET(0, 0, 10, fp);
        CB_USE(10, PTR32(0x4b6400 + 4u * G8(SUBMENU)));
    }
}

/* 0x43c6f0: OK on option page row: 10 = next page, 9 = pause, else play the entry */
void __cdecl re_Mn_OptOk(void)
{
    int16_t c = G16(CURSOR);
    if (c == 10) {
        CALL0(0x43c6b0);
        G16(PAGE) = 5;
        G16(CURSOR) = 10;
        return;
    }
    if (c == 9) {
        CALL0(0x43c4f0);
        return;
    }
    CALL0(0x43ca10);
}

/* 0x43c730: option page 6 (12 rows; rows 10 and 11 are special labels) */
void __cdecl re_Mn_OptPage6(void)
{
    uint16_t i;
    re_Mn_OptMarkers();
    for (i = 0; i < 12; i++) {
        int x = 0, dy = 0;
        int sel;
        if (i == 11) {
            x = 0x24;
            dy = -2;
        }
        if (i == 9)
            dy++;
        sel = ((int)G16(CURSOR) == (int)i);
        if (i == 10)
            TEXTCYC(x + 2, dy + 6 + i * 2, sel, 1);
        else if (i == 11)
            TEXTCYC(x + 2, dy + 6 + i * 2, sel, 0);
        else
            ROW_LABEL(dy + 6 + i * 2, sel, i);
    }
    if (S8(0x4cfb78) <= 0) {
        uint32_t fp = PTR32(0x4b6400 + 4u * G8(SUBMENU));
        char a, b;
        CB_SET(10, fp, 0xb, fp);
        a = CLICK_ROW(0, 10);
        b = CLICK_ROW(1, 10);
        if (a != 1 && b != 1)
            CB_USE(0xb, PTR32(0x4b6400 + 4u * G8(SUBMENU)));
    }
}

/* 0x43c920: option page 7 (8 rows, row 7 is a special label) */
void __cdecl re_Mn_OptPage7(void)
{
    uint16_t i;
    re_Mn_OptMarkers();
    for (i = 0; i < 8; i++) {
        int sel = ((int)i == (int)G16(CURSOR));
        if (i == 7)
            TEXTCYC(2, i * 2 + 6, sel, 1);
        else
            ROW_LABEL((i == 6) + 6 + i * 2, sel, i);
    }
    if (S8(0x4cfb78) <= 0) {
        uint32_t fp = PTR32(0x4b6400 + 4u * G8(SUBMENU));
        CB_SET(7, fp, 0, 0);
        CB_USE(7, PTR32(0x4b6400 + 4u * G8(SUBMENU)));
    }
}

/* 0x43ca10: play (or pause, if already the playing one) the entry sub-menu*9 + 3 + cursor */
void __cdecl re_Mn_PlayEntry(void)
{
    uint8_t sub = G8(SUBMENU);
    int16_t cur = G16(CURSOR);
    int16_t id = (int16_t)(sub * 9 + 3 + cur);
    if (G32(0x4cf928) == 3 && (int)(uint16_t)G16(0x4cfb90) == (int)id) {
        CALL0(0x412710);
        return;
    }
    G16(0x4cfb90) = id;
    G8(0x4cf934) = sub;
    G8(0x4cfb79) = (uint8_t)cur;
    MUSIC_REQ(id, 1);
    G8(0x4cfb78) = 10;
}

/* 0x43cb40: four frame-end hooks in a row */
void __cdecl re_Mn_FourFrames(void)
{
    FRAME_END();
    FRAME_END();
    FRAME_END();
    FRAME_END();
}
