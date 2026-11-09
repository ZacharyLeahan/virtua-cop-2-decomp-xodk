/* Lane MISC batch misc-b46 (proving-ground coverage): 18 functions of the Proving Ground (Pk_*) stage / marker-select / HUD / result
 * code in 0x42c480..0x43a7b2. Names are descriptive guesses from the callees.
 *
 * Stage state (all in the EXE's .data):
 *   0x4d43b0 countdown timer     0x4d43b8 chosen marker index (-1 = none yet)   0x4d43bc marker point array (12 bytes / entry)
 *   0x4d43c0 sub-state (indexes the function table at 0x48aa88)   0x4d460c marker count
 *   0x4d43d0 per-marker screen position table, 8 bytes / entry {int x, int y}, filled by Pk_DrawStageMarkers
 *   0x4dcdb4 frame counter       0x4d45b8 the marker index published to the net-sync word builder
 *   0x52b8f0 pad port 0 (+0xf button bits, +0x14/+0x16 cursor x/y shorts, +0x3a... see Pk_StageCursorHit)
 * 0x42ce10/0x42ce1c are ONE function (Ghidra split it at a nop): only 0x42ce10 is hooked (Pk_NetPollTimeout).
 * 0x436510 is 0x167 bytes, not 353 as listed; it falls into the tick body at 0x436530, which is inlined here.
 * Everything is plain C; the previous verbatim naked-asm versions are kept (unused) in extract/tmp/b46/misc_b46_asm_version.c. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include <string.h>
#include "sys.h"

#define G32(a)  MEM(uint32_t, a)
#define GI(a)   MEM(int32_t, a)
#define G16(a)  MEM(uint16_t, a)
#define G8(a)   MEM(uint8_t, a)

#define DRAW_RECT(r, s, n)   CALL(void, __cdecl, 0x4459d0, (const void *, uint32_t, uint32_t))((r), (uint32_t)(s), (n))   /* Gfx_DrawSprite */
#define SAT_RECT(r, s, n)    CALL(void, __cdecl, 0x445820, (const void *, uint32_t, uint32_t))((r), (uint32_t)(s), (n))   /* Gfx_DrawSaturnRect */
#define SAT_RECT2(r, s, n)   CALL(void, __cdecl, 0x445ab0, (const void *, uint32_t, uint32_t))((r), (uint32_t)(s), (n))
#define PROJECT(pt, out)     CALL(void, __cdecl, 0x445d00, (const void *, float *))((pt), (out))                          /* R3d_ProjectToSaturn */
#define PLAY(code)           CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                                              /* Snd_PlayCode */
#define NET_SYNC(w)          CALL(uint32_t, __cdecl, 0x41e230, (uint32_t))(w)                                             /* Net_SyncWord */
#define READ_PAD(p)          CALL(uint32_t, __cdecl, 0x43a780, (uint32_t))(p)                                             /* Pk_ReadPad */
#define VCALL0(a)            CALL(void, __cdecl, a, (void))()

/* 0x42c480: set the Pk "active" flag from the sign of a (a > 0 -> 1 else 0). cdecl (int a). */
void __cdecl re_Pk_SetActiveFlag(int32_t a)
{
    G32(0x4d4598) = (a > 0) ? 1 : 0;
}

/* 0x42c4d0: once the stage timer 0x4d453c passes 0x87, draw the rect {245,150,395,250} (attr 0x4860e0). */
void __cdecl re_Pk_DrawHudRect(void)
{
    float r[4] = { 245.0f, 150.0f, 395.0f, 250.0f };
    if (GI(0x4d453c) > 0x87)
        DRAW_RECT(r, 0x4860e0, 2);
}

/* 0x42c520: on the toggle button (bit 3 of port 0 +0xf; with a net link, of the second pad at 0x52b94f) flip the mode word 0xb <-> 0x1a
 * and remember who asked in 0x4dcdb9 (1 = local, 2 = peer). Leaving 0x1a back to 0xb tail-calls 0x40eef0. */
