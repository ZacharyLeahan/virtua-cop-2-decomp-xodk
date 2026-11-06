/* Lane MISC batch misc-b36 (coverage-driven): the low-address scene set-up / stage-event block 0x401640-0x403960 and Config_GetIniPath.
 *
 *  - 0x401640..0x401ca0: scene set-up sequences (the title / menu scenes): long runs of calls into the Snd_* / Hud_* / "ClearLayer" helpers.  Every
 *    argument is a pushed dword, so all calls go through the C0..C4 macros (uint32 arguments; floats are passed as their bit patterns).
 *  - 0x401ca0 / 0x401eb0: scene switch (short mode id; 0xffff = none).  0x41a6a0 / 0x401c80 / 0x401c90 / 0x403650 / 0x429e50 are one-byte `ret` stubs.
 *  - 0x401f10 Stage_TimedEvents: per-stage back-colour / backdrop-tile / camera events keyed on the 16-bit stage timer 0x4db8d8 (all compares unsigned).
 *  - 0x402cc0..0x403390: the scrolling backdrop (tiles drawn left / right of a start position, camera tracking and the sun-like quad group).
 *  - 0x403660: deferred sprite-cache cursor moves; 0x4037b0: the boss / progress bar.
 * x87: float stores are casts, every intermediate sum / product stays long double like the original (excess-precision=standard). */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))

#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_GetModuleFileNameA IAT(DWORD, (HMODULE, LPSTR, DWORD), 0x8073a4)

#define C0(a)            CALL(void, __cdecl, (a), (void))()
#define C1(a, p)         CALL(void, __cdecl, (a), (uint32_t))((uint32_t)(p))
#define C2(a, p, q)      CALL(void, __cdecl, (a), (uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q))
#define C3(a, p, q, r)   CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r))
#define C4(a, p, q, r, s) \
    CALL(void, __cdecl, (a), (uint32_t, uint32_t, uint32_t, uint32_t))((uint32_t)(p), (uint32_t)(q), (uint32_t)(r), (uint32_t)(s))

#define G_STAGE_TIMER   MEM(uint16_t, 0x4db8d8)
#define STAGE_CUR       MEM(uint8_t *, 0x4cf164)
#define SB(r, g, b)     CALL(void, __cdecl, 0x445cd0, (int16_t, int16_t, int16_t))((r), (g), (b))
#define Backdrop(m)     C1(0x402d70, m)                  /* Backdrop_Draw(mask) */
#define LUT_4000(a)     CALL(long double, __cdecl, 0x405110, (int16_t))(a)
#define SprCache_Cursor(x, y, l)  C3(0x429900, x, y, l)
#define SprCache_ShowAt(t, i)     C2(0x429a20, t, i)

static const float K_33_1  = 33.1f;
static const float K_16    = 16.0f;
static const float K_0_008 = 0.008f;
static const float K_0_1   = 0.1f;
static const float K_m32   = -32.0f;
static const float K_1_8   = 1.8f;
static const float K_0_25  = 0.25f;
static const float K_u_a0  = 0x1.7fff94p-7f;   /* bit pattern 0x3c3fffca */
static const float K_0_0625 = 0.0625f;

static uint32_t fbits(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }
static float    bitsf(uint32_t u) { union { float f; uint32_t u; } c; c.u = u; return c.f; }

/* 0x401640 Snd_ResetMixer: unit gains, zeroed pan / reverb setters. */
void __cdecl re_Snd_ResetMixer(void)
{
    C2(0x437ac0, 0x3f800000, 0x3f800000);
    C2(0x437ae0, 0x3f800000, 0x3f800000);
    C2(0x4379f0, 0, 0);
    C2(0x437a10, 0, 0);
    C2(0x437a30, 0, 0);
    C2(0x437a50, 0, 0);
}

/* 0x4016a0 Scene0_SetDefaults: clear two flags, device settings 0x412600..0x412640, the Snd_SetParam table and Snd (0x437ba0). */
void __cdecl re_Scene0_SetDefaults(void)
{
    uint8_t i;
    MEM(uint8_t, 0x806ae5) = 0;
    MEM(uint8_t, 0x806ae4) = 0;
    C1(0x412600, 0);
    C1(0x412610, 1);
    C1(0x412620, 2);
    C1(0x412630, 3);
    C1(0x412640, 3);
    C2(0x437b00, 2, 7);
    C2(0x437b00, 3, 6);
    C2(0x437b00, 1, 5);
    C2(0x437b00, 1, 4);
    for (i = 0; i < 7; i++)
        C2(0x437b00, (uint32_t)(uint16_t)(int16_t)MEM(int8_t, 0x44f2d8 + i), 3);   /* movsx ax, byte: only the low word is sign-extended */
    C2(0x437b00, 5, 2);
    C2(0x437b00, 0, 1);
    C1(0x437ba0, 0x12);
}

