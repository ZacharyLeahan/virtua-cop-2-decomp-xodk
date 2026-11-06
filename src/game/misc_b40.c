/* Lane MISC batch misc-b40 (coverage-driven): HUD / menu widgets 0x40f030-0x410560, the oscillator step 0x4108b0, the menu input
 * decoder dispatch 0x410ce0, the pause check 0x411250 and the stage-object states 0x411460-0x411d00 (boss 1 stage props).
 *
 *  - HUD widgets draw through the sprite-cache API (0x429900 cursor x,y,layer; 0x429a20 show table[idx]; 0x429ac0 clear cell;
 *    0x429c30 print number; 0x436720 print chars; 0x4366a0 clear layer).  All of them read only the low 16 bits of the cursor
 *    arguments, so uint32 arguments are fine; counters follow the original's 16-bit loop variables.
 *  - 0x4108b0: x87 maths keeps products / sums in long double (unrounded) exactly where the original does.
 *  - Stage-object states call the shared helpers (0x41b2b0, 0x41aec0, 0x41bab0 ...) with the original argument lists.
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

#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))
#define C4(a, p, q, r, s) \
    CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r), (uint32_t)(s))

#define CURSOR(x, y, l)  C3(0x429900, (uint16_t)(x), (y), (l))   /* SprCache_SetCursor */
#define SHOW(t, i)       C2(0x429a20, (t), (i))                  /* SprCache_Show */
#define CLEAR()          C0(0x429ac0)                            /* SprCache_ClearCell */
#define NUMBER(t, v, f)  C3(0x429c30, (t), (v), (f))             /* SprCache_PrintNumber */
#define SND(x)           C1(0x431ee0, (x))
#define G_STAGE_TIMER    MEM(uint16_t, 0x4db8d8)
#define STAGE_CUR        MEM(uint8_t *, 0x4cf164)
#define MAT_PUSH()       C0(0x441a90)
#define MAT_POP()        C0(0x441a70)
#define MAT_TRANS(x, y, z) C3(0x441e70, (x), (y), (z))
#define MAT_ROTX(a)      CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define MAT_ROTY(a)      CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define MAT_ROTZ(a)      CALL(void, __cdecl, 0x441d00, (int16_t))(a)

