/* Lane MISC batch misc-b44 (proving-ground coverage): the net-play sync packet builders 0x41e2f0..0x41e750, the proving-ground
 * mode entry / tick chain 0x4270e0..0x427370, and the result-screen init / draw helpers 0x42a9b0..0x42b350.
 *
 *  - 0x4dd150/0x4dd154 are the two received sync words, 0x4dd158 the word we send; bits 0..7 = player id (word 0x4cf120 low byte), 8..11 =
 *    packet kind (2, 3, 4, 5), 12.. = payload, bit 31 = valid. 0x489d8c != 0 means a real link, 0x489d88 picks which word is the source.
 *  - 0x4459d0 is the screen-rect draw: (float rect[4], text, 2/3) cdecl. The rects are 4 floats {x0,y0,x1,y1}.
 *  - The mode chains and result init (0x4270e0, 0x427180, 0x4271f0, 0x4272d0, 0x42a9b0, 0x42a9e0, 0x42b350) are plain C built with LEAF
 *    (no frame pointer, tail jumps kept); the rest are ordinary C.
 */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define G32(a)  MEM(uint32_t, a)
#define GI(a)   MEM(int32_t, a)
#define GF(a)   MEM(float, a)
#define PID()   ((uint32_t)MEM(uint16_t, 0x4cf120) & 0xff)         /* low byte of the current mode / player word */
#define FLAG(a, m) (G32(a) != 0 ? (m) : 0u)                        /* (x==0 ? 0 : -1) & m, the cmp/adc idiom */

#define RAND()      CALL(int32_t, __cdecl, 0x4050b0, (void))()
#define DRAW_RECT(r, s, n) CALL(void, __cdecl, 0x4459d0, (uint32_t, uint32_t, uint32_t))( \
        (uint32_t)(uintptr_t)(r), (uint32_t)(uintptr_t)(s), (n))

/* ================================================================================================================== */
/* net-play sync words                                                                                                */
/* ================================================================================================================== */

/* 0x41e2f0: build the kind-2 sync word (stage number in bits 12..19, bit 20 = ready when a >= 0) and compare it with what both
 * links report; returns 1 when all three agree and the peer is ready (stores the received stage into 0x4d4540). Without a link
 * (0x489d8c == 0) it picks a random stage `rand() % 0x4d460c` and returns a >= 0. cdecl (int32 a). */
uint32_t __cdecl re_Net_SyncKind2(int32_t a)
{
    if (G32(0x489d8c) == 0) {
        GI(0x4d4540) = RAND() % GI(0x4d460c);
        return a >= 0;
    }
    uint32_t id = PID();
    uint32_t word = (((uint32_t)a & 0xff) << 12) | id | 0x80000200u;
    G32(0x4dd158) = word;
    if (a >= 0) {
        word |= 0x100000;
        G32(0x4dd158) = word;
    }
    uint32_t mine = id | 0x80000200u;
    uint32_t w0 = G32(0x4dd150) & 0x80000fffu;
    uint32_t w1 = G32(0x4dd154) & 0x80000fffu;
    if (w1 != w0) {
        char buf[0x50];
        ((int (__cdecl *)(char *, uint32_t, uint32_t, uint32_t))MEM(uint32_t, 0x807458))(
            buf, 0x475d10, G32(0x4dd150), G32(0x4dd154));              /* wsprintfA via the EXE's IAT slot */
        return 0;
    }
    if (mine != w0 || mine != w1)
        return 0;
    if (!(G32(0x4dd150) & 0x100000) || !(G32(0x4dd154) & 0x100000))
        return 0;
    uint32_t src = G32(0x489d88) ? G32(0x4dd154) : G32(0x4dd150);
    G32(0x4d4540) = (src & 0xff000) >> 12;
    return 1;
}

/* 0x41e410: kind-3 sync word = the local setup flags (0x4d45bc, 0x463c, 0x45c8, 0x45f8: nonzero bits 22/25/23/24; 0x4598 bits 20-21;
 * 0x4590 / 0x4594 nibbles at 12 / 16). With a link and both received words agreeing on 0x80000300 it copies the peer's setup out of the
 * word into 0x4d4568.. (nibbles, flags) and mirrors the other word to 0x4dd148; without a link it synthesises the packet from the
 * local state and a rand-based countdown (0x475cf0). Finally maps game-type 3 -> 2 in 0x4d4598. No return value. */
