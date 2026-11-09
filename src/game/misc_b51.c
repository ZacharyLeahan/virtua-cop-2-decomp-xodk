/* Lane MISC batch misc-b51 (poke coverage: recordings menu8 and padhud): 20 functions of the mode 8/9 front-end menu page
 * (0x403980..0x409400) and the pointer-device cursor/HUD styles (0x40cde0..0x40f870).
 *
 * Shared data: the player ports start at 0x52b8f0, 0x50 bytes each (+1 device type, '%' = 0x25 is a pointer device;
 * +2 trigger-pending flag; +0xe/+0xc button bits held/pressed; +0x14/+0x16 and +0x24/+0x26 cursor x/y shorts).
 * 0x786ac0/1 are the per-side menu states, 0x786ac2 the cursor trail length, 0x786ac4/6 the two scrolling banner x positions.
 * 0x403980 / 0x403a60 are the two case bodies of the jump table at 0x4519e0 (reached from 0x404080); they begin and end like real
 * functions (no stack adjustment at the jump), so they are hooked as entries.
 * Everything is plain C. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define G8(a)   MEM(uint8_t, a)
#define G16(a)  MEM(int16_t, a)
#define U16(a)  MEM(uint16_t, a)
#define G32(a)  MEM(int32_t, a)

#define PORT(i)        ((uint8_t *)(uintptr_t)(0x52b8f0u + (uint32_t)(i) * 0x50u))
#define SND(c)         CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)                          /* Snd_PlayCode */
#define SET_CURSOR(x, y, l) CALL(void, __cdecl, 0x429900, (int, int, int))((x), (y), (l))    /* SprCache_SetCursor */
#define MENU_DRAW(x, y, s)  CALL(void, __cdecl, 0x404140, (int, int, const void *))((x), (y), (const void *)(uintptr_t)(s))
#define CALL0(a)       CALL(void, __cdecl, a, (void))()
#define CALL1(a, v)    CALL(void, __cdecl, a, (int))(v)

#define ST0 0x786ac0
#define ST1 0x786ac1
#define TRAIL 0x786ac2
#define BAN_A 0x786ac4
#define BAN_B 0x786ac6

typedef void (__cdecl *fn_v)(void);

/* 0x404080: mode 8/9 menu dispatcher: jump through the table at 0x4519e0 indexed by (mode & 0xf) */
void __cdecl re_M8_Dispatch(void)
{
    ((fn_v)(uintptr_t)(uint32_t)G32(0x4519e0 + (G8(0x4cfb92) & 0xf) * 4))();
}

/* 0x403980: menu page init: reset both sides, remember the two pad cursor positions, set the banner positions */
void __cdecl re_M8_Init(void)
{
    CALL0(0x418b50);
    CALL1(0x40eab0, 5);
    CALL0(0x40eed0);
    CALL1(0x442060, 0x182d);
    SET_CURSOR(0, 0, 1);
    G8(0x52b97a) = 0;
    G8(0x52b92a) = 0;
    {
        uint8_t *a = (uint8_t *)(uintptr_t)G32(0x4cfb70), *b = (uint8_t *)(uintptr_t)G32(0x4cfb74);
        int16_t v;
        v = *(int16_t *)(a + 0xa); G16(0x52b914) = v; G16(0x786ab8) = v;
        v = *(int16_t *)(a + 0xc); G16(0x52b916) = v; G16(0x786aba) = v;
        v = *(int16_t *)(b + 0xa); G16(0x52b964) = v; G16(0x786abc) = v;
        v = *(int16_t *)(b + 0xc); G16(0x52b966) = v; G16(0x786abe) = v;
    }
    G8(0x4cfb92) = (uint8_t)(G8(0x4cfb92) + 1);
    G8(ST0) = 0;
    G8(ST1) = 0;
    G8(TRAIL) = 0;
    G16(BAN_B) = G16(0x4519be);
    G8(0x786ac3) = 0;
    G16(BAN_A) = G16(0x4519c0);
    CALL0(0x418b40);
}

/* 0x403a60: menu page frame: cursor frame + trail, then the state function of each side (table 0x451930) */
void __cdecl re_M8_Tick(void)
{
    CALL0(0x403f30);
    CALL0(0x403fd0);
    CALL1(G32(0x451930 + G8(ST0) * 4), 0);
    if (G8(ST0) != 2)
        CALL1(G32(0x451930 + G8(ST1) * 4), 1);
}

/* 0x403b40: per-side state 0 (idle): confirm with button 8, scroll the banners, start the side with 8, back out with 4 */
void __cdecl re_M8_State0(uint32_t arg)
{
    uint32_t i;
    uint8_t *p;
    CALL(void, __cdecl, 0x4040c0, (int, uint32_t))(0, arg);
    i = arg & 0xff;
    p = PORT(i);
    if (p[1] != 0x25 && (p[0xf] & 8)) {
        SND(0xa01102ff);
        G8(ST0 + i) = 2;
    }
    if ((uint32_t)G8(ST1) + (uint32_t)G8(ST0) == 0) {
        G16(BAN_B) = (int16_t)(G16(BAN_B) - 1);
        CALL1(0x404100, G16(BAN_B));
        G16(BAN_A) = (int16_t)(G16(BAN_A) - 1);
        CALL1(0x404100, G16(BAN_A));
        if (G16(BAN_B) < G16(0x4519c2)) G16(BAN_B) = G16(0x4519be);
        if (G16(BAN_A) < G16(0x4519c2)) G16(BAN_A) = G16(0x4519be);
        if (p[0x2c] != 0) {
            G8(ST0 + i) = 5;
            SND(0xa01103ff);
        }
    }
    if (p[1] == 0x25) {
        if ((G8(ST1) | G8(ST0)) < 2) {
            int32_t t = G32(0x4cf168), s = t >> 31;
            int32_t r = ((((t ^ s) - s) & 0x1f) ^ s) - s;
            if (r > 7) {
                CALL1(0x404090, i + 2);
                CALL1(0x404090, i);
            }
            if (p[0xf] & 8) {
                SND(0xa01129ff);
                G8(ST0 + i) = 1;
                G16(BAN_B) = G16(0x4519be);
                G16(BAN_A) = G16(0x4519c0);
            }
        }
        if (p[0xf] & 4) {
            SND(0xa01102ff);
            p[2] = 1;
            CALL1(0x40d330, (uintptr_t)p);
            CALL1(0x403eb0, arg);
        }
    }
}

/* 0x403f30: draw the cursor frame sprite; cycles through ten sprite pointers while exactly one side is active */
void __cdecl re_M8_DrawFrame(void)
{
    static const uint32_t sp[10] = { 0x476548, 0x476538, 0x476528, 0x476518, 0x476508,
                                     0x4764f8, 0x476508, 0x476518, 0x476528, 0x476538 };
    if ((G8(ST1) | G8(ST0)) == 1) {
        int32_t t = G32(0x4cf168);
        int32_t q = (t + ((t >> 31) & 3)) >> 2;
        MENU_DRAW(0, 0, sp[q % 10]);
    } else {
        MENU_DRAW(0, 0, 0x4764f8);
    }
}

/* 0x403fd0: draw the cursor trail: ring buffer of 128 int8 {x,y} pairs at (*0x4cfb80)+0x2a, 0x786ac2 entries long */
void __cdecl re_M8_DrawTrail(void)
{
    uint8_t cnt = G8(TRAIL);
    uint16_t i;
    const int8_t *buf;
    if (cnt >= 0x7f) {
        for (i = cnt & 0x7f; i <= 0x7f; i++) {
            buf = (const int8_t *)(uintptr_t)G32(0x4cfb80);
            MENU_DRAW(buf[0x2a + i * 2], buf[0x2b + i * 2], 0x4616b0);
        }
    }
    i = 0;
    if (G8(TRAIL) != 0) {
        for (;;) {
            if ((G8(TRAIL) & 0x7f) <= i) break;
            buf = (const int8_t *)(uintptr_t)G32(0x4cfb80);
            MENU_DRAW(buf[0x2a + i * 2], buf[0x2b + i * 2], 0x4616b0);
            i++;
            if (!(G8(TRAIL) > i)) break;
        }
    }
}

