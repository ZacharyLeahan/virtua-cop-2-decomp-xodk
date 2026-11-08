/* Lane UNV batch unv-b2: 25 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x40ef60, 0x40f430, 0x410bf0, 0x410cb0: port/menu helpers (device cursor hide, port menu rows, stick/pad -> menu step).
 *  - 0x413000..0x414080: a spinning 8-frame effect object (spawn + run), two HUD gauge/number draws.
 *  - 0x415350, 0x416530: actor script step on idle, enemy "launch debris" death state.
 *  - 0x4188a0: high-score table insert for one port (shifts entries 8..slot down, copies score + initials).
 *  - 0x418dc0..0x419070, 0x41a8f0: stage object track-follow / fall state (0x4dd160 StageObj records, 0x858 bytes).
 *  - 0x41d3f0..0x41d510: StageObj track-script commands (ctx+0xc is the command-stream cursor, 0x10/0x20 bytes per command).
 *  - 0x41d870, 0x41d990: draw an object with its parts / break-apart state machine of a destructible object.
 *
 * Float code keeps the x87 grouping of the disassembly: long double temporaries, rounded to float where the original
 * stores.  Float constants are read as the exact bit patterns of the .rdata words (bitsf).  __ftol is the 64-bit fistp
 * truncation, written as (int64_t) casts.  Not skipped: all 25 are real entries (16-aligned). */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include "sys.h"

#define P8(p, o)   MEM(uint8_t,  (uintptr_t)(p) + (o))
#define PS8(p, o)  MEM(int8_t,   (uintptr_t)(p) + (o))
#define P16(p, o)  MEM(uint16_t, (uintptr_t)(p) + (o))
#define PS16(p, o) MEM(int16_t,  (uintptr_t)(p) + (o))
#define P32(p, o)  MEM(uint32_t, (uintptr_t)(p) + (o))
#define PF(p, o)   MEM(float,    (uintptr_t)(p) + (o))

#define SND(code)  CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                    /* Snd_PlayCode */
#define SPR_SETCURSOR(x, y, l) CALL(void, __cdecl, 0x429900, (uint32_t, uint32_t, uint32_t))((x), (y), (l)) /* SprCache_SetCursor */
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((a), (b), (c))
#define MAT_SCALE(a, b, c)     CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))((a), (b), (c))
#define MAT_PUSH()  CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()   CALL(int, __cdecl, 0x441a70, (void))()
#define DRAW_OBJECT(o) CALL(void, __cdecl, 0x4421c0, (uint32_t))((uint32_t)(uintptr_t)(o)) /* R3d_DrawObject */

static inline float bitsf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* ---------------------------------------------------------------- port / menu helpers */

/* 0x40ef60: InputPort-like record p: if p[1] == 2 and the device record at p+0xc has all of flags 0x70 set (word at +0xc),
 * hide its cursor when flag 8 is set (0x40ebc0) and return 1; else 0. */
uint32_t __cdecl re_Port_CheckDeviceCursor(uint8_t *p)
{
    uint32_t r = 0;
    if (P8(p, 1) == 2) {
        uint8_t *dev = (uint8_t *)(uintptr_t)P32(p, 0xc);
        uint16_t f = P16(dev, 0xc);
        if (((uint8_t)f & 0x70) == 0x70) {
            if (f & 8)
                CALL(void, __cdecl, 0x40ebc0, (void *))(dev);
            r = 1;
        }
    }
    return r;
}

/* 0x40f430: port menu: blank the player's HUD column, print 4 rows of the 2-char string 0x45fba4 at row (p[0]+0x7c1)*0x21
 * (16-bit math, zero-extended), then park the sprite cursor on slot p[0]*0x16-0x15 and show sprite table 0x457898 entry 1.
 * (SprCache_SetCursor's x/y are the zero-extended 16-bit results the original pushes.) */
void __cdecl re_Hud_DrawPortMenuRows(int8_t *p)
{
    uint32_t i = 0;
    CALL(void, __cdecl, 0x410660, (void *))(p);                /* Hud_ClearPlayerText */
    do {
        uint32_t row = i + 3;
        i++;
        CALL(void, __cdecl, 0x436720, (uint32_t, uint32_t, uint32_t, uint32_t))   /* Hud_PrintChars */
            ((uint16_t)((uint16_t)((int16_t)p[0] + 0x7c1) * 0x21), row, 0x45fba4, 2);
    } while (i < 4);
    SPR_SETCURSOR((uint16_t)((int16_t)p[0] * 0x16 - 0x15), 0x15, 1);
    CALL(void, __cdecl, 0x429a20, (uint32_t, uint32_t))(0x457898, 1);          /* SprCache_Show */
}