static void net_UnpackSetup(uint32_t src, uint32_t other)
{
    G32(0x4d4568) = (src & 0xf000) >> 12;
    G32(0x4d456c) = (src & 0xf0000) >> 16;
    G32(0x4d4570) = (src & 0x300000) >> 20;
    G32(0x4dd148) = other;
    G32(0x4d45e4) = (src & 0x1000000) >> 24;
    G32(0x4d45b0) = (src & 0x2000000) >> 25;
    G32(0x4dd14c) = src;
}

void __cdecl re_Net_SyncKind3(void)
{
    if (G32(0x489d8c)) {
        uint32_t word = FLAG(0x4d45bc, 0x400000) | FLAG(0x4d463c, 0x2000000) | FLAG(0x4d45c8, 0x800000)
                      | ((G32(0x4d4598) & 3) << 20) | FLAG(0x4d45f8, 0x1000000)
                      | ((G32(0x4d4590) & 0xf) << 12) | ((G32(0x4d4594) & 0xf) << 16) | PID() | 0x80000300u;
        G32(0x4dd158) = word;
        uint32_t w0 = G32(0x4dd150) & 0x80000f00u;
        uint32_t w1 = G32(0x4dd154) & 0x80000f00u;
        if (w1 == w0 && w0 == 0x80000300u && w1 == 0x80000300u) {
            if (G32(0x489d88))
                net_UnpackSetup(G32(0x4dd154), G32(0x4dd150));
            else
                net_UnpackSetup(G32(0x4dd150), G32(0x4dd154));
        }
    } else {
        uint32_t id = PID();
        uint32_t word = FLAG(0x4d45bc, 0x400000) | FLAG(0x4d45c8, 0x800000) | ((G32(0x4d4598) & 3) << 20)
                      | FLAG(0x4d45f8, 0x1000000) | ((G32(0x4d4590) & 0xf) << 12) | ((G32(0x4d4594) & 0xf) << 16)
                      | id | 0x80000300u;
        uint32_t out = id | 0x80949300u;
        G32(0x4dd148) = word;
        int32_t cd = GI(0x475cf0);
        GI(0x475cf0) = cd - 1;
        uint32_t ecx = G32(0x4d45bc);
        if (cd < 0) {
            out |= 0x2000000;
            GI(0x475cf0) = RAND() % 0x14 + 0x14;
            ecx = G32(0x4d45bc);
        }
        if (GI(0x4d453c) < 0x1e) {
            out |= 0x1000000;
            if ((out & 0x2000000) && ecx == 0)
                out |= 0x400000;
        }
        G32(0x4dd14c) = out;
    }
    if (G32(0x4d4598) == 3)
        G32(0x4d4598) = 2;
}

/* 0x41e6f0: kind-4 sync word (id only); returns 1 when no link or when both received words equal it. */
uint32_t __cdecl re_Net_SyncKind4(void)
{
    if (G32(0x489d8c) == 0)
        return 1;
    uint32_t mine = PID() | 0x80000400u;
    uint32_t w0 = G32(0x4dd150) & 0x80000fffu;
    uint32_t w1 = G32(0x4dd154) & 0x80000fffu;
    G32(0x4dd158) = mine;
    return w1 == w0 && w0 == mine && w1 == mine;
}

/* 0x41e750: kind-5 sync word carrying the 20-bit timing value 0x4d45d8 in bits 12..; on agreement (or with no link) derives the
 * percentage-style timing ratios 0x4d4584 = 100*own/0x4d4614 and 0x4d45ac = 100*peer/0x4d45a4 (0 when the divisor is 0). Returns 1. */
uint32_t __cdecl re_Net_SyncKind5(void)
{
    int32_t own = GI(0x4d45d8);
    if (G32(0x489d8c)) {
        uint32_t id = PID();
        G32(0x4dd158) = ((uint32_t)own << 12) | id | 0x80000500u;
        uint32_t w1 = G32(0x4dd154) & 0x80000fffu;
        uint32_t w0 = G32(0x4dd150) & 0x80000fffu;
        uint32_t mine = id | 0x80000500u;
        if (w1 != w0 || mine != w0 || mine != w1)
            return 0;
    }
    int32_t div = GI(0x4d4614);
    int32_t peer = (int32_t)((G32(0x4dd154) & 0xffff000u) >> 12);
    GI(0x4d457c) = div;
    GI(0x4d4580) = own;
    GI(0x4d45a8) = peer;
    GI(0x4d4584) = div != 0 ? (own * 4 * 25) / div : 0;
    int32_t pdiv = GI(0x4d45a4);
    GI(0x4d45ac) = pdiv != 0 ? (GI(0x4d45a8) * 4 * 25) / pdiv : 0;
    return 1;
}

