/* Lane MISC batch misc-b43 (proving-ground coverage): 19 functions that only run in the Proving Ground recording (game modes 0xb/0xc).
 *
 *  - 0x401000..0x4014f0: HUD helpers drawn through Gfx_DrawSprite (0x4459d0, (rect*, attr*, 2)) / Gfx_DrawSaturnRect (0x445820):
 *    life icons, life gauges, the mm:ss style digit counter, flash overlay, target marker and the corner frame.
 *  - 0x409500, 0x416a40, 0x416bb0, 0x417a20, 0x417a50: Proving Ground mode / setup code, plain C built with LEAF (no frame pointer, tail
 *    `jmp 0x418ad0` kept as a sibling call). 0x416a40 is a small asm call skeleton around two C helpers (see there).
 *  - x87: 0x401420 and 0x4110b0 keep the intermediate sums in long double (the originals never round them before the store). */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include <string.h>
#include "sys.h"

#define MEM32(a)  MEM(int32_t, a)
#define SPR(d, s) Gfx_DrawSprite((const float *)(uintptr_t)(d), (const uint16_t *)(uintptr_t)(s), 2)
#define KF(a)     MEM(float, a)
#define TICK      MEM(uint32_t, 0x4dcdb4)

#define LEAF  __attribute__((optimize("omit-frame-pointer", "optimize-sibling-calls")))   /* no frame pointer: the callees read stale stack */
#define V0(a) CALL(void, __cdecl, (a), (void))()
#define SETLIGHT(a, b, c) CALL(void, __cdecl, 0x437bc0, (int32_t, int32_t, int32_t))((a), (b), (c))
#define SNDCODE(c) CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define W16(a) MEM(uint16_t, a)
#define G32(a) MEM(uint32_t, a)
#define GI(a)  MEM(int32_t, a)
#define GF(a)  MEM(float, a)
#define RAND() CALL(int32_t, __cdecl, 0x4050b0, (void))()

/* 0x401000 Pg_DrawLivesIcons: up to 5 life icons per player (0x44f020.. for player 1 from 0x4d4564, 0x44f130.. for player 2 from
 * 0x4d458c), 16 bytes apart. Player 1's icon blinks (0x4861b0 / 0x4861c0 every other tick) in mode 0xb when 0x4d45e4 is set. */
void __cdecl re_Pg_DrawLivesIcons(void)
{
    int32_t n = MEM32(0x4d4564);
    uint32_t src, dst;
    if (n >= 5) n = 5;
    if (MEM32(0x4d45e4) == 0 || MEM(uint16_t, 0x4cf120) != 0xb)
        src = 0x4861b0;
    else
        src = (TICK & 1) ? 0x4861b0 : 0x4861c0;
    for (dst = 0x44f020; n > 0; n--, dst += 0x10) SPR(dst, src);

    n = MEM32(0x4d458c);
    if (n >= 5) n = 5;
    for (dst = 0x44f130; n > 0; n--, dst += 0x10) SPR(dst, 0x4861b0);
}

/* one life gauge: `cur` full cells (0x4860f0), up to `max` empty ones (0x486100), then a half/partial cell for kind 1 / 2 */
static void life_gauge(int32_t max, int32_t cur, int32_t kind, uint32_t base)
{
    int32_t full = 0, n;
    uint32_t dst;
    if (max >= 10) max = 10;
    if (cur >= 10) cur = 10;
    if (cur > 0) {
        for (dst = base, n = cur; n != 0; n--, dst += 0x10) SPR(dst, 0x4860f0);
        full = cur;
    }
    if (full < max) {
        n = max - full;
        dst = base + full * 0x10;
        full += n;
        for (; n != 0; n--, dst += 0x10) SPR(dst, 0x486100);
    }
    if (kind == 1)
        SPR(base + full * 0x10, 0x486110);
    else if (kind == 2)
        SPR(base + full * 0x10, 0x486120);
}

