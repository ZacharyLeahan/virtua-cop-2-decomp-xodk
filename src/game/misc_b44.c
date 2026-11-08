/* Lane MISC batch misc-b44 (proving-ground coverage): the net-play sync packet builders 0x41e2f0..0x41e750, the proving-ground
 * mode entry / tick chain 0x4270e0..0x427370, and the result-screen init / draw helpers 0x42a9b0..0x42b350.
 *
 *  - 0x4dd150/0x4dd154 are the two received sync words, 0x4dd158 the word we send; bits 0..7 = player id (word 0x4cf120 low byte), 8..11 =
 *    packet kind (2, 3, 4, 5), 12.. = payload, bit 31 = valid. 0x489d8c != 0 means a real link, 0x489d88 picks which word is the source.
 *  - 0x4459d0 is the screen-rect draw: (float rect[4], text, 2/3) cdecl. The rects are 4 floats {x0,y0,x1,y1}.
 *  - Functions that call a chain of mode helpers and draw routines (0x4270e0, 0x427180, 0x4271f0, 0x42a9b0, 0x42a9e0, 0x42b350) are
 *    verbatim naked ports at the original frame depth (generated from the disassembly, extract/tmp/b44/gen.py): the callees read
 *    stale stack, as in misc_fix3.c. The rest are plain C.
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

/* 0x4272d0 Pg_SetView(float a, b, c, s16 p4, p5, p6) is a verbatim naked port below: a C version pushes ebx into the dead slot under
 * its return address and diverged the draw stream (2 polys missing, state identical) at proving-ground t1004. The original sets
 * 0x4db910 = (b - 0x4db8bc) * k, 0x4db914 = (a - 0x4db8b8) * k, 0x4db918 = (c - 0x4db8c0) * k (k = 0x44d7a4) and the 16-bit angle
 * deltas p5/p4/p6 against 0x4db8b2 / 0x4db8b4 / 0x4db8c4, /30, into 0x4db8e2 / 0x4db8e4 / 0x4db8c8. */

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
/* verbatim naked ports (stale-stack callees)                                                                         */
/* ================================================================================================================== */
/* absolute call targets in the EXE (indirect calls keep every register untouched) */
__asm__(".data\n\t"
    ".align 4\n\tb44_401000: .long 0x401000\n\t"
    ".align 4\n\tb44_401f10: .long 0x401f10\n\t"
    ".align 4\n\tb44_404ea0: .long 0x404ea0\n\t"
    ".align 4\n\tb44_404f20: .long 0x404f20\n\t"
    ".align 4\n\tb44_4050c0: .long 0x4050c0\n\t"
    ".align 4\n\tb44_40a990: .long 0x40a990\n\t"
    ".align 4\n\tb44_40c7d0: .long 0x40c7d0\n\t"
    ".align 4\n\tb44_40d300: .long 0x40d300\n\t"
    ".align 4\n\tb44_410720: .long 0x410720\n\t"
    ".align 4\n\tb44_410770: .long 0x410770\n\t"
    ".align 4\n\tb44_412690: .long 0x412690\n\t"
    ".align 4\n\tb44_412a40: .long 0x412a40\n\t"
    ".align 4\n\tb44_418ad0: .long 0x418ad0\n\t"
    ".align 4\n\tb44_41ad60: .long 0x41ad60\n\t"
    ".align 4\n\tb44_41af70: .long 0x41af70\n\t"
    ".align 4\n\tb44_41e410: .long 0x41e410\n\t"
    ".align 4\n\tb44_427180: .long 0x427180\n\t"
    ".align 4\n\tb44_4272d0: .long 0x4272d0\n\t"
    ".align 4\n\tb44_427370: .long 0x427370\n\t"
    ".align 4\n\tb44_429180: .long 0x429180\n\t"
    ".align 4\n\tb44_429810: .long 0x429810\n\t"
    ".align 4\n\tb44_429b20: .long 0x429b20\n\t"
    ".align 4\n\tb44_42a6f0: .long 0x42a6f0\n\t"
    ".align 4\n\tb44_42aad0: .long 0x42aad0\n\t"
    ".align 4\n\tb44_42b4d0: .long 0x42b4d0\n\t"
    ".align 4\n\tb44_431920: .long 0x431920\n\t"
    ".align 4\n\tb44_431ee0: .long 0x431ee0\n\t"
    ".align 4\n\tb44_437bc0: .long 0x437bc0\n\t"
    ".align 4\n\tb44_440cd0: .long 0x440cd0\n\t"
    ".align 4\n\tb44_440df0: .long 0x440df0\n\t"
    ".align 4\n\tb44_441a70: .long 0x441a70\n\t"
    ".align 4\n\tb44_441ac0: .long 0x441ac0\n\t"
    ".align 4\n\tb44_441af0: .long 0x441af0\n\t"
    ".align 4\n\tb44_441c00: .long 0x441c00\n\t"
    ".align 4\n\tb44_441d00: .long 0x441d00\n\t"
    ".align 4\n\tb44_445cd0: .long 0x445cd0\n\t"
    ".text\n\t");