/* ================================================================================================================== */
/* proving-ground camera + draw helpers                                                                               */
/* ================================================================================================================== */


/* 0x427370: draw the proving-ground label for the countdown 0x4d45e0: the rect {0x43870000,0x430c0000,0x43b90000,0x43820000}
 * with text 0x4860a0 (<10), 0x4860b0 (<20) or 0x4860c0. */
void __cdecl re_Pg_DrawCountdown(void)
{
    float r[4];
    int32_t t = GI(0x4d45e0);
    ((uint32_t *)r)[0] = 0x43870000;
    ((uint32_t *)r)[1] = 0x430c0000;
    ((uint32_t *)r)[2] = 0x43b90000;
    ((uint32_t *)r)[3] = 0x43820000;
    DRAW_RECT(r, t < 10 ? 0x4860a0 : t < 20 ? 0x4860b0 : 0x4860c0, 2);
}

/* 0x42ab20: result-screen page 1 tick (arg = pad word): redraw the backdrop, and on a button (0x1010) jump to the 0x96-tick
 * state 4, otherwise count 0x4d48bc down and fall back to state 1 / 30 ticks. */
void __cdecl re_Pg_ResultTick1(uint32_t pad)
{
    CALL(void, __cdecl, 0x42acf0, (void))();
    if (pad & 0x1010) {
        GI(0x4d48bc) = 0x96;
        GI(0x4d48b8) = 4;
        return;
    }
    int32_t n = GI(0x4d48bc) - 1;
    GI(0x4d48bc) = n;
    if (n <= 0) {
        GI(0x4d48bc) = 0x1e;
        GI(0x4d48b8) = 1;
    }
}

/* 0x42ac80: result-screen page 2 tick (arg = pad word): draw backdrop, score boxes, message, rank boxes, blink text; on a button
 * press play sound 0xa01129ff and go to mode 4 (toggling 0x4d45b4) or, if either player has >= 2 credits (0x4d4560 / 0x4d4588),
 * mode 0x16. */
void __cdecl re_Pg_ResultTick2(uint32_t pad)
{
    CALL(void, __cdecl, 0x42acf0, (void))();
    CALL(void, __cdecl, 0x42ad30, (void))();
    CALL(void, __cdecl, 0x42ae50, (void))();
    CALL(void, __cdecl, 0x42ae70, (void))();
    CALL(void, __cdecl, 0x42af10, (void))();
    GI(0x4d48bc) -= 1;
    if (!(pad & 0x1010))
        return;
    CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01129ff);
    if (GI(0x4d4560) < 2 && GI(0x4d4588) < 2) {
        MEM(uint16_t, 0x4cf120) = 4;
        G32(0x4d45b4) = (G32(0x4d45b4) + 1) & 1;
    } else {
        MEM(uint16_t, 0x4cf120) = 0x16;
    }
}

/* 0x42acf0: draw the full-screen rect {0,0,640,480} with text 0x486280. */
void __cdecl re_Pg_ResultBackdrop(void)
{
    float r[4] = {0.0f, 0.0f, 640.0f, 480.0f};
    DRAW_RECT(r, 0x486280, 3);
}

/* 0x42ad30: score boxes: five rects (a header box + two number boxes + two for the zero case). The tens digit of 0x4d45c0 picks the
 * strings: with tens != 0 draw header 0x4862c0 in rect 1, tbl[min(tens,9)] in rect 2 and tbl[units] in rect 3; otherwise header in
 * rect 4 and tbl[units] in rect 5 (tbl = 0x4899c0). */