void __cdecl re_Pk_ToggleModeOnPad(void)
{
    uint16_t m;
    if (G8(0x52b8ff) & 8) {
        if (G8(0x4dcdb9) == 2)
            return;
        m = G16(0x4cf120);
        if (m == 0xb) {
            G8(0x4dcdb9) = 1;
            G16(0x4cf120) = 0x1a;
            return;
        }
    } else {
        if (G32(0x489d8c) == 0 || !(G8(0x52b94f) & 8))
            return;
        uint8_t who = G8(0x4dcdb9);
        if (who != 0 && who != 2)
            return;
        m = G16(0x4cf120);
        if (m == 0xb) {
            G8(0x4dcdb9) = 2;
            G16(0x4cf120) = 0x1a;
            return;
        }
    }
    if (m == 0x1a) {
        G8(0x4dcdb9) = 0;
        G16(0x4cf120) = 0xb;
        VCALL0(0x40eef0);
    }
}

/* 0x42ce10: with a net link (0x489d8c == 1) send a 0x18-byte kind-0x21 packet {0x21, 0x18, [4d457c], [4d4580], [4d4584], [4d4578]}
 * through the link function 0x4d446c(pkt, 0x18) then poll 0x4d4450(handle 0x52b87c, pkt) until a kind-0x21 packet arrives or 5 s
 * (GetTickCount, IAT 0x8074ac) pass; on timeout close the link (0x4d44b4), drop 0x489d8c and run 0x42d2c0. The received payload words
 * 2..5 go to 0x4d45a4, 0x4d45a8, 0x4d45ac, 0x4d45a0. */
void __cdecl re_Pk_NetPollTimeout(void)
{
    if (GI(0x489d8c) != 1)
        return;
    uint32_t (__stdcall *tick)(void) = (uint32_t (__stdcall *)(void))G32(0x8074ac);
    uint32_t deadline = tick() + 0x1388;
    uint32_t pkt[6];
    pkt[0] = 0x21;
    pkt[1] = 0x18;
    pkt[2] = G32(0x4d457c);
    pkt[3] = G32(0x4d4580);
    pkt[4] = G32(0x4d4584);
    pkt[5] = G32(0x4d4578);
    ((void (__stdcall *)(uint32_t *, uint32_t))G32(0x4d446c))(pkt, 0x18);
    for (;;) {
        pkt[0] = 0;
        if (((int (__stdcall *)(uint32_t, uint32_t *))G32(0x4d4450))(G32(0x52b87c), pkt)) {
            if (pkt[0] == 0x21)
                break;
        } else if (tick() >= deadline) {
            ((void (__stdcall *)(uint32_t))G32(0x4d44b4))(G32(0x52b87c));
            G32(0x489d8c) = 0;
            VCALL0(0x42d2c0);
            break;
        }
    }
    G32(0x4d45a4) = pkt[2];
    G32(0x4d45a8) = pkt[3];
    G32(0x4d45ac) = pkt[4];
    G32(0x4d45a0) = pkt[5];
}

/* 0x42d370: marker-select stage setup. Clears the stage counters, resets actors / light / camera / task pools, loads the stage record
 * (36 bytes each, table at 0x4d4604[0x4d45b4], entry 0x4d45cc), publishes its fields, copies the camera words into the 0x4db8xx block,
 * advances the stage counter 0x4d4558 (every second round bumps the difficulty index 0x4d45cc, capped at 4), sets mode 7 and runs 0x42d500. */
