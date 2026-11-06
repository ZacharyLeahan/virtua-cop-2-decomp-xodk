/* Lane MISC batch misc-b27 (coverage-driven): player pause / join / continue-countdown handlers, stage load-prep
 * sequences and a group of boss (gauge + knock-back) state functions, 0x4244c0-0x426480.
 *
 *  - 0x4244c0: stage-object helper (script run, then post step).
 *  - 0x4248b0: draws a sprite centred on a normalised screen position (rect built from x/y and the sprite size).
 *  - 0x425520: pause toggle of one player slot (start button); byte 0x4dcdb9 = mask of the pausing player, word 0x4cf120 =
 *    game-phase (0x14 paused, 9 running).
 *  - 0x4256a0 / 0x425750 / 0x425810 / 0x4258e0: another player joining on start, the continue-on-start reaction, a player
 *    entering the continue state (p[1] = 4, countdown word 0x4dcdba = 0x12c) and the countdown tick (one step per tick; the
 *    digit shown is countdown / 30).
 *  - 0x425e00-0x426040: stage load-prep sequences (call lists around 0x41a6xx/0x41a7xx).
 *  - 0x4260c0-0x426480: a boss's gauge (byte 0x4cf90e starts at 100) and its states. */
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
#define VF32(p, o) (*(volatile float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))

#define B27_SND(x)   CALL(void, __cdecl, 0x431ee0, (uint32_t))(x)

#define STAGE_PTR     MEM(uint8_t *, 0x4cf164)
#define G_PAUSE_MASK  MEM(uint8_t, 0x4dcdb9)
#define G_CONT_TIMER  MEM(int16_t, 0x4dcdba)
#define G_PHASE       MEM(uint16_t, 0x4cf120)
#define G_GAUGE       MEM(uint8_t, 0x4cf90e)
#define G_GAUGE_TIER  MEM(uint8_t, 0x4cf90d)

/* MSVC __ftol: truncate through a 64-bit fistp and keep the low dword. */
static inline int32_t b27_ftol(long double x) { return (int32_t)(int64_t)x; }

typedef void (__cdecl *b27_fn1)(uint32_t);

/* 0x4244c0 Obj_RunScriptAndPost(o) */
void __cdecl re_Obj_RunScriptAndPost(uint8_t *o)
{
    CALL(void, __cdecl, 0x41c2f0, (void *, void *))(o, o + 0x730);
    CALL(void, __cdecl, 0x41aec0, (void *))(o);
}

/* 0x4248b0 Hud_DrawSpriteCentered(pos, spr, w, h): pos[0..1] = normalised screen position, w/h = sprite size (16 bit). */
void __cdecl re_Hud_DrawSpriteCentered(float *pos, void *spr, int16_t w, int16_t h)
{
    float rect[4];
    int16_t x0, y0;
    int32_t x1, y1;

    x0 = (int16_t)b27_ftol((long double)(int16_t)b27_ftol(pos[0]) * KF(0x44d76c) - (long double)(int16_t)(w / 2) + KF(0x44d770));
    y0 = (int16_t)(b27_ftol(pos[1]) * 2 + 0xf0 - (int16_t)(h / 2));
    x1 = w + x0;
    y1 = h + y0;
    rect[0] = (float)x0;
    rect[1] = (float)y0;
    rect[2] = (float)x1;
    rect[3] = (float)y1;
    CALL(void, __cdecl, 0x4459d0, (void *, void *, uint32_t))(rect, spr, 0);
}

/* 0x425520 Player_PauseToggle(p): start button on an active player (p[1] == 2, p[2] != 0). */
void __cdecl re_Player_PauseToggle(uint8_t *p)
{
    uint8_t *pad;

    if (p[1] == 2 && p[2] != 0) {
        pad = *(uint8_t **)(p + 0xc);
        if (pad[0xf] & 8) {
            if (G_PAUSE_MASK == 0) {
                G_PHASE = 0x14;
                G_PAUSE_MASK = p[0];
                B27_SND(0xa00004ff);
                if (MEM(uint8_t, 0x4d42a6) == 0)
                    B27_SND(0xa00220ff);
                else
                    CALL(void, __cdecl, 0x412a60, (void))();
            } else if (G_PAUSE_MASK & p[0]) {
                CALL(void, __cdecl, 0x40caf0, (void *))(p);
                CALL(void, __cdecl, 0x40caf0, (uint32_t))(U32(p, 0x3c));
                G_PAUSE_MASK = 0;
                G_PHASE = 9;
                B27_SND(0xa00004ff);
                if (MEM(uint8_t, 0x4d42a6) == 0)
                    B27_SND(0xa00240ff);
                else
                    CALL(void, __cdecl, 0x412b10, (void))();
            }
        }
        if ((int8_t)G_PAUSE_MASK < 0) {
            G_PHASE = 0x14;
            G_PAUSE_MASK = (uint8_t)-(int8_t)G_PAUSE_MASK;
        }
    }
}