/* 0x4010d0 Pg_DrawLifeGauges: player 1 (only when 0x489d8c, i.e. two-player layout: 0x4d4568 max, 0x4d456c cur, 0x4d4570 kind, row at
 * 0x44f070) and player 2 (0x4d4590/0x4d4594/0x4d4598, row at 0x44f180) */
void __cdecl re_Pg_DrawLifeGauges(void)
{
    if (MEM32(0x489d8c) != 0) life_gauge(MEM32(0x4d4568), MEM32(0x4d456c), MEM32(0x4d4570), 0x44f070);
    life_gauge(MEM32(0x4d4590), MEM32(0x4d4594), MEM32(0x4d4598), 0x44f180);
}

/* 0x401240 Pg_DrawTimeDigits(t): t in hundredths; digit sprites from the table of pointers at 0x44f2a0 (index 10 = separator) for
 * "TT:TT" at 0x44f240..0x44f280 (the tens digit of the first pair is omitted when 0), then the status icon at 0x44f290 */
void __cdecl re_Pg_DrawTimeDigits(int32_t t)
{
    int32_t h = t / 100;
    int32_t r = t % 100;
    if (h / 10 != 0) SPR(0x44f240, MEM(uint32_t, 0x44f2a0 + ((h / 10) % 10) * 4));
    SPR(0x44f250, MEM(uint32_t, 0x44f2a0 + (h % 10) * 4));
    SPR(0x44f260, MEM(uint32_t, 0x44f2c8));
    SPR(0x44f270, MEM(uint32_t, 0x44f2a0 + (r / 10) * 4));
    SPR(0x44f280, MEM(uint32_t, 0x44f2a0 + (r % 10) * 4));
    if (MEM(uint8_t, MEM(uint32_t, 0x786aa0) + 1) == 0)
        SPR(0x44f290, 0x486180);
    else
        SPR(0x44f290, 0x486190);
}

/* 0x401340 Pg_DrawFlash: while 0x4d4548 is set, odd value: draw the flash rect (192,112)-(448,368) and clear the light; even: dim it */
void __cdecl re_Pg_DrawFlash(void)
{
    uint32_t r[4] = { 0x43400000, 0x42e00000, 0x43e00000, 0x43b80000 };
    uint32_t f = MEM(uint32_t, 0x4d4548);
    if (f != 0) {
        if (f & 1) {
            SPR(r, 0x461f50);
            Gfx_SetLight(0, 0, 0);
            return;
        }
        Gfx_SetLight(0x40, -0x40, -0x40);
    }
}

/* 0x4013b0 Pg_DrawBackdrop: the fixed rect (192,112)-(448,368) with attr 0x461f50 */
void __cdecl re_Pg_DrawBackdrop(void)
{
    uint32_t r[4] = { 0x43400000, 0x42e00000, 0x43e00000, 0x43b80000 };
    SPR(r, 0x461f50);
}

/* 0x4013f0 Pg_DrawTimeFromTicks: ticks (0x4d453c) at 30/s -> hundredths -> Pg_DrawTimeDigits */
void __cdecl re_Pg_DrawTimeFromTicks(void)
{
    re_Pg_DrawTimeDigits((MEM32(0x4d453c) * 100) / 0x1e);
}

/* 0x401420 Pg_DrawTargetMarker: clear 0x4d45f8; find the first live object (0x52bbe0 + n*0x5d0, 10 slots; +0 set, +0x4ce == 7, +0xa0 set)
 * and, on odd ticks, draw a box around its screen position (+0x98,+0x9c) with Gfx_DrawSaturnRect; 0x4d45f8 = 1 when found. */
void __cdecl re_Pg_DrawTargetMarker(void)
{
    uint8_t *p;
    float rect[4];
    MEM32(0x4d45f8) = 0;
    for (p = (uint8_t *)0x52bbe0; p < (uint8_t *)0x52f600; p += 0x5d0) {
        if (p[0] != 0 && p[0x4ce] == 7 && p[0xa0] != 0) {
            long double a = (long double)*(float *)(p + 0x98) + KF(0x44d010);
            long double b = (long double)*(float *)(p + 0x9c) + KF(0x44d014);
            rect[0] = (float)(a - KF(0x44d018));
            rect[2] = (float)(a + KF(0x44d018));
            rect[1] = (float)(b - KF(0x44d01c));
            rect[3] = (float)(b - KF(0x44d018));
            if (TICK & 1) Gfx_DrawSaturnRect(rect, (const uint16_t *)0x486270, 2);
            MEM32(0x4d45f8) = 1;
            return;
        }
    }
}

