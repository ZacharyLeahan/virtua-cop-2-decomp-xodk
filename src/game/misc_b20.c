/* Lane MISC batch misc-b20 (coverage-driven): the results-screen HUD printers at 0x441140-0x4416a0, the three
 * rotate-matrix sin/cos helpers + shared epilogues at 0x441ba7-0x441df5, and the Game_Init / task-queue block at
 * 0x4461b0-0x446650.  Every function here runs on every recording except where noted in re/coverage.csv.
 *
 * Sprite tables (0x473e48 ...) are arrays of pointers to descriptors {uint16 *tex (+0), int16 dx (+8), int16 dy (+0xa)}.
 * All sprite / number calls keep the original call order (draw stream must stay identical). */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))

/* Calls into the (possibly hooked) originals, by address. */
#define SPR_DRAW(x, y, tbl, idx, fl) \
    CALL(void, __cdecl, 0x441210, (int, int, uint32_t, int, int))((x), (y), (uint32_t)(tbl), (idx), (fl))
#define NUM_DRAW(x, y, tbl, v, w) \
    CALL(void, __cdecl, 0x441280, (int, int, uint32_t, uint32_t, uint32_t))((x), (y), (uint32_t)(tbl), (v), (w))
#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))
#define C4(a, p, q, r, s) \
    CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r), (uint32_t)(s))

/* 0x441140 Obj_ClearWord44(obj): word at +0x44 = 0. */
void __cdecl re_Obj_ClearWord44(uint8_t *obj) { SYS_COV(); U16(obj, 0x44) = 0; }

/* 0x441210 Hud_DrawSpriteIdx(x, y, table, idx, flag): draw table[idx] (descriptor: texture ptr +0, offset shorts +8/+0xa)
 * as the quad (x, y)-(x+dx, y+dy) via Gfx_DrawSprite.  x, y are shorts (read with movsx). */
void __cdecl re_Hud_DrawSpriteIdx(int16_t x, int16_t y, uint8_t **table, int32_t idx, int32_t flag)
{
    uint8_t *d = table[idx];
    float q[4];
    SYS_COV();
    q[0] = (float)(int32_t)x;
    q[1] = (float)(int32_t)y;
    q[2] = (float)((int32_t)S16(d, 8) + (int32_t)x);
    q[3] = (float)((int32_t)S16(d, 0xa) + (int32_t)y);
    Gfx_DrawSprite(q, (const uint16_t *)U32(d, 0), flag);
}

/* 0x441280 Hud_DrawNumber(x, y, table, value, width): right-aligned decimal (sprintf "%<width>d" built in two steps, so a
 * space-padded string), one digit sprite per char: table[c - '0'] (table[10] for ' '), advancing 0x1d per digit.  The
 * start x is a 16-bit expression: x*0x140 - 29*width + 0x13c.  x and y are 16-bit (y read unsigned). */
void __cdecl re_Hud_DrawNumber(uint16_t x, uint16_t y, uint8_t **table, uint32_t value, uint32_t width)
{
    int (__cdecl *spf)(char *, const char *, ...) = *(int (__cdecl **)(char *, const char *, ...))(uintptr_t)0x807458;
    char fmt[0x40], buf[0x40];
    uint16_t xp, cx, ax;
    uint32_t i;
    SYS_COV();
    spf(fmt, (const char *)0x4c8910, width);          /* "%%%dd" -> "%8d" */
    spf(buf, fmt, value);
    cx = (uint16_t)(x * 0x140);
    ax = (uint16_t)((int16_t)width * -29);
    xp = (uint16_t)(ax + cx + 0x13c);
    for (i = 0; width > i; i++) {
        uint8_t c = (uint8_t)buf[i];
        uint8_t *d = (c == 0x20) ? table[10] : table[(int32_t)c - 0x30];
        float q[4];
        q[1] = (float)(uint32_t)y;
        q[0] = (float)(uint32_t)xp;
        q[2] = (float)((int32_t)S16(d, 8) + (int32_t)xp);
        q[3] = (float)((int32_t)S16(d, 0xa) + (int32_t)y);
        xp = (uint16_t)(xp + 0x1d);
        Gfx_DrawSprite(q, (const uint16_t *)U32(d, 0), 0);
    }
}