/* verbatim port of the original at 0x004272d0 */
__attribute__((naked)) void re_Pg_SetView(void)
{
    __asm__ volatile(
        "flds   0x4(%esp)\n\t"
        "fsubs  0x4db8b8\n\t"
        "flds   0x8(%esp)\n\t"
        "fsubs  0x4db8bc\n\t"
        "fxch   %st(1)\n\t"
        "fmuls  0x44d7a4\n\t"
        "flds   0xc(%esp)\n\t"
        "fsubs  0x4db8c0\n\t"
        "fxch   %st(2)\n\t"
        "fmuls  0x44d7a4\n\t"
        "fxch   %st(1)\n\t"
        "fstps  0x4db910\n\t"
        "fstps  0x4db914\n\t"
        "fmuls  0x44d7a4\n\t"
        "mov    0x14(%esp),%ax\n\t"
        "fstps  0x4db918\n\t"
        "sub    0x4db8b2,%ax\n\t"
        "mov    $0x1e,%cx\n\t"
        "cwtd\n\t"
        "idiv   %cx\n\t"
        "mov    %ax,0x4db8e2\n\t"
        "mov    0x10(%esp),%ax\n\t"
        "sub    0x4db8b4,%ax\n\t"
        "cwtd\n\t"
        "idiv   %cx\n\t"
        "mov    %ax,0x4db8e4\n\t"
        "mov    0x18(%esp),%ax\n\t"
        "sub    0x4db8c4,%ax\n\t"
        "cwtd\n\t"
        "idiv   %cx\n\t"
        "mov    %ax,0x4db8c8\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x004270e0 */
__attribute__((naked)) void re_Pg_EnterModeA(void)
{
    __asm__ volatile(
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "xor    %esi,%esi\n\t"
        "push   %esi\n\t"
        "push   %esi\n\t"
        "push   %esi\n\t"
        "call *b44_437bc0\n\t"
        "movl $0x4270ec,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    0x4d45b8,%edx\n\t"
        "mov    0x4d4518,%eax\n\t"
        "mov    0x4d45b8,%ecx\n\t"
        "mov    0x4d4600,%ebx\n\t"
        "nop\n\t"
        "lea    (%ecx,%ecx,2),%ecx\n\t"
        "lea    (%eax,%edx,8),%edx\n\t"
        "mov    0x4(%edx),%ax\n\t"
        "lea    (%ebx,%ecx,4),%ecx\n\t"
        "mov    0x2(%edx),%bx\n\t"
        "push   %eax\n\t"
        "mov    (%edx),%dx\n\t"
        "push   %ebx\n\t"
        "push   %edx\n\t"
        "mov    0x8(%ecx),%eax\n\t"
        "push   %eax\n\t"
        "mov    0x4(%ecx),%ebx\n\t"
        "push   %ebx\n\t"
        "mov    (%ecx),%ecx\n\t"
        "push   %ecx\n\t"
        "call *b44_4272d0\n\t"
        "movl $0x42712e,-4(%esp)\n\t"
        "add    $0x18,%esp\n\t"
        "mov    %esi,0x4d4548\n\t"
        "movl   $0x1d,0x4d45e0\n\t"
        "call *b44_410720\n\t"
        "movl $0x427146,-4(%esp)\n\t"
        "mov    %esi,0x4d4644\n\t"
        "mov    %esi,0x4d4510\n\t"
        "mov    %esi,0x4d4548\n\t"
        "mov    %esi,0x4d45bc\n\t"
        "mov    %esi,0x4d45c8\n\t"
        "mov    %esi,0x4d4544\n\t"
        "movw   $0x9,0x4cf120\n\t"
        "call *b44_427180\n\t"
        "movl $0x427178,-4(%esp)\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x00427180 */
__attribute__((naked)) void re_Pg_ModeTickA(void)
{
    __asm__ volatile(
        "call *b44_40c7d0\n\t"
        "movl $0x427185,-4(%esp)\n\t"
        "call *b44_429810\n\t"
        "movl $0x42718a,-4(%esp)\n\t"
        "call *b44_440cd0\n\t"
        "movl $0x42718f,-4(%esp)\n\t"
        "call *b44_41ad60\n\t"
        "movl $0x427194,-4(%esp)\n\t"
        "call *b44_41af70\n\t"
        "movl $0x427199,-4(%esp)\n\t"
        "call *b44_440df0\n\t"
        "movl $0x42719e,-4(%esp)\n\t"
        "call *b44_401f10\n\t"
        "movl $0x4271a3,-4(%esp)\n\t"
        "call *b44_431920\n\t"
        "movl $0x4271a8,-4(%esp)\n\t"
        "call *b44_401000\n\t"
        "movl $0x4271ad,-4(%esp)\n\t"
        "call *b44_40d300\n\t"
        "movl $0x4271b2,-4(%esp)\n\t"
        "call *b44_427370\n\t"
        "movl $0x4271b7,-4(%esp)\n\t"
        "call *b44_41e410\n\t"
        "movl $0x4271bc,-4(%esp)\n\t"
        "mov    0x4d45e0,%ecx\n\t"
        "mov    %ecx,%eax\n\t"
        "dec    %ecx\n\t"
        "mov    %ecx,0x4d45e0\n\t"
        "test   %eax,%eax\n\t"
        "jg .L4271e4\n\t"
        "call *b44_410770\n\t"
        "movl $0x4271d4,-4(%esp)\n\t"
        "movb   $0x0,0x4cf90f\n\t"
        "movw   $0xa,0x4cf120\n\t"
        ".L4271e4:\n\tjmp *b44_418ad0\n\t"
    );
}

/* verbatim port of the original at 0x004271f0 */
__attribute__((naked)) void re_Pg_EnterModeB(void)
{
    __asm__ volatile(
        "call *b44_40a990\n\t"
        "movl $0x4271f5,-4(%esp)\n\t"
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "call *b44_437bc0\n\t"
        "movl $0x427200,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    0x4d45f4,%eax\n\t"
        "mov    0x4(%eax),%ax\n\t"
        "mov    0x4d45f4,%ecx\n\t"
        "mov    0x2(%ecx),%dx\n\t"
        "push   %eax\n\t"
        "mov    (%ecx),%ax\n\t"
        "push   %edx\n\t"
        "push   %eax\n\t"
        "mov    0x4d45c4,%edx\n\t"
        "mov    0x8(%edx),%ecx\n\t"
        "mov    0x4(%edx),%eax\n\t"
        "push   %ecx\n\t"
        "push   %eax\n\t"
        "mov    (%edx),%ecx\n\t"
        "push   %ecx\n\t"
        "call *b44_4272d0\n\t"
        "movl $0x427232,-4(%esp)\n\t"
        "movl   $0x1d,0x4d45e0\n\t"
        "movl   $0x0,0x4d4548\n\t"
        "movw   $0x13,0x4cf120\n\t"
        "add    $0x18,%esp\n\t"
        "call *b44_410720\n\t"
        "movl $0x427257,-4(%esp)\n\t"
        "jmp .L427260\n\t"
        "int3\n\t"
        "int3\n\t"
        "int3\n\t"
        "int3\n\t"
        ".L427260:\n\tcall *b44_40c7d0\n\t"
        "movl $0x427265,-4(%esp)\n\t"
        "call *b44_429810\n\t"
        "movl $0x42726a,-4(%esp)\n\t"
        "call *b44_440cd0\n\t"
        "movl $0x42726f,-4(%esp)\n\t"
        "call *b44_41ad60\n\t"
        "movl $0x427274,-4(%esp)\n\t"
        "call *b44_41af70\n\t"
        "movl $0x427279,-4(%esp)\n\t"
        "call *b44_440df0\n\t"
        "movl $0x42727e,-4(%esp)\n\t"
        "call *b44_401f10\n\t"
        "movl $0x427283,-4(%esp)\n\t"
        "call *b44_431920\n\t"
        "movl $0x427288,-4(%esp)\n\t"
        "call *b44_401000\n\t"
        "movl $0x42728d,-4(%esp)\n\t"
        "call *b44_40d300\n\t"
        "movl $0x427292,-4(%esp)\n\t"
        "call *b44_41e410\n\t"
        "movl $0x427297,-4(%esp)\n\t"
        "mov    0x4d45e0,%ecx\n\t"
        "mov    %ecx,%eax\n\t"
        "dec    %ecx\n\t"
        "mov    %ecx,0x4d45e0\n\t"
        "test   %eax,%eax\n\t"
        "jg .L4272bf\n\t"
        "call *b44_410770\n\t"
        "movl $0x4272af,-4(%esp)\n\t"
        "movb   $0x0,0x4cf90f\n\t"
        "movw   $0x6,0x4cf120\n\t"
        ".L4272bf:\n\tjmp *b44_418ad0\n\t"
    );
}

/* verbatim port of the original at 0x0042a9b0 */
__attribute__((naked)) void re_Pg_SetPage(void)
{
    __asm__ volatile(
        "movl   $0x0,0x4d509c\n\t"
        "movl   $0x4f000000,0x4d48c8\n\t"
        "mov    0x4(%esp),%eax\n\t"
        "mov    %eax,0x4d5098\n\t"
        "jmp *b44_42a6f0\n\t"
    );
}

/* verbatim port of the original at 0x0042a9e0 */
__attribute__((naked)) void re_Pg_ResultInit(void)
{
    __asm__ volatile(
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "call *b44_437bc0\n\t"
        "movl $0x42a9eb,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "push   $0x0\n\t"
        "call *b44_445cd0\n\t"
        "movl $0x42a9f9,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *b44_429b20\n\t"
        "movl $0x42aa01,-4(%esp)\n\t"
        "movl   $0x0,0x4d48c4\n\t"
        "mov    0x4d4564,%ecx\n\t"
        "test   %ecx,%ecx\n\t"
        "jle .L42aa41\n\t"
        "mov    0x4d4560,%eax\n\t"
        "push   $0xa02904ff\n\t"
        "movl   $0x486290,0x4d48c4\n\t"
        "movl   $0x489978,0x4d48c0\n\t"
        "inc    %eax\n\t"
        "mov    %eax,0x4d4560\n\t"
        "call *b44_431ee0\n\t"
        "movl $0x42aa3e,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L42aa41:\n\tmov    0x4d458c,%eax\n\t"
        "test   %eax,%eax\n\t"
        "jle .L42aa76\n\t"
        "mov    0x4d4588,%eax\n\t"
        "push   $0xa02900ff\n\t"
        "movl   $0x4862a0,0x4d48c4\n\t"
        "movl   $0x489988,0x4d48c0\n\t"
        "inc    %eax\n\t"
        "mov    %eax,0x4d4588\n\t"
        "call *b44_431ee0\n\t"
        "movl $0x42aa73,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L42aa76:\n\tmov    0x4d4564,%eax\n\t"
        "test   %eax,%eax\n\t"
        "jg .L42aa9c\n\t"
        "mov    0x4d458c,%eax\n\t"
        "test   %eax,%eax\n\t"
        "jg .L42aa9c\n\t"
        "movl   $0x4862b0,0x4d48c4\n\t"
        "movl   $0x489998,0x4d48c0\n\t"
        ".L42aa9c:\n\tmovl   $0x1e,0x4d48bc\n\t"
        "xor    %eax,%eax\n\t"
        "mov    %eax,0x4d48b8\n\t"
        "mov    %eax,0x4d48b4\n\t"
        "call *b44_412a40\n\t"
        "movl $0x42aab7,-4(%esp)\n\t"
        "movw   $0x15,0x4cf120\n\t"
        "jmp *b44_42aad0\n\t"
    );
}

/* verbatim port of the original at 0x0042b350 */
__attribute__((naked)) void re_Pg_Init(void)
{
    __asm__ volatile(
        "push   %ebx\n\t"
        "mov    0x4cfbb0,%al\n\t"
        "push   %esi\n\t"
        "test   %al,%al\n\t"
        "push   %edi\n\t"
        "push   %ebp\n\t"
        "jne .L42b369\n\t"
        "push   $0xf\n\t"
        "push   $0x2e\n\t"
        "call *b44_412690\n\t"
        "movl $0x42b366,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        ".L42b369:\n\txor    %ebx,%ebx\n\t"
        "push   %ebx\n\t"
        "mov    %bl,0x4cfbb0\n\t"
        "push   %ebx\n\t"
        "push   %ebx\n\t"
        "call *b44_437bc0\n\t"
        "movl $0x42b379,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "mov    $0x4d46a0,%esi\n\t"
        "xor    %edi,%edi\n\t"
        "nop\n\t"
        "push   %ebx\n\t"
        "push   %ebx\n\t"
        "push   %ebx\n\t"
        "call *b44_445cd0\n\t"
        "movl $0x42b38c,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *b44_429180\n\t"
        "movl $0x42b394,-4(%esp)\n\t"
        "jmp .L42b399\n\t"
        ".L42b396:\n\tfstps  -0x4(%esi)\n\t"
        ".L42b399:\n\tmov    $0x1e,%ecx\n\t"
        "mov    %ebx,%eax\n\t"
        "cltd\n\t"
        "idiv   %ecx\n\t"
        "mov    %ax,%bp\n\t"
        "push   %ebp\n\t"
        "call *b44_404f20\n\t"
        "movl $0x42b3ac,-4(%esp)\n\t"
        "fmuls  0x44d89c\n\t"
        "add    $0x4,%esp\n\t"
        "add    $0xc,%esi\n\t"
        "add    $0x8000,%ebx\n\t"
        "push   %ebp\n\t"
        "fstps  -0xc(%esi)\n\t"
        "mov    %edi,-0x8(%esi)\n\t"
        "call *b44_4050c0\n\t"
        "movl $0x42b3ca,-4(%esp)\n\t"
        "fmuls  0x44d8a4\n\t"
        "add    $0x4,%esp\n\t"
        "cmp    $0xf8000,%ebx\n\t"
        "jl .L42b396\n\t"
        "fstps  -0x4(%esi)\n\t"
        "mov    0x4d4688,%eax\n\t"
        "test   %eax,%eax\n\t"
        "jle .L42b409\n\t"
        "xor    %edx,%edx\n\t"
        "mov    %eax,%ecx\n\t"
        ".L42b3eb:\n\tmov    0x535700(%edx),%eax\n\t"
        "add    $0x4,%edx\n\t"
        "mov    0x4(%eax),%esi\n\t"
        "add    $0x48,%eax\n\t"
        "dec    %ecx\n\t"
        "mov    %esi,0x4d487c(%edx)\n\t"
        "mov    %eax,0x4d465c(%edx)\n\t"
        "jne .L42b3eb\n\t"
        ".L42b409:\n\tmovl   $0x42200000,0x4db8bc\n\t"
        "xor    %esi,%esi\n\t"
        "mov    $0x2aaa,%eax\n\t"
        "mov    %ax,0x4db8c4\n\t"
        "mov    %esi,0x4db8b8\n\t"
        "movl   $0x43a00000,0x4db8c0\n\t"
        "movw   $0xccc,0x4db8b2\n\t"
        "movw   $0x8000,0x4db8b4\n\t"
        "mov    %ax,0x4db8c6\n\t"
        "mov    %si,0x4d464c\n\t"
        "call *b44_441ac0\n\t"
        "movl $0x42b454,-4(%esp)\n\t"
        "mov    0x4db8b2,%ax\n\t"
        "push   %eax\n\t"
        "call *b44_441af0\n\t"
        "movl $0x42b460,-4(%esp)\n\t"
        "mov    0x4db8b4,%ax\n\t"
        "add    $0x4,%esp\n\t"
        "push   %eax\n\t"
        "call *b44_441c00\n\t"
        "movl $0x42b46f,-4(%esp)\n\t"
        "mov    0x4db8b6,%ax\n\t"
        "add    $0x4,%esp\n\t"
        "push   %eax\n\t"
        "call *b44_441d00\n\t"
        "movl $0x42b47e,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x4cf270\n\t"
        "push   %esi\n\t"
        "push   $0xbf3504f3\n\t"
        "push   $0xbf3504f3\n\t"
        "call *b44_404ea0\n\t"
        "movl $0x42b496,-4(%esp)\n\t"
        "add    $0x10,%esp\n\t"
        "call *b44_441a70\n\t"
        "movl $0x42b49e,-4(%esp)\n\t"
        "mov    %esi,0x4d4650\n\t"
        "mov    %esi,0x4d4690\n\t"
        "movw   $0x3,0x4cf120\n\t"
        "mov    %esi,0x4d48a8\n\t"
        "call *b44_42b4d0\n\t"
        "movl $0x42b4be,-4(%esp)\n\t"
        "pop    %ebp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "ret\n\t"
    );
}