/* 0x4014f0 Pg_DrawCornerFrame: while 0x4d45e4 is set, four 60x60 corner sprites of the 640x480 screen (attr tables 0x4861d0.. on odd
 * ticks, 0x486210.. on even ones) and a sound cue (0xa02902ff) every 16th call of the counter at 0x44f2cc; counter reset otherwise */
void __cdecl re_Pg_DrawCornerFrame(void)
{
    static const uint32_t init[16] = {
        0, 0, 0x42700000, 0x42700000,   0x44110000, 0, 0x44200000, 0x42700000,
        0, 0x43d20000, 0x42700000, 0x43f00000,   0x44110000, 0x43d20000, 0x44200000, 0x43f00000 };
    uint32_t v[16];
    uint32_t odd, n;
    memcpy(v, init, sizeof v);
    if (MEM32(0x4d45e4) == 0) {
        MEM32(0x44f2cc) = 0;
        return;
    }
    odd = TICK & 1;
    SPR(&v[0], odd ? 0x4861f0 : 0x486230);
    SPR(&v[4], odd ? 0x4861d0 : 0x486210);
    SPR(&v[8], odd ? 0x486200 : 0x486240);
    SPR(&v[12], odd ? 0x4861e0 : 0x486220);
    n = MEM(uint32_t, 0x44f2cc);
    if ((n & 0xf) == 0) {
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa02902ff);
        n = MEM(uint32_t, 0x44f2cc);
    }
    MEM(uint32_t, 0x44f2cc) = n + 1;
}

/* 0x40a8c0 Tex_UploadFromMemory(a1..a5, slot): release the slot's two GlobalAlloc'd blocks (slot * 32 + 0x52f610 / +4, through the
 * EXE's IAT GlobalFree), call the HGL upload slot (0x52b868, stdcall) and remember the six arguments in the slot record. Returns a3
 * (eax is left holding it). */