/* 0x4413b0 Result_ScreenInit: reset-and-load sequence of the results screen (asset pack 0x15, colours, mode setup). */
void __cdecl re_Result_ScreenInit(void)
{
    SYS_COV();
    C0(0x418b50);
    C0(0x401760);
    C1(0x41a650, 0x15);
    C3(0x445cd0, 0, 0, 0);
    C2(0x4377a0, 0, 0);
    C0(0x436680);
    C1(0x40eab0, 0x15);
    C1(0x4379c0, 0x160009);
    C2(0x4366a0, 1, 0);
    C2(0x4366a0, 1, 3);
    C4(0x418b10, 0x4929f0, 0x7c6ae0, 0x4000, 0xa);
    C0(0x418b30);
    C0(0x418b30);
    C0(0x418b40);
    M8(0x44f2d4) = 0xff;
}

/* 0x4416a0 Result_RankFromStats(p): rank 0-10 from the player record: a weighted score
 * t = [+0x32] + 2*([+0x3a] - 4*([+0x37] + 3*s16[+0x24])) + 5*[+0x38]; s16[+0x24]==0 with t >= 0x834 and [+0x38] >= 250 is the
 * top rank 10; negative t gives 8 or 9 (9 when s16[+0x24] >= 10); otherwise the highest index 9..1 whose threshold
 * (s16 table at 0x4c88e0) exceeds t, or 0. */
uint8_t __cdecl re_Result_RankFromStats(uint8_t *p)
{
    int16_t si = S16(p, 0x24);
    uint16_t dx = U16(p, 0x38);
    uint32_t a = U16(p, 0x32), b = U16(p, 0x3a), cl = U8(p, 0x37);
    int32_t t;
    uint8_t al;
    SYS_COV();
    t = (int32_t)(a + 2u * (b - ((cl + 3u * (uint32_t)(int32_t)si) << 2)) + 5u * dx);
    if (si == 0 && t >= 0x834 && dx >= 0xfa)
        return 10;
    if (t < 0)
        return (uint8_t)((si >= 10) + 8);
    for (al = 9; al != 0; al--)
        if ((int32_t)*(int16_t *)(uintptr_t)(0x4c88e0 + al * 2) > t)
            return al;
    return 0;
}

/* 0x441450 Result_DrawPlayerPanel(player): header sprites at x = player*320 (16-bit), the rank sprite row, then the stats of
 * record 0x4cf1c0 + player*0x44.  Returns the rank. */
uint8_t __cdecl re_Result_DrawPlayerPanel(uint8_t player)
{
    uint32_t pl = player;
    uint16_t x = (uint16_t)(pl * 0x140);
    uint8_t *rec;
    uint8_t rank;
    SYS_COV();
    SPR_DRAW(x, 0, 0x473e48, pl + 1, 0);
    SPR_DRAW(x, 0x44, 0x473e48, 0, 1);
    SPR_DRAW(x, 0x122, 0x473e48, pl + 3, 1);
    x = (uint16_t)(x + 8);
    SPR_DRAW(x, 0x12b, 0x473ed0, 0, 0);
    SPR_DRAW(x, 0x12b, 0x473ed0, 1, 0);
    SPR_DRAW(x, 0x12b, 0x473ed0, 2, 0);
    rec = (uint8_t *)(uintptr_t)(0x4cf1c0 + pl * 0x44);
    rank = CALL(uint8_t, __cdecl, 0x4416a0, (uint8_t *))(rec);
    CALL(void, __cdecl, 0x441560, (uint8_t *, uint32_t))(rec, rank);
    return rank;
}

/* 0x441520 Result_PlayRankSfx(player): sound/voice call 0x412690 with (rank + 0x19) as a word (value 0x19-0x23), flag 1. */
void __cdecl re_Result_PlayRankSfx(uint8_t player)
{
    uint8_t *rec = (uint8_t *)(uintptr_t)(0x4cf1c0 + (uint32_t)player * 0x44);
    uint8_t rank;
    SYS_COV();
    rank = CALL(uint8_t, __cdecl, 0x4416a0, (uint8_t *))(rec);
    C2(0x412690, (uint16_t)(rank + 0x19), 1);
}

/* 0x441560 Result_DrawStats(rec, v): v is the rank.  rec[0] (signed byte) is the panel number (1-based); each sprite / number
 * is placed at a 16-bit column derived from it. */