static uint32_t fbits(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* small helper: number of the life-bar value shown (min(v, 9)) */
static int bar_number(int8_t v) { return v > 8 ? 9 : (int)v; }

/* 0x40f030 Hud_LifeBarUpdate(bar): bar+0 side (1 = left), +2 new value, +3 shown value.  Grows / shrinks the row of icons (2 cells each,
 * up to 5 icons, above that a number) and queues the flicker callback 0x40efa0 / 0x40efb0 with the table 0x45fb88. */
void __cdecl re_Hud_LifeBarUpdate(uint8_t *p)
{
    int8_t cur = S8(p, 2), prev = S8(p, 3);
    if (cur != prev) {
        int16_t d = (int16_t)((int16_t)prev - (int16_t)cur);
        uint16_t i;
        int16_t x;
        if (p[0] == 1) {
            if (d < 1) {
                if (cur < 6) {
                    i = 0;
                    if (cur > 0) {
                        x = 5;
                        do { i++; CURSOR(x, 0x19, 1); x = (int16_t)(x + 2); SHOW(0x457748, 0); } while ((int)i < (int)S8(p, 2));
                    }
                } else {
                    C1(0x40efc0, 0);
                    CURSOR(5, 0x19, 1);
                    SHOW(0x457748, 0);
                    CURSOR(7, 0x19, 1);
                    NUMBER(0x457868, bar_number(S8(p, 2)), 0x45fba0);
                }
            } else if (cur < 6) {
                if (prev < 6) {
                    i = 0;
                    if (d > 0) {
                        do {
                            int16_t v = (int16_t)((int16_t)S8(p, 2) + (int16_t)i);
                            i++;
                            CURSOR((int16_t)(v * 2 + 5), 0x19, 1);
                            CLEAR();
                        } while ((int)i < (int)d);
                    }
                } else {
                    i = 0;
                    if (cur > 0) {
                        x = 5;
                        do { i++; CURSOR(x, 0x19, 1); x = (int16_t)(x + 2); SHOW(0x457748, 0); } while ((int)i < (int)S8(p, 2));
                    }
                }
            } else {
                C1(0x40efc0, 0);
                CURSOR(7, 0x19, 1);
                NUMBER(0x457868, bar_number(S8(p, 2)), 0x45fba0);
            }
        } else if (d < 1) {
            if (cur < 6) {
                i = 0;
                if (cur > 0) {
                    x = 0x25;
                    do { i++; CURSOR(x, 0x19, 1); x = (int16_t)(x - 2); SHOW(0x457748, 0); } while ((int)i < (int)S8(p, 2));
                }
            } else {
                C1(0x40efc0, 1);
                CURSOR(0x25, 0x19, 1);
                SHOW(0x457748, 0);
                CURSOR(0x23, 0x19, 1);
                NUMBER(0x457868, bar_number(S8(p, 2)), 0x45fba0);
            }
        } else if (cur < 6) {
            if (prev < 6) {
                i = 0;
                if (d > 0) {
                    do {
                        int16_t v = (int16_t)((int16_t)S8(p, 2) + (int16_t)i);
                        i++;
                        CURSOR((int16_t)(v * -2 + 0x25), 0x19, 1);
                        CLEAR();
                    } while ((int)i < (int)d);
                }
            } else {
                i = 0;
                if (cur > 0) {
                    x = 0x25;
                    do { i++; CURSOR(x, 0x19, 1); x = (int16_t)(x - 2); SHOW(0x457748, 0); } while ((int)i < (int)S8(p, 2));
                }
            }
        } else {
            C1(0x40efc0, 1);
            CURSOR(0x23, 0x19, 1);
            NUMBER(0x457868, bar_number(S8(p, 2)), 0x45fba0);
        }
        U8(p, 3) = U8(p, 2);
    }
    {
        int mul;
        int8_t v = S8(p, 2);
        if (v < 4) mul = (v < 2) ? 4 : 2;
        else mul = 1;
        if (p[0] == 1) {
            MEM(uint16_t, 0x52b832) = (uint8_t)MEM(uint8_t, 0x45fb88 + (mul * MEM(int32_t, 0x4cf168)) % 0x18);
            C1(0x446300, 0x40efa0);
        } else {
            MEM(uint16_t, 0x52b834) = (uint8_t)MEM(uint8_t, 0x45fb88 + (mul * MEM(int32_t, 0x4cf168)) % 0x18);
            C1(0x446300, 0x40efb0);
        }
    }
}

/* 0x40f4a0 Hud_ScoreRow(slot, value): slot != 0 draws one player's two number fields, slot == NULL clears layer 2 and draws the shared
 * score box plus one credit field per active player (kind 4 entries of the player table at 0x4cf1c0, stride 0x44). */
void __cdecl re_Hud_ScoreRow(int8_t *slot, int16_t value)
{
    if (slot != NULL) {
        int16_t b = (int16_t)(*slot * 0x16);
        CURSOR((int16_t)(b - 0x15), 0x15, 1);
        SHOW(0x457860, 0);
        b = (int16_t)(*slot * 0x16);
        CURSOR((int16_t)(b - 0xc), 0x17, 1);
        NUMBER(0x457868, (int)value, 0x45fba0);
        b = (int16_t)(*slot * 0x16);
        CURSOR((int16_t)(b - 0x12), 2, 1);
        SHOW(0x457860, 1);
        b = (int16_t)(*slot * 0x16);
        CURSOR((int16_t)(b - 0xb), 2, 1);
        NUMBER(0x4578f0, U32(slot, 0x10), 0x45fbac);
        return;
    }
    C2(0x4366a0, 2, 1);
    CURSOR(10, 0xf, 1);
    SHOW(0x457860, 0);
    CURSOR(0x1f, 0xf, 1);
    NUMBER(0x457868, (int)value, 0x45fba0);
    {
        uint8_t i = 0;
        do {
            if (MEM(uint8_t, 0x4cf1c1 + (uint32_t)i * 0x44) == 4) {
                int16_t x = (int16_t)((int16_t)i * 0x16);
                CURSOR((int16_t)(x + 4), 2, 1);
                SHOW(0x457860, 1);
                CURSOR((int16_t)(x + 0xb), 2, 1);
                NUMBER(0x4578f0, MEM(uint32_t, 0x4cf1d0 + (uint32_t)i * 0x44), 0x45fbac);
            }
            i++;
        } while (i < 2);
    }
}

/* 0x40f650 Hud_ScoreRowClear(slot): clear the cells of the score row and print its blank string (0x45fbb0). */
void __cdecl re_Hud_ScoreRowClear(int8_t *slot)
{
    if (slot == NULL) {
        CURSOR(10, 0xf, 1);
        CLEAR();
        C4(0x436720, 0x1f, 0xf, 0x45fbb0, 1);
        return;
    }
    CURSOR((int16_t)(*slot * 0x16 - 0x15), 0x15, 1);
    CLEAR();
    C4(0x436720, (int16_t)(*slot * 0x16 - 0xc), 0x17, 0x45fbb0, 1);
}

/* 0x40f6c0 Hud_StageNumber(): current stage's number (+0xd, -1 = none) as an icon plus a digit. */
void __cdecl re_Hud_StageNumber(void)
{
    int8_t n = (int8_t)STAGE_CUR[0xd];
    if (n == -1) {
        CURSOR(0x11, 0x1a, 1);
        SHOW(0x4578b8, 2);
        return;
    }
    CURSOR(0x11, 0x1a, 1);
    SHOW(0x4578b8, 1 < (int8_t)STAGE_CUR[0xd]);
    CURSOR(0x19, 0x1a, 1);
    NUMBER(0x457920, (int)(int8_t)STAGE_CUR[0xd], 0x45fba0);
}

/* 0x40f770 Hud_ButtonFlash(b): +0x2d phase counter (1.. = running), +0x28 base frame; shows frames base+14 / +7 / +0 (left) or
 * +35 / +28 / +21 (right) at phases 2, 4 and >4 (then clears the counter). */
void __cdecl re_Hud_ButtonFlash(uint8_t *b)
{
    if (S8(b, 0x2d) > 0) {
        int8_t ph = (int8_t)(S8(b, 0x2d) + 1);
        b[0x2d] = (uint8_t)ph;
        if (ph == 2) {
            if (b[0] == 1) { CURSOR(1, 0x14, 1); SHOW(0x4576a0, S16(b, 0x28) + 0xe); }
            else           { CURSOR(0x26, 0x14, 1); SHOW(0x4576a0, S16(b, 0x28) + 0x23); }
        }
        if (S8(b, 0x2d) == 4) {
            if (b[0] == 1) { CURSOR(1, 0x14, 1); SHOW(0x4576a0, S16(b, 0x28) + 7); }
            else           { CURSOR(0x26, 0x14, 1); SHOW(0x4576a0, S16(b, 0x28) + 0x1c); }
            return;
        }
        if (S8(b, 0x2d) > 4) {
            if (b[0] == 1) {
                CURSOR(1, 0x14, 1);
                SHOW(0x4576a0, (int)S16(b, 0x28));
                b[0x2d] = 0;
                return;
            }
            CURSOR(0x26, 0x14, 1);
            SHOW(0x4576a0, S16(b, 0x28) + 0x15);
            b[0x2d] = 0;
        }
    }
}

/* 0x40f970 Hud_AmmoBarDraw(b): draws the 14-cell ammo bar (b+0x28 = value 0..15, b+0x2d = redraw flag) after queueing the bar's
 * background rectangle (x0 15 / 582, y 320, x1 = x0 + 42, y1 440). */
void __cdecl re_Hud_AmmoBarDraw(uint8_t *b)
{
    float r[4];
    r[0] = 15.0f;
    if (b[0] != 1) r[0] = 582.0f;
    r[2] = (float)((long double)r[0] + (long double)KF(0x44d260));
    r[1] = 320.0f;
    r[3] = 440.0f;
    C3(0x445ab0, r, 0x44f3c8, 0);
    if (b[0x2d] != 0) {
        int16_t v = S16(b, 0x28);
        uint8_t side = (uint8_t)(b[0] - 1);
        uint16_t half = (uint16_t)(v / 2);
        uint16_t odd = (uint16_t)(v % 2);
        uint16_t i = 0;
        b[0x2d] = 0;
        if (half != 0) {
            do {
                uint16_t y = (uint16_t)(i + 0x14);
                i++;
                CURSOR((uint16_t)(side * 0x27 + 1), y, 1);
                SHOW(0x457750, side * 5 + 2);
            } while (i < half);
        }
        if (odd != 0) {
            if (S16(b, 0x28) == 0xf) {
                CURSOR((uint16_t)(side * 0x27 + 1), (uint16_t)(i + 0x14), 1);
                SHOW(0x457750, side * 5 + 4);
                return;
            }
            CURSOR((uint16_t)(side * 0x27 + 1), (uint16_t)(i + 0x14), 1);
            i++;
            SHOW(0x457750, side * 5 + 1);
        }
        if (i < 7) {
            do {
                uint16_t y = (uint16_t)(i + 0x14);
                i++;
                CURSOR((uint16_t)(side * 0x27 + 1), y, 1);
                SHOW(0x457750, side * 5);
            } while (i < 7);
        }
        if (S16(b, 0x28) == 0xf) {
            CURSOR((uint16_t)(side * 0x27 + 1), (uint16_t)(i + 0x14), 1);
            SHOW(0x457750, side * 5 + 4);
            return;
        }
        CURSOR((uint16_t)(side * 0x27 + 1), (uint16_t)(i + 0x14), 1);
        SHOW(0x457750, side * 5 + 3);
    }
}

/* shared body of 0x40ff40 / 0x410070: a 6-icon row filled up to b+0x28 icons (table `tbl`), the rest cleared. */
static void bar_row(uint8_t *b, uint32_t tbl)
{
    if (b[0x2d] == 0) return;
    b[0x2d] = 0;
    if (b[0] == 1) {
        uint16_t i = 0;
        if (S16(b, 0x28) > 0) {
            int16_t x = 1;
            uint16_t n;
            do {
                n = (uint16_t)(i + 1);
                i = n;
                CURSOR(x, 0x15, 1);
                x = (int16_t)(x + 2);
                SHOW(tbl, 0);
            } while ((int)n < (int)S16(b, 0x28));
        }
        if (i < 6) {
            uint32_t x = (uint32_t)i * 2 + 1;
            int16_t cnt = (int16_t)(6 - i);
            do {
                CURSOR(x, 0x15, 1);
                x = (uint16_t)(x + 2);
                CLEAR();
                cnt = (int16_t)(cnt - 1);
            } while (cnt != 0);
        }
    } else {
        uint16_t i = 0;
        if (S16(b, 0x28) > 0) {
            int16_t x = 0x29;
            do {
                i++;
                CURSOR(x, 0x15, 1);
                x = (int16_t)(x - 2);
                SHOW(tbl, 0);
            } while ((int)i < (int)S16(b, 0x28));
        }
        if (i < 6) {
            int16_t x = (int16_t)(i * -2 + 0x29);
            int16_t cnt = (int16_t)(6 - i);
            do {
                CURSOR(x, 0x15, 1);
                x = (int16_t)(x - 2);
                CLEAR();
                cnt = (int16_t)(cnt - 1);
            } while (cnt != 0);
        }
    }
}

/* 0x40ff40 / 0x410070 Hud_BarRowA / Hud_BarRowB: 6-icon rows with sprite tables 0x4577ec / 0x4577e8. */
void __cdecl re_Hud_BarRowA(uint8_t *b) { bar_row(b, 0x4577ec); }
void __cdecl re_Hud_BarRowB(uint8_t *b) { bar_row(b, 0x4577e8); }

/* 0x410280 Hud_PlayerMarker(p, blink): the "player here" marker; hides it (0x410230) unless blinking; flashes on the 30-tick cycle. */
void __cdecl re_Hud_PlayerMarker(uint8_t *p, int8_t blink)
{
    int16_t st;
    if (!((MEM(int16_t, 0x4dcdb2) < 1 || MEM(int16_t, 0x4dcdb2) == 0x96) && MEM(uint8_t, 0x4cf90f) != 1)) return;
    st = S16(STAGE_CUR, 0x18);
    if ((st == 0 && G_STAGE_TIMER == 0xaf0) || (st == 1 && G_STAGE_TIMER == 0x575) || (st == 2 && G_STAGE_TIMER == 0xf96)) {
        C1(0x410230, p[0]);
        return;
    }
    if (blink == 0) {
        C1(0x410230, p[0]);
    } else {
        if (p[0x2a] % 0x1e < 2) {
            C1(0x410230, p[0]);
            return;
        }
        {
            int8_t pl = (int8_t)p[0];
            MEM(uint8_t, 0x806ae3 + (int32_t)pl) = 1;
            CURSOR((int16_t)(*(int8_t *)p * 0x16 - 0x15), 9, 1);
            SHOW(0x457848, (MEM(int32_t, 0x4cf168) % 9) / 3);
            if (p[1] == 0x25 && p[0x2a] > 0x3c) {
                CURSOR((int16_t)(*(int8_t *)p * 0x16 - 0x15), 0xd, 1);
                SHOW(0x457858, 1);
            }
            if (p[0x2a] > 0xf0) p[0x2a] = (uint8_t)(p[0x2a] + 0x4c);
        }
    }
}

/* 0x4103d0 Hud_WeaponIconDraw(p): weapon icon of the player in the sprite cache (layer 2); p+0x31 weapon mask 1 / 4 / 8 / 0x40. */
void __cdecl re_Hud_WeaponIconDraw(uint8_t *p)
{
    int16_t x;
    int idx;
    if (MEM(uint16_t, 0x4cf1b4) == 6) return;
    CALL(void, __cdecl, 0x437bc0, (int16_t, int16_t, int16_t))(0, 0, 0);
    C1(0x410230, p[0]);
    if (MEM(uint8_t, 0x52b458 + 3 + (int16_t)(int8_t)p[0]) == 2) x = (int16_t)((int8_t)p[0] * 0x14 - 0xf);
    else x = 0xf;
    CURSOR(x, 7, 2);
    switch ((int8_t)p[0x31]) {
    case 1:    idx = 0; break;
    case 4:    idx = 2; break;
    case 8:    idx = 1; break;
    case 0x40: idx = 3; break;
    default:   return;
    }
    SHOW(0x457838, idx);
}

/* 0x4104e0 Hud_WeaponIconClear(p): clear that cell, redraw the marker (unless the cabinet flag is 1), queue / reset the light. */
void __cdecl re_Hud_WeaponIconClear(uint8_t *p)
{
    int16_t x;
    if (MEM(uint16_t, 0x4cf1b4) == 6) return;
    if (MEM(uint8_t, 0x52b458 + 3 + (int16_t)(int8_t)p[0]) == 2) x = (int16_t)((int8_t)p[0] * 0x14 - 0xf);
    else x = 0xf;
    CURSOR(x, 7, 2);
    CLEAR();
    if (*(uint8_t *)(MEM(uintptr_t, 0x786aa0) + 6) != 1)
        C2(0x410280, U32(p, 0xc), 1);
    if (p[5] == 0) {
        CALL(void, __cdecl, 0x437bc0, (int16_t, int16_t, int16_t))(0, 0, 0);
        return;
    }
    C1(0x446300, 0x4103c0);
}

/* 0x4108b0 Osc_Step(p): three-axis damped oscillator: angles from p[12..14] * p[17] (via Math_MulFtol), position p[6..8] = p[16] *
 * (cos * p[0..2] + p[3..5] / p[12..14] * sin), velocity p[9..11] = new - old, p[16] *= p[15], p[17] += 1.  The new positions stay
 * unrounded (long double) for the velocity difference, like the original x87 sequence. */
void __cdecl re_Osc_Step(float *p)
{
    int16_t a0 = (int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(fbits((float)((long double)p[12] * (long double)p[17])), 0x4622f983);
    int16_t a1 = (int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(fbits((float)((long double)p[17] * (long double)p[13])), 0x4622f983);
    int16_t a2 = (int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(fbits((float)((long double)p[14] * (long double)p[17])), 0x4622f983);
    float t0 = (float)(((long double)p[3] / (long double)p[12]) * Math_SinLut(a0));
    float F1 = (float)(Math_CosLut(a0) * (long double)p[0] + (long double)t0);
    float t1 = (float)(((long double)p[4] / (long double)p[13]) * Math_SinLut(a1));
    float F2 = (float)(Math_CosLut(a1) * (long double)p[1] + (long double)t1);
    float t2 = (float)(((long double)p[5] / (long double)p[14]) * Math_SinLut(a2));
    long double c2 = Math_CosLut(a2);
    long double f1 = (long double)p[16] * (long double)F1;
    long double f2 = (long double)p[16] * (long double)F2;
    long double f3 = (c2 * (long double)p[2] + (long double)t2) * (long double)p[16];
    float old6 = p[6], old7 = p[7], old8 = p[8];
    p[9] = (float)(f1 - (long double)old6);
    p[6] = (float)f1;
    p[11] = (float)(f3 - (long double)old8);
    p[10] = (float)(f2 - (long double)old7);
    p[16] = (float)((long double)p[15] * (long double)p[16]);
    p[7] = (float)f2;
    p[17] = (float)((long double)p[17] + (long double)KF(0x44d280));
    p[8] = (float)f3;
}

/* 0x410ce0 Input_DecPort(dev): clear this device's menu-nav record at 0x52b484 + 4 * id (id stored in byte 0), then dispatch on the
 * device kind (+1): 2 pad, 0x16 / 0x25 other pads, 0xe3 mouse. */
void __cdecl re_Input_DecPort(uint8_t *dev)
{
    int8_t id = (int8_t)dev[0];
    uint8_t *rec = (uint8_t *)(uintptr_t)(0x52b484 + id * 4);
    rec[0] = (uint8_t)id;
    rec[1] = 0;
    rec[2] = 0;
    rec[3] = 0;
    switch (dev[1]) {
    case 0x02: C2(0x410b00, dev, rec); break;
    case 0x16: C2(0x410bf0, dev, rec); break;
    case 0x25: C2(0x410cb0, dev, rec); break;
    case 0xe3: C2(0x410b60, dev, rec); break;
    default: break;
    }
}

/* 0x411250 Pause_Check(p): when p+3 == 1 pause the music, play the pause sound and run the pause menu for the active mode. */
void __cdecl re_Pause_Check(uint8_t *p)
{
    if (p[3] == 1) {
        C0(0x412710);
        SND(0xa01129ff);
        if (MEM(uint8_t, 0x52b482) == 0) {
            C1(0x4112b0, p);
            return;
        }
        if (MEM(uint8_t, 0x52b482) == 1 && (p[0] == 1 || MEM(uint32_t, 0x489d8c) != 0))
            C1(0x411310, p);
    }
}

/* ---- stage-object states (boss-1 stage props); o = stage object, sub-struct at o + 0x730 ---- */

/* 0x411460 StageObj_State411460(o): waits for the asset (phase 0), spawns the hit marker, picks the model table by stage, then draws. */
void __cdecl re_StageObj_State411460(uint8_t *o)
{
    if (o[8] == 0) {
        if (CALL(uint8_t, __cdecl, 0x41b770, (void *))(o) != 0) {
            if (o[10] != 0) {
                float y = (float)((long double)F32(o, 0x90) - (long double)KF(0x44d2e8));
                C4(0x412060, o[10], U32(o, 0x8c), fbits(y), U32(o, 0x94));
                o[10] = 0;
            }
            U32(o, 0x3c) = 0x656fb0;
            if (S16(STAGE_CUR, 0x18) != 7) U32(o, 0x3c) = 0x656d30;
            SND(0xa01910ff);
            o[8] = (uint8_t)(o[8] + 1);
        }
        S16(o, 0x27a) = (int16_t)(S16(o, 0x27a) + 0x1000);
    } else if (o[8] != 3) {
        C2(0x41b2b0, o, o + 0x730);
        C1(0x41aec0, o);
        return;
    }
    C1(0x41aec0, o);
}

/* shared draw tail of 0x411750 / 0x411c00 */
static void stageobj_draw_tail(uint8_t *o)
{
    if (!(U32(o, 0) & 0x40)) {
        uint32_t hi = U32(o, 0x18);
        if (U32(o, 0x18) & 1) {
            hi = U32(o, 0x3c);
            R3d_DrawObject((const void *)(uintptr_t)U32(o, 0x3c));
        }
        C3(0x41bab0, o, 1, (hi & 0xffffff00u) | (uint8_t)(o[6] - 1));
    }
    MAT_POP();
}

/* 0x411750 StageObj_State411750(o): variant 0 / 2 attach a child at an offset, phase 0 fires the sound / spark once triggered,
 * flag 0x40 (hidden) follows the parent's, then draws with the rotations stored at +0x278..+0x27c. */
void __cdecl re_StageObj_State411750(uint8_t *o)
{
    int8_t var = (int8_t)o[7];
    if (var == 0) {
        CALL(void, __cdecl, 0x41b3b0, (uint32_t, void *, uint32_t, uint32_t, uint32_t))(U32(o, 0x34), o, 0x3f333333, 0xbe99999a, 0x3fc00000);
    } else if (var == 2) {
        CALL(void, __cdecl, 0x41b3b0, (uint32_t, void *, uint32_t, uint32_t, uint32_t))(U32(o, 0x34), o, 0xbf800000, 0xbe99999a, 0xbf666666);
    }
    if (o[8] == 0) {
        uint8_t a = CALL(uint8_t, __cdecl, 0x41b590, (void *))(o);
        uint8_t b = CALL(uint8_t, __cdecl, 0x41b770, (void *))(o);
        if ((uint8_t)(a | b) != 0) {
            C3(0x446890, U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
            C3(0x4466d0, U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
            o[8] = (uint8_t)(o[8] + 1);
        }
    } else if (o[8] == 3) {
        U32(o, 0) &= 0xffffff7fu;
    }
    C2(0x41b2b0, o, o + 0x730);
    if (U32(U32(o, 0x34), 0) & 0x40) U32(o, 0) |= 0x40;
    else U32(o, 0) &= 0xffffffbfu;
    MAT_PUSH();
    MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MAT_ROTZ(S16(o, 0x27c));
    MAT_ROTY(S16(o, 0x27a));
    MAT_ROTX(S16(o, 0x278));
    C1(0x4417c0, o + 0x370);
    stageobj_draw_tail(o);
}

/* 0x411960 StageObj_State411960(o): phase 0 applies a random upward force to the body when the stage timer reaches the variant's
 * trigger tick, 1 plays the sound, 2 blinks the visible bit for 90 ticks, 3 clears the active flag; then body update / facing / draw. */
void __cdecl re_StageObj_State411960(uint8_t *o)
{
    uint8_t *sub = o + 0x730;
    switch (o[8]) {
    case 0: {
        int8_t var = (int8_t)o[7];
        uint16_t trig = 0;
        int hit = 0;
        if (var == 0) { trig = 0x1568; hit = 1; }
        else if (var == 1) { trig = 0x1621; hit = 1; }
        else if (var == 2) { trig = 0x163a; hit = 1; }
        if (hit && G_STAGE_TIMER == trig) {
            uint32_t v[3];
            uint32_t r;
            v[0] = 0x3f19999a; v[1] = 0; v[2] = 0xbe99999a;
            r = (uint32_t)(int32_t)(int64_t)((long double)MEM(float, 0x4ea200) * (long double)KF(0x44d2e4));
            C3(0x4041b0, sub, v, sub + (r & 7) * 12 + 0x84);
            o[8] = (uint8_t)(o[8] + 1);
        }
        break;
    }
    case 1:
        SND(0xa0190fff);
        o[9] = 0;
        o[8] = (uint8_t)(o[8] + 1);
        break;
    case 2: {
        uint8_t t = o[9];
        if (t > 0x3c) U32(o, 0x18) = t & 1;
        o[9] = (uint8_t)(t + 1);
        if (t > 0x5a) o[8] = (uint8_t)(o[8] + 1);
        break;
    }
    case 3:
        U32(o, 0) &= 0xffffff7fu;
        break;
    default: break;
    }
    C2(0x404640, o, sub);
    C1(0x41b030, o);
    C2(0x41bc40, o, sub);
}

/* 0x411b40 StageObj_State411b40(o): waits for the variant's tick, plays the sound, then drifts the position for 6 ticks; triggers
 * the event when the asset test passes; draws. */
void __cdecl re_StageObj_State411b40(uint8_t *o)
{
    uint8_t st = o[8];
    if (st == 0) {
        if (S8(o, 7) == 0) {
            if (G_STAGE_TIMER == 0x1675) o[8] = 1;
        } else if (S8(o, 7) == 1 && G_STAGE_TIMER == 0x1805) {
            o[8] = 1;
        }
    } else if (st == 1) {
        SND(0xa01901ff);
        o[8] = (uint8_t)(o[8] + 1);
    } else if (st == 2) {
        uint8_t t = o[9];
        o[9] = (uint8_t)(t + 1);
        if (t > 5) o[8] = 3;
        {
            float x = (float)((long double)F32(o, 0x8c) - (long double)KF(0x44d318));
            float z = (float)((long double)F32(o, 0x98) - (long double)KF(0x44d31c));
            F32(o, 0x8c) = x;
            F32(o, 0x98) = z;
        }
    }
    if (CALL(uint8_t, __cdecl, 0x41b770, (void *))(o) != 0) C0(0x41bfa0);
    C1(0x41aec0, o);
}

/* 0x411c00 StageObj_State411c00(o): rises after tick 0x1a76, spins parts, hidden outside ticks 0x1a5e..0x1ada; draws. */
void __cdecl re_StageObj_State411c00(uint8_t *o)
{
    if (G_STAGE_TIMER > 0x1a76)
        F32(o, 0x90) = (float)((long double)F32(o, 0x90) + (long double)KF(0x44d2f0));
    S16(o, 0x27e) = (int16_t)(S16(o, 0x27e) + 0x1000);
    S16(o, 0x284) = (int16_t)(S16(o, 0x284) - 0x1000);
    if (G_STAGE_TIMER < 0x1a5e || G_STAGE_TIMER > 0x1ada) U32(o, 0) |= 0x40;
    else U32(o, 0) &= 0xffffffbfu;
    MAT_PUSH();
    MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    C1(0x4417c0, o + 0x370);
    stageobj_draw_tail(o);
}

/* 0x411d00 StageObj_State411d00(o): slides z by +-5 at tick 0x1a77 (variant 0 / 1), then +-0.1 per tick until 0x1ade; visible only in
 * the timer windows 0x189c..0x18bd, 0x197d..0x1982, 0x1a77..0x1ade; draws the model only. */
void __cdecl re_StageObj_State411d00(uint8_t *o)
{
    uint8_t st = o[8];
    if (st == 0) {
        if (G_STAGE_TIMER == 0x1a77) {
            if (S8(o, 7) == 0) {
                F32(o, 0x94) = (float)((long double)F32(o, 0x94) + (long double)KF(0x44d320));
                o[8] = (uint8_t)(st + 1);
            } else if (S8(o, 7) == 1) {
                F32(o, 0x94) = (float)((long double)F32(o, 0x94) - (long double)KF(0x44d320));
                o[8] = (uint8_t)(st + 1);
            } else {
                o[8] = (uint8_t)(st + 1);
            }
        }
    } else if (st == 1) {
        if (G_STAGE_TIMER == 0x1ade) o[8] = (uint8_t)(st + 1);
        if (S8(o, 7) == 0)
            F32(o, 0x94) = (float)((long double)F32(o, 0x94) + (long double)KF(0x44d2f8));
        else if (S8(o, 7) == 1)
            F32(o, 0x94) = (float)((long double)F32(o, 0x94) - (long double)KF(0x44d2f8));
    }
    {
        uint16_t t = G_STAGE_TIMER;
        if ((t >= 0x189c && t <= 0x18bd) || (t >= 0x197d && t <= 0x1982) || (t >= 0x1a77 && t <= 0x1ade)) U32(o, 0) &= 0xffffffbfu;
        else U32(o, 0) |= 0x40;
    }
    if (G_STAGE_TIMER == 0x1ada && o[7] == 0) U32(o, 0) &= 0xffffff7fu;
    MAT_PUSH();
    MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    C1(0x4417c0, o + 0x370);
    if (!(U32(o, 0) & 0x40)) R3d_DrawObject((const void *)(uintptr_t)U32(o, 0x3c));
    MAT_POP();
}