/* 0x410bf0: stick (in = port record: +0x22 / +0x20 signed axis shorts, +0xe button word) -> menu step out[1], out[2] (signed
 * bytes) and out[3] (+1 for buttons 0xc00, -1 for 0x200).  Two accumulators 0x45fc00 / 0x45fc04 (int16) gather the axes;
 * every 0x180 counts as one step (truncating 16-bit idiv); they reset when the axis returns to 0 or leaves +-383. */
void __cdecl re_Input_StickToCursorDelta(uint8_t *in, uint8_t *out)
{
    if (MEM(int16_t, 0x45fc00) <= -0x180 || MEM(int16_t, 0x45fc00) >= 0x180)
        MEM(int16_t, 0x45fc00) = 0;
    if (MEM(int16_t, 0x45fc04) <= -0x180 || MEM(int16_t, 0x45fc04) >= 0x180)
        MEM(int16_t, 0x45fc04) = 0;
    int16_t ax = PS16(in, 0x22);
    MEM(int16_t, 0x45fc00) = (int16_t)(MEM(int16_t, 0x45fc00) + ax);
    int16_t cx = PS16(in, 0x20);
    int16_t q0 = (int16_t)(MEM(int16_t, 0x45fc00) / 0x180);
    MEM(int16_t, 0x45fc04) = (int16_t)(MEM(int16_t, 0x45fc04) + cx);
    P8(out, 1) = (uint8_t)q0;
    P8(out, 2) = (uint8_t)(int16_t)(MEM(int16_t, 0x45fc04) / 0x180);
    if (PS16(in, 0x22) == 0)
        MEM(int16_t, 0x45fc00) = 0;
    if (PS16(in, 0x20) == 0)
        MEM(int16_t, 0x45fc04) = 0;
    if (P16(in, 0xe) & 0xc00) {
        P8(out, 3) = 1;
        return;
    }
    if (P16(in, 0xe) & 0x200)
        P8(out, 3) = 0xff;
}

/* 0x410cb0: pad (in = port record: +0x2c button, +0xf bits 4/8) -> menu step: out[1] = -1 (button), +1 (bit 4); out[3] = +1 (bit 8). */
void __cdecl re_Input_PadToMenuMove(uint8_t *in, uint8_t *out)
{
    if (P8(in, 0x2c) != 0)
        P8(out, 1) = 0xff;
    if (P8(in, 0xf) & 4)
        P8(out, 1) = 1;
    if (P8(in, 0xf) & 8)
        P8(out, 3) = 1;
}

/* ---------------------------------------------------------------- spinning effect object + HUD draws */

/* 0x413000: spawn a 0x3c-byte event task running 0x413060: pos = (a,b,c) raw dwords, scale 0.5^3, mode 3, phase 1, 0x96 ticks,
 * frame 0.  data record at task+4: +0 u16 (3), +2 u16 (1), +4..+0xc pos, +0x10..+0x18 scale, +0x34 u16 life, +0x38 u32 frame. */
void __cdecl re_FxSpinObj_Spawn(uint32_t a, uint32_t b, uint32_t c)
{
    uint8_t *t = Event_Alloc(0x3c);
    if (t != 0) {
        uint8_t *d = (uint8_t *)(uintptr_t)P32(t, 4);
        P32(t, 8) = 0x413060;                          /* FxSpinObj_Run */
        P8(t, 1) = 1;
        P16(d, 0) = 3;
        P32(d, 4) = a;
        P32(d, 8) = b;
        P32(d, 0xc) = c;
        P32(d, 0x10) = 0x3f000000;
        P32(d, 0x14) = 0x3f000000;
        P32(d, 0x18) = 0x3f000000;
        P16(d, 2) = 1;
        P16(d, 0x34) = 0x96;
        P32(d, 0x38) = 0;
    }
}

/* 0x413060: task fn of FxSpinObj_Spawn: (unless the game is paused, 0x4dcdae == 1) count the life down (phase 1 -> 3 when it
 * hit 0, the counter wraps), phase 3 kills the task (task[0] = 2); draws model table 0x46c4d8[frame] translated to pos, scaled,
 * and advances the frame mod 8. */
void __cdecl re_FxSpinObj_Run(uint8_t *t)
{
    uint8_t *d = (uint8_t *)(uintptr_t)P32(t, 4);
    if (MEM(uint8_t, 0x4dcdae) != 1) {
        uint32_t ph = P16(d, 2);
        if (ph == 1) {
            if (P16(d, 0x34) == 0)
                P16(d, 2) = 3;
            P16(d, 0x34)--;
        } else if (ph == 3) {
            P16(d, 0) = 0;
            P8(t, 0) = 2;
        }
    }
    MAT_PUSH();
    MAT_TRANSLATE(P32(d, 4), P32(d, 8), P32(d, 0xc));
    MAT_PUSH();
    CALL(void, __cdecl, 0x40e9e0, (void))();               /* Matrix_SetDiagDefault */
    MAT_SCALE(P32(d, 0x10), P32(d, 0x14), P32(d, 0x18));
    uint8_t fr = P8(d, 0x38);
    DRAW_OBJECT(MEM(uint32_t, 0x46c4d8 + (uint32_t)fr * 4));
    if (MEM(uint8_t, 0x4dcdae) != 1)
        P32(d, 0x38) = (uint8_t)((fr + 1) & 7);
    MAT_POP();
    MAT_POP();
}