/* 0x401760 Scene0_Setup: three-layer bank loads (0x4377a0.. / 0x4378e0..) with their palette rect lists, colours, rect and video params. */
void __cdecl re_Scene0_Setup(void)
{
    MEM(uint8_t, 0x4cf90f) = 0;
    C1(0x40eab0, 0xd);
    C2(0x437770, 0x7a6ade, 0x8000);
    C0(0x4265f0);
    MEM(uint8_t, 0x44f2d4) = 1;
    C2(0x4377a0, 0x10, 0);
    C3(0x4378e0, 0x7f6ae0, 0, 0xc000);
    C4(0x437820, 0x7d0ae0, 0x7d0ae0, 0x7d0ae0, 0x7d0ae0);
    C1(0x437960, 0);
    C2(0x4377c0, 0x10, 0);
    C3(0x437900, 0x786ae0, 0, 0xc000);
    C4(0x437850, 0x7ccae0, 0x7ceae0, 0x7ccae0, 0x7ceae0);
    C1(0x437970, 0);
    C2(0x4377e0, 0, 0);
    C3(0x437920, 0x7eeae0, 0, 0xc000);
    C4(0x437880, 0x7caae0, 0x7caae0, 0x7caae0, 0x7caae0);
    C1(0x437980, 0);
    C2(0x437800, 0, 0);
    C3(0x437940, 0x7e6ae0, 0, 0xc000);
    C4(0x4378b0, 0x7c6ae0, 0x7c8ae0, 0x7c6ae0, 0x7c8ae0);
    C1(0x437990, 0);
    C0(0x401640);
    C4(0x4125e0, 0x7446ffff, 0x1032ffff, 0xfeeeffff, 0x55feffff);
    C1(0x437bb0, 2);
    C3(0x437bc0, 0, 0, 0);
    C4(0x437a70, 0, 0, 0x2c0, 0xf0);
    C1(0x412660, 0x5f);
    C1(0x412670, 8);
    C1(0x412650, 3);
    C2(0x4125c0, 2, 0);
}

/* 0x401930 SprCache_ShowCursorA: cursor (5, 0x1b, 0), show table 0x486788 idx 0. */
void __cdecl re_SprCache_ShowCursorA(void)
{
    SprCache_Cursor(5, 0x1b, 0);
    SprCache_ShowAt(0x486788, 0);
}

/* 0x401950 SprCache_ShowCursorB: cursor (0, 0, 1), table 0x486788 idx 2, then tail-jumps to 0x401930. */
void __cdecl re_SprCache_ShowCursorB(void)
{
    SprCache_Cursor(0, 0, 1);
    SprCache_ShowAt(0x486788, 2);
    C0(0x401930);
}

/* 0x401980 Scene0_Enter(): load texture pack 0x13, defaults + set-up, hud cache reset, sound ctrl word, clear layers 0..3 of group 1. */
void __cdecl re_Scene0_Enter(void)
{
    uint8_t i;
    C1(0x41a650, 0x13);
    C0(0x4016a0);
    C0(0x401760);
    C0(0x436680);
    C1(0x4379c0, 0x10000f);
    for (i = 0; i < 4; i++)
        C2(0x4366a0, 1, i);
    C0(0x401950);
}

/* 0x4019d0 Scene1_Setup: second scene's bank loads, colour / texture state and the Hud_ClearLayer(2, 0..3) run. */
void __cdecl re_Scene1_Setup(void)
{
    C1(0x40eab0, 5);
    MEM(uint8_t, 0x44f2d4) = 2;
    C2(0x4377a0, 0, 0);
    C3(0x4378e0, 0x7f6ae0, 0, 0xc000);
    C4(0x437820, 0x7ccae0, 0x7ceae0, 0x7ccae0, 0x7ceae0);
    C3(0x437900, 0x7f6ae0, 0, 0xc000);
    C4(0x437850, 0x7d0ae0, 0x7d0ae0, 0x7d0ae0, 0x7d0ae0);
    C3(0x437920, 0x7e7da0, 0, 0xc000);
    C4(0x437880, 0x7caae0, 0x7caae0, 0x7caae0, 0x7caae0);
    C3(0x437940, 0x7e6ae0, 0, 0xc000);
    C4(0x4378b0, 0x7c6ae0, 0x7c8ae0, 0x7c6ae0, 0x7c8ae0);
    C0(0x401640);
    C0(0x436680);
    C1(0x437bb0, 0x57);
    C4(0x4125e0, 0x55674fee, 0x123ffee, 0xffffffff, 0xffffffff);
    C1(0x4379c0, 0x13000c);
    C1(0x412590, 0x7a69e0);
    C1(0x412530, 0x786ae0);
    C2(0x4124e0, 0, 0);
    C3(0x412570, 0x786ae0, 0, 0xc000);
    C1(0x412580, 0);
    C1(0x4124c0, 0x7a6ae0);
    C1(0x4124d0, 0x7a6ae0);
    C1(0x412550, 0);
    C1(0x412560, 0);
    C2(0x412510, 0x786ae0, 0x41);
    C2(0x412520, 0x786ae0, 0x41);
    C1(0x4125a0, 0);
    C1(0x4124f0, 0);
    C2(0x412500, 0x43300000, 0x42f00000);
    C2(0x412540, 0x43300000, 0x42f00000);
    C1(0x4124f0, 1);
    C2(0x412500, 0x43300000, 0x42f00000);
    C2(0x412540, 0x43300000, 0x42f00000);
    C4(0x437a70, 0, 0, 0x160, 0xf0);
    C1(0x412660, 0x5f);
    C1(0x412670, 8);
    C1(0x412650, 3);
    C2(0x4125c0, 2, 0xf);
    C2(0x4366a0, 2, 0);
    C2(0x4366a0, 2, 1);
    C2(0x4366a0, 2, 2);
    C2(0x4366a0, 2, 3);
    C2(0x437770, 0x7a6ade, 0x8000);
    C0(0x403650);
    MEM(uint8_t, 0x806aec) = 0;
}