/* 0x4256a0 Player_JoinOnStart(p): the other player presses start while credits remain. */
void __cdecl re_Player_JoinOnStart(uint8_t *p)
{
    uint16_t mask;
    uint8_t *stage;
    int8_t credits;

    if (STAGE_PTR[0xd] == 0)
        return;
    mask = (G_CONT_TIMER > 0x118) ? 0x800 : 0xc00;
    if (!(U16(*(uint8_t **)(p + 0xc), 0xe) & mask))
        return;
    B27_SND(0xa01129ff);
    if (p[1] & 0x11)
        CALL(void, __cdecl, 0x425390, (void *))(p);
    p[1] = 2;
    if (MEM(uint8_t, 0x4cf90f) == 1) {
        CALL(void, __cdecl, 0x40f650, (void *))(p);
        CALL(void, __cdecl, 0x4105d0, (void *))(p);
    } else {
        CALL(void, __cdecl, 0x410660, (void *))(p);
    }
    CALL(void, __cdecl, 0x4462b0, (void))();
    CALL(void, __cdecl, 0x418b30, (void))();
    CALL(void, __cdecl, 0x4253d0, (void))();
    CALL(void, __cdecl, 0x425400, (void *))(p);
    stage = STAGE_PTR;
    credits = (int8_t)stage[0xd];
    if (credits > 0)
        stage[0xd] = (uint8_t)(credits - 1);
    CALL(void, __cdecl, 0x40f6c0, (uint32_t))(0);
}

/* 0x425750 Player_ContinueOnStart(p): start pressed during the continue countdown. */
void __cdecl re_Player_ContinueOnStart(uint8_t *p)
{
    uint16_t mask;
    uint8_t *stage;
    int8_t credits;

    if (STAGE_PTR[0xd] == 0)
        return;
    if (G_CONT_TIMER > 0x129)
        return;
    if (G_CONT_TIMER == 0x129) {
        CALL(void, __cdecl, 0x4462b0, (void))();
        CALL(void, __cdecl, 0x418b30, (void))();
    }
    mask = (G_CONT_TIMER > 0x118) ? 0x800 : 0xc00;
    if (!(U16(*(uint8_t **)(p + 0xc), 0xe) & mask))
        return;
    B27_SND(0xa01129ff);
    if (p[1] & 0x11) {
        G_CONT_TIMER = 0;
        CALL(void, __cdecl, 0x425390, (void *))(p);
    }
    p[1] = 2;
    stage = STAGE_PTR;
    credits = (int8_t)stage[0xd];
    if (credits > 0)
        stage[0xd] = (uint8_t)(credits - 1);
    G_PHASE = 9;
    CALL(void, __cdecl, 0x4253d0, (void))();
    CALL(void, __cdecl, 0x425400, (void *))(p);
    CALL(void, __cdecl, 0x410660, (void *))(p);
    CALL(void, __cdecl, 0x40f650, (uint32_t))(0);
    CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
}

/* 0x425810 Player_EnterContinue(p): an active player with no lives left enters the continue state (p[1] = 4). */
void __cdecl re_Player_EnterContinue(uint8_t *p)
{
    uint8_t credits;

    if (p[1] == 2 && (int8_t)p[2] <= 0) {
        credits = STAGE_PTR[0xd];
        G_CONT_TIMER = 0;
        if (credits != 0)
            G_CONT_TIMER = 0x12c;
        p[1] = 4;
        p[5] = 0;
        U8(*(uint8_t **)(p + 0xc), 2) = 0;
        U16(*(uint8_t **)(p + 0xc), 0xe) = 0;
        U16(*(uint8_t **)(p + 0xc), 0xc) = 0;
        U8(*(uint8_t **)(p + 0xc), 0x2a) = 0;
        U8(*(uint8_t **)(p + 0xc), 3) = 0;
        CALL(void, __cdecl, 0x40ebc0, (void *))(*(uint8_t **)(p + 0xc));
        CALL(void, __cdecl, 0x4253d0, (void))();
        CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
    }
}