/* 0x413fa0: HUD gauge of a port record p (p[7] == 1 active, p[0] port, signed byte p[0x2a] = fill): n = ftol(fill * 2) (0 when
 * < 2); rect {x, 62, x2, 78} with x = p[0]*480-452 drawn twice via Gfx_DrawRectPoly: the filled part (width n, image 0x46cbc8)
 * only when n != 0, then the frame (x + n, to x + 100, image 0x44f3c8). */
void __cdecl re_Hud_DrawBarGauge(int8_t *p)
{
    if ((uint8_t)p[7] != 1)
        return;
    int32_t n = (int32_t)(int64_t)((long double)(int32_t)p[0x2a] * MEM(float, 0x44d384));   /* __ftol */
    if (n < 2)
        n = 0;
    float r[4];
    r[1] = bitsf(0x42780000);                            /* 62.0 */
    r[3] = bitsf(0x429c0000);                            /* 78.0 */
    r[0] = (float)((int32_t)p[0] * 0x1e0 - 0x1c4);
    if (n != 0) {
        r[2] = (float)((long double)n + r[0]);
        Gfx_DrawRectPoly(r, (const uint16_t *)0x46cbc8, 0);
    }
    r[0] = (float)((long double)n + r[0]);
    r[2] = (float)((long double)(float)((int32_t)p[0] * 0x1e0 - 0x1c4) + MEM(float, 0x44d390));  /* + 100.0 */
    Gfx_DrawRectPoly(r, (const uint16_t *)0x44f3c8, 0);
}

/* 0x414080: HUD number of a port record p (p[7] == 1): cursor at (p[0]*0x21-0x20, 2, 1), then prints the BCD value p+0x10
 * with sprite table 0x457920 and format 0x46cbf0 (SprCache_PrintNumber). */
void __cdecl re_Hud_DrawPortNumber(int8_t *p)
{
    if ((uint8_t)p[7] == 1) {
        SPR_SETCURSOR((uint16_t)((int16_t)p[0] * 0x21 - 0x20), 2, 1);
        CALL(void, __cdecl, 0x429c30, (uint32_t, uint32_t, uint32_t))(0x457920, P32(p, 0x10), 0x46cbf0);
    }
}

/* ---------------------------------------------------------------- actor / enemy */

/* 0x415350: an actor whose current script word (+0x3c) is 0 takes its next script step (Actor_NextScriptStep 0x415da0). */
void __cdecl re_Actor_StepIfScriptDone(uint8_t *a)
{
    if (P32(a, 0x3c) == 0)
        CALL(void, __cdecl, 0x415da0, (void *))(a);
}

/* 0x416530: enemy e enters the debris-fall state 0x1c: velocity-ish block +0x18.. copied from +0x70.. / +0x64 / +0x6c, constants
 * (-0.0136.. at +0x34, 0.16 at +0x28), timer +0x4a = 0x51, launches debris (0x41a260), clears 0x550 / 0xb / 0x4e7, remembers the old
 * state in +9, sets flag 0x10, state 0x1c, +0x4cd = 3, +0x500 = 0xff and selects the state fn (0x415e30). */
void __cdecl re_Enemy_StartDebrisFall(uint8_t *e)
{
    P32(e, 0x18) = P32(e, 0x70);
    P32(e, 0x1c) = P32(e, 0x74);
    P32(e, 0x20) = P32(e, 0x78);
    P32(e, 0x24) = P32(e, 0x64);
    P32(e, 0x2c) = P32(e, 0x6c);
    P32(e, 0x34) = 0xbc67ecb4;
    P32(e, 0x28) = 0x3e23d70a;
    P16(e, 0x4a) = 0x51;
    CALL(void, __cdecl, 0x41a260, (void *))(e);            /* Enemy_LaunchDebris */
    P8(e, 0x550) = 0;
    P8(e, 0xb) = 0;
    P8(e, 0x4e7) = 0;
    P8(e, 9) = P8(e, 8);
    P32(e, 0xc) |= 0x10;
    P8(e, 8) = 0x1c;
    P8(e, 0x4cd) = 3;
    P8(e, 0x500) = 0xff;
    CALL(void, __cdecl, 0x415e30, (void *))(e);            /* Enemy_SetStateFn */
}