/* 0x401ca0 Scene_Switch(mode): leave the current scene (mode 0xd is treated as 0) and set up scene `mode` (-1..5):
 * cases -1 / 5 (default scene), 0 (camera reset 160 / 238 / 1.0), 1 (extra bank 0x7f6ee0), 2 (cursor + sound param), 3 / 4 (nothing extra). */
void __cdecl re_Scene_Switch(int16_t mode)
{
    uint16_t si = (uint16_t)mode;
    uint32_t edi = (si == 0xd) ? 0u : 0xffffffffu;
    uint16_t di;
    int32_t idx;
    edi = (edi & 0xffff0000u) | ((edi & si) & 0xffffu);          /* and di, si */
    di = (uint16_t)edi;
    if (di != 0xffff)
        C1(0x41a6a0, edi);                                          /* stub (ret) */
    C0(0x418b50);
    C2(0x4366a0, 2, 2);
    C3(0x437900, 0x7faae0, 0, 0xc000);
    if (si == 0xd || si == 5)
        C1(0x41a6a0, 0xd);
    if (si != 0xd && si != 0xffff) {
        C0(0x401c90);
    } else {
        C3(0x437920, 0x7e8a20, 0, 0xc000);
        C0(0x436680);
        C0(0x401c80);
    }
    MEM(uint8_t, 0x786ad0) = 0;
    idx = (int32_t)(int16_t)di + 1;
    if ((uint32_t)idx <= 6) {
        switch (idx) {
        case 0:
        case 6:
            C0(0x418b30);
            SprCache_Cursor(0, 0, 1);
            if ((int16_t)di == 5)
                C1(0x412550, 0);
            C1(0x4125a0, 0);
            C1(0x4124c0, 0x7a6ae0);
            break;
        case 1:
            C0(0x418b30);
            SprCache_Cursor(0, 0, 1);
            MEM(uint32_t, 0x806ae0) = 0x43200000;
            MEM(uint32_t, 0x806ae8) = 0x436e0000;
            MEM(uint32_t, 0x806af4) = 0x3f800000;
            C1(0x4125a0, 0);
            C1(0x4124c0, 0x7a6ae0);
            break;
        case 2:
            C3(0x437900, 0x7f6ee0, 0, 0xc000);
            SprCache_Cursor(0, 0, 1);
            C1(0x4125a0, 0);
            C1(0x4124c0, 0x7a6ae0);
            C1(0x4124d0, 0x7acae0);
            break;
        case 3:
            SprCache_Cursor(0, 0, 1);
            SprCache_Cursor(0, 0, 0);
            C0(0x418b30);
            C2(0x437b00, 1, 2);
            C1(0x4125a0, 0);
            C1(0x4124c0, 0x7a6ae0);
            C1(0x4124d0, 0x7aaae0);
            break;
        default:
            break;
        }
    }
    C2(0x4366a0, 2, 2);
    C2(0x4366a0, 2, 3);
    C0(0x418b30);
}

/* 0x401eb0 Scene_SwitchSimple(mode): stub call, then mode 3 -> 0x418b30; mode 4 -> 0x418b30, stub, camera reset (160 / 238 / 1.0). */
void __cdecl re_Scene_SwitchSimple(int16_t mode)
{
    C1(0x41a6a0, (uint32_t)(int32_t)mode);
    if (mode == 3) {
        C0(0x418b30);
    } else if (mode == 4) {
        C0(0x418b30);
        C1(0x41a6a0, 3);
        MEM(uint32_t, 0x806ae0) = 0x43200000;
        MEM(uint32_t, 0x806ae8) = 0x436e0000;
        MEM(uint32_t, 0x806af4) = 0x3f800000;
    }
}

/* 0x401f10 Stage_TimedEvents: Gfx back colour + backdrop (0x402d70) + camera (0x403250 / 0x403390) events by stage id (+0x18 of the stage record)
 * and the 16-bit stage timer.  Stage ids 0 and 5 share the long table (the long double wrapper compares are all unsigned 16-bit). */