void __cdecl re_Pg_DrawScoreBoxes(void)
{
    static const uint32_t R[20] = {
        0x43660000, 0x41a00000, 0x43a60000, 0x42a00000,     /* rect 1 */
        0x43a60000, 0x41a00000, 0x43b98000, 0x42a00000,     /* rect 2 */
        0x43b98000, 0x41a00000, 0x43cd0000, 0x42a00000,     /* rect 3 */
        0x43660000, 0x41a00000, 0x43b40000, 0x42a00000,     /* rect 4 */
        0x43b40000, 0x41a00000, 0x43cd0000, 0x42a00000,     /* rect 5 */
    };
    int32_t v = GI(0x4d45c0);
    int32_t tens = v / 10;
    if (tens != 0) {
        DRAW_RECT(&R[0], 0x4862c0, 2);
        if (tens >= 9)
            tens = 9;
        DRAW_RECT(&R[4], G32(0x4899c0 + tens * 4), 2);
        DRAW_RECT(&R[8], G32(0x4899c0 + (GI(0x4d45c0) % 10) * 4), 2);
    } else {
        DRAW_RECT(&R[12], 0x4862c0, 2);
        DRAW_RECT(&R[16], G32(0x4899c0 + (GI(0x4d45c0) % 10) * 4), 2);
    }
}

/* 0x42ae50: draw the current message (rect 0x4d48c0, text 0x4d48c4) when one is set. */
void __cdecl re_Pg_DrawMessage(void)
{
    uint32_t text = G32(0x4d48c4);
    if (text != 0)
        DRAW_RECT(G32(0x4d48c0), text, 2);
}

/* 0x42ae70: the two players' credit-count boxes: tbl[min(credits,9)] (tbl = 0x4899f0) for 0x4d4560 in rect 1 and 0x4d4588 in rect 2. */
void __cdecl re_Pg_DrawRankBoxes(void)
{
    static const uint32_t R[8] = {
        0x43a00000, 0x43b40000, 0x43b90000, 0x43d20000,
        0x44020000, 0x43b40000, 0x440e8000, 0x43d20000,
    };
    int32_t i = GI(0x4d4560) < 10 ? GI(0x4d4560) : 9;
    DRAW_RECT(&R[0], G32(0x4899f0 + i * 4), 2);
    i = GI(0x4d4588) < 10 ? GI(0x4d4588) : 9;
    DRAW_RECT(&R[4], G32(0x4899f0 + i * 4), 2);
}

/* 0x42af10: blinking prompt: text table 0x4b4c08[0x4d48bc % 3] (unsigned) drawn at 0x4b4c68. */
void __cdecl re_Pg_DrawBlinkText(void)
{
    DRAW_RECT(0x4b4c68, G32(0x4b4c08 + (G32(0x4d48bc) % 3) * 4), 2);
}

/* ================================================================================================================== */
/* mode entry / result init chains, clean C. The callees read stale stack, so every function here is built without a frame  */
/* pointer or callee-saved registers (no push of ebx/esi/edi/ebp: those would write dead slots the callees read), and the    */
/* original's tail `jmp` is kept as a sibling call.                                                                          */
/* ================================================================================================================== */
#define LEAF  __attribute__((optimize("omit-frame-pointer", "optimize-sibling-calls")))
#define V0(a) CALL(void, __cdecl, (a), (void))()
#define SETLIGHT(a, b, c) CALL(void, __cdecl, 0x437bc0, (int32_t, int32_t, int32_t))((a), (b), (c))
#define SNDCODE(c) CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define W16(a) MEM(uint16_t, a)

/* 0x4272d0 Pg_SetView(float a, b, c, s16 p4, p5, p6): 0x4db910 = (a - 0x4db8b8) * k, 0x4db914 = (b - 0x4db8bc) * k, 0x4db918 = (c -
 * 0x4db8c0) * k (k = 0x44d7a4) with the sub/mul kept in extended precision, and the 16-bit angle deltas p5/p4/p6 against 0x4db8b2 /
 * 0x4db8b4 / 0x4db8c4, /30, into 0x4db8e2 / 0x4db8e4 / 0x4db8c8. */
/* out = (int16)(v - g) / 30 as the original does it: sub ax, cwd, idiv cx. Only ax/cx/dx are used (memory operands), so GCC needs no
 * callee-saved register and pushes nothing under the return address. */
#ifdef VC2_WASM
#define ANGLE_DELTA30(out, v, g) ((out) = (int16_t)((int16_t)((uint16_t)(v) - (uint16_t)(g)) / 30))
#else
#define ANGLE_DELTA30(out, v, g) \
    __asm__("movw $30,%%cx\n\tmovw %1,%%ax\n\tsubw %2,%%ax\n\tcwtd\n\tidivw %%cx\n\tmovw %%ax,%0" : "=m"(out) : "m"(v), "m"(g) : "eax", "ecx", "edx", "cc")