/* ---------------------------------------------------------------- high-score table */

/* 0x4188a0: insert port's result into the 10-entry high-score table (8-byte entries at *0x52b160): the slot is the signed byte
 * 0x52b15e[port]; entries 8..slot move down one place (entry i -> i+1, two dwords), then entry[slot] = { score = 0x4cf1d0 + port*0x44,
 * +7 = 0x4dcdb0[port] } and the 3 initials (+4..+6): the three letter indices 0x52b168[port*3..] pick a letter byte in the 12-byte
 * records at 0x470c98; when the 3 letters equal one of the 4 banned words (3 bytes each, 0x470e58) the initials are replaced by the
 * default 0x470e64.  (The first loop runs only while slot <= 8; with slot > 8 nothing is shifted.) */
void __cdecl re_Score_InsertEntry(uint8_t port)
{
    uint32_t p = port;
    int8_t slot = MEM(int8_t, 0x52b15e + p);
    int8_t i = 8;
    if (slot <= i) {
        do {
            uint8_t *e = (uint8_t *)(uintptr_t)(MEM(uint32_t, 0x52b160) + (int32_t)i * 8);
            uint32_t lo = P32(e, 0), hi = P32(e, 4);
            P32(e, 8) = lo;
            P32(e, 0xc) = hi;
            i--;
        } while (MEM(int8_t, 0x52b15e + p) <= i);
    }
    int8_t j = 0;
    P32(MEM(uint32_t, 0x52b160), (int32_t)MEM(int8_t, 0x52b15e + p) * 8) = MEM(uint32_t, 0x4cf1d0 + p * 0x44);
    P8(MEM(uint32_t, 0x52b160), (int32_t)MEM(int8_t, 0x52b15e + p) * 8 + 7) = MEM(uint8_t, 0x4dcdb0 + p);
    for (;;) {
        uint8_t same = 1;
        uint8_t k = 0;
        do {
            uint8_t letter = MEM(uint8_t, 0x470c98 + (uint32_t)MEM(uint8_t, 0x52b168 + p * 3 + k) * 12);
            if (letter != MEM(uint8_t, 0x470e58 + (int32_t)j * 3 + k))
                same = 0;
            k++;
        } while (k < 3);
        if (same == 1)
            break;
        j++;
        if (!(j < 4)) {
            uint32_t base = MEM(uint32_t, 0x52b160);
            P8(base, (int32_t)MEM(int8_t, 0x52b15e + p) * 8 + 4) = MEM(uint8_t, 0x470c98 + (uint32_t)MEM(uint8_t, 0x52b168 + p * 3 + 0) * 12);
            P8(base, (int32_t)MEM(int8_t, 0x52b15e + p) * 8 + 5) = MEM(uint8_t, 0x470c98 + (uint32_t)MEM(uint8_t, 0x52b168 + p * 3 + 1) * 12);
            P8(base, (int32_t)MEM(int8_t, 0x52b15e + p) * 8 + 6) = MEM(uint8_t, 0x470c98 + (uint32_t)MEM(uint8_t, 0x52b168 + p * 3 + 2) * 12);
            return;
        }
    }
    uint8_t k = 0;
    do {
        uint32_t base = MEM(uint32_t, 0x52b160);
        P8(base, (int32_t)MEM(int8_t, 0x52b15e + p) * 8 + 4 + k) = MEM(uint8_t, 0x470e64 + k);
        k++;
    } while (k < 3);
}

/* ---------------------------------------------------------------- stage objects: track follow / fall */

/* 0x418dc0: track-follow tick of a stage object (StageObj_StepAlongTrack 0x41d5a0). */
void __cdecl re_StageObj_StepTrackW(uint8_t *o)
{
    CALL(void, __cdecl, 0x41d5a0, (void *))(o);
}

/* 0x418dd0: start following track point with parameters (+0x735 = 0x1e, +0x736 = 0x141e), snap to it (0x41d560), tick fn = 0x418dc0. */
void __cdecl re_StageObj_StartTrackA(uint8_t *o)
{
    P8(o, 0x735) = 0x1e;
    P16(o, 0x736) = 0x141e;
    CALL(void, __cdecl, 0x41d560, (void *))(o);            /* StageObj_SnapToTrackPoint */
    P32(o, 0x38) = 0x418dc0;
    re_StageObj_StepTrackW(o);
}

/* 0x418e00: same as StartTrackA with +0x736 = 0x14b4. */
void __cdecl re_StageObj_StartTrackB(uint8_t *o)
{
    P8(o, 0x735) = 0x1e;
    P16(o, 0x736) = 0x14b4;
    CALL(void, __cdecl, 0x41d560, (void *))(o);
    P32(o, 0x38) = 0x418dc0;
    re_StageObj_StepTrackW(o);
}