void __cdecl re_Pk_StageInit(void)
{
    G32(0x4d4568) = 0;
    G32(0x4d456c) = 0;
    G32(0x4d4570) = 0;
    G32(0x4d4590) = 0;
    G32(0x4d4594) = 0;
    G32(0x4d4598) = 0;
    VCALL0(0x40a990);                                                              /* Actors_Clear */
    CALL(void, __cdecl, 0x437bc0, (int, int, int))(0, 0, 0);                       /* Gfx_SetLight */

    uint8_t *base = (uint8_t *)MEM(uint32_t, MEM(uint32_t, 0x4d4604) + G32(0x4d45b4) * 4);
    uint8_t *rec = base + G32(0x4d45cc) * 36;
    G32(0x4d45c4) = (uint32_t)(uintptr_t)base;
    G32(0x4d45f4) = (uint32_t)(uintptr_t)(base + 0xc);
    G32(0x4d43b0) = 0x59;
    G32(0x4d4600) = *(uint32_t *)(rec + 0x14);
    G32(0x4d43bc) = *(uint32_t *)(rec + 0x14);
    G32(0x4d4518) = *(uint32_t *)(rec + 0x18);
    G32(0x4d43b4) = *(uint32_t *)(rec + 0x18);
    G32(0x4d45d4) = (uint32_t)(uintptr_t)(rec + 0x1c);
    G32(0x4d4608) = (uint32_t)(uintptr_t)(rec + 0x28);
    G32(0x4d43b8) = 0xffffffffu;
    GI(0x4d460c) = *(int16_t *)(rec + 0x34);
    G32(0x4d45b8) = 0xffffffffu;
    G32(0x4d43c0) = 0;
    VCALL0(0x429180);                                                              /* Camera_Reset */
    VCALL0(0x4265f0);                                                              /* Task_InitPools */

    const uint32_t *cam = (const uint32_t *)(uintptr_t)G32(0x4d45c4);
    G32(0x4db8b8) = cam[0];
    G32(0x4db8bc) = cam[1];
    G32(0x4db8c0) = cam[2];
    const uint16_t *w = (const uint16_t *)(uintptr_t)G32(0x4d45f4);
    G16(0x4db8b4) = w[0];
    G16(0x4db8b2) = w[1];
    G16(0x4db8c4) = w[2];
    uint16_t a = G16(0x4db8b4);
    uint16_t b = G16(0x4db8b2);
    int32_t n = GI(0x4d4558);
    G16(0x4db8de) = a;
    n++;
    G16(0x4db8dc) = b;
    G16(0x4db8c6) = w[2];
    GI(0x4d4558) = n;
    if (n % 2 == 0) {
        int32_t d = GI(0x4d45cc) + 1;
        GI(0x4d45cc) = d;
        if (d >= 4)
            d = 4;
        GI(0x4d45cc) = d;
    }
    MEM(uint8_t, MEM(uint32_t, 0x4cf164) + 6) = 0;
    G16(0x4cf120) = 7;
    VCALL0(0x42d500);
}

/* 0x42d500: marker-select tick: bump the frame counter, run the sub-state function [0x48aa88 + 0x4d43c0 * 4], the usual HUD/draw chain,
 * publish the chosen marker through Net_SyncKind2 (0x41e2f0; non-zero -> mode 8), then tail-call 0x418ad0. */
void __cdecl re_Pk_StageTick42d500(void)
{
    GI(0x4dcdb4)++;
    VCALL0(0x40c7d0);
    ((void (__cdecl *)(void))MEM(uint32_t, 0x48aa88 + G32(0x4d43c0) * 4))();
    VCALL0(0x440df0);
    VCALL0(0x431920);
    VCALL0(0x40d300);
    VCALL0(0x401000);
    VCALL0(0x42da10);
    if (CALL(uint32_t, __cdecl, 0x41e2f0, (uint32_t))(G32(0x4d45b8)))
        G16(0x4cf120) = 8;
    VCALL0(0x418ad0);
}

/* Project marker point `pt` and draw its two decorations: the blinking frame (Saturn rect via 0x445ab0, attr 0x48aa90) and the cursor
 * square (0x445820, attr table at 0x48aa60). Returns the projected position through x/y. The 7/9/11 offsets and the 20/11 x scale are
 * the floats at 0x44d8ec/f0/f4/f8/fc (7, 1.81818, 9, 2, 11). */
static void pk_draw_marker(const void *pt, uint32_t attr, float *x, float *y)
{
    float s[2];
    float r[4];
    PROJECT(pt, s);
    r[0] = (s[0] - 7.0f) * 1.8181818723678589f;
    r[1] = (s[1] - 9.0f) * 2.0f;
    r[2] = (s[0] + 7.0f) * 1.8181818723678589f;
    r[3] = (s[1] + 9.0f) * 2.0f;
    SAT_RECT2(r, 0x48aa90, 2);
    r[0] = s[0] - 9.0f;
    r[1] = s[1] - 11.0f;
    r[2] = s[0] + 9.0f;
    r[3] = s[1] + 11.0f;
    SAT_RECT(r, attr, 2);
    *x = s[0];
    *y = s[1];
}

/* 0x42d550: draw every marker (and record its integer screen position in the table at 0x4d43d0), then the two caption rects
 * {120,64,520,124} and {320,420,570,453}. The cursor attr cycles every 2 frames through 6 entries. */