#endif

LEAF void __cdecl re_Pg_SetView(float a, float b, float c, int32_t p4, int32_t p5, int32_t p6)
{
    long double k = GF(0x44d7a4);
    GF(0x4db910) = (float)(((long double)a - GF(0x4db8b8)) * k);
    GF(0x4db914) = (float)(((long double)b - GF(0x4db8bc)) * k);
    GF(0x4db918) = (float)(((long double)c - GF(0x4db8c0)) * k);
    ANGLE_DELTA30(MEM(int16_t, 0x4db8e2), *(int16_t *)&p5, MEM(int16_t, 0x4db8b2));
    ANGLE_DELTA30(MEM(int16_t, 0x4db8e4), *(int16_t *)&p4, MEM(int16_t, 0x4db8b4));
    ANGLE_DELTA30(MEM(int16_t, 0x4db8c8), *(int16_t *)&p6, MEM(int16_t, 0x4db8c4));
}

/* 0x427180 Pg_ModeTickA: the per-tick chain; when the countdown 0x4d45e0 runs out, back to mode 0xa */
LEAF void __cdecl re_Pg_ModeTickA(void)
{
    int32_t t;
    V0(0x40c7d0); V0(0x429810); V0(0x440cd0); V0(0x41ad60); V0(0x41af70); V0(0x440df0);
    V0(0x401f10); V0(0x431920); V0(0x401000); V0(0x40d300); V0(0x427370); V0(0x41e410);
    t = GI(0x4d45e0);
    GI(0x4d45e0) = t - 1;
    if (t <= 0) {
        V0(0x410770);
        MEM(uint8_t, 0x4cf90f) = 0;
        W16(0x4cf120) = 0xa;
    }
    V0(0x418ad0);
}