/* 0x418e60: fall/slide state machine of a stage object (state byte +8 = 10..14, timer +9):
 * 10 waits until port 0x52b339's record byte (+0x5d0 stride, +0xbe8 .. = 9) is 9, then timer 0x1e; 11 on timer expiry applies a
 * Y rotation of the angle +0x27a and two Mat_TransformPoint(0,0,k, &vec) to velocity +0x17c / accel +0x26c (k = 0.74..., -0.0184..),
 * turn rate +0x36a = -16, timer 0x14; 12 sets turn rate 0x10 and plays 0xa01a05ff; 13 zeroes turn / velocity / accel; 14 resets
 * state to 0, runs Obj_Init430770 and Spring_SetState(o+0x730, o+0x748, {0.01, ?, 0.01}).
 * The y component of that last vector is never written (stale stack slot of the original); 0 is used here.
 * Common tail: vel += accel (x, z), pos(+0x8c, +0x94) += vel, turn += rate, angle +0x27a += turn, then the swing / facing / draw calls. */
void __cdecl re_StageObj_FallState(uint8_t *o)
{
    uint8_t st = P8(o, 8);
    switch (st) {
    case 10:
        if (MEM(uint8_t, 0x52bbe8 + (int32_t)MEM(int8_t, 0x52b339) * 0x5d0) == 9) {
            P8(o, 9) = 0x1e;
            P8(o, 8) = (uint8_t)(st + 1);
        }
        break;
    case 11: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t - 1);
        if (t == 0) {
            CALL(int, __cdecl, 0x441ac0, (void))();        /* Mat_PushUnit */
            CALL(void, __cdecl, 0x441c00, (uint32_t))(P16(o, 0x27a));   /* Mat_RotY */
            CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(0, 0, 0x3f3da12f, o + 0x17c);  /* Mat_TransformPoint */
            CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(0, 0, 0xbc97b426, o + 0x26c);
            MAT_POP();
            P8(o, 9) = 0x14;
            P16(o, 0x36a) = 0xfff0;
            P8(o, 8)++;
        }
        break;
    }
    case 12: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t - 1);
        if (t == 0) {
            P8(o, 9) = 0x14;
            P16(o, 0x36a) = 0x10;
            SND(0xa01a05ff);
            P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
        }
        break;
    }
    case 13: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t - 1);
        if (t == 0) {
            P16(o, 0x2f2) = 0;
            P32(o, 0x184) = 0;
            P16(o, 0x36a) = 0;
            P32(o, 0x17c) = 0;
            P32(o, 0x274) = 0;
            P32(o, 0x26c) = 0;
            P8(o, 8) = (uint8_t)(st + 1);
        }
        break;
    }
    case 14: {
        float v[3];
        P8(o, 8) = 0;
        CALL(void, __cdecl, 0x430770, (void *))(o);        /* Obj_Init430770 */
        v[0] = bitsf(0x3c23d70a);
        v[1] = 0.0f;                                        /* stale stack in the original */
        v[2] = bitsf(0x3c23d70a);
        CALL(void, __cdecl, 0x410870, (void *, void *, void *))(o + 0x730, o + 0x748, v);  /* Spring_SetState */
        break;
    }
    default:
        break;
    }
    float vx = (float)((long double)PF(o, 0x26c) + PF(o, 0x17c));
    float vz = (float)((long double)PF(o, 0x274) + PF(o, 0x184));
    PF(o, 0x17c) = vx;
    PF(o, 0x184) = vz;
    float px = (float)((long double)PF(o, 0x17c) + PF(o, 0x8c));
    float pz = (float)((long double)PF(o, 0x184) + PF(o, 0x94));
    PF(o, 0x8c) = px;
    PF(o, 0x94) = pz;
    int16_t turn = (int16_t)(PS16(o, 0x36a) + PS16(o, 0x2f2));
    PS16(o, 0x2f2) = turn;
    PS16(o, 0x27a) = (int16_t)(PS16(o, 0x27a) + turn);
    CALL(void, __cdecl, 0x41c6d0, (void *, uint32_t, uint32_t, uint32_t, uint32_t))(o, 3, 4, 5, 6);  /* StageObj_SwingQuad */
    CALL(void, __cdecl, 0x41b030, (void *))(o);            /* StageObj_UpdateFacingFlag */
    CALL(void, __cdecl, 0x41d6e0, (void *))(o);            /* StageObj_DrawAll */
}