void __cdecl re_Stage_TimedEvents(void)
{
    uint16_t t;
    uint8_t flag;
    int32_t n;
    switch (S16(STAGE_CUR, 0x18)) {
    case 1:
        t = G_STAGE_TIMER;
        if (t > 0x575) {
            if (U8(STAGE_CUR, 0xb) == 0) {
                if (t < 0x6cc)      { SB(0x40, 8, 8); return; }
                if (t < 0x834)      { SB(0xb0, 0x98, 0x60); return; }
                if (t < 0x960)      { SB(0x80, 0x80, 0x80); return; }
                if (t < 0xa0d)      { SB(0x30, 0x58, 0x60); Backdrop(0xf); return; }
                if (t < 0xa75)      { SB(0xb0, 0x98, 0x60); Backdrop(0xf); return; }
                SB(0x90, 0xe0, 0xf8); Backdrop(0xf);
                return;
            }
            if (t < 0x614)  { SB(8, 0x40, 8); return; }
            if (t < 0x708)  { SB(0x40, 8, 8); return; }
            if (t < 0x7a8)  { SB(8, 0x40, 8); return; }
            if (t < 2000)   { SB(0x40, 8, 8); return; }
            if (t < 0x7f8)  { SB(8, 0x40, 8); return; }
            if (t < 0x82f)  { SB(0x40, 8, 8); return; }
            if (t < 0x852)  { SB(8, 0x40, 8); return; }
            if (t < 0x893)  { SB(0x70, 0x70, 0x50); return; }
            if (t < 0x922)  { SB(0x70, 0x70, 0x50); return; }
            if (t < 0x9c9)  { SB(0x30, 0x58, 0x60); return; }
            SB(0x68, 0x80, 0x88); Backdrop(0xf);
            return;
        }
        if (t < 0x46)   { SB(0x50, 0x50, 0x58); Backdrop(3); return; }
        if (t < 0x154)  { SB(0x50, 0x50, 0x58); Backdrop(0xf); return; }
        if (t < 0x226)  { SB(0x80, 0x80, 0x80); return; }
        if (t < 0x27b)  { SB(0x40, 8, 8); return; }
        if (t < 0x2b2)  { SB(0x80, 0x80, 0x80); return; }
        if (t < 0x2c1)  { SB(0x70, 0x70, 0x50); return; }
        if (t < 0x2e4)  { SB(0x40, 8, 8); return; }
        if (t < 0x2ee)  { SB(0x70, 0x70, 0x50); return; }
        if (t < 800)    { SB(0, 0, 0); Backdrop(0xf); return; }
        if (t < 0x37e)  { SB(0, 0, 0); return; }
        if (t < 1000)   { SB(0x40, 8, 8); return; }
        SB(8, 8, 0x40);
        return;
    case 2:
        t = G_STAGE_TIMER;
        if (t < 0xf96) {
            if (t == 0)     { SB(0x90, 0x90, 0x90); Backdrop(0xf); return; }
            if (t < 0x46)   { SB(0x90, 0x90, 0x90); return; }
            if (t < 0x6d1)  { SB(0, 0, 0x40); return; }
            if (t < 0xa28)  { SB(0x80, 0x80, 0x50); Backdrop(0xf); return; }
            if (t < 0xa8c)  { SB(0, 0, 0x40); return; }
            if (t < 0xcbc)  { SB(0, 0, 0x40); Backdrop(0xf); return; }
            if (t == 0xee2) { SB(0, 0, 0x40); Backdrop(0xf); return; }
            SB(0, 0, 0x40);
            return;
        }
        if (U8(STAGE_CUR, 0xb) == 0) {
            if (t < 0xffd)  { SB(0x90, 0x90, 0x90); return; }
            if (t < 0x1676) { SB(0, 0, 0); return; }
            if (t < 0x1a5e) { SB(0, 0, 0x40); return; }
            if (t < 0x1ae0) { SB(0, 0, 0x40); Backdrop(0xf); return; }
            SB(0, 0, 0x40);
            return;
        }
        /* camera pan for the second route: x sweeps with the timer */
        if (t < 0x1073 || t > 0x1086) {
            float fx;
            if (t != 0x1087) {
                if (t < 0x1088) {
                    if (t < 0x14dd) goto colors2;
                } else if (t < 0x14dd) {
                    C0(0x403250);
                    goto colors2;
                }
                if (t > 0x14f0) goto colors2;
                n = (int32_t)t - 0x14dc;
                fx = (float)((long double)n * K_m32 + MEM(float, 0x806ae0));
                CALL(void, __cdecl, 0x403390, (float, float))(fx, MEM(float, 0x806ae8));
                goto colors2;
            }
            MEM(uint16_t, 0x806af2) = 0x8000;
            MEM(uint16_t, 0x806af0) = 0x8000;
            MEM(uint32_t, 0x806ae0) = 0x444d9000;
            CALL(void, __cdecl, 0x403390, (float, float))(822.25f, MEM(float, 0x806ae8));
        } else {
            n = (int32_t)t - 0x1072;
            CALL(void, __cdecl, 0x403390, (float, float))((float)((long double)n * K_33_1 + MEM(float, 0x806ae0)), MEM(float, 0x806ae8));
        }
    colors2:
        t = G_STAGE_TIMER;
        if (t < 0x1004) { SB(0, 0, 0x40); return; }
        if (t < 0x1518) { SB(0x50, 0x50, 0x58); Backdrop(0xf); return; }
        if (t < 0x15e0) { SB(0x50, 0x50, 0x58); return; }
        if (t < 0x166c) { SB(0, 0, 0); return; }
        if (t < 0x1a7c) { SB(0, 0, 0x40); return; }
        if (t < 0x1ae0) { SB(0, 0, 0x40); Backdrop(0xf); return; }
        SB(0, 0, 0x40);
        return;
    case 3:
        SB(0x80, 0x80, 0x50);
        Backdrop(0xf);
        return;
    case 4:
        t = G_STAGE_TIMER;
        if (t < 0x146) { SB(0x80, 0x80, 0x50); Backdrop(0xf); return; }
        if (t < 0x4fa) { SB(0x50, 0x50, 0x58); Backdrop(0xf); return; }
        if (t < 2000)  { SB(0xbf, 0x60, 0x3f); Backdrop(0xf); return; }
        SB(0, 0, 0);
        return;
    case 6:
        SB(0x50, 0x50, 0x58);
        t = G_STAGE_TIMER;
        if (t > 0x29c) {
            if (t < 0x2f2) { Backdrop(0xc); return; }
            if (t > 0x562) {
                if (t < 0x5be) { Backdrop(0xc); return; }
                if (t > 0x654 && t < 0x6a6)
                    Backdrop(0xc);
            }
        }
        return;
    case 7:
        SB(MEM(int16_t, 0x4d45d0), MEM(int16_t, 0x4d45de), MEM(int16_t, 0x4d45dc));
        if (MEM(int32_t, 0x4d45fc) == 0)
            Backdrop(0);
        else
            Backdrop(0xf);
        return;
    case 0:
    case 5:
        break;
    default:
        return;
    }

    /* stage ids 0 and 5 */
    t = G_STAGE_TIMER;
    if (t < 0xaf1) {
        if (t == 0) {
            SB(0x50, 0x50, 0x58); Backdrop(0xc);
        } else if (t < 0x6b) {
            SB(0x50, 0x50, 0x58); Backdrop(4);
        } else if (t < 0x352) {
            SB(0x50, 0x50, 0x58);
        } else if (t == 0xa1d) {
            SB(0x28, 0x48, 0x98); Backdrop(0xf);
        } else if (t == 0xa1e || t == 0xa1f) {
            SB(0x28, 0x48, 0x98);
        } else if (t == 0xa8b) {
            SB(0x28, 0x48, 0x98); Backdrop(0xf);
        } else if (t == 0xa8c) {
            SB(0x28, 0x48, 0x98);
        } else {
            SB(0x50, 0x50, 0x58); Backdrop(0xf);
        }
        if (t > 0x3ac && t < 0x3c1) {
            n = (int32_t)t - 0x3ac;
            CALL(void, __cdecl, 0x403390, (float, float))((float)((long double)n * K_33_1 + MEM(float, 0x806ae0)), MEM(float, 0x806ae8));
            return;
        }
        if (t > 0x3c0 && t < 0x88e) {
            if (t == 0x3c1) {
                MEM(uint32_t, 0x806ae0) = 0x444d9000;
                MEM(uint16_t, 0x806af2) = 0xc542;
                MEM(uint16_t, 0x806af0) = 0xc542;
            }
            C0(0x403250);
            return;
        }
        if (t < 0x88f || t > 0x8b6)
            return;
        n = (int32_t)t - 0x88e;
        CALL(void, __cdecl, 0x403390, (float, float))((float)((long double)n * K_16 + MEM(float, 0x806ae0)), MEM(float, 0x806ae8));
        return;
    }

    /* t >= 0xaf1: the dolly-out.  Route flag (+0xb) picks the end time of the zoom (0x13f6 / 0x13ba). */
    flag = U8(STAGE_CUR, 0xb);
    {
        uint16_t lim1 = flag ? 0x1389 : 0x13cf;       /* below: plain camera tracking (0x403250) */
        uint16_t lim2 = flag ? 0x13ba : 0x13f6;       /* above: no more zoom */
        int32_t base  = flag ? 5000 : 0x13ce;
        if (t == 0xaf1) {
            MEM(uint32_t, 0x806af4) = 0x3f800000;
            MEM(uint16_t, 0x806af2) = 0xbffa;
            MEM(uint32_t, 0x806ae0) = 0x444d9000;
            MEM(uint32_t, 0x806ae8) = 0x436e0000;
            MEM(uint16_t, 0x806af0) = 0xbffa;
            CALL(void, __cdecl, 0x403390, (float, float))(MEM(float, 0x806ae0), 238.0f);
        } else if (t < 0xb06) {
            CALL(void, __cdecl, 0x403390, (float, float))(MEM(float, 0x806ae0), MEM(float, 0x806ae8));
        } else if (t < lim1) {
            C0(0x403250);
        } else if (t <= lim2) {
            long double nn;
            float fy;
            n = (int32_t)t - base;
            nn = (long double)n;
            MEM(float, 0x806af4) = (float)(1.0L / (1.0L - nn * K_0_008));
            fy = (float)((long double)MEM(float, 0x806ae8) - nn * K_0_1);
            CALL(void, __cdecl, 0x403390, (float, float))(MEM(float, 0x806ae0), fy);
        }
    }
    t = G_STAGE_TIMER;
    if (t == 0x1585) { SB(0x28, 0x48, 0x98); Backdrop(0xf); return; }
    if (t > 0x1585 && t < 0x16ac) { SB(0x28, 0x48, 0x98); return; }
    if (t == 0x174d) { SB(0x28, 0x48, 0x98); Backdrop(0xf); return; }
    if (t == 0x174e) { SB(0x28, 0x48, 0x98); return; }
    SB(0x50, 0x50, 0x58);
    Backdrop(0xf);
}