/* 0x4270e0 Pg_EnterModeA */
LEAF void __cdecl re_Pg_EnterModeA(void)
{
    const uint16_t *p;
    const uint32_t *q;
    SETLIGHT(0, 0, 0);
    p = (const uint16_t *)(uintptr_t)(G32(0x4d4518) + G32(0x4d45b8) * 8);
    q = (const uint32_t *)(uintptr_t)(G32(0x4d4600) + G32(0x4d45b8) * 12);
    CALL(void, __cdecl, 0x4272d0, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(q[0], q[1], q[2], p[0], p[1], p[2]);
    GI(0x4d4548) = 0;
    GI(0x4d45e0) = 0x1d;
    V0(0x410720);
    GI(0x4d4644) = 0; GI(0x4d4510) = 0; GI(0x4d4548) = 0; GI(0x4d45bc) = 0; GI(0x4d45c8) = 0; GI(0x4d4544) = 0;
    W16(0x4cf120) = 9;
    V0(0x427180);
}

/* 0x4271f0 Pg_EnterModeB: as A with the camera from 0x4d45f4 / 0x4d45c4, then the tick chain inline (mode word 6 at the end) */
LEAF void __cdecl re_Pg_EnterModeB(void)
{
    const uint16_t *p;
    const uint32_t *q;
    int32_t t;
    V0(0x40a990);
    SETLIGHT(0, 0, 0);
    p = (const uint16_t *)(uintptr_t)G32(0x4d45f4);
    q = (const uint32_t *)(uintptr_t)G32(0x4d45c4);
    CALL(void, __cdecl, 0x4272d0, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(q[0], q[1], q[2], p[0], p[1], p[2]);
    GI(0x4d45e0) = 0x1d;
    GI(0x4d4548) = 0;
    W16(0x4cf120) = 0x13;
    V0(0x410720);
    V0(0x40c7d0); V0(0x429810); V0(0x440cd0); V0(0x41ad60); V0(0x41af70); V0(0x440df0);
    V0(0x401f10); V0(0x431920); V0(0x401000); V0(0x40d300); V0(0x41e410);
    t = GI(0x4d45e0);
    GI(0x4d45e0) = t - 1;
    if (t <= 0) {
        V0(0x410770);
        MEM(uint8_t, 0x4cf90f) = 0;
        W16(0x4cf120) = 6;
    }
    V0(0x418ad0);
}

/* 0x42a9b0 Pg_SetPage(page): arm the result page and tail-jump to 0x42a6f0 with the same argument */
LEAF void __cdecl re_Pg_SetPage(uint32_t page)
{
    GI(0x4d509c) = 0;
    G32(0x4d48c8) = 0x4f000000;
    G32(0x4d5098) = page;
    CALL(void, __cdecl, 0x42a6f0, (uint32_t))(page);
}

/* 0x42a9e0 Pg_ResultInit: award the result sound / message for each player that still has lives, then tail-jump to 0x42aad0 */
LEAF void __cdecl re_Pg_ResultInit(void)
{
    SETLIGHT(0, 0, 0);
    CALL(void, __cdecl, 0x445cd0, (uint32_t, uint32_t, uint32_t))(0, 0, 0);
    V0(0x429b20);
    G32(0x4d48c4) = 0;
    if (GI(0x4d4564) > 0) {
        G32(0x4d48c4) = 0x486290;
        G32(0x4d48c0) = 0x489978;
        GI(0x4d4560)++;
        SNDCODE(0xa02904ff);
    }
    if (GI(0x4d458c) > 0) {
        G32(0x4d48c4) = 0x4862a0;
        G32(0x4d48c0) = 0x489988;
        GI(0x4d4588)++;
        SNDCODE(0xa02900ff);
    }
    if (GI(0x4d4564) <= 0 && GI(0x4d458c) <= 0) {
        G32(0x4d48c4) = 0x4862b0;
        G32(0x4d48c0) = 0x489998;
    }
    GI(0x4d48bc) = 0x1e;
    GI(0x4d48b8) = 0;
    GI(0x4d48b4) = 0;
    V0(0x412a40);
    W16(0x4cf120) = 0x15;
    V0(0x42aad0);
}

/* 0x42b350 Pg_Init: Proving Ground one-time setup: a 31-entry sin/cos ring (0x4d46a0.., 12 bytes each: cos*k1, 0, sin*k2), the target
 * pointer tables, the default camera, then mode 3. */
LEAF void __cdecl re_Pg_Init(void)
{
    int32_t i, n;
    if (MEM(uint8_t, 0x4cfbb0) == 0) CALL(void, __cdecl, 0x412690, (uint32_t, uint32_t))(0x2e, 0xf);
    MEM(uint8_t, 0x4cfbb0) = 0;
    SETLIGHT(0, 0, 0);
    CALL(void, __cdecl, 0x445cd0, (uint32_t, uint32_t, uint32_t))(0, 0, 0);
    V0(0x429180);
    for (i = 0; i < 31; i++) {
        int16_t ang = (int16_t)((i * 0x8000) / 0x1e);
        float *r = (float *)(uintptr_t)(0x4d46a0 + i * 12);
        r[0] = (float)(Math_CosLut(ang) * GF(0x44d89c));
        G32(0x4d46a4 + i * 12) = 0;
        r[2] = (float)(Math_SinLut(ang) * GF(0x44d8a4));
    }
    n = GI(0x4d4688);
    for (i = 0; i < n; i++) {
        uint32_t p = G32(0x535700 + i * 4);
        G32(0x4d4880 + i * 4) = *(uint32_t *)(uintptr_t)(p + 4);
        G32(0x4d4660 + i * 4) = p + 0x48;
    }
    G32(0x4db8bc) = 0x42200000;
    W16(0x4db8c4) = 0x2aaa;
    G32(0x4db8b8) = 0;
    G32(0x4db8c0) = 0x43a00000;
    W16(0x4db8b2) = 0xccc;
    W16(0x4db8b4) = 0x8000;
    W16(0x4db8c6) = 0x2aaa;
    W16(0x4d464c) = 0;
    V0(0x441ac0);
    CALL(void, __cdecl, 0x441af0, (uint32_t))(W16(0x4db8b2));
    CALL(void, __cdecl, 0x441c00, (uint32_t))(W16(0x4db8b4));
    CALL(void, __cdecl, 0x441d00, (uint32_t))(W16(0x4db8b6));
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, uint32_t))(0xbf3504f3, 0xbf3504f3, 0, 0x4cf270);
    V0(0x441a70);
    G32(0x4d4650) = 0;
    G32(0x4d4690) = 0;
    W16(0x4cf120) = 3;
    G32(0x4d48a8) = 0;
    V0(0x42b4d0);
}