void __cdecl re_Pk_DrawStageMarkers(void)
{
    static const float capA[4] = { 120.0f, 64.0f, 520.0f, 124.0f };
    static const float capB[4] = { 320.0f, 420.0f, 570.0f, 453.0f };
    float ra[4], rb[4];
    int i;
    memcpy(ra, capA, sizeof ra);
    memcpy(rb, capB, sizeof rb);
    const uint8_t *pt = (const uint8_t *)(uintptr_t)G32(0x4d43bc);
    for (i = 0; i < GI(0x4d460c); i++) {
        float x, y;
        pk_draw_marker(pt, MEM(uint32_t, 0x48aa60 + ((G32(0x4dcdb4) >> 1) % 6) * 4), &x, &y);
        pt += 12;
        MEM(int32_t, 0x4d43d0 + i * 8) = (int32_t)x;
        MEM(int32_t, 0x4d43d4 + i * 8) = (int32_t)y;
    }
    DRAW_RECT(ra, MEM(uint8_t, MEM(uint32_t, 0x786aa0) + 1) ? 0x486140 : 0x486130, 2);
    DRAW_RECT(rb, MEM(uint32_t, 0x48aa78 + (G32(0x4dcdb4) % 3) * 4), 3);
}

/* 0x42d710: like Pk_DrawStageMarkers but for the chosen marker only (0x4d43b8 == i, blinking on even timer values) plus the rect
 * {190,150,450,250}; the cursor attr alternates on the frame parity. */
void __cdecl re_Pk_DrawStageMarkers2(void)
{
    float rc[4] = { 190.0f, 150.0f, 450.0f, 250.0f };
    const uint8_t *pt = (const uint8_t *)(uintptr_t)G32(0x4d43bc);
    int i;
    for (i = 0; i < GI(0x4d460c); i++, pt += 12) {
        if (GI(0x4d43b8) == i && GI(0x4d43b0) % 2 == 0) {
            float x, y;
            pk_draw_marker(pt, MEM(uint32_t, 0x48aa60 + (G32(0x4dcdb4) & 1) * 4), &x, &y);
        }
    }
    DRAW_RECT(rc, 0x4860d0, 2);
}

/* 0x42d870: cursor pick. When bit 2 of port +0xf is set, play the click sound (table 0x459508 indexed by the signed byte at 0x52b92a) and
 * hit-test the pad cursor (shorts at port+0x14 / +0x16, offset by (176,120)) against each marker position; within 9 x 11 pixels picks that
 * marker: sub-state 1, timer 0x1d, chosen index = i. */
void __cdecl re_Pk_StageCursorHit(const uint8_t *port)
{
    int i;
    if (!(G8(0x52b8ff) & 4))
        return;
    PLAY(MEM(uint32_t, 0x459508 + (int32_t)(int8_t)G8(0x52b92a) * 4));
    for (i = 0; i < GI(0x4d460c); i++) {
        int32_t cx = *(const int16_t *)(port + 0x14);
        int32_t cy = *(const int16_t *)(port + 0x16);
        int32_t dy = cy - MEM(int32_t, 0x4d43d4 + i * 8) + 0x78;
        int32_t dx = cx - MEM(int32_t, 0x4d43d0 + i * 8) + 0xb0;
        if (dy < 0) dy = -dy;
        if (dx < 0) dx = -dx;
        if (dx <= 9 && dy <= 0xb) {
            G32(0x4d43c0) = 1;
            G32(0x4d43b0) = 0x1d;
            GI(0x4d43b8) = i;
            return;
        }
    }
}

/* 0x42d910: marker-select sub-state 0 (waiting for the pick): the stage object chain, the marker draws, the pick test; when the timer
 * runs out without a pick choose a random marker; either way switch to sub-state 1 with a 0x1d tick timer. */
void __cdecl re_Pk_MarkerSelectTick(void)
{
    VCALL0(0x4297e0);
    VCALL0(0x440cd0);
    VCALL0(0x41ad60);
    VCALL0(0x41af70);
    VCALL0(0x42a2f0);
    VCALL0(0x42a940);
    VCALL0(0x425b10);
    VCALL0(0x401f10);
    VCALL0(0x42d550);
    VCALL0(0x42d9e0);
    CALL(void, __cdecl, 0x42d870, (uint32_t))(0x52b8f0);
    int32_t t = GI(0x4d43b0);
    GI(0x4d43b0) = t - 1;
    if (t <= 0) {
        if (GI(0x4d43b8) < 0)
            GI(0x4d43b8) = CALL(int32_t, __cdecl, 0x4050b0, (void))() % GI(0x4d460c);
        G32(0x4d43c0) = 1;
        G32(0x4d43b0) = 0x1d;
    }
}