/* 0x419070: start the fall state machine: state 10, tick fn 0x418e60, clear flag 4 of +0x18, run the first tick. */
void __cdecl re_StageObj_FallStart(uint8_t *o)
{
    P8(o, 8) = 10;
    P32(o, 0x38) = 0x418e60;
    P32(o, 0x18) &= 0xfffffffb;
    re_StageObj_FallState(o);
}

/* 0x419170: object o: yaw +0x32 = Math_Atan2(camZ - o.z(+0x14), camX - o.x(+0xc)) with the camera anchor 0x4db8c0 / 0x4db8b8,
 * then 3 rotation rate words: +0x34 = 0x18e3 (or 0xe71d when the byte at (*(o+0x7c))+0x4f1 is not 1), +0x36 = 0x1c71, +0x38 = +0x3a = 0. */
void __cdecl re_StageObj_AimYawAtCamera(uint8_t *o)
{
    float a = (float)((long double)MEM(float, 0x4db8c0) - PF(o, 0x14));
    float b = (float)((long double)MEM(float, 0x4db8b8) - PF(o, 0xc));
    P16(o, 0x32) = (uint16_t)CALL(int16_t, __cdecl, 0x404e60, (float, float))(a, b);   /* Math_Atan2 */
    uint8_t c = P8(P32(o, 0x7c), 0x4f1);
    P16(o, 0x34) = 0x18e3;
    if (c != 1)
        P16(o, 0x34) = 0xe71d;
    P16(o, 0x36) = 0x1c71;
    P16(o, 0x38) = 0;
    P16(o, 0x3a) = 0;
}

/* 0x41a8f0: 0x4ea1f8 = pointer table 0x473fa8[stage index (signed short at *(0x4cf164)+0x18)]. */
void __cdecl re_Stage_SetBgTable(void)
{
    MEM(uint32_t, 0x4ea1f8) = MEM(uint32_t, 0x473fa8 + (int32_t)MEM(int16_t, MEM(uint32_t, 0x4cf164) + 0x18) * 4);
}

/* ---------------------------------------------------------------- track-script commands (ctx+0xc = stream cursor) */

/* 0x41d3f0: ctx+0x10 = sin(angle word at cursor+8), +0x14 = 0, +0x18 = cos(same); cursor += 0x10.  (arg 1 unused.) */
void __cdecl re_TrackCmd_SetHeadingVec(void *unused, uint8_t *ctx)
{
    (void)unused;
    PF(ctx, 0x10) = (float)Math_SinLut((int16_t)P32(P32(ctx, 0xc), 8));
    P32(ctx, 0x14) = 0;
    PF(ctx, 0x18) = (float)Math_CosLut((int16_t)P32(P32(ctx, 0xc), 8));
    P32(ctx, 0xc) = P32(ctx, 0xc) + 0x10;
}

/* 0x41d470: obj+0x18 = dword at cursor+8; cursor += 0x10. */
void __cdecl re_TrackCmd_SetField18(uint8_t *o, uint8_t *ctx)
{
    P32(o, 0x18) = P32(P32(ctx, 0xc), 8);
    P32(ctx, 0xc) += 0x10;
}

/* 0x41d490: accel (+0x26c, +0x270, +0x274) = dwords at cursor+0xc, +0x14, +0x1c; cursor += 0x20. */
void __cdecl re_TrackCmd_SetAccel(uint8_t *o, uint8_t *ctx)
{
    P32(o, 0x26c) = P32(P32(ctx, 0xc), 0xc);
    P32(o, 0x270) = P32(P32(ctx, 0xc), 0x14);
    P32(o, 0x274) = P32(P32(ctx, 0xc), 0x1c);
    P32(ctx, 0xc) += 0x20;
}

/* 0x41d4d0: velocity (+0x17c, +0x180, +0x184) = dwords at cursor+0xc, +0x14, +0x1c; cursor += 0x20. */
void __cdecl re_TrackCmd_SetVelocity(uint8_t *o, uint8_t *ctx)
{
    P32(o, 0x17c) = P32(P32(ctx, 0xc), 0xc);
    P32(o, 0x180) = P32(P32(ctx, 0xc), 0x14);
    P32(o, 0x184) = P32(P32(ctx, 0xc), 0x1c);
    P32(ctx, 0xc) += 0x20;
}

/* 0x41d510: angle rates (shorts +0x2f0, +0x2f2, +0x2f4) = ftol(floats at cursor+0xc, +0x14, +0x1c); cursor += 0x20. */
void __cdecl re_TrackCmd_SetAngVel(uint8_t *o, uint8_t *ctx)
{
    P16(o, 0x2f0) = (uint16_t)(int64_t)PF(P32(ctx, 0xc), 0xc);
    P16(o, 0x2f2) = (uint16_t)(int64_t)PF(P32(ctx, 0xc), 0x14);
    P16(o, 0x2f4) = (uint16_t)(int64_t)PF(P32(ctx, 0xc), 0x1c);
    P32(ctx, 0xc) += 0x20;
}