/* 0x402cc0 Rect_DrawLeft(rect, attr): 0 if the right edge (rect[2]) is negative; draws via Gfx_DrawSaturnRect unless the rect is entirely off screen
 * (left > 368.0 / top > 240.0 as signed bit patterns, or a negative right / bottom); returns 1. */
int __cdecl re_Rect_DrawLeft(const float *r, const uint16_t *attr)
{
    const uint32_t *b = (const uint32_t *)r;
    if (b[2] > 0x80000000u) return 0;
    if ((int32_t)b[0] <= 0x43b00000 && (int32_t)b[1] <= 0x43700000 && b[2] <= 0x80000000u && b[3] <= 0x80000000u)
        CALL(void, __cdecl, 0x445820, (const void *, const void *, uint32_t))(r, attr, 0x4fffff);
    return 1;
}

/* 0x402d20 Rect_DrawRight(rect, attr): 0 if the left edge is beyond 352.0 (signed bits); otherwise as Rect_DrawLeft (without the right edge test). */
int __cdecl re_Rect_DrawRight(const float *r, const uint16_t *attr)
{
    const uint32_t *b = (const uint32_t *)r;
    if ((int32_t)b[0] > 0x43b00000) return 0;
    if ((int32_t)b[1] <= 0x43700000 && b[2] <= 0x80000000u && b[3] <= 0x80000000u)
        CALL(void, __cdecl, 0x445820, (const void *, const void *, uint32_t))(r, attr, 0x4fffff);
    return 1;
}