/* 0x4258e0 Continue_Tick(p): per-tick continue countdown of a player in state 4. */
void __cdecl re_Continue_Tick(uint8_t *p)
{
    uint8_t *other = *(uint8_t **)(p + 0x3c);

    if (other[1] & 0x1d) {
        CALL(void, __cdecl, 0x410230, (int32_t))((int32_t)(int8_t)p[0]);
        CALL(void, __cdecl, 0x4104e0, (void *))(p);
        CALL(void, __cdecl, 0x40f740, (void *))((void *)0x4cf1c0);
        CALL(void, __cdecl, 0x40f740, (void *))((void *)0x4cf204);
        if (STAGE_PTR[0xd] == 0)
            G_PHASE = 0xe;
        else
            G_PHASE = 0xc;
        return;
    }
    if (p[5] != 0)
        return;
    if (G_CONT_TIMER == 0x12c) {
        CALL(void, __cdecl, 0x410660, (void *))(p);
        CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
        CALL(void, __cdecl, 0x410230, (int32_t))((int32_t)(int8_t)p[0]);
        CALL(void, __cdecl, 0x4104e0, (void *))(p);
        CALL(void, __cdecl, 0x40f740, (void *))(p);
    }
    if (G_CONT_TIMER > 0x12a)
        CALL(void, __cdecl, 0x40ebc0, (void *))(*(uint8_t **)(p + 0xc));
    G_CONT_TIMER--;
    if (G_CONT_TIMER <= 0) {
        p[1] = 8;
        MEM(uint16_t, 0x4dcdda) = 0x5a;
        CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
        return;
    }
    CALL(void, __cdecl, 0x425a10, (void *))(p);
    CALL(void, __cdecl, 0x40f4a0, (void *, int16_t))(p, (int16_t)(G_CONT_TIMER / 0x1e));
    if (G_CONT_TIMER < 0x129)
        CALL(void, __cdecl, 0x4256a0, (void *))(p);
}

/* ---- stage load-prep sequences ---- */
#define B27_A(a, n)  CALL(void, __cdecl, a, (uint32_t))(n)
#define B27_B(a, f, n) CALL(void, __cdecl, a, (uint32_t, uint32_t))((uint32_t)(f), n)

/* 0x425e00 */
void __cdecl re_Stage_LoadPrep07(void)
{
    B27_A(0x41a660, 7);
    B27_A(0x41a690, 9);
    B27_B(0x41a7c0, 0x41a6d0, 7);
    B27_B(0x41a7c0, 0x40a630, 0xd);
    B27_A(0x401eb0, 3);
    B27_B(0x41a7c0, 0x41a610, 0xd);
}

/* Runs table fn[i](byte table[i]) (fn table 0x47ffe0, NULL-terminated, byte args at argTab) from index first. */
static void b27_run_table(uint8_t first, uint32_t argTab)
{
    uint8_t i = first;
    b27_fn1 fn = MEM(b27_fn1, 0x47ffe0 + 4 * first);

    while (fn) {
        uint8_t idx = i++;
        fn(MEM(uint8_t, argTab + idx));
        fn = MEM(b27_fn1, 0x47ffe0 + 4 * (uint32_t)i);
    }
}

/* 0x425ea0 */
void __cdecl re_Stage_LoadPrepRun02(void)
{
    b27_run_table(0, 0x480018);
    B27_B(0x41a790, 0x41a610, 2);
    B27_A(0x401ca0, 0);
    B27_B(0x41a7b0, 0x41a610, 2);
}

/* 0x425f00 */
void __cdecl re_Stage_LoadPrepRun08(void)
{
    b27_run_table(1, 0x480027);
    B27_B(0x41a790, 0x41a610, 8);
    B27_A(0x401ca0, 1);
    B27_B(0x41a7b0, 0x41a610, 8);
}

/* 0x425f60 (same loop as 0x425f00, other argument table) */
void __cdecl re_Stage_LoadPrepRun0C(void)
{
    b27_run_table(1, 0x480037);
    B27_B(0x41a790, 0x41a610, 0xc);
    B27_A(0x401ca0, 2);
    B27_B(0x41a7b0, 0x41a610, 0xc);
}