void __cdecl re_Result_DrawStats(uint8_t *rec, uint8_t v)
{
    int32_t pn = S8(rec, 0);
    uint32_t vi = v, idx;
    SYS_COV();
    SPR_DRAW((int16_t)(pn * 0x140 - 0x6a), 0x44, 0x473e60, vi % 10, 0);
    idx = (v > 3 && v != 0xa) ? vi + 7 : vi;
    SPR_DRAW((int16_t)((pn - 1) * 0x140), 0xde, 0x473e88, idx, 0);
    SPR_DRAW((int16_t)(pn * 0x140 - 0x112), 0x5e, 0x473ee0, vi, 0);
    NUM_DRAW((int16_t)(pn - 1), 0x12c, 0x473f10, U32(rec, 0x10), 8);
    NUM_DRAW((int16_t)(pn - 1), 0x14e, 0x473f10, U16(rec, 0x32), 4);
    NUM_DRAW((int16_t)(pn - 1), 0x170, 0x473f10, U16(rec, 0x38), 5);
    NUM_DRAW((int16_t)(pn - 1), 0x190, 0x473f10, U16(rec, 0x3a), 5);
    NUM_DRAW((int16_t)(pn - 1), 0x1b6, 0x473f3c, (uint32_t)(int32_t)S16(rec, 0x24), 5);
}

/* 0x441ba7 / 0x441cb2 / 0x441db2: three identical "load sin/cos" subroutines of the rotate-matrix functions around 0x441a00-0x441dfd.
 * They use the CALLER's frame: angle word at [ebp+8], results floats at [ebp-8] / [ebp-4]:
 *   i = angle & 0xfffc, f = angle & 3 (quarter step);  s = A[i] + (A[i+1]-A[i]) * K[f] with A = 0x492a10 (sin) / 0x496a10 (cos),
 *   K = 0x4c8928 {0, .25, .5, .75}.  Naked asm, verbatim (the 16-bit load keeps eax's upper half). */
#define LOAD_SINCOS_ASM \
    "movw 8(%ebp), %ax\n\t" \
    "movl %eax, %ecx\n\t" \
    "andl $0xfffc, %eax\n\t" \
    "andl $3, %ecx\n\t" \
    "flds 0x492a10(%eax)\n\t" \
    "flds 0x492a14(%eax)\n\t" \
    "fsub %st(1), %st\n\t" \
    "fmuls 0x4c8928(,%ecx,4)\n\t" \
    "faddp %st, %st(1)\n\t" \
    "fstps -8(%ebp)\n\t" \
    "flds 0x496a10(%eax)\n\t" \
    "flds 0x496a14(%eax)\n\t" \
    "fsub %st(1), %st\n\t" \
    "fmuls 0x4c8928(,%ecx,4)\n\t" \
    "faddp %st, %st(1)\n\t" \
    "fstps -4(%ebp)\n\t" \
    "ret"
/* Shared epilogue of those functions (reached by jmp): pops the saved esi/edi/edi/esi/ebx and leaves. */
#define MAT_EPILOG_ASM \
    "popl %esi\n\t" \
    "popl %edi\n\t" \
    "popl %edi\n\t" \
    "popl %esi\n\t" \
    "popl %ebx\n\t" \
    "movl %ebp, %esp\n\t" \
    "popl %ebp\n\t" \
    "ret"
#ifdef VC2_WASM
void re_Mat_LoadSinCosA(void)
{
    port_naked_todo("re_Mat_LoadSinCosA");
}
#else
__attribute__((naked)) void re_Mat_LoadSinCosA(void)   { __asm__ volatile(LOAD_SINCOS_ASM); }
#endif
#ifdef VC2_WASM
void re_Mat_EpilogA(void)
{
    port_naked_todo("re_Mat_EpilogA");
}
#else
__attribute__((naked)) void re_Mat_EpilogA(void)       { __asm__ volatile(MAT_EPILOG_ASM); }
#endif
#ifdef VC2_WASM
void re_Mat_LoadSinCosB(void)
{
    port_naked_todo("re_Mat_LoadSinCosB");
}
#else
__attribute__((naked)) void re_Mat_LoadSinCosB(void)   { __asm__ volatile(LOAD_SINCOS_ASM); }
#endif
#ifdef VC2_WASM
void re_Mat_EpilogB(void)
{
    port_naked_todo("re_Mat_EpilogB");
}
#else
__attribute__((naked)) void re_Mat_EpilogB(void)       { __asm__ volatile(MAT_EPILOG_ASM); }
#endif
#ifdef VC2_WASM
void re_Mat_LoadSinCosC(void)
{
    port_naked_todo("re_Mat_LoadSinCosC");
}
#else
__attribute__((naked)) void re_Mat_LoadSinCosC(void)   { __asm__ volatile(LOAD_SINCOS_ASM); }
#endif
#ifdef VC2_WASM
void re_Mat_EpilogC(void)
{
    port_naked_todo("re_Mat_EpilogC");
}
#else
__attribute__((naked)) void re_Mat_EpilogC(void)       { __asm__ volatile(MAT_EPILOG_ASM); }
#endif