/* 0x402d70 Backdrop_Draw(mask): the scrolling backdrop (two tile sets of two textures, drawn leftward / rightward of the start x until a tile is
 * off screen).  mask bits 1/2/4/8 pick the four runs (swapped pairs when the mirror flag 0x4c8940 is set). */
void __cdecl re_Backdrop_Draw(uint32_t mask)
{
    float R[4];
    float l4, lc, fs, l8, l10, fy, x, yy, fs2, stp;
    long double s, d, tmp, q, a, t;
    int16_t sVar1;
    int32_t idx, n;
    const uint32_t *ptrs;
    uint32_t cnt;
    int b, mirror;

    l4 = (float)(uint32_t)MEM(uint16_t, 0x4cf266);
    lc = (float)((long double)MEM(float, 0x4cf260) + 32.0L);
    fs = (float)(uint32_t)MEM(uint16_t, 0x4cf268);
    s = LUT_4000(0xaaa);
    l10 = (float)((long double)l4 / s + 32.0L);
    sVar1 = S16(STAGE_CUR, 0x18);
    if (sVar1 == 2 && G_STAGE_TIMER == 0xee2) {
        l8 = 1.0f;
        idx = 7;
    } else {
        idx = (sVar1 == 7) ? 8 : (int32_t)(uint8_t)sVar1;
        d = (long double)l10 / (long double)lc;
        l8 = (float)d;
        if (d > 10.0L)
            l8 = 10.0f;
    }
    n = (int32_t)MEM(int16_t, 0x4db8b4);
    mirror = MEM(uint8_t, 0x4c8940) != 0;
    if (!mirror)
        fy = (float)(-((long double)l8 * (long double)l4 + (long double)n * K_0_0625) + 176.0L);
    else
        fy = (float)(-(((long double)l8 * (long double)l4 - (long double)n * K_0_0625) + 176.0L));
    {
        int16_t b16 = (int16_t)((int16_t)MEM(int16_t, 0x4db8c4) >> 1);
        a = (long double)(int32_t)MEM(int16_t, 0x4db8b2);
        t = a / (long double)(int32_t)b16;
        t = t * ((long double)l8 * (long double)l4);
        t = t + (long double)fs;
        t = t + 112.0L;
        t = t - (long double)l8 * (long double)fs;
        t = t - (long double)fs;
        t = t + 256.0L;
        yy = (float)t;
    }
    if (sVar1 != 7 && fbits(yy) > 0x80000000u)
        yy = 0.0f;
    ptrs = (const uint32_t *)MEM(uint32_t, 0x44f378 + idx * 4);
    tmp = (long double)MEM(float, 0x44f2f0 + idx * 4) + (long double)yy;
    x  = (float)(-((long double)fy / (long double)l8));
    yy = (float)(-(tmp / (long double)l8));
    if (sVar1 == 7 && (int32_t)fbits(yy) > 0)
        SB(MEM(uint16_t, 0x4d45f0), MEM(uint16_t, 0x4d45ee), MEM(uint16_t, 0x4d45ec));
    q = 256.0L / (long double)l8;
    fs2 = (float)q;
    stp = (float)(q * 2.0L);
    if ((int32_t)fbits(x) > 0x43b00000) {
        cnt = 0;
        while ((int32_t)fbits(x) > 0x43b00000) {
            x = (float)((long double)x - (long double)stp);
            cnt++;
            if (cnt > 0x64) return;
        }
    } else if (fbits(x) > 0x80000000u) {
        cnt = 0;
        while (fbits(x) > 0x80000000u) {
            x = (float)((long double)stp + (long double)x);
            cnt++;
            if (cnt > 0x64) return;
        }
    }
    R[0] = x;
    R[1] = yy;
    R[2] = 0.0f;
    R[3] = (float)((long double)fs2 + (long double)yy);
    {
        int r;
        int (__cdecl *drawL)(const float *, const void *) = (int (__cdecl *)(const float *, const void *))(uintptr_t)0x402cc0;
        int (__cdecl *drawR)(const float *, const void *) = (int (__cdecl *)(const float *, const void *))(uintptr_t)0x402d20;
        uint32_t m1 = mirror ? 2u : 1u, m2 = mirror ? 1u : 2u, m3 = mirror ? 8u : 4u, m4 = mirror ? 4u : 8u;
        b = 1;
        if (mask & m1) {
            do { b = (b + 1) & 1; R[2] = R[0]; R[0] = (float)((long double)R[0] - (long double)fs2); r = drawL(R, (const void *)ptrs[b]); } while (r);
        }
        R[2] = x;
        b = 0;
        if (mask & m2) {
            do { b = (b + 1) & 1; R[0] = R[2]; R[2] = (float)((long double)R[2] + (long double)fs2); r = drawR(R, (const void *)ptrs[b]); } while (r);
        }
        R[1] = R[3];
        R[3] = (float)((long double)R[3] + (long double)fs2);
        R[0] = x;
        b = 1;
        if (mask & m3) {
            do { b = (b + 1) & 1; R[2] = R[0]; R[0] = (float)((long double)R[0] - (long double)fs2); r = drawL(R, (const void *)ptrs[b + 2]); } while (r);
        }
        R[2] = x;
        b = 0;
        if (mask & m4) {
            do { b = (b + 1) & 1; R[0] = R[2]; R[2] = (float)((long double)R[2] + (long double)fs2); r = drawR(R, (const void *)ptrs[b + 2]); } while (r);
        }
    }
}