/* 0x425fc0 */
void __cdecl re_Stage_LoadPrep0F(void)
{
    B27_A(0x41a690, 0xa);
    B27_A(0x41a710, 3);
    B27_A(0x41a5e0, 4);
    CALL(void, __cdecl, 0x432620, (void))();
    B27_A(0x41a6d0, 9);
    B27_A(0x41a660, 9);
    B27_A(0x41a730, 0);
    B27_A(0x41a720, 3);
    B27_A(0x41a650, 0xf);
    B27_B(0x41a790, 0x41a610, 0xf);
    B27_A(0x401ca0, 5);
    B27_B(0x41a7b0, 0x41a610, 0xf);
}

/* 0x426040 */
void __cdecl re_Stage_LoadPrep10(void)
{
    B27_A(0x41a690, 0xb);
    B27_A(0x41a710, 4);
    B27_A(0x41a5e0, 5);
    B27_A(0x41a6d0, 0xa);
    B27_A(0x41a660, 0);
    B27_A(0x41a720, 3);
    B27_A(0x41a650, 0x10);
    B27_B(0x41a790, 0x41a610, 0x10);
    B27_A(0x401ca0, 0xd);
    B27_B(0x41a7b0, 0x41a610, 0x10);
}

/* ---- boss gauge and states ---- */
#define BOSS_TBL(o) (*(uint8_t *)(0x4dd168 + 0x858 * (uint32_t)U8(o, 0x500)))

/* 0x4260c0 Boss_InitHealthGauge(o) */
void __cdecl re_Boss_InitHealthGauge(uint8_t *o)
{
    STAGE_PTR[5] = 0;
    U8(o, 0x4e5) = 0x64;
    U8(o, 0x4e6) = 3;
    U8(o, 0xb) = 0;
    G_GAUGE = 0x64;
    MEM(uint8_t, 0x4cf912) = 0xa0;
    MEM(uint8_t, 0x4cf915) = 0xff;
    G_GAUGE_TIER = 0;
}

/* 0x426100 Boss_UpdateGaugeTier(o): gauge (signed byte) -> tier 0..4, then count the tick and run 0x43dea0. */
void __cdecl re_Boss_UpdateGaugeTier(uint8_t *o)
{
    int8_t g = (int8_t)G_GAUGE;

    if (g >= 0x4b)
        G_GAUGE_TIER = 0;
    else if (g > 0x3c)
        G_GAUGE_TIER = 1;
    else if (g > 0x32)
        G_GAUGE_TIER = 2;
    else if (g > 0x1e)
        G_GAUGE_TIER = 3;
    else if (g > 0xa)
        G_GAUGE_TIER = 4;
    U32(o, 0x514) = U32(o, 0x514) + 1;
    CALL(void, __cdecl, 0x43dea0, (void *))(o);
}

/* 0x426180 Boss_StateTimeline(o): events keyed on the tick counter at +0x514. */
void __cdecl re_Boss_StateTimeline(uint8_t *o)
{
    CALL(void, __cdecl, 0x437bf0, (void *))(o);
    if (U32(o, 0x514) == 1)
        BOSS_TBL(o) = 0xb;
    if (U32(o, 0x514) == 0xa)
        MEM(uint8_t, 0x4cf915) = 1;
    if (U32(o, 0x514) == 0x96)
        U32(o, 0x4bc) = 0x4b9e40;
    {
        int32_t t = (int32_t)U32(o, 0x514);
        if (t == 0x97)
            U8(o, 0x550) = 1;
        if (t >= 0x97)
            CALL(void, __cdecl, 0x410720, (void))();
    }
    if (U32(o, 0x514) == 0xb4) {
        CALL(void, __cdecl, 0x403940, (uint32_t, uint32_t))(2, 0);
        B27_SND(0xa0190aff);
    }
    if (U32(o, 0x514) == 0xd2)
        CALL(void, __cdecl, 0x403940, (uint32_t, uint32_t))(2, 1);
    if (U32(o, 0x3c) == 0) {
        CALL(void, __cdecl, 0x415da0, (void *))(o);
        if (U16(o, 0x4c) == 0xdd) {
            B27_SND(0xa0190bff);
            U8(o, 0x550) = 0;
            MEM(uint16_t, 0x4db8c6) = 0x2000;
            CALL(void, __cdecl, 0x410770, (void))();
            CALL(void, __cdecl, 0x403950, (void))();
            BOSS_TBL(o) = 0xd;
        }
    }
}