/* 0x42d990: marker-select sub-state 1 (the chosen marker blinks): same chain with the single-marker draw; when the timer runs out the
 * choice is published in 0x4d45b8 (picked up by the net sync in the main tick). */
void __cdecl re_Pk_MarkerBlinkTick(void)
{
    VCALL0(0x4297e0);
    VCALL0(0x440cd0);
    VCALL0(0x41ad60);
    VCALL0(0x41af70);
    VCALL0(0x42a2f0);
    VCALL0(0x42a940);
    VCALL0(0x425b10);
    VCALL0(0x401f10);
    VCALL0(0x42d710);
    VCALL0(0x42d9e0);
    int32_t t = GI(0x4d43b0);
    GI(0x4d43b0) = t - 1;
    if (t <= 0)
        G32(0x4d45b8) = G32(0x4d43b8);
}

/* 0x42d9e0: while no marker is chosen, draw the countdown with Pg_DrawTimeDigits (0x401240) in hundredths: timer * 100 / 30. */
void __cdecl re_Pk_DrawTimeHud(void)
{
    if (GI(0x4d43b8) < 0)
        CALL(void, __cdecl, 0x401240, (int32_t))(GI(0x4d43b0) * 100 / 30);
}

/* 0x42da10: draw the two projected bar rects: {0, 0, x(0x4d45d4 point), 240} and {x(0x4d4608 point), 0, 352, 240}, attr 0x48aa50. */
void __cdecl re_Pk_DrawProjectedMark(void)
{
    float s[2];
    float r[4];
    PROJECT((const void *)(uintptr_t)G32(0x4d45d4), s);
    r[0] = 0.0f;
    r[1] = 0.0f;
    r[2] = s[0];
    r[3] = 240.0f;
    SAT_RECT(r, 0x48aa50, 2);
    PROJECT((const void *)(uintptr_t)G32(0x4d4608), s);
    r[0] = s[0];
    r[1] = 0.0f;
    r[2] = 352.0f;
    r[3] = 240.0f;
    SAT_RECT(r, 0x48aa50, 2);
}

/* 0x436510: enter the "continue?" screen (mode 0x19, answer 0x4d4254 = 0 = yes, counter 0x4d4258 = 0) and run its tick (0x436530): draw
 * the title and the yes/no frames (selected one highlighted, the arrow blinks every 4 ticks), left/right (0x404 / 0x808) move the
 * answer, confirm (0x1010) plays the sound and either leaves to mode 2 (yes) or soft-resets (no). */
void __cdecl re_Pk_ContinueScreen(void)
{
    G16(0x4cf120) = 0x19;
    G32(0x4d4254) = 0;
    G32(0x4d4258) = 0;
#ifdef VC2_PORT
    { extern void __cdecl re_Pk_ContinueTick(void); re_Pk_ContinueTick(); }   /* port-replay: the tick half is also a table entry (0x436530), see src/port/core_extra.c */
}
void __cdecl re_Pk_ContinueTick(void)
{
#endif
    int32_t cnt = GI(0x4d4258) + 1;
    GI(0x4d4258) = cnt;
    uint32_t pad = NET_SYNC(READ_PAD(0x52b8f0));
    DRAW_RECT((const void *)0x48fd98, MEM(uint8_t, MEM(uint32_t, 0x786aa0) + 1) ? 0x486680 : 0x486670, 3);
    if (G32(0x4d4254) == 0) {
        DRAW_RECT((const void *)0x48fda8, 0x486690, 2);
        DRAW_RECT((const void *)0x48fdd8, 0x4866a0, 2);
    } else {
        DRAW_RECT((const void *)0x48fdb8, 0x486690, 2);
        DRAW_RECT((const void *)0x48fdc8, 0x4866a0, 2);
    }
    cnt = GI(0x4d4258);
    DRAW_RECT((const void *)0x48fde8, ((cnt / 4) & 1) ? 0x4866b0 : 0x4866c0, 2);
    if (G32(0x4d4254) == 0 && (pad & 0x404)) {
        G32(0x4d4254) = 1;
        PLAY(0xa01103ff);
    }
    if (G32(0x4d4254) == 1 && (pad & 0x808)) {
        G32(0x4d4254) = 0;
        PLAY(0xa01103ff);
    }
    if (pad & 0x1010) {
        PLAY(0xa01129ff);
        if (G32(0x4d4254) == 0)
            G16(0x4cf120) = 2;
        else
            VCALL0(0x436ec0);                                                      /* Mode_SoftReset */
    }
}