/* 0x403250 Backdrop_TrackCamera: track the camera x offset (words 0x806af0 / af2, previous / current), recompute zoom 0x806af4 and the quad group
 * position, call Backdrop_DrawFrame(x, y), then roll the words (af2 = old af0, af0 = timer-ish word 0x4db8de). */
void __cdecl re_Backdrop_TrackCamera(void)
{
    uint16_t a;
    int32_t d;
    long double v, r, sum, inv, A, B, D, C;
    float ox, g;
    int32_t k;
    uint16_t c;

    a = MEM(uint8_t, 0x4dcdae) ? MEM(uint16_t, 0x806af2) : MEM(uint16_t, 0x806af0);
    MEM(uint16_t, 0x806af0) = a;
    d = (int32_t)MEM(uint16_t, 0x4db8de) - (int32_t)a;
    v = (long double)(d * 3) * (long double)K_0_25;
    ox = (float)v;
    if (!(v < 400.0L))
        ox = 400.0f;
    if (fbits(ox) >= 0xc3c80000u)
        ox = bitsf(0xc3c80000u);
    r = (long double)(int32_t)MEM(int16_t, 0x4db8ce) / (long double)(int32_t)MEM(int16_t, 0x4db8cc);
    sum = r + (long double)1.0f;
    inv = (long double)1.0f / sum;
    MEM(float, 0x806af4) = (float)sum;
    MEM(float, 0x44f39c) = (float)inv;
    g = MEM(float, 0x44f39c);
    A = (long double)g * 460.0L;
    B = (long double)g * 340.0L;
    A = A * 0.5L;
    B = B * 0.5L;
    k = (int32_t)MEM(int16_t, 0x4db8dc);
    D = (long double)MEM(float, 0x44f3a0) - (long double)ox;
    C = (long double)MEM(float, 0x44f3a4) - (long double)k * (long double)K_u_a0;
    {
        float fx = (float)((A + D) - 230.0L);
        float fy2 = (float)((B + C) - 170.0L);
        CALL(void, __cdecl, 0x403390, (float, float))(fx, fy2);
    }
    c = MEM(uint16_t, 0x806af0);
    MEM(uint16_t, 0x806af2) = c;
    MEM(uint16_t, 0x806af0) = MEM(uint16_t, 0x4db8de);
}

/* 0x403390 Backdrop_DrawFrame(px, py): the sprite at 0x4623a0 (Gfx_DrawSpriteRot, scale 2 * zoom) and the four saturn quads at 0x44f3a8 around the
 * scaled / offset position (832 - px, 346 - py; x negated when mirrored).  zoom = float 0x806af4. */
void __cdecl re_Backdrop_DrawFrame(float px, float py)
{
    float P[4];
    float S[10];
    P[0] = (float)(832.0L - (long double)px);
    if (MEM(uint8_t, 0x4c8940) != 0)
        P[0] = -P[0];
    P[1] = (float)(346.0L - (long double)py);
    P[3] = (float)((long double)MEM(float, 0x806af4) * 2.0L);
    P[2] = 0.0f;
    Gfx_DrawSpriteRot(P, (const void *)0x4623a0, 0);

#define Z   ((long double)MEM(float, 0x806af4))
    /* quad 1: x0 = -512, y0 = 40; x1 = -256, y1 = -6 */
    S[0] = (float)(Z * -512.0L + (long double)P[0]);
    S[1] = (float)(Z * 40.0L + (long double)P[1]);
    S[4] = (float)(Z * -256.0L + (long double)P[0]);
    S[5] = (float)(Z * -6.0L + (long double)P[1]);
    S[2] = 0.0f; S[3] = 0.0f;
    S[6] = S[4]; S[7] = S[1]; S[8] = S[0]; S[9] = S[1];
    Gfx_DrawSaturnQuad(S, (const uint16_t *)0x44f3a8);

    /* quad 2: x0 = 254, y0 = -6; x1 = 510, y1 = 40 */
    S[0] = (float)(Z * 254.0L + (long double)P[0]);
    S[1] = (float)(Z * -6.0L + (long double)P[1]);
    S[4] = (float)(Z * 510.0L + (long double)P[0]);
    S[5] = (float)(Z * 40.0L + (long double)P[1]);
    S[2] = 0.0f;
    S[6] = S[0]; S[7] = S[5]; S[8] = S[0]; S[9] = S[1];
    Gfx_DrawSaturnQuad(S, (const uint16_t *)0x44f3a8);

    /* quad 3 */
    S[0] = (float)(Z * -436.0L + (long double)P[0]);
    S[1] = (float)(Z * -280.0L + (long double)P[1]);
    S[4] = (float)(Z * -416.0L + (long double)P[0]);
    S[6] = (float)(Z * -180.0L + (long double)P[0]);
    S[7] = (float)(Z * -28.0L + (long double)P[1]);
    S[8] = (float)(Z * -204.0L + (long double)P[0]);
    S[2] = 0.0f;
    S[5] = S[1]; S[9] = S[7];
    Gfx_DrawSaturnQuad(S, (const uint16_t *)0x44f3a8);

    /* quad 4 */
    S[0] = (float)(Z * 414.0L + (long double)P[0]);
    S[1] = (float)(Z * -280.0L + (long double)P[1]);
    S[4] = (float)(Z * 434.0L + (long double)P[0]);
    S[6] = (float)(Z * 204.0L + (long double)P[0]);
    S[7] = (float)(Z * -28.0L + (long double)P[1]);
    S[8] = (float)(Z * 184.0L + (long double)P[0]);
    S[2] = 0.0f;
    S[5] = S[1]; S[9] = S[7];
    Gfx_DrawSaturnQuad(S, (const uint16_t *)0x44f3a8);
#undef Z
}