/* 0x4262a0 Boss_GaugeStepState(o): while the boss slot is in mode 1, step the counter at +0x4cd and the gauge. */
void __cdecl re_Boss_GaugeStepState(uint8_t *o)
{
    if (BOSS_TBL(o) != 1)
        return;
    U8(o, 0x4cd) = U8(o, 0x4cd) + 1;
    G_GAUGE = G_GAUGE - 1;
    CALL(void, __cdecl, 0x43de50, (uint32_t))(0x3fcccccd);
    if ((int8_t)U8(o, 0x4e5) > (int8_t)U8(o, 0x4cd)) {
        if (*(uint8_t *)(0x4dd16f + 0x858 * (uint32_t)U8(o, 0x500)) != 0)
            return;
    }
    U8(o, 0x500) = 0xff;
    U8(o, 0x4cd) = 0;
    U8(o, 0x4e5) = 5;
    G_GAUGE = 5;
    MEM(uint8_t, 0x4cf912) = 0xa0;
    MEM(uint8_t, 0x4cf915) = 1;
    U32(o, 0x450) = 0x656e90;
    U16(o, 0x4a) = 0x51;
    CALL(void, __cdecl, 0x426370, (void *))(o);
    U8(o, 8) = 0x3a;
    CALL(void, __cdecl, 0x415e30, (void *))(o);
}

/* 0x426370 Boss_InitKnockVelocity(o): velocity (+0x24, +0x2c) towards the boss' home (+0x70, +0x78) scaled by K, heading to +0x12. */
void __cdecl re_Boss_InitKnockVelocity(uint8_t *o)
{
    long double a = (long double)KF(0x44d77c) - F32(o, 0x70);
    long double b = (long double)MEM(float, 0x4db8c0) - F32(o, 0x78);
    long double kz = (long double)KF(0x44d780) * b;
    long double kx = (long double)KF(0x44d780) * a;

    U32(o, 0x28) = 0x3e8ff4fd;
    F32(o, 0x2c) = (float)kz;
    F32(o, 0x24) = (float)kx;
    U16(o, 0x10) = 0;
    U16(o, 0x12) = (uint16_t)(CALL(uint16_t, __cdecl, 0x404e60, (float, float))((float)b, (float)a) - 0x8000);
}

/* 0x4263e0 Boss_KnockbackState(o): ballistic fall; lands when y + dy < floor (+0x4dc). */
void __cdecl re_Boss_KnockbackState(uint8_t *o)
{
    long double a = (long double)F32(o, 0x24) + F32(o, 0x18);
    long double b = (long double)F32(o, 0x28) + F32(o, 0x1c);
    long double c = (long double)F32(o, 0x2c) + F32(o, 0x20);
    long double s;

    F32(o, 0x18) = (float)a;
    F32(o, 0x1c) = (float)b;
    F32(o, 0x20) = (float)c;
    F32(o, 0x28) = (float)((long double)F32(o, 0x28) - KF(0x44d788));
    U16(o, 0x10) = U16(o, 0x10) - 0xbba;
    if (U32(o, 0x3c) == 0)
        U16(o, 0x4a) = 0x51;
    s = (long double)VF32(o, 0x28) + VF32(o, 0x1c);
    if (!(s >= (long double)F32(o, 0x4dc))) {
        U16(o, 0x10) = 0;
        U16(o, 0x12) = 0x4000;
        U32(o, 0x1c) = U32(o, 0x4dc);
        U32(o, 0x4bc) = 0x4b9e68;
        U8(o, 8) = 0x3b;
        U16(o, 0x4a) = 0x4f;
        U32(o, 0x20) = MEM(uint32_t, 0x4db8c0);
        CALL(void, __cdecl, 0x415e30, (void *))(o);
        B27_SND(0xa0112aff);
    }
}

/* 0x426480 Boss_StateAnimEvents(o) */
void __cdecl re_Boss_StateAnimEvents(uint8_t *o)
{
    CALL(void, __cdecl, 0x437bf0, (void *))(o);
    if (U16(o, 0x4e) == 0xd7 && U16(o, 0x44) == 0x14)
        CALL(void, __cdecl, 0x416680, (void *, uint32_t))(o, 8);
    if (U16(o, 0x4e) == 0xd8 && U16(o, 0x44) == 0x39)
        CALL(void, __cdecl, 0x416680, (void *, uint32_t))(o, 8);
    if (U32(o, 0x3c) == 0) {
        if (*(uint16_t *)U32(o, 0x4bc) == 0xffff)
            U16(o, 0x4a) = U16(o, 0x4c);
        else
            CALL(void, __cdecl, 0x415da0, (void *))(o);
        if (U16(o, 0x4a) == 0xd7)
            U8(o, 0xb) = 1;
    }
}