/* 0x4040c0: draw the marker of side `side` (pointer pad only) at (table 0x4519a0[port], 0x3c) */
void __cdecl re_M8_DrawPlayerMark(int side, uint32_t arg)
{
    uint32_t i = arg & 0xff;
    if (PORT(i)[1] == 0x25)
        MENU_DRAW(U16(0x4519a0 + i * 2), 0x3c, G32(0x451998 + side * 4));
}

/* 0x404100: the two banner sprites at x-200 and x+200 */
void __cdecl re_M8_DrawBanner(int16_t x)
{
    MENU_DRAW((int16_t)(x - 200), 0x54, 0x4764d8);
    MENU_DRAW((int16_t)(x + 200), 0x54, 0x4764e8);
}

/* 0x404140: menu sprite draw: build {x, y, 1.0 + 0x4cf260, scale} (scale 1/6 for the trail dot) and call Gfx_DrawSpriteRot */
void __cdecl re_M8_DrawSprite(int16_t x, int16_t y, const void *spr)
{
    float v[4];
    v[2] = MEM(float, 0x4cf260) + MEM(float, 0x44d130);
    v[0] = (float)(int)x;
    v[1] = (float)(int)y;
    MEM(uint32_t, (uintptr_t)&v[3]) = 0x3f800000;
    if ((uintptr_t)spr == 0x4616b0) MEM(uint32_t, (uintptr_t)&v[3]) = 0x3e2aaaab;
    CALL(void, __cdecl, 0x444360, (const float *, const void *, int))(v, spr, 0);
}

/* 0x408b80: draw/update the pad page of side 0, and of side 1 when the second player is active (0x4cf120 word) */
void __cdecl re_M8_PadsRun(void)
{
    CALL1(0x408ba0, 0);
    if (G16(0x4cf120) != 0) CALL1(0x408ba0, 1);
}

/* 0x409160: pad move/shift: the button word of port `arg` (a one-hot direction bit) is stored into slot 0/1/2 of the
 * per-port 3-entry binding record (*0x4cfb70[port] + 4/6/8), swapping with the slot that already holds it. */
void __cdecl re_M8_PadMove(uint32_t arg, uint32_t flag)
{
    uint32_t i = arg & 0xffff;
    const int16_t *bits = (const int16_t *)(PORT(i) + 0xe);
    int16_t st = G16(0x4ceb8c + i * 2);
    int16_t v;
    uint8_t *o;
    if (!(PORT(i)[0xf] & 1) || st != 3) SND(0xa01100ff);
    if (G16(0x4ceb8c + i * 2) == 3 && !(PORT(i)[0xf] & 1)) CALL0(0x4092a0);
    st = G16(0x4ceb8c + i * 2);
    v = *bits;
    o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
    if (st == 0) {
        if (*(int16_t *)(o + 6) == v) {
            if (*(int16_t *)(o + 8) == v) return;
            *(int16_t *)(o + 6) = *(int16_t *)(o + 4);
        }
        o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
        if (*(int16_t *)(o + 8) == v) *(int16_t *)(o + 8) = *(int16_t *)(o + 4);
        o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
        *(int16_t *)(o + 4) = v;
    } else if (st == 1) {
        if (*(int16_t *)(o + 4) == v) {
            int16_t t = *(int16_t *)(o + 6);
            if (*(int16_t *)(o + 8) == t) return;
            *(int16_t *)(o + 4) = t;
        }
        if ((uint8_t)flag) {
            o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
            if (*(int16_t *)(o + 8) == v) *(int16_t *)(o + 8) = *(int16_t *)(o + 6);
        }
        o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
        *(int16_t *)(o + 6) = v;
    } else if (st == 2) {
        if (*(int16_t *)(o + 4) == v) {
            int16_t t = *(int16_t *)(o + 8);
            if (*(int16_t *)(o + 6) == t) return;
            *(int16_t *)(o + 4) = t;
        }
        o = (uint8_t *)(uintptr_t)G32(0x4cfb70 + i * 4);
        *(int16_t *)(o + 8) = v;
    }
}

/* 0x4092a0: switch the pad page off: two helpers, then clear the second-player word */
void __cdecl re_M8_PadsOff(void)
{
    CALL0(0x43cb40);
    CALL0(0x43afa0);
    G16(0x4cf120) = 0;
}

/* 0x4093a0 / 0x4093d0 are byte-identical: move the row cursor to (side*13+14, state*2+3) on layer 2 */
void __cdecl re_M8_RowCursorA(uint16_t side)
{
    SET_CURSOR((int16_t)(side * 13 + 14), (int16_t)(G16(0x4ceb8c + (uint32_t)side * 2) * 2 + 3), 2);
}

void __cdecl re_M8_RowCursorB(uint16_t side)
{
    SET_CURSOR((int16_t)(side * 13 + 14), (int16_t)(G16(0x4ceb8c + (uint32_t)side * 2) * 2 + 3), 2);
}

/* 0x409400: draw the pad icon for pad kind `kind` at (x,y) plus its kind-specific extra sprites */
void __cdecl re_M8_DrawPadIcon(uint8_t kind, int unused, int16_t x, int16_t y)
{
    (void)unused;
    MENU_DRAW(x, y, G32(0x456a38 + kind * 4));
    if (kind == 0) {
        int16_t y2 = (int16_t)(y - 0x1c);
        MENU_DRAW((int16_t)(x - 0x24), y2, 0x476638);
        MENU_DRAW((int16_t)(x + 0x26), y2, 0x476648);
        MENU_DRAW((int16_t)(x + 0x22), (int16_t)(y + 2), 0x476618);
        MENU_DRAW(x, (int16_t)(y + 5), 0x476628);
    } else if (kind == 2) {
        MENU_DRAW((int16_t)(x + 0x1c), (int16_t)(y - 7), 0x4765f8);
        MENU_DRAW((int16_t)(x + 3), (int16_t)(y + 0x13), 0x476608);
    } else if (kind == 3) {
        MENU_DRAW((int16_t)(x - 3), (int16_t)(y - 0xc), 0x4766f8);
    }
}

/* ---- pointer-device cursor/HUD styles (0x40cde0..0x40f870). p = port (0x50 bytes); +0x28 life/ammo short, +0x2d state byte,
 * +0x2e cooldown short, +0x34 trigger mask, +0x40 sound code, +0x44 flash byte. ---- */
#define SPR_A(x, y, l)  SET_CURSOR((x), (y), (l))
#define P16(p, o)  (*(int16_t *)((p) + (o)))
#define P8(p, o)   (*(uint8_t *)((p) + (o)))

static void cur_header(uint8_t *p, int mul, int sub, int sprite)
{
    SPR_A((int16_t)((int8_t)p[0] * mul - sub), 0x18, 1);
    CALL(void, __cdecl, 0x429a20, (const void *, int))((const void *)0x4577f0, sprite);
    SPR_A((int16_t)((int8_t)p[0] * 0x1e - 0x19), 0x15, 1);
    CALL(void, __cdecl, 0x429c30, (const void *, int, const void *))((const void *)0x457808, P16(p, 0x28), (const void *)0x459598);
}