/* ---------------------------------------------------------------- stage object draw / break apart */

typedef struct { uint32_t pad; uint32_t x, y, z; uint16_t kind; } VisPoint;

/* 0x41d870: draw object o (parts 2..n-1, n = byte +6) under matrix `m` (Mat_Multiply) at pos (+0x8c): unless flag 0x40, the main model
 * (flag 1 of +0x18 -> R3d_DrawObject(+0x3c)) and every part whose bit is set in +0x1c are drawn (StageObj_DrawPart 0x41bb90); then
 * for the parts whose +0x1c bit is clear: a visibility test of the part position (0x440f50 on {?, x, y, z, kind 3}); visible -> clear the
 * part's bit in +0x18, hidden -> draw it.  Finally the ground shadow (0x41bcb0) unless flag 0x40.  The first dword of the VisPoint is
 * uninitialised in the original. */
void __cdecl re_StageObj_DrawWithParts(uint8_t *o, uint32_t m)
{
    uint8_t bl;
    MAT_PUSH();
    MAT_TRANSLATE(P32(o, 0x8c), P32(o, 0x90), P32(o, 0x94));
    CALL(void, __cdecl, 0x4418a0, (uint32_t))(m);          /* Mat_Multiply */
    CALL(void, __cdecl, 0x4417c0, (void *))(o + 0x370);    /* Mat_GetCurrent */
    if (!(P32(o, 0) & 0x40)) {
        if (P32(o, 0x18) & 1)
            DRAW_OBJECT(P32(o, 0x3c));
        bl = 2;
        while (P8(o, 6) > bl) {
            if (P32(o, 0x1c) & (1u << (bl & 31)))
                CALL(void, __cdecl, 0x41bb90, (void *, uint32_t))(o, bl);   /* StageObj_DrawPart */
            bl++;
        }
    }
    bl = 2;
    MAT_POP();
    while (P8(o, 6) > bl) {
        uint32_t bit = 1u << (bl & 31);
        if (!(P32(o, 0x1c) & bit)) {
            VisPoint v;
            v.kind = 3;
            v.x = P32(o, (uint32_t)bl * 12 + 0x8c);
            v.y = P32(o, (uint32_t)bl * 12 + 0x90);
            v.z = P32(o, (uint32_t)bl * 12 + 0x94);
            uint8_t vis = CALL(uint8_t, __cdecl, 0x440f50, (void *))(&v);
            if (vis == 0)
                CALL(void, __cdecl, 0x41bb90, (void *, uint32_t))(o, bl);
            else
                P32(o, 0x18) &= ~bit;
        }
        bl++;
    }
    if (!(P32(o, 0) & 0x40))
        CALL(void, __cdecl, 0x41bcb0, (void *, uint32_t, uint32_t))(o, m, 1);   /* StageObj_DrawShadow */
}

/* 0x41d990: break-apart state machine of a destructible stage object o (state byte +8):
 * 0: pick body parameters by stage (short at *(0x4cf164)+0x18: 0 -> model 0x656a90 / block 0x480798, 2 -> 0x676a40 / 0x453340; Body_Init),
 *    rotate the fall velocity (+0x17c, +0x184) by +-0.14673 rad (sign flips with tick parity), damping 0.98918 * 1.2, set part velocity
 *    (0x790 = -0.0030..., 0x794 / 0x798 from 0x4ea200 / 0x4ea204 * 0.01 + 0.03/0.02, negated when kind byte +0x11 is 4 or 6), then
 *    every part 7..10 flagged in +0x1c gets offsets (0x41aba0), a velocity record (0x48afe8 + i*20, 0x41b0e0), +0.5 * body velocity, and
 *    its +0x1c bit cleared; parts 3..6 not flagged get the same plus angle words (+0x2f2/4 = 0, +0x2f0 = 0x2600) -- but every part 3..6
 *    gets +0x2f0 = 0x1300 afterwards, which overwrites the 0x2600 (kept as in the original); plays 0xa01108ff, state 1.
 * 1: 0x41b160 debris fall for parts 7..10 and 3..6 (unflagged); when flag 0x40 is set state 2.
 * 2: clear flag 0x80.
 * Tail: angle words +0x28a/+0x296 += +0x302/+0x30e, +0x290/+0x29c -= +0x308/+0x314, Body_Update(0x404640), facing flag, DrawWithParts. */