/* 0x403660 SprCache_FlushPending: if 0x53601a is clear, apply the two deferred cursor moves (flags 0x44f2d0 / 0x44f2d1), clearing each flag.
 * The following call to 0x429e50 is a one-byte `ret` stub. */
void __cdecl re_SprCache_FlushPending(void)
{
    if (MEM(uint8_t, 0x53601a) != 0)
        return;
    if (MEM(uint8_t, 0x44f2d0) != 0) {
        SprCache_Cursor(MEM(uint16_t, 0x786ac8), MEM(uint16_t, 0x786ace), 3);
        C4(0x429e50, 0x44f4b8, 0x4d1250, MEM(uint16_t, 0x4d024e), MEM(uint16_t, 0x4d4250));   /* stub */
        MEM(uint8_t, 0x44f2d0) = 0;
    }
    if (MEM(uint8_t, 0x44f2d1) != 0) {
        SprCache_Cursor(MEM(uint16_t, 0x786aca), MEM(uint16_t, 0x786acc), 3);
        C4(0x429e50, 0x44f4b8, 0x4d1250, (uint16_t)(MEM(uint16_t, 0x4d024e) + 9), MEM(uint16_t, 0x4d4250));   /* stub */
        MEM(uint8_t, 0x44f2d1) = 0;
    }
}

/* 0x4037b0 Hud_DrawBar(value): the framed bar at the top; fill width = (int)(value * 1.8), x from 192; value stored at 0x44f3e4. */
void __cdecl re_Hud_DrawBar(int32_t value)
{
    float R[4];
    int32_t w;
    MEM(int32_t, 0x44f3e4) = value;
    w = (int32_t)(int64_t)((long double)MEM(int32_t, 0x44f3e4) * (long double)K_1_8);   /* __ftol */
    if (w <= 1)
        w = 0;
    R[0] = 129.0f; R[1] = 64.0f; R[2] = 187.0f; R[3] = 93.0f;
    Gfx_DrawSprite(R, (const uint16_t *)0x462370, 0x4fffff);
    R[0] = 192.0f; R[1] = 69.0f; R[2] = 479.0f; R[3] = 70.0f;
    Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3d8, 0);
    R[0] = 192.0f; R[1] = 86.0f; R[2] = 479.0f; R[3] = 87.0f;
    Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3d8, 0);
    R[0] = 191.0f; R[1] = 70.0f; R[2] = 192.0f; R[3] = 86.0f;
    Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3d8, 0);
    R[0] = 479.0f; R[1] = 70.0f; R[2] = 480.0f; R[3] = 86.0f;
    Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3d8, 0);
    R[1] = 70.0f;
    R[3] = 86.0f;
    if (w != 0) {
        R[0] = 192.0f;
        R[2] = (float)((long double)w + 192.0L);
        Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3b8, 0);
    }
    R[0] = (float)((long double)w + 192.0L);
    R[2] = 479.0f;
    Gfx_DrawRectPoly(R, (const uint16_t *)0x44f3c8, 0);
}

/* 0x403950 Flag4cf90f_Clear */
void __cdecl re_Flag4cf90f_Clear(void)
{
    MEM(uint8_t, 0x4cf90f) = 0;
}

/* 0x403960 SprCache_ShowCursorC: cursor (4, 0xd, 2), show table 0x44f490 idx 0. */
void __cdecl re_SprCache_ShowCursorC(void)
{
    SprCache_Cursor(4, 0xd, 2);
    SprCache_ShowAt(0x44f490, 0);
}

/* 0x405fc0 Config_GetIniPath(hModule, name): GetModuleFileNameA into the 128-byte buffer 0x4cead8, cut after the last '\' or '/', append `name`,
 * and (re)seed the pointer globals into the 0x4cf9xx config block.  Returns the buffer. */
char * __cdecl re_Config_GetIniPath(HMODULE hMod, const char *name)
{
    char *buf = (char *)0x4cead8;
    char *p1, *p2, *p;
    char *dst;
    X_GetModuleFileNameA(hMod, buf, 0x80);
    p1 = CALL(char *, __cdecl, 0x448830, (const char *, int))(buf, 0x5c);
    p2 = CALL(char *, __cdecl, 0x448830, (const char *, int))(buf, 0x2f);
    p = p1;
    if ((uintptr_t)p2 > (uintptr_t)p1) p = p2;
    p[1] = 0;
    dst = buf;
    while (*dst) dst++;
    while ((*dst++ = *name++) != 0) { }
    MEM(uint32_t, 0x7869f0) = 0x4cf944;
    MEM(uint32_t, 0x786aa0) = 0x4cfa04;
    MEM(uint32_t, 0x786aa8) = 0x4cf948;
    MEM(uint32_t, 0x786aac) = 0x4cf956;
    MEM(uint32_t, 0x786a98) = 0x4cfa10;
    MEM(uint32_t, 0x786a90) = 0x4cf964;
    MEM(uint32_t, 0x786a94) = 0x4cf9b4;
    return buf;
}