/* 0x40cde0 */
void __cdecl re_Cur_StyleA(uint8_t *p)
{
    cur_header(p, 0x1a, 0x15, 2);
    if (P8((uint8_t *)(uintptr_t)G32(0x4cf164), 6) == 0) return;
    if (G8(0x4dcdb9) == 0) {
        uint16_t m;
        if (P16(p, 0x2e) != 0) P16(p, 0x2e) = (int16_t)(P16(p, 0x2e) - 1);
        m = *(uint16_t *)(p + 0x34);
        if (*(uint16_t *)(p + 0xe) & m) {
            SND(*(uint32_t *)(p + 0x40));
            P16(p, 0x28) = (int16_t)(P16(p, 0x28) - 1);
            P16(p, 0x2e) = 5;
            p[2] = 1;
            p[0x2d] = 1;
            p[0x44] = (uint8_t)(p[0] + 4);
            CALL1(0x40d3e0, (uintptr_t)p);
        } else if (*(uint16_t *)(p + 0xc) & m) {
            if (p[1] != 0x25 && P16(p, 0x2e) == 0) {
                SND(*(uint32_t *)(p + 0x40));
                P16(p, 0x28) = (int16_t)(P16(p, 0x28) - 1);
                P16(p, 0x2e) = 5;
                p[2] = 1;
                p[0x2d] = 1;
                p[0x44] = 0;
                CALL1(0x40d3e0, (uintptr_t)p);
            }
        } else {
            p[0x44] = 0;
        }
    }
    CALL1(0x40fd80, (uintptr_t)p);
    if (P16(p, 0x28) <= 0) {
        p[0x3a] = 0;
        CALL1(0x40d200, (uintptr_t)p);
    }
}

/* 0x40cf10 */
void __cdecl re_Cur_StyleB(uint8_t *p)
{
    cur_header(p, 0x1e, 0x19, 1);
    if (P8((uint8_t *)(uintptr_t)G32(0x4cf164), 6) == 0) return;
    if (G8(0x4dcdb9) == 0) {
        int16_t w = P16(p, 0x2e);
        if (w == 0) {
            if (*(uint16_t *)(p + 0x34) & *(uint16_t *)(p + 0xe)) {
                p[2] = 1;
                P16(p, 0x2e) = 6;
                p[0x44] = 2;
            }
        } else {
            w = (int16_t)(w - 1);
            P16(p, 0x2e) = w;
            if (p[1] == 0x25) {
                if (*(uint16_t *)(p + 0x34) & *(uint16_t *)(p + 0xe)) {
                    p[2] = 1;
                    if (w != 0) p[0x44] = 2;
                }
            } else if (w % 3 == 0) {
                p[2] = 1;
                p[0x44] = 0;
            }
        }
        if (p[2] != 0) {
            P16(p, 0x28) = (int16_t)(P16(p, 0x28) - 1);
            p[0x2d] = 1;
            SND(*(uint32_t *)(p + 0x40));
            CALL1(0x40d3e0, (uintptr_t)p);
        }
    }
    CALL1(0x40fbc0, (uintptr_t)p);
    if (P16(p, 0x28) <= 0) {
        p[0x3a] = 0;
        CALL1(0x40d200, (uintptr_t)p);
    }
}

/* 0x40d0f0 */
void __cdecl re_Cur_StyleC(uint8_t *p)
{
    cur_header(p, 0x1c, 0x17, 5);
    if (P8((uint8_t *)(uintptr_t)G32(0x4cf164), 6) == 0) return;
    if (G8(0x4dcdb9) == 0) {
        uint16_t m;
        if (P16(p, 0x2e) != 0) P16(p, 0x2e) = (int16_t)(P16(p, 0x2e) - 1);
        m = *(uint16_t *)(p + 0x34);
        if (*(uint16_t *)(p + 0xe) & m) {
            SND(*(uint32_t *)(p + 0x40));
            p[2] = 1;
            p[0x44] = 2;
            P16(p, 0x2e) = 3;
            CALL1(0x40d3e0, (uintptr_t)p);
        } else if (*(uint16_t *)(p + 0xc) & m) {
            if (p[1] != 0x25 && P16(p, 0x2e) == 0) {
                SND(*(uint32_t *)(p + 0x40));
                p[2] = 1;
                p[0x44] = 0;
                P16(p, 0x2e) = 3;
                CALL1(0x40d3e0, (uintptr_t)p);
            }
        } else {
            p[0x44] = 0;
        }
    }
    P16(p, 0x28) = 0x1e;
    CALL1(0x40fd80, (uintptr_t)p);
    P16(p, 0x28) = 0x63;
}

/* 0x40f870: draw the state animation (state byte +0x2d: 2 / 4 / >=5) for side p[0] (1 = left) */
void __cdecl re_Cur_DrawStateAnim(uint8_t *p)
{
    int8_t s = (int8_t)p[0x2d];
    int left;
    if (s <= 0) return;
#define ANIM(lx, rx, loff, roff) do { \
        if (left) { SPR_A(lx, 0x14, 1); a = P16(p, 0x28) + (loff); } \
        else      { SPR_A(rx, 0x14, 1); a = P16(p, 0x28) + (roff); } } while (0)
    {
        int a;
        left = p[0] == 1;
        if (s == 2) {
            ANIM(1, 0x26, 0xe, 0x23);
            CALL(void, __cdecl, 0x429a20, (const void *, int))((const void *)0x4576a0, a);
        }
        s = (int8_t)p[0x2d];
        left = p[0] == 1;
        if (s == 4) {
            ANIM(1, 0x26, 7, 0x1c);
            CALL(void, __cdecl, 0x429a20, (const void *, int))((const void *)0x4576a0, a);
            return;
        }
        if (s >= 5) {
            ANIM(1, 0x26, 0, 0x15);
            CALL(void, __cdecl, 0x429a20, (const void *, int))((const void *)0x4576a0, a);
            p[0x2d] = 0;
        }
    }