/* 0x4461b0 Game_Init: one-time startup sequence (registers 0x446290 as the frame callback), then clears the word at 0x4cf1b4. */
void __cdecl re_Game_Init(void)
{
    SYS_COV();
    C3(0x418a10, 5, 0, 2);
    C0(0x418b50);
    C0(0x41a400);
    C0(0x41a330);
    C0(0x40bc10);
    C1(0x418ac0, 0x446290);
    C1(0x442360, 3);
    C1(0x412680, 0);
    C0(0x431ec0);
    C0(0x4462d0);
    C0(0x446270);
    M16(0x4cf1b4) = 0;
}

/* 0x446300 Game_QueueTask(fn): append fn to the 16-entry deferred-call table at 0x4cf170 (index = word 0x4cf1b6, post-incremented
 * as a 16-bit value, no bounds check).  Returns 0. */
int __cdecl re_Game_QueueTask(uint32_t fn)
{
    uint16_t n;
    SYS_COV();
    n = M16(0x4cf1b6);
    M16(0x4cf1b6) = (uint16_t)(n + 1);
    M32(0x4cf170 + (uint32_t)n * 4) = fn;
    return 0;
}

/* 0x446330 Game_RunTasks: (unless byte 0x53601a) run and clear the deferred calls queued by Game_QueueTask, in order, until a
 * zero entry (calls queued while running are picked up); then reset the count.  Tail-jumped from the frame callback 0x446290. */
void __cdecl re_Game_RunTasks(void)
{
    SYS_COV();
    if (M8(0x53601a) == 0) {
        uint16_t i = 0;
        if (M32(0x4cf170) != 0) {
            do {
                uint32_t *slot = (uint32_t *)(uintptr_t)(0x4cf170 + (uint32_t)i * 4);
                void (__cdecl *fn)(void) = (void (__cdecl *)(void))(uintptr_t)*slot;
                i = (uint16_t)(i + 1);
                fn();
                *slot = 0;
            } while (M32(0x4cf170 + (uint32_t)i * 4) != 0);
        }
        M16(0x4cf1b6) = 0;
    }
}

/* 0x446600 Hud_ShowBadge: place the sprite cursor at (0x18, 0x1a, layer 1) and show 0x4b6898[1]. */
void __cdecl re_Hud_ShowBadge(void)
{
    SYS_COV();
    C3(0x429900, 0x18, 0x1a, 1);
    C2(0x429a20, 0x4b6898, 1);
}

/* 0x446640 Hud_ResetKeyIdx: dword 0x4cf11c = 0. */
void __cdecl re_Hud_ResetKeyIdx(void) { SYS_COV(); M32(0x4cf11c) = 0; }

/* 0x446650 Hud_KeyFrameStep(t, mode): store t (0x4cf118); when mode == 4 and t has reached the next key time of the 16-byte
 * record 0x4cb1d0[g_idx] {t, x, y, frame} (t >= rec.t, rec.t != -1) move the sprite cursor to (x, y, 0), show frame (or clear the
 * cell when it is -1) and advance g_idx (0x4cf11c). */
void __cdecl re_Hud_KeyFrameStep(int32_t t, uint8_t mode)
{
    SYS_COV();
    M32(0x4cf118) = (uint32_t)t;
    if (mode == 4) {
        uint32_t off = M32(0x4cf11c) << 4;
        int32_t kt = (int32_t)M32(0x4cb1d0 + off);
        if (kt != -1 && t >= kt) {
            uint32_t fr;
            C3(0x429900, M32(0x4cb1d4 + off), M32(0x4cb1d8 + off), 0);
            fr = M32(0x4cb1dc + (M32(0x4cf11c) << 4));
            if (fr == 0xffffffffu)
                C0(0x429ac0);
            else
                C2(0x429a20, 0x4cb190, fr);
            M32(0x4cf11c)++;
        }
    }
}