uint32_t __cdecl re_Tex_UploadFromMemory(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t slot)
{
    uint8_t *ent = (uint8_t *)(uintptr_t)(0x52f610 + (slot << 5));
    BOOL (__stdcall *gfree)(void *) = (BOOL (__stdcall *)(void *))(uintptr_t)MEM(uint32_t, 0x8072f4);
    if (*(void **)(ent + 0)) { gfree(*(void **)(ent + 0)); *(void **)(ent + 0) = 0; }
    if (*(void **)(ent + 4)) { gfree(*(void **)(ent + 4)); *(void **)(ent + 4) = 0; }
    ((void (__stdcall *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(uintptr_t)MEM(uint32_t, 0x52b868))(a1, a2, a3, a4, a5, slot);
    *(uint32_t *)(ent + 8) = a1;
    *(uint32_t *)(ent + 0xc) = a2;
    *(uint32_t *)(ent + 0x10) = a3;
    *(uint32_t *)(ent + 0x14) = a4;
    *(uint32_t *)(ent + 0x18) = a5;
    *(uint32_t *)(ent + 0x1c) = slot;
    return a3;
}

/* 0x4110b0 Menu_DrawCursorPair: two sprites whose rects are computed from the selection index 0x4cebc8 (rows 4 - sel and sel + 4):
 * A = K0*i + K1, B = i*K2 + K3, rect = { K5 - K4*A, K6/K7 - K4*B, A + rect.x, B + rect.y } with the constants at 0x44d2b8..0x44d2d4.
 * A and B stay unrounded (long double) until the stores, like the original's x87 stack. */
static void cursor_rect(int32_t i, float k6, uint32_t attr)
{
    float r[4];
    long double fi = (long double)i;
    long double A = (long double)KF(0x44d2b8) * fi + KF(0x44d2bc);
    long double B = fi * KF(0x44d2c0) + KF(0x44d2c4);
    r[0] = (float)(KF(0x44d2cc) - (long double)KF(0x44d2c8) * A);
    r[1] = (float)(k6 - (long double)KF(0x44d2c8) * B);
    r[2] = (float)(A + r[0]);
    r[3] = (float)(B + r[1]);
    Gfx_DrawSprite(r, (const uint16_t *)(uintptr_t)attr, 0);
}
void __cdecl re_Menu_DrawCursorPair(void)
{
    cursor_rect(4 - MEM32(0x4cebc8), KF(0x44d2d0), 0x46f788);
    cursor_rect(MEM32(0x4cebc8) + 4, KF(0x44d2d4), 0x46f7a8);
}

/* 0x411310 Mode_ExitToTitle: player 1 state 2, flag 1, 0x4cf1b4 = 0xb, mode 0 */
void __cdecl re_Mode_ExitToTitle(void)
{
    MEM(uint8_t, 0x4cf1c1) = 2;
    MEM(uint8_t, 0x4cf205) = 1;
    MEM(uint16_t, 0x4cf1b4) = 0xb;
    MEM(uint16_t, 0x4cf120) = 0;
}

/* 0x41bfd0 Stage_CopySeed: 0x4ea1f8 = 0x4d4554 (value also left in eax) */
uint32_t __cdecl re_Stage_CopySeed(void)
{
    uint32_t v = MEM(uint32_t, 0x4d4554);
    MEM(uint32_t, 0x4ea1f8) = v;
    return v;
}

/* 0x417d70 Pg_CheckAllDone: counts the entries (8 bytes apart from 0x52b330, int16 count at 0x52b43e) whose first byte is 1;
 * with none left sets 0x4d4510 */
void __cdecl re_Pg_CheckAllDone(void)
{
    int32_t n = MEM(int16_t, 0x52b43e), live = 0;
    const uint8_t *e = (const uint8_t *)0x52b330;
    for (; n > 0; n--, e += 8)
        if (*e == 1) live++;
    if (live == 0) MEM32(0x4d4510) = 1;
}

/* 0x41e230 Net_SyncWord(a): net-play stage-sync check. With 0x489d8c clear returns a. Otherwise builds
 * (a & 0xff) << 12 | mode | 0x80000100 into 0x4dd158 and compares the two peer words 0x4dd150 / 0x4dd154 (low 12 bits and bit 31)
 * with it; any mismatch returns 0 (the first one also wsprintfA's a debug line into a local buffer), a match returns the merged
 * ((peer150 & 0xff000) >> 8 | peer154 & 0xff000) >> 4. */
uint32_t __cdecl re_Net_SyncWord(uint32_t a)
{
    char buf[0x50];
    uint32_t mode, mine, other, peer;
    if (MEM32(0x489d8c) == 0) return a;
    mode = MEM(uint16_t, 0x4cf120) & 0xff;
    peer = MEM(uint32_t, 0x4dd154) & 0x80000fff;
    mine = ((a & 0xff) << 12) | mode | 0x80000100;
    mode |= 0x80000100;
    MEM(uint32_t, 0x4dd158) = mine;
    other = MEM(uint32_t, 0x4dd150) & 0x80000fff;
    if (peer != other) {
        ((int (__cdecl *)(char *, const char *, ...))(uintptr_t)MEM(uint32_t, 0x807458))(buf, (const char *)0x475cf4, MEM(uint32_t, 0x4dd150), MEM(uint32_t, 0x4dd154));
        return 0;
    }
    if (mode != other) return 0;
    if (mode != peer) return 0;
    return (((MEM(uint32_t, 0x4dd150) & 0xff000) >> 8) | (MEM(uint32_t, 0x4dd154) & 0xff000)) >> 4;
}



/* 0x417a50 Pg_SpawnTargets(n): lay out the Proving Ground targets for the stage. Shuffles the candidate slot list (rand, 0x4050b0), takes
 * 60% of the slots at random (one of them the "special" target at +0x6c when n > 1, the rest a random one of three 36-byte variants), adds
 * the fixed record at stage list +0x2c, sorts everything by distance (sqrt 0x4050f0) from the camera position 0x4d4600[0x4d45b8] and fills
 * the 0x52b330 table (8 bytes/entry) and the 0x52b1a0 records (36 bytes), then 0x42c470 / 0x42c480 with the two kinds' counts. */
LEAF void __cdecl re_Pg_SpawnTargets(int32_t n)
{
    int32_t I[16];                           /* candidate indices, later reused for the float distances (as the original's frame did) */
    uint32_t P[16];                          /* chosen records */
    float *D = (float *)I;
    uint32_t cnt1 = 0, cnt2 = 0, L, q0, q1, q2, bsel;
    int32_t N = GI(0x4d460c), m = N - 1, pickn = (N * 60) / 100, pick, i, j, k, cnt;

    L = G32(G32(0x4d4654) + G32(0x4d45b4) * 4);
    for (i = 0, k = 0; i < N; i++)
        if (GI(0x4d4540) != i) I[k++] = i;
    for (i = 0; i < m; i++) {
        j = RAND() % m;
        { int32_t a = I[j], b = I[i]; I[i] = a; I[j] = b; }
    }
    { uint32_t qb = G32(0x4d4600) + G32(0x4d45b8) * 12; q0 = G32(qb); q1 = G32(qb + 4); q2 = G32(qb + 8); }
    pick = RAND() % pickn;
    for (k = 0; k < pickn; k++) {
        uint32_t b = G32(L + I[k] * 4);
        if (pick == k && n > 1) {
            P[k] = b + 0x6c;
            cnt2++;
        } else {
            j = RAND() % 3;
            cnt1++;
            P[k] = b + j * 36;
        }
    }
    P[pickn] = G32(L + 0x2c) + G32(0x4d4540) * 36;
    bsel = MEM(uint8_t, P[pickn] + 4);
    cnt = pickn + 1;
    for (k = 0; k < cnt; k++) {
        uint32_t r = P[k];
        long double dz = (long double)*(float *)&q2 - GF(r + 0x14);
        long double dx = (long double)*(float *)&q0 - GF(r + 0xc);
        long double dy = (long double)*(float *)&q1 - GF(r + 0x10);
        long double sum = (dz * dz + dy * dy) + dx * dx;
        D[k] = (float)CALL(long double, __cdecl, 0x4050f0, (float))((float)sum);
    }
    for (i = 0; i < cnt; i++)
        for (j = i; j < cnt; j++)
            if (D[j] < D[i]) {
                uint32_t tp = P[i]; float td = D[i];
                P[i] = P[j]; D[i] = D[j];
                P[j] = tp; D[j] = td;
            }
    for (k = 0; k < cnt; k++) {
        uint8_t *e = (uint8_t *)(uintptr_t)(0x52b330 + k * 8);
        e[0] = 1; e[1] = 0xff; e[2] = 0;
        memcpy((void *)(uintptr_t)(0x52b1a0 + k * 36), (const void *)(uintptr_t)P[k], 36);
        if (G32(0x489d8c) != 0 && MEM(uint8_t, 0x52b1a4 + k * 36) == bsel) {
            MEM(uint8_t, 0x52b1a4 + k * 36) = 0x35;
            if (G32(0x489d88) == 0) MEM(uint8_t, 0x52b1a4 + k * 36) = 0x34;
        }
        *(uint32_t *)(e + 4) = 0x52b1a0 + k * 36;
    }
    MEM(uint8_t, 0x52b1a3) = 0x14;
    CALL(void, __cdecl, 0x42c470, (uint32_t))(cnt1);
    CALL(void, __cdecl, 0x42c480, (uint32_t))(cnt2);
    MEM(uint16_t, 0x52b43e) = (uint16_t)(cnt > 0 ? cnt : 0);      /* number of target entries filled in */
    { uint32_t ctx = G32(0x4cf164); MEM(uint8_t, ctx) = 0; MEM(uint16_t, ctx + 0x12) = 0; MEM(uint16_t, ctx + 0x14) = 0; MEM(uint16_t, ctx + 0x10) = 0; }
    for (k = 0; k < 10; k++) MEM(uint8_t, 0x52bbe0 + k * 0x5d0) = 0;
}



/* 0x417a20 Pg_StageSetup2(n): Pg_SpawnTargets(n), then stage ctx +0x1e = 0, +0x10 = 0xa, clears bytes 0x52b32c / 0x52b199 */
LEAF void __cdecl re_Pg_StageSetup2(int32_t n)
{
    uint32_t ctx;
    CALL(void, __cdecl, 0x417a50, (int32_t))(n);
    ctx = G32(0x4cf164);
    MEM(uint16_t, ctx + 0x1e) = 0;
    ctx = G32(0x4cf164);
    MEM(uint16_t, ctx + 0x10) = 0xa;
    MEM(uint8_t, 0x52b32c) = 0;
    MEM(uint8_t, 0x52b199) = 0;
}



/* 0x409500 Pg_Mode_Countdown (mode handler, ends with a tail jump to Game_FrameEndHook 0x418ad0): camera angles from the saved
 * pose, 0x32 ticks of replay words from 0x489c50 into 0x4db8b2, then mode 0x12 (0x14 with 0x4d4648 set). */
LEAF void __cdecl re_Pg_Mode_Countdown(void)
{
    uint16_t ax, cx, dx;
    SETLIGHT(0x20, -0x20, -0x20);
    ax = W16(0x4db8dc);
    G32(0x4d4640) = 0x32;
    GI(0x4d4548) = 0;
    G32(0x4d4610) = 0x489c50;
    cx = W16(0x4db8de);
    dx = W16(0x4db8c6);
    W16(0x4db8b2) = ax;
    W16(0x4db8b4) = cx;
    W16(0x4db8c4) = dx;
    V0(0x410720);
    W16(0x4cf120) = 0x11;
    if (G32(0x489d8c) == 0) SNDCODE(0xa02901ff);
    else if (G32(0x489d88) != 0) SNDCODE(0xa02901ff);
    else SNDCODE(0xa02903ff);
    G32(0x4dcdb4)++;
    V0(0x40c7d0);
    if (G32(0x4d4648) == 0 || (G32(0x4dcdb4) & 1) != 0) {
        uint32_t p = G32(0x4d4610);
        W16(0x4db8b2) = W16(p);
        G32(0x4d4610) = p + 2;
        GI(0x4d4640) = GI(0x4d4640) - 1;
    }
    V0(0x42c190); V0(0x4013b0); V0(0x41e410);
    if (GI(0x4d4640) <= 0) {
        W16(0x4db8b2) = 0xc0b7;
        V0(0x410770);
        MEM(uint8_t, 0x4cf90f) = 0;
        W16(0x4cf120) = (G32(0x4d4648) != 0) ? 0x14 : 0x12;
    }
    V0(0x418ad0);
}



/* 0x416a40 Pg_Start: Proving Ground start-up: reset lights, options, camera, input and the arcade player/stage state, load the camera pose
 * of the chosen course (0x4d4604[0x4d45b4]), copy the timer state, set the lives / credits counters and queue the intro (mode 5).
 * The call sequence stays in a small asm skeleton at the original frame (push ebx, push esi): Pg_SetPage (0x42a9b0) is called with no
 * argument and takes whatever the earlier callees left in the word on top of that frame (0x04a3a680 in the recording), which is
 * stored in 0x4d5098. The two data blocks between the calls are C. */
__attribute__((used)) LEAF void re_b43_pg_start_pose(void)
{
    uint32_t p, edx;
    uint16_t ax, bx, cx;
    MEM(uint16_t, G32(0x4cf164) + 0x18) = 7;
    p = G32(G32(0x4d4604) + G32(0x4d45b4) * 4);
    edx = p + 0xc;
    G32(0x4db8b8) = G32(p);
    G32(0x4db8bc) = G32(p + 4);
    G32(0x4db8c0) = G32(p + 8);
    ax = W16(edx); W16(0x4db8b4) = ax;
    bx = W16(edx + 2); W16(0x4db8b2) = bx;
    cx = W16(edx + 4); W16(0x4db8c4) = cx;
    W16(0x4db8de) = ax; W16(0x4db8dc) = bx; W16(0x4db8c6) = cx;
}

__attribute__((used)) LEAF void re_b43_pg_start_counters(void)
{
    G32(0x4d4558) = 0; G32(0x4d45cc) = 0;
    GI(0x4d45c0) = GI(0x4d45c0) + 1;
    GI(0x4d4564) = 5; GI(0x4d4568) = 9; GI(0x4d456c) = 5;
    GI(0x4d458c) = 5; GI(0x4d4590) = 9;
    GI(0x4d4570) = 1; GI(0x4d4594) = 3; GI(0x4d4598) = 2;
    GI(0x4d4548) = 0;
    W16(0x4dcdb2) = 0;
    GI(0x52b458) = 0x1e;
    MEM(uint8_t, 0x4cf90f) = 0;
}

uint32_t re_b43_s40_tbl[] = { 0x437bc0, 0x43cd40, 0x429180, 0x40c700, 0x4252e0, 0x425350, 0x425450, 0x4254b0, 0x4253d0, 0x440f70, 0x41bfd0, 0x42a9b0, 0x431ee0, 0x412690, 0x416bb0 };
#define PS_CALL(i) "call *_re_b43_s40_tbl+" #i "\n\t"
__attribute__((naked)) void __cdecl re_Pg_Start(void)
{
    __asm__ volatile (
        "push %ebx\n\tpush %esi\n\t"
        "push $0xff\n\tpush $0xff\n\tpush $0xff\n\t" PS_CALL(0) "add $0xc,%esp\n\t"
        PS_CALL(4) PS_CALL(8) PS_CALL(12) PS_CALL(16) PS_CALL(20) PS_CALL(24) PS_CALL(28) PS_CALL(32)
        "call _re_b43_pg_start_pose\n\t"
        PS_CALL(36) PS_CALL(40)
        "mov 0x4d45b4,%ecx\n\tmov 0x4d454c,%eax\n\tmov (%eax,%ecx,4),%edx\n\tpush %edx\n\t" PS_CALL(44) "add $0x4,%esp\n\t"
        "call _re_b43_pg_start_counters\n\t"
        "push $0xa00003ff\n\t" PS_CALL(48) "add $0x4,%esp\n\t"
        "push $0xf\n\tpush $0x2d\n\t" PS_CALL(52) "add $0x8,%esp\n\t"
        "movw $5,0x4cf120\n\t"
        PS_CALL(56)
        "pop %esi\n\tpop %ebx\n\tret\n\t");
}


/* 0x416bb0 Pg_Mode_Intro: fade-in countdown 0x52b458 (30 -> 0): light level (count << 8) / 30, then the stage chain; mode 6 at 0. Ends with
 * a tail jump to Game_FrameEndHook 0x418ad0. */
LEAF void __cdecl re_Pg_Mode_Intro(void)
{
    int32_t v;
    CALL(void, __cdecl, 0x41e230, (uint32_t))(0);
    v = (GI(0x52b458) << 8) / 0x1e;
    SETLIGHT(v, v, v);
    CALL(void, __cdecl, 0x442060, (uint32_t))(W16(0x4db8c4));
    CALL(void, __cdecl, 0x4084b0, (uint32_t))(0x4db8b0);
    V0(0x440cd0); V0(0x41ad60); V0(0x41af70); V0(0x401f10);
    v = GI(0x52b458) - 1;
    GI(0x52b458) = v;
    if (v <= 0) W16(0x4cf120) = 6;
    V0(0x418ad0);
}