void __cdecl re_StageObj_BreakApart(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint32_t st = P8(o, 8);
    if (st == 0) {
        int32_t stage = MEM(int16_t, MEM(uint32_t, 0x4cf164) + 0x18);
        if (stage == 0) {
            P32(o, 0x40) = 0x656a90;
            CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, body, 0x480798);   /* Body_Init */
        } else if (stage == 2) {
            P32(o, 0x40) = 0x676a40;
            CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, body, 0x453340);
        }
        float L = bitsf(0x3e164064);
        if (g_tickCounter & 1)
            L = bitsf(0xbe164064);
        const float K1 = bitsf(0x3f7d3ae7), K2 = bitsf(0x3f99999a), K3 = bitsf(0x3c23d70a);
        const float K4 = bitsf(0x3cf5c28f), K5 = bitsf(0x3ca3d70a), HALF = bitsf(0x3f000000);
        float a = PF(o, 0x17c);
        float b = PF(o, 0x184);
        float na = (float)((L * b + K1 * a) * K2);
        float nb = (float)((b * K1 + (-L) * a) * K2);
        PF(o, 0x17c) = na;
        PF(o, 0x184) = nb;
        P32(body, 0x60) = 0xbb449ba6;
        PF(body, 0x64) = (float)(MEM(float, 0x4ea200) * K3 + K4);
        PF(body, 0x68) = (float)(MEM(float, 0x4ea204) * K3 + K5);
        if (P8(o, 0x11) == 4 || P8(o, 0x11) == 6) {
            PF(body, 0x64) = -PF(body, 0x64);
            PF(body, 0x68) = -PF(body, 0x68);
        }
        uint8_t i = 7;
        do {
            uint32_t bit = 1u << (i & 31);
            if (P32(o, 0x1c) & bit) {
                CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, i, i);       /* StageObj_ApplyPartOffsets */
                CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(o, 0x48afe8 + (uint32_t)i * 20, i, i); /* Obj_SetPartVel */
                PF(o, (uint32_t)i * 12 + 0x17c) = (float)((long double)PF(o, 0x17c) * HALF + PF(o, (uint32_t)i * 12 + 0x17c));
                PF(o, (uint32_t)i * 12 + 0x180) = (float)((long double)PF(o, 0x180) * HALF + PF(o, (uint32_t)i * 12 + 0x180));
                PF(o, (uint32_t)i * 12 + 0x184) = (float)((long double)PF(o, 0x184) * HALF + PF(o, (uint32_t)i * 12 + 0x184));
                P32(o, 0x1c) &= ~bit;
            }
            i++;
        } while (i <= 10);
        i = 3;
        do {
            if (!(P32(o, 0x1c) & (1u << (i & 31)))) {
                CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, i, i);
                CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(o, 0x48afe8 + (uint32_t)i * 20, i, i);
                PF(o, (uint32_t)i * 12 + 0x17c) = (float)((long double)PF(o, 0x17c) * HALF + PF(o, (uint32_t)i * 12 + 0x17c));
                PF(o, (uint32_t)i * 12 + 0x180) = (float)((long double)PF(o, 0x180) * HALF + PF(o, (uint32_t)i * 12 + 0x180));
                PF(o, (uint32_t)i * 12 + 0x184) = (float)((long double)PF(o, 0x184) * HALF + PF(o, (uint32_t)i * 12 + 0x184));
                P16(o, (uint32_t)i * 6 + 0x2f2) = 0;
                P16(o, (uint32_t)i * 6 + 0x2f4) = 0;
                P16(o, (uint32_t)i * 6 + 0x2f0) = 0x2600;
            }
            uint8_t k = i;
            i++;
            P16(o, (uint32_t)k * 6 + 0x2f0) = 0x1300;
        } while (i <= 6);
        SND(0xa01108ff);
        P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 1) {
        uint8_t i = 3;
        CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, P32(o, 0x24), 7, 10);   /* Obj_PartsFall */
        do {
            if (!(P32(o, 0x1c) & (1u << (i & 31))))
                CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, P32(o, 0x24), i, i);
            i++;
        } while (i <= 6);
        if (P32(o, 0) & 0x40)
            P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 2) {
        P32(o, 0) &= 0xffffff7f;
    }
    P16(o, 0x28a) = (uint16_t)(P16(o, 0x28a) + P16(o, 0x302));
    P16(o, 0x290) = (uint16_t)(P16(o, 0x290) - P16(o, 0x308));
    P16(o, 0x296) = (uint16_t)(P16(o, 0x296) + P16(o, 0x30e));
    P16(o, 0x29c) = (uint16_t)(P16(o, 0x29c) - P16(o, 0x314));
    CALL(void, __cdecl, 0x404640, (void *, void *))(o, body);   /* Body_Update */
    CALL(void, __cdecl, 0x41b030, (void *))(o);                 /* StageObj_UpdateFacingFlag */
    re_StageObj_DrawWithParts(o, (uint32_t)(uintptr_t)body);
}