/* 0x43a3c0: Proving Ground menu entry: black light / back colour, clear the menu state (0x4cfba0 item, 0x4cfba4 key-repeat dir,
 * 0x4cfba8 tick), load sound set 0x14, start music 0x2e (volume 0xf), mode 1, then run the first tick (0x43a420). */
void __cdecl re_Pk_MenuStart(void)
{
    CALL(void, __cdecl, 0x437bc0, (int, int, int))(0, 0, 0);                       /* Gfx_SetLight */
    CALL(void, __cdecl, 0x445cd0, (int, int, int))(0, 0, 0);                       /* Gfx_SetBackColor */
    G32(0x4cfba0) = 0;
    G32(0x4cfba8) = 0;
    G32(0x4cfba4) = 0;
    CALL(void, __cdecl, 0x437de0, (int))(0x14);                                    /* Snd_LoadStageBanks */
    G8(0x4c8940) = 0;
    CALL(void, __cdecl, 0x412690, (int, int))(0x2e, 0xf);                          /* Music_Request */
    G16(0x4cf120) = 1;
    G8(0x4cfbb0) = 1;
    VCALL0(0x43a420);
}

/* 0x43a420: menu tick: bump the tick counter, read the pad (Pk_ReadPad -> Net_SyncWord) and hand it to the state function
 * [0x4b4c98 + 0x4cfba4 * 4]. */
void __cdecl re_Pk_MenuTick(void)
{
    void (__cdecl *fn)(uint32_t);
    GI(0x4cfba8)++;
    fn = (void (__cdecl *)(uint32_t))MEM(uint32_t, 0x4b4c98 + G32(0x4cfba4) * 4);
    fn(NET_SYNC(READ_PAD(0x52b8f0)));
}

/* 0x43a460: menu state 0/idle: draw the title, the two blinking arrows, the caption (cycling every tick mod 3); up/down (0x808 / 0x404)
 * change the item 0x4cfba0 (0 or 1, sets key-repeat dir 1 / 3), confirm (0x1010) plays the sound and goes to mode 2. cdecl (pad). */
void __cdecl re_Pk_MenuState(uint32_t pad)
{
    int32_t item = GI(0x4cfba0);
    DRAW_RECT((const void *)0x4b4c18, MEM(uint32_t, (MEM(uint8_t, MEM(uint32_t, 0x786aa0) + 1) ? 0x4b4c00 : 0x4b4bf8) + item * 4), 3);
    VCALL0(0x43a870);
    if (G32(0x4cfba8) & 1) {
        if (GI(0x4cfba0) > 0)
            DRAW_RECT((const void *)0x4b4c78, 0x486260, 2);
        if (GI(0x4cfba0) < 1)
            DRAW_RECT((const void *)0x4b4c88, 0x486250, 2);
    }
    DRAW_RECT((const void *)0x4b4c68, MEM(uint32_t, 0x4b4c08 + (GI(0x4cfba8) % 3) * 4), 2);
    item = GI(0x4cfba0);
    if (item > 0 && (pad & 0x808)) {
        G32(0x4cfba4) = 1;
        GI(0x4cfba0) = item - 1;
        return;
    }
    item = GI(0x4cfba0);
    if (item < 1 && (pad & 0x404)) {
        G32(0x4cfba4) = 3;
        GI(0x4cfba0) = item + 1;
        return;
    }
    if (pad & 0x1010) {
        G16(0x4cf120) = 2;
        PLAY(0xa01129ff);
    }
}

/* 0x43a780: read a pad port: the controller type byte at port+1 selects the decoder (2 -> 0x43a7c0, 0x16 / 0xe3 -> 0x43a810), else 0. */
uint32_t __cdecl re_Pk_ReadPad(const uint8_t *port)
{
    uint32_t type = port[1];
    if (type == 2)
        return CALL(uint32_t, __cdecl, 0x43a7c0, (const uint8_t *))(port);
    if (type == 0x16 || type == 0xe3)
        return CALL(uint32_t, __cdecl, 0x43a810, (const uint8_t *))(port);
    return 0;
}