#undef ANIM
}
uint32_t re_M8_PadPage_tbl[] = { 0x409370, 0x40ebc0, 0x4093d0, 0x409400, 0x4093a0, 0x4092a0, 0x404140, 0x40c480, 0x410ce0, 0x431ee0, 0x409340, 0x4092c0, 0x409160 };
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_M8_PadPage(uint32_t arg)
{
    uint32_t side = arg & 0xff;
    uint8_t *port = PORT(side);
    uint8_t kind = 0xff, found = 5, i;
    uint16_t idxA = 0, idxB = 0, idxC = 0;
    int16_t x0 = 0, y0 = 0, mark = 0;
    uint8_t *cfg;
    if (port[1] == 0xff && G8(0x4ceb88 + side) == 0) {
        CALL1(0x409370, side);
        CALL(void, __cdecl, 0x40ebc0, (void *))(port);
        CALL1(0x4093d0, side);
        G8(0x4ceb88 + side) = 1;
        U16(0x4ceb8c + side * 2) = 3;
    }
    for (i = 0; i < 5; i++)
        if (G8(0x456b48 + i) == port[1]) { kind = i; found = i; break; }
    if (kind == 0 && U16(0x4ceb8c + side * 2) == 2)
        CALL1(0x409370, side);
    if (found < 4) {
        y0 = 0x32;
        x0 = G16(0x456b28 + (kind + side * 4) * 2);
        CALL(void, __cdecl, 0x409400, (uint32_t, uint32_t, uint32_t, uint32_t))(kind, side, (uint16_t)x0, 0x32);
        G8(0x4ceb88 + side) = 0;
    }
    if (found < 3) {
        int32_t t, s;
        int32_t iA, iB, tblA = 0;
        cfg = (uint8_t *)(uintptr_t)G32(0x4cfb70 + side * 4);
        if (kind != 0 && *(int16_t *)(cfg + 6) == *(int16_t *)(cfg + 8)) {
            *(uint16_t *)(cfg + 4) = 0x400;
            *(uint16_t *)(cfg + 8) = 0x100;
            *(uint16_t *)(cfg + 6) = 0x200;
        }
        t = G32(0x4cf168);
        s = t >> 31;
        if ((((t ^ s) - s) & 0xf ^ s) - s < 8) CALL1(0x4093a0, side);
        else CALL1(0x4093d0, side);
        cfg = (uint8_t *)(uintptr_t)G32(0x4cfb70 + side * 4);
        for (i = 0; i < 8; i++) {
            int16_t v = G16(0x456b38 + i * 2);
            if (*(int16_t *)(cfg + 4) == v) idxA = i;
            if (*(int16_t *)(cfg + 6) == v) idxB = i;
            if (*(int16_t *)(cfg + 8) == v) idxC = i;
        }
        if (kind == 1 && (idxA > 2 || idxB > 2 || idxC > 2)) {
            idxA = 0; idxC = 1; idxB = 2;
            *(uint16_t *)(cfg + 4) = 0x400;
            *(uint16_t *)(cfg + 8) = 0x100;
            *(uint16_t *)(cfg + 6) = 0x200;
        }
        mark = 0;
        if (idxC == idxB) {
            mark = 9;
            if (kind == 1 || idxC > 2) mark = -9;
        }
        iA = (kind * 8 + idxA) * 4;
        iB = (kind * 8 + idxB) * 4;
        MENU_DRAW((int16_t)(G16(0x456a68 + iA) + x0), (int16_t)(G16(0x456a6a + iA) + y0), 0x476698);
        MENU_DRAW((int16_t)(G16(0x456a68 + iB) + x0), (int16_t)(G16(0x456a6a + iB) + y0), 0x476688);
        if (kind == 0) {
            int32_t iC = idxC * 4;
            MENU_DRAW((int16_t)(G16(0x456a68 + iC) + x0), (int16_t)(G16(0x456a6a + iC) + y0 + mark), 0x4766a8);
        }
        tblA = (kind == 1) ? 3 : 0;
        MENU_DRAW((int16_t)(G16(0x456ac8 + iA) + x0), (int16_t)(G16(0x456aca + iA) + y0), G32(0x456a48 + (idxA + tblA) * 4));
        MENU_DRAW((int16_t)(G16(0x456ac8 + iB) + x0), (int16_t)(G16(0x456aca + iB) + y0), G32(0x456a48 + (tblA + idxB) * 4));
        if (kind == 0) {
            int32_t iC = idxC * 4;
            MENU_DRAW((int16_t)(G16(0x456ac8 + iC) + x0), (int16_t)(G16(0x456aca + iC) + y0), G32(0x456a48 + idxC * 4));
        }
        if ((kind == 1 || kind == 2) && U16(0x4ceb8c + side * 2) == 2) {
            if (port[0xd] & 1) {
                G8(0x52b8e5) = (G8(0x52b8f3) == 1 && G8(0x52b943) == 1) ? 1 : 0;
                CALL(void, __cdecl, 0x40c480, (void *))(port);
                return;
            }
            CALL(void, __cdecl, 0x40ebc0, (void *))(port);
            {
                int16_t sv = (int16_t)((int16_t)side * 0x16 + 0xb);
                *(int16_t *)(port + 0x10) = sv;
                *(int16_t *)(port + 0x14) = (int16_t)(sv * 8 - 0xb0);
                *(uint16_t *)(port + 0x12) = 0xf;
                *(int16_t *)(port + 0x16) = (int16_t)(*(int16_t *)(port + 0x1a) + 4);
                port[3] = 0;
            }
        }
        CALL(void, __cdecl, 0x410ce0, (void *))(port);
        if (G8(0x52b489 + side * 4) != 0) {
            uint16_t *st = (uint16_t *)(uintptr_t)(0x4ceb8c + side * 2);
            int16_t sum;
            SND(0xa01103ff);
            CALL1(0x4093d0, side);
            sum = (int16_t)((int8_t)G8(0x52b489 + side * 4) + (int16_t)*st);
            *st = (uint16_t)sum;
            if (sum < 0) *st = 3;
            if ((int16_t)*st > 3) *st = 0;
            if (kind == 1 || kind == 2) {
                if (*st == 2) CALL1(0x409340, side);
                else CALL1(0x409370, side);
            }
        }
        if ((kind == 1 || kind == 2) && U16(0x4ceb8c + side * 2) == 2) {
            CALL1(0x4092c0, side);
            return;
        }
        if (*(uint16_t *)(port + 0xe) & 0x7f8) {
            uint8_t n = 0, b;
            for (b = 0; b < 0x10; b++)
                if (*(uint16_t *)(port + 0xe) & (1u << b)) n++;
            if (n == 1)
                CALL(void, __cdecl, 0x409160, (uint32_t, uint32_t))(side, kind);
        }
    } else {
        CALL1(0x4093a0, side);
        if (*(uint16_t *)(port + 0xe) != 0)
            CALL0(0x4092a0);
    }
}
#else
__attribute__((naked)) void __cdecl re_M8_PadPage(void)
{
    __asm__ volatile (
        ".intel_syntax noprefix\n"
        "LM8_PadPage_408ba0:\n"
        "mov    al,BYTE PTR [esp+0x4]\n"
        "LM8_PadPage_408ba4:\n"
        "sub    esp,0x20\n"
        "LM8_PadPage_408ba7:\n"
        "and    eax,0xffff00ff\n"
        "LM8_PadPage_408bac:\n"
        "mov    WORD PTR [esp+0xc],ax\n"
        "LM8_PadPage_408bb1:\n"
        "push   ebx\n"
        "LM8_PadPage_408bb2:\n"
        "push   esi\n"
        "LM8_PadPage_408bb3:\n"
        "push   edi\n"
        "LM8_PadPage_408bb4:\n"
        "mov    esi,DWORD PTR [esp+0x18]\n"
        "LM8_PadPage_408bb8:\n"
        "push   ebp\n"
        "LM8_PadPage_408bb9:\n"
        "and    esi,0xffff\n"
        "LM8_PadPage_408bbf:\n"
        "lea    ebp,[esi+esi*4]\n"
        "LM8_PadPage_408bc2:\n"
        "shl    ebp,0x4\n"
        "LM8_PadPage_408bc5:\n"
        "mov    cl,BYTE PTR [ebp+0x52b8f1]\n"
        "LM8_PadPage_408bcb:\n"
        "cmp    cl,0xff\n"
        "LM8_PadPage_408bce:\n"
        "jne LM8_PadPage_408c14\n"
        "LM8_PadPage_408bd0:\n"
        "mov    al,BYTE PTR [esi+0x4ceb88]\n"
        "LM8_PadPage_408bd6:\n"
        "test   al,al\n"
        "LM8_PadPage_408bd8:\n"
        "jne LM8_PadPage_408c14\n"
        "LM8_PadPage_408bda:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408bde:\n"
        "push   eax\n"
        "LM8_PadPage_408bdf:\n"
        "call dword ptr [_re_M8_PadPage_tbl+0]\n"
        "LM8_PadPage_408be4:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408be7:\n"
        "lea    eax,[ebp+0x52b8f0]\n"
        "LM8_PadPage_408bed:\n"
        "push   eax\n"
        "LM8_PadPage_408bee:\n"
        "call dword ptr [_re_M8_PadPage_tbl+4]\n"
        "LM8_PadPage_408bf3:\n"
        "mov    eax,DWORD PTR [esp+0x20]\n"
        "LM8_PadPage_408bf7:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408bfa:\n"
        "push   eax\n"
        "LM8_PadPage_408bfb:\n"
        "call dword ptr [_re_M8_PadPage_tbl+8]\n"
        "LM8_PadPage_408c00:\n"
        "mov    BYTE PTR [esi+0x4ceb88],0x1\n"
        "LM8_PadPage_408c07:\n"
        "mov    WORD PTR [esi*2+0x4ceb8c],0x3\n"
        "LM8_PadPage_408c11:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408c14:\n"
        "xor    bl,bl\n"
        "LM8_PadPage_408c16:\n"
        "mov    al,BYTE PTR [ebp+0x52b8f1]\n"
        "LM8_PadPage_408c1c:\n"
        "xor    ecx,ecx\n"
        "LM8_PadPage_408c1e:\n"
        "mov    cl,bl\n"
        "LM8_PadPage_408c20:\n"
        "cmp    BYTE PTR [ecx+0x456b48],al\n"
        "LM8_PadPage_408c26:\n"
        "je LM8_PadPage_408c31\n"
        "LM8_PadPage_408c28:\n"
        "inc    bl\n"
        "LM8_PadPage_408c2a:\n"
        "cmp    bl,0x5\n"
        "LM8_PadPage_408c2d:\n"
        "jb LM8_PadPage_408c1c\n"
        "LM8_PadPage_408c2f:\n"
        "jmp LM8_PadPage_408c35\n"
        "LM8_PadPage_408c31:\n"
        "mov    BYTE PTR [esp+0x13],bl\n"
        "LM8_PadPage_408c35:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408c39:\n"
        "test   al,al\n"
        "LM8_PadPage_408c3b:\n"
        "jne LM8_PadPage_408c55\n"
        "LM8_PadPage_408c3d:\n"
        "cmp    WORD PTR [esi*2+0x4ceb8c],0x2\n"
        "LM8_PadPage_408c46:\n"
        "jne LM8_PadPage_408c55\n"
        "LM8_PadPage_408c48:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408c4c:\n"
        "push   eax\n"
        "LM8_PadPage_408c4d:\n"
        "call dword ptr [_re_M8_PadPage_tbl+0]\n"
        "LM8_PadPage_408c52:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408c55:\n"
        "cmp    bl,0x3\n"
        "LM8_PadPage_408c58:\n"
        "ja LM8_PadPage_408c9a\n"
        "LM8_PadPage_408c5a:\n"
        "xor    eax,eax\n"
        "LM8_PadPage_408c5c:\n"
        "push   0x32\n"
        "LM8_PadPage_408c5e:\n"
        "mov    WORD PTR [esp+0x1c],0x32\n"
        "LM8_PadPage_408c65:\n"
        "mov    al,BYTE PTR [esp+0x17]\n"
        "LM8_PadPage_408c69:\n"
        "mov    ecx,DWORD PTR [esp+0x38]\n"
        "LM8_PadPage_408c6d:\n"
        "mov    edx,DWORD PTR [esp+0x17]\n"
        "LM8_PadPage_408c71:\n"
        "lea    eax,[eax+esi*4]\n"
        "LM8_PadPage_408c74:\n"
        "mov    ax,WORD PTR [eax*2+0x456b28]\n"
        "LM8_PadPage_408c7c:\n"
        "mov    WORD PTR [esp+0x1e],ax\n"
        "LM8_PadPage_408c81:\n"
        "mov    eax,DWORD PTR [esp+0x1e]\n"
        "LM8_PadPage_408c85:\n"
        "push   eax\n"
        "LM8_PadPage_408c86:\n"
        "push   ecx\n"
        "LM8_PadPage_408c87:\n"
        "push   edx\n"
        "LM8_PadPage_408c88:\n"
        "call dword ptr [_re_M8_PadPage_tbl+12]\n"
        "LM8_PadPage_408c8d:\n"
        "mov    BYTE PTR [esi+0x4ceb88],0x0\n"
        "LM8_PadPage_408c94:\n"
        "add    esp,0x10\n"
        "LM8_PadPage_408c97:\n"
        "cmp    bl,0x3\n"
        "LM8_PadPage_408c9a:\n"
        "jb LM8_PadPage_408cc4\n"
        "LM8_PadPage_408c9c:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408ca0:\n"
        "push   eax\n"
        "LM8_PadPage_408ca1:\n"
        "call dword ptr [_re_M8_PadPage_tbl+16]\n"
        "LM8_PadPage_408ca6:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408ca9:\n"
        "cmp    WORD PTR [ebp+0x52b8fe],0x0\n"
        "LM8_PadPage_408cb1:\n"
        "je LM8_PadPage_40914c\n"
        "LM8_PadPage_408cb7:\n"
        "call dword ptr [_re_M8_PadPage_tbl+20]\n"
        "LM8_PadPage_408cbc:\n"
        "pop    ebp\n"
        "LM8_PadPage_408cbd:\n"
        "pop    edi\n"
        "LM8_PadPage_408cbe:\n"
        "pop    esi\n"
        "LM8_PadPage_408cbf:\n"
        "pop    ebx\n"
        "LM8_PadPage_408cc0:\n"
        "add    esp,0x20\n"
        "LM8_PadPage_408cc3:\n"
        "ret\n"
        "LM8_PadPage_408cc4:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408cc8:\n"
        "test   al,al\n"
        "LM8_PadPage_408cca:\n"
        "je LM8_PadPage_408cfd\n"
        "LM8_PadPage_408ccc:\n"
        "mov    eax,DWORD PTR [esi*4+0x4cfb70]\n"
        "LM8_PadPage_408cd3:\n"
        "mov    cx,WORD PTR [eax+0x8]\n"
        "LM8_PadPage_408cd7:\n"
        "cmp    WORD PTR [eax+0x6],cx\n"
        "LM8_PadPage_408cdb:\n"
        "jne LM8_PadPage_408cfd\n"
        "LM8_PadPage_408cdd:\n"
        "mov    WORD PTR [eax+0x4],0x400\n"
        "LM8_PadPage_408ce3:\n"
        "mov    eax,DWORD PTR [esi*4+0x4cfb70]\n"
        "LM8_PadPage_408cea:\n"
        "mov    WORD PTR [eax+0x8],0x100\n"
        "LM8_PadPage_408cf0:\n"
        "mov    eax,DWORD PTR [esi*4+0x4cfb70]\n"
        "LM8_PadPage_408cf7:\n"
        "mov    WORD PTR [eax+0x6],0x200\n"
        "LM8_PadPage_408cfd:\n"
        "mov    eax,ds:0x4cf168\n"
        "LM8_PadPage_408d02:\n"
        "cdq\n"
        "LM8_PadPage_408d03:\n"
        "xor    eax,edx\n"
        "LM8_PadPage_408d05:\n"
        "sub    eax,edx\n"
        "LM8_PadPage_408d07:\n"
        "and    eax,0xf\n"
        "LM8_PadPage_408d0a:\n"
        "xor    eax,edx\n"
        "LM8_PadPage_408d0c:\n"
        "sub    eax,edx\n"
        "LM8_PadPage_408d0e:\n"
        "cmp    eax,0x8\n"
        "LM8_PadPage_408d11:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408d15:\n"
        "push   eax\n"
        "LM8_PadPage_408d16:\n"
        "jge LM8_PadPage_408d1f\n"
        "LM8_PadPage_408d18:\n"
        "call dword ptr [_re_M8_PadPage_tbl+16]\n"
        "LM8_PadPage_408d1d:\n"
        "jmp LM8_PadPage_408d24\n"
        "LM8_PadPage_408d1f:\n"
        "call dword ptr [_re_M8_PadPage_tbl+8]\n"
        "LM8_PadPage_408d24:\n"
        "mov    eax,DWORD PTR [esi*4+0x4cfb70]\n"
        "LM8_PadPage_408d2b:\n"
        "mov    ebx,DWORD PTR [esi*4+0x4cfb70]\n"
        "LM8_PadPage_408d32:\n"
        "mov    ax,WORD PTR [eax+0x4]\n"
        "LM8_PadPage_408d36:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_408d39:\n"
        "mov    di,WORD PTR [ebx+0x6]\n"
        "LM8_PadPage_408d3d:\n"
        "xor    cl,cl\n"
        "LM8_PadPage_408d3f:\n"
        "mov    WORD PTR [esp+0x20],ax\n"
        "LM8_PadPage_408d44:\n"
        "lea    edx,[esi*4+0x4cfb70]\n"
        "LM8_PadPage_408d4b:\n"
        "mov    ax,WORD PTR [ebx+0x8]\n"
        "LM8_PadPage_408d4f:\n"
        "mov    WORD PTR [esp+0x2c],di\n"
        "LM8_PadPage_408d54:\n"
        "mov    di,WORD PTR [esp+0x28]\n"
        "LM8_PadPage_408d59:\n"
        "mov    WORD PTR [esp+0x24],ax\n"
        "LM8_PadPage_408d5e:\n"
        "mov    al,cl\n"
        "LM8_PadPage_408d60:\n"
        "and    eax,0xffff00ff\n"
        "LM8_PadPage_408d65:\n"
        "mov    ebx,eax\n"
        "LM8_PadPage_408d67:\n"
        "and    ebx,0xffff\n"
        "LM8_PadPage_408d6d:\n"
        "mov    bx,WORD PTR [ebx*2+0x456b38]\n"
        "LM8_PadPage_408d75:\n"
        "cmp    WORD PTR [esp+0x20],bx\n"
        "LM8_PadPage_408d7a:\n"
        "jne LM8_PadPage_408d7f\n"
        "LM8_PadPage_408d7c:\n"
        "mov    di,ax\n"
        "LM8_PadPage_408d7f:\n"
        "cmp    WORD PTR [esp+0x2c],bx\n"
        "LM8_PadPage_408d84:\n"
        "jne LM8_PadPage_408d8b\n"
        "LM8_PadPage_408d86:\n"
        "mov    WORD PTR [esp+0x14],ax\n"
        "LM8_PadPage_408d8b:\n"
        "cmp    WORD PTR [esp+0x24],bx\n"
        "LM8_PadPage_408d90:\n"
        "jne LM8_PadPage_408d97\n"
        "LM8_PadPage_408d92:\n"
        "mov    WORD PTR [esp+0x16],ax\n"
        "LM8_PadPage_408d97:\n"
        "inc    cl\n"
        "LM8_PadPage_408d99:\n"
        "cmp    cl,0x8\n"
        "LM8_PadPage_408d9c:\n"
        "jb LM8_PadPage_408d5e\n"
        "LM8_PadPage_408d9e:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408da2:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408da4:\n"
        "jne LM8_PadPage_408de5\n"
        "LM8_PadPage_408da6:\n"
        "cmp    di,0x3\n"
        "LM8_PadPage_408daa:\n"
        "jae LM8_PadPage_408dbc\n"
        "LM8_PadPage_408dac:\n"
        "cmp    WORD PTR [esp+0x14],0x3\n"
        "LM8_PadPage_408db2:\n"
        "jae LM8_PadPage_408dbc\n"
        "LM8_PadPage_408db4:\n"
        "cmp    WORD PTR [esp+0x16],0x3\n"
        "LM8_PadPage_408dba:\n"
        "jb LM8_PadPage_408de5\n"
        "LM8_PadPage_408dbc:\n"
        "xor    di,di\n"
        "LM8_PadPage_408dbf:\n"
        "mov    eax,DWORD PTR [edx]\n"
        "LM8_PadPage_408dc1:\n"
        "mov    WORD PTR [esp+0x16],0x1\n"
        "LM8_PadPage_408dc8:\n"
        "mov    WORD PTR [esp+0x14],0x2\n"
        "LM8_PadPage_408dcf:\n"
        "mov    WORD PTR [eax+0x4],0x400\n"
        "LM8_PadPage_408dd5:\n"
        "mov    eax,DWORD PTR [edx]\n"
        "LM8_PadPage_408dd7:\n"
        "mov    WORD PTR [eax+0x8],0x100\n"
        "LM8_PadPage_408ddd:\n"
        "mov    eax,DWORD PTR [edx]\n"
        "LM8_PadPage_408ddf:\n"
        "mov    WORD PTR [eax+0x6],0x200\n"
        "LM8_PadPage_408de5:\n"
        "mov    WORD PTR [esp+0x20],0x0\n"
        "LM8_PadPage_408dec:\n"
        "mov    ax,WORD PTR [esp+0x14]\n"
        "LM8_PadPage_408df1:\n"
        "cmp    WORD PTR [esp+0x16],ax\n"
        "LM8_PadPage_408df6:\n"
        "jne LM8_PadPage_408e16\n"
        "LM8_PadPage_408df8:\n"
        "mov    WORD PTR [esp+0x20],0x9\n"
        "LM8_PadPage_408dff:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408e03:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408e05:\n"
        "je LM8_PadPage_408e0f\n"
        "LM8_PadPage_408e07:\n"
        "cmp    WORD PTR [esp+0x16],0x3\n"
        "LM8_PadPage_408e0d:\n"
        "jb LM8_PadPage_408e16\n"
        "LM8_PadPage_408e0f:\n"
        "mov    WORD PTR [esp+0x20],0xfff7\n"
        "LM8_PadPage_408e16:\n"
        "xor    eax,eax\n"
        "LM8_PadPage_408e18:\n"
        "and    edi,0xffff\n"
        "LM8_PadPage_408e1e:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408e22:\n"
        "push   0x476698\n"
        "LM8_PadPage_408e27:\n"
        "shl    eax,0x3\n"
        "LM8_PadPage_408e2a:\n"
        "mov    DWORD PTR [esp+0x2c],eax\n"
        "LM8_PadPage_408e2e:\n"
        "add    eax,edi\n"
        "LM8_PadPage_408e30:\n"
        "lea    ebx,[eax*4+0x0]\n"
        "LM8_PadPage_408e37:\n"
        "mov    ax,WORD PTR [ebx+0x456a6a]\n"
        "LM8_PadPage_408e3e:\n"
        "add    ax,WORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408e43:\n"
        "push   eax\n"
        "LM8_PadPage_408e44:\n"
        "mov    ax,WORD PTR [ebx+0x456a68]\n"
        "LM8_PadPage_408e4b:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408e50:\n"
        "push   eax\n"
        "LM8_PadPage_408e51:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408e56:\n"
        "mov    eax,DWORD PTR [esp+0x20]\n"
        "LM8_PadPage_408e5a:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408e5d:\n"
        "and    eax,0xffff\n"
        "LM8_PadPage_408e62:\n"
        "mov    DWORD PTR [esp+0x2c],eax\n"
        "LM8_PadPage_408e66:\n"
        "push   0x476688\n"
        "LM8_PadPage_408e6b:\n"
        "mov    eax,DWORD PTR [esp+0x2c]\n"
        "LM8_PadPage_408e6f:\n"
        "mov    ecx,DWORD PTR [esp+0x30]\n"
        "LM8_PadPage_408e73:\n"
        "add    eax,ecx\n"
        "LM8_PadPage_408e75:\n"
        "shl    eax,0x2\n"
        "LM8_PadPage_408e78:\n"
        "mov    DWORD PTR [esp+0x28],eax\n"
        "LM8_PadPage_408e7c:\n"
        "mov    ax,WORD PTR [eax+0x456a6a]\n"
        "LM8_PadPage_408e83:\n"
        "mov    ecx,DWORD PTR [esp+0x28]\n"
        "LM8_PadPage_408e87:\n"
        "add    ax,WORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408e8c:\n"
        "push   eax\n"
        "LM8_PadPage_408e8d:\n"
        "mov    ax,WORD PTR [ecx+0x456a68]\n"
        "LM8_PadPage_408e94:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408e99:\n"
        "push   eax\n"
        "LM8_PadPage_408e9a:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408e9f:\n"
        "mov    cl,BYTE PTR [esp+0x1f]\n"
        "LM8_PadPage_408ea3:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408ea6:\n"
        "test   cl,cl\n"
        "LM8_PadPage_408ea8:\n"
        "jne LM8_PadPage_408ee8\n"
        "LM8_PadPage_408eaa:\n"
        "mov    eax,DWORD PTR [esp+0x16]\n"
        "LM8_PadPage_408eae:\n"
        "mov    ecx,DWORD PTR [esp+0x28]\n"
        "LM8_PadPage_408eb2:\n"
        "and    eax,0xffff\n"
        "LM8_PadPage_408eb7:\n"
        "push   0x4766a8\n"
        "LM8_PadPage_408ebc:\n"
        "add    eax,ecx\n"
        "LM8_PadPage_408ebe:\n"
        "shl    eax,0x2\n"
        "LM8_PadPage_408ec1:\n"
        "mov    cx,WORD PTR [eax+0x456a6a]\n"
        "LM8_PadPage_408ec8:\n"
        "add    cx,WORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408ecd:\n"
        "add    cx,WORD PTR [esp+0x24]\n"
        "LM8_PadPage_408ed2:\n"
        "mov    ax,WORD PTR [eax+0x456a68]\n"
        "LM8_PadPage_408ed9:\n"
        "push   ecx\n"
        "LM8_PadPage_408eda:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408edf:\n"
        "push   eax\n"
        "LM8_PadPage_408ee0:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408ee5:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408ee8:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408eec:\n"
        "dec    al\n"
        "LM8_PadPage_408eee:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408ef0:\n"
        "sbb    eax,eax\n"
        "LM8_PadPage_408ef2:\n"
        "and    ax,0x3\n"
        "LM8_PadPage_408ef6:\n"
        "movsx  eax,ax\n"
        "LM8_PadPage_408ef9:\n"
        "add    edi,eax\n"
        "LM8_PadPage_408efb:\n"
        "mov    DWORD PTR [esp+0x20],eax\n"
        "LM8_PadPage_408eff:\n"
        "mov    ax,WORD PTR [ebx+0x456aca]\n"
        "LM8_PadPage_408f06:\n"
        "mov    ecx,DWORD PTR [edi*4+0x456a48]\n"
        "LM8_PadPage_408f0d:\n"
        "add    ax,WORD PTR [esp+0x18]\n"
        "LM8_PadPage_408f12:\n"
        "push   ecx\n"
        "LM8_PadPage_408f13:\n"
        "push   eax\n"
        "LM8_PadPage_408f14:\n"
        "mov    ax,WORD PTR [ebx+0x456ac8]\n"
        "LM8_PadPage_408f1b:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408f20:\n"
        "push   eax\n"
        "LM8_PadPage_408f21:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408f26:\n"
        "mov    eax,DWORD PTR [esp+0x2c]\n"
        "LM8_PadPage_408f2a:\n"
        "mov    ecx,DWORD PTR [esp+0x38]\n"
        "LM8_PadPage_408f2e:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408f31:\n"
        "add    eax,ecx\n"
        "LM8_PadPage_408f33:\n"
        "mov    edx,DWORD PTR [eax*4+0x456a48]\n"
        "LM8_PadPage_408f3a:\n"
        "mov    ecx,DWORD PTR [esp+0x24]\n"
        "LM8_PadPage_408f3e:\n"
        "mov    eax,DWORD PTR [esp+0x24]\n"
        "LM8_PadPage_408f42:\n"
        "push   edx\n"
        "LM8_PadPage_408f43:\n"
        "mov    ax,WORD PTR [eax+0x456aca]\n"
        "LM8_PadPage_408f4a:\n"
        "add    ax,WORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408f4f:\n"
        "push   eax\n"
        "LM8_PadPage_408f50:\n"
        "mov    ax,WORD PTR [ecx+0x456ac8]\n"
        "LM8_PadPage_408f57:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408f5c:\n"
        "push   eax\n"
        "LM8_PadPage_408f5d:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408f62:\n"
        "mov    cl,BYTE PTR [esp+0x1f]\n"
        "LM8_PadPage_408f66:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408f69:\n"
        "test   cl,cl\n"
        "LM8_PadPage_408f6b:\n"
        "jne LM8_PadPage_408fa9\n"
        "LM8_PadPage_408f6d:\n"
        "mov    eax,DWORD PTR [esp+0x16]\n"
        "LM8_PadPage_408f71:\n"
        "mov    ecx,DWORD PTR [esp+0x28]\n"
        "LM8_PadPage_408f75:\n"
        "and    eax,0xffff\n"
        "LM8_PadPage_408f7a:\n"
        "add    ecx,eax\n"
        "LM8_PadPage_408f7c:\n"
        "shl    ecx,0x2\n"
        "LM8_PadPage_408f7f:\n"
        "mov    eax,DWORD PTR [eax*4+0x456a48]\n"
        "LM8_PadPage_408f86:\n"
        "push   eax\n"
        "LM8_PadPage_408f87:\n"
        "mov    ax,WORD PTR [ecx+0x456aca]\n"
        "LM8_PadPage_408f8e:\n"
        "add    ax,WORD PTR [esp+0x1c]\n"
        "LM8_PadPage_408f93:\n"
        "push   eax\n"
        "LM8_PadPage_408f94:\n"
        "mov    ax,WORD PTR [ecx+0x456ac8]\n"
        "LM8_PadPage_408f9b:\n"
        "add    ax,WORD PTR [esp+0x22]\n"
        "LM8_PadPage_408fa0:\n"
        "push   eax\n"
        "LM8_PadPage_408fa1:\n"
        "call dword ptr [_re_M8_PadPage_tbl+24]\n"
        "LM8_PadPage_408fa6:\n"
        "add    esp,0xc\n"
        "LM8_PadPage_408fa9:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_408fad:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408faf:\n"
        "je LM8_PadPage_408fb9\n"
        "LM8_PadPage_408fb1:\n"
        "cmp    al,0x2\n"
        "LM8_PadPage_408fb3:\n"
        "jne LM8_PadPage_40905d\n"
        "LM8_PadPage_408fb9:\n"
        "cmp    WORD PTR [esi*2+0x4ceb8c],0x2\n"
        "LM8_PadPage_408fc2:\n"
        "jne LM8_PadPage_40905d\n"
        "LM8_PadPage_408fc8:\n"
        "test   BYTE PTR [ebp+0x52b8fd],0x1\n"
        "LM8_PadPage_408fcf:\n"
        "je LM8_PadPage_40900a\n"
        "LM8_PadPage_408fd1:\n"
        "mov    al,ds:0x52b8f3\n"
        "LM8_PadPage_408fd6:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408fd8:\n"
        "jne LM8_PadPage_408fec\n"
        "LM8_PadPage_408fda:\n"
        "mov    al,ds:0x52b943\n"
        "LM8_PadPage_408fdf:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_408fe1:\n"
        "jne LM8_PadPage_408fec\n"
        "LM8_PadPage_408fe3:\n"
        "mov    BYTE PTR ds:0x52b8e5,0x1\n"
        "LM8_PadPage_408fea:\n"
        "jmp LM8_PadPage_408ff3\n"
        "LM8_PadPage_408fec:\n"
        "mov    BYTE PTR ds:0x52b8e5,0x0\n"
        "LM8_PadPage_408ff3:\n"
        "add    ebp,0x52b8f0\n"
        "LM8_PadPage_408ff9:\n"
        "push   ebp\n"
        "LM8_PadPage_408ffa:\n"
        "call dword ptr [_re_M8_PadPage_tbl+28]\n"
        "LM8_PadPage_408fff:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_409002:\n"
        "pop    ebp\n"
        "LM8_PadPage_409003:\n"
        "pop    edi\n"
        "LM8_PadPage_409004:\n"
        "pop    esi\n"
        "LM8_PadPage_409005:\n"
        "pop    ebx\n"
        "LM8_PadPage_409006:\n"
        "add    esp,0x20\n"
        "LM8_PadPage_409009:\n"
        "ret\n"
        "LM8_PadPage_40900a:\n"
        "lea    eax,[ebp+0x52b8f0]\n"
        "LM8_PadPage_409010:\n"
        "push   eax\n"
        "LM8_PadPage_409011:\n"
        "call dword ptr [_re_M8_PadPage_tbl+4]\n"
        "LM8_PadPage_409016:\n"
        "mov    ax,WORD PTR [esp+0x20]\n"
        "LM8_PadPage_40901b:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_40901e:\n"
        "imul   ax,ax,0x16\n"
        "LM8_PadPage_409022:\n"
        "add    ax,0xb\n"
        "LM8_PadPage_409026:\n"
        "mov    WORD PTR [ebp+0x52b900],ax\n"
        "LM8_PadPage_40902d:\n"
        "lea    eax,[eax*8-0xb0]\n"
        "LM8_PadPage_409034:\n"
        "mov    WORD PTR [ebp+0x52b904],ax\n"
        "LM8_PadPage_40903b:\n"
        "mov    WORD PTR [ebp+0x52b902],0xf\n"
        "LM8_PadPage_409044:\n"
        "mov    ax,WORD PTR [ebp+0x52b90a]\n"
        "LM8_PadPage_40904b:\n"
        "add    ax,0x4\n"
        "LM8_PadPage_40904f:\n"
        "mov    WORD PTR [ebp+0x52b906],ax\n"
        "LM8_PadPage_409056:\n"
        "mov    BYTE PTR [ebp+0x52b8f3],0x0\n"
        "LM8_PadPage_40905d:\n"
        "lea    eax,[ebp+0x52b8f0]\n"
        "LM8_PadPage_409063:\n"
        "push   eax\n"
        "LM8_PadPage_409064:\n"
        "call dword ptr [_re_M8_PadPage_tbl+32]\n"
        "LM8_PadPage_409069:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_40906c:\n"
        "mov    al,BYTE PTR [esi*4+0x52b489]\n"
        "LM8_PadPage_409073:\n"
        "test   al,al\n"
        "LM8_PadPage_409075:\n"
        "je LM8_PadPage_4090df\n"
        "LM8_PadPage_409077:\n"
        "push   0xa01103ff\n"
        "LM8_PadPage_40907c:\n"
        "call dword ptr [_re_M8_PadPage_tbl+36]\n"
        "LM8_PadPage_409081:\n"
        "mov    eax,DWORD PTR [esp+0x20]\n"
        "LM8_PadPage_409085:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_409088:\n"
        "push   eax\n"
        "LM8_PadPage_409089:\n"
        "call dword ptr [_re_M8_PadPage_tbl+8]\n"
        "LM8_PadPage_40908e:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_409091:\n"
        "lea    ecx,[esi*2+0x4ceb8c]\n"
        "LM8_PadPage_409098:\n"
        "movsx  ax,BYTE PTR [esi*4+0x52b489]\n"
        "LM8_PadPage_4090a1:\n"
        "add    ax,WORD PTR [ecx]\n"
        "LM8_PadPage_4090a4:\n"
        "mov    WORD PTR [ecx],ax\n"
        "LM8_PadPage_4090a7:\n"
        "jns LM8_PadPage_4090ae\n"
        "LM8_PadPage_4090a9:\n"
        "mov    WORD PTR [ecx],0x3\n"
        "LM8_PadPage_4090ae:\n"
        "cmp    WORD PTR [ecx],0x3\n"
        "LM8_PadPage_4090b2:\n"
        "jle LM8_PadPage_4090b9\n"
        "LM8_PadPage_4090b4:\n"
        "mov    WORD PTR [ecx],0x0\n"
        "LM8_PadPage_4090b9:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_4090bd:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_4090bf:\n"
        "je LM8_PadPage_4090c5\n"
        "LM8_PadPage_4090c1:\n"
        "cmp    al,0x2\n"
        "LM8_PadPage_4090c3:\n"
        "jne LM8_PadPage_4090df\n"
        "LM8_PadPage_4090c5:\n"
        "cmp    WORD PTR [ecx],0x2\n"
        "LM8_PadPage_4090c9:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_4090cd:\n"
        "push   eax\n"
        "LM8_PadPage_4090ce:\n"
        "jne LM8_PadPage_4090d7\n"
        "LM8_PadPage_4090d0:\n"
        "call dword ptr [_re_M8_PadPage_tbl+40]\n"
        "LM8_PadPage_4090d5:\n"
        "jmp LM8_PadPage_4090dc\n"
        "LM8_PadPage_4090d7:\n"
        "call dword ptr [_re_M8_PadPage_tbl+0]\n"
        "LM8_PadPage_4090dc:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_4090df:\n"
        "mov    al,BYTE PTR [esp+0x13]\n"
        "LM8_PadPage_4090e3:\n"
        "cmp    al,0x1\n"
        "LM8_PadPage_4090e5:\n"
        "je LM8_PadPage_4090eb\n"
        "LM8_PadPage_4090e7:\n"
        "cmp    al,0x2\n"
        "LM8_PadPage_4090e9:\n"
        "jne LM8_PadPage_40910b\n"
        "LM8_PadPage_4090eb:\n"
        "cmp    WORD PTR [esi*2+0x4ceb8c],0x2\n"
        "LM8_PadPage_4090f4:\n"
        "jne LM8_PadPage_40910b\n"
        "LM8_PadPage_4090f6:\n"
        "mov    eax,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_4090fa:\n"
        "push   eax\n"
        "LM8_PadPage_4090fb:\n"
        "call dword ptr [_re_M8_PadPage_tbl+44]\n"
        "LM8_PadPage_409100:\n"
        "add    esp,0x4\n"
        "LM8_PadPage_409103:\n"
        "pop    ebp\n"
        "LM8_PadPage_409104:\n"
        "pop    edi\n"
        "LM8_PadPage_409105:\n"
        "pop    esi\n"
        "LM8_PadPage_409106:\n"
        "pop    ebx\n"
        "LM8_PadPage_409107:\n"
        "add    esp,0x20\n"
        "LM8_PadPage_40910a:\n"
        "ret\n"
        "LM8_PadPage_40910b:\n"
        "mov    ax,WORD PTR [ebp+0x52b8fe]\n"
        "LM8_PadPage_409112:\n"
        "test   ax,0x7f8\n"
        "LM8_PadPage_409116:\n"
        "je LM8_PadPage_40914c\n"
        "LM8_PadPage_409118:\n"
        "xor    ecx,ecx\n"
        "LM8_PadPage_40911a:\n"
        "xor    bl,bl\n"
        "LM8_PadPage_40911c:\n"
        "and    eax,0xffff\n"
        "LM8_PadPage_409121:\n"
        "mov    edx,0x1\n"
        "LM8_PadPage_409126:\n"
        "shl    edx,cl\n"
        "LM8_PadPage_409128:\n"
        "test   eax,edx\n"
        "LM8_PadPage_40912a:\n"
        "je LM8_PadPage_40912e\n"
        "LM8_PadPage_40912c:\n"
        "inc    bl\n"
        "LM8_PadPage_40912e:\n"
        "inc    cl\n"
        "LM8_PadPage_409130:\n"
        "cmp    cl,0x10\n"
        "LM8_PadPage_409133:\n"
        "jb LM8_PadPage_409121\n"
        "LM8_PadPage_409135:\n"
        "cmp    bl,0x1\n"
        "LM8_PadPage_409138:\n"
        "jne LM8_PadPage_40914c\n"
        "LM8_PadPage_40913a:\n"
        "mov    eax,DWORD PTR [esp+0x13]\n"
        "LM8_PadPage_40913e:\n"
        "mov    ecx,DWORD PTR [esp+0x1c]\n"
        "LM8_PadPage_409142:\n"
        "push   eax\n"
        "LM8_PadPage_409143:\n"
        "push   ecx\n"
        "LM8_PadPage_409144:\n"
        "call dword ptr [_re_M8_PadPage_tbl+48]\n"
        "LM8_PadPage_409149:\n"
        "add    esp,0x8\n"
        "LM8_PadPage_40914c:\n"
        "pop    ebp\n"
        "LM8_PadPage_40914d:\n"
        "pop    edi\n"
        "LM8_PadPage_40914e:\n"
        "pop    esi\n"
        "LM8_PadPage_40914f:\n"
        "pop    ebx\n"
        "LM8_PadPage_409150:\n"
        "add    esp,0x20\n"
        "LM8_PadPage_409153:\n"
        "ret\n"
        ".att_syntax prefix\n"
    );
}
#endif
