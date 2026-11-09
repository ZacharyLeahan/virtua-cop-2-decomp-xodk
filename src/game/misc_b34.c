/* Lane MISC batch misc-b34 (coverage-driven): sound/DirectSound helpers 0x4379c0-0x437de0, the stage-intro player picker / scene
 * 0x43ab00-0x43ac90, small def-record helpers 0x43cd10-0x43cdb0, the scripted stage-actor drawing + timeline 0x43f4c0-0x43f6a0, three
 * "animation command" steppers 0x43fc70-0x43fe60 and two stage-script runners 0x440da0 / 0x440dc0.
 *
 *  - Snd_*: DirectSound primary buffer set-up, the u16 control-word at 0x4d0198, small parameter setters (0x4d015c.. / 0x4d0188..) and the
 *    per-stage list of SE\*.WVP banks to load.
 *  - Stage actor (0x43f4e0 / 0x43f6a0): `p` is a 0x5d0-byte actor (+0x8c..0x94 position, +0x278/0x27a/0x27c angles), `a` the 0x50-byte animation
 *    control block whose +0 is the cursor into the command list (the steppers advance it by 0x18 / 0x20 when a command is done), +0x4e flags
 *    (0x80 = command started, 0x10 = just advanced, 0x20 = mirror), +0x4f = course (0 / 1 / 2).
 *  - g_stageTimer (0x4db8d8) is an unsigned 16-bit counter: every compare below is unsigned.
 * Float code keeps the original x87 order: float stores are casts, intermediate sums stay long double. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))

#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_GlobalAlloc    IAT(HGLOBAL, (UINT, SIZE_T), 0x8072e0)
#define X_GlobalLock     IAT(LPVOID, (HGLOBAL), 0x807314)

#define G_STAGE_TIMER   MEM(uint16_t, 0x4db8d8)
#define STAGE_CUR       MEM(uint8_t *, 0x4cf164)

#define Snd_Shutdown()          CALL(void, __cdecl, 0x437d70, (void))()
#define Snd_LoadWvp(b)          CALL(void, __cdecl, 0x437ff0, (int32_t))(b)
#define Snd_FreeWvp(b)          CALL(void, __cdecl, 0x4383c0, (int32_t))(b)
#define Snd_FreeAllBanks(f)     CALL(void, __cdecl, 0x438450, (int32_t))(f)
#define Mat_PushX()             CALL(int, __cdecl, 0x441a90, (void))()
#define Mat_PopX()              CALL(int, __cdecl, 0x441a70, (void))()
#define Mat_PushUnitX()         CALL(int, __cdecl, 0x441ac0, (void))()
#define Mat_RotYX(a)            CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define Mat_RotXX(a)            CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define Mat_RotZX(a)            CALL(void, __cdecl, 0x441d00, (int16_t))(a)
#define Mat_TranslateX(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define Mat_GetCurrentX(m)      CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define Mat_TransformPointX(x, y, z, o) CALL(void, __cdecl, 0x404ea0, (float, float, float, float *))(x, y, z, o)
#define DrawObjectX(o)          CALL(void, __cdecl, 0x4421c0, (const void *))(o)
#define Rng16()                 CALL(uint32_t, __cdecl, 0x4050b0, (void))()
#define Sqrtf_(x)               CALL(long double, __cdecl, 0x4050f0, (float))(x)
#define MulFtol(a, b)           CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(a, b)   /* (int)(a * b), a and b float bit patterns */
#define Event_Post(code)        CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)
#define Player_InitX(p, k, t, s) CALL(void, __cdecl, 0x432060, (int8_t, int8_t, void *, uint16_t *))(p, k, t, s)
#define Players_TickX()         CALL(void, __cdecl, 0x432160, (void))()
#define Part_Prep(p)            CALL(void, __cdecl, 0x4108b0, (void *))(p)
#define Part_Clip(s)            CALL(uint8_t, __cdecl, 0x440e20, (void *))(s)
#define DrawParts(o, f, l)      CALL(void, __cdecl, 0x41bab0, (void *, uint8_t, uint8_t))(o, f, l)
#define Stage_Run1()       CALL(void, __cdecl, 0x440a20, (void))()
#define Stage_Run2()       CALL(void, __cdecl, 0x440cd0, (void))()

/* "call X" with the call target in edx (never touches eax/ecx beyond what the original does) */
#define CALLA(a) "movl $" #a ",%edx\n\t" "call *%edx\n\t"

static const float K_0_1   = 0.1f;
static const float K_1000  = 1000.0f;
static const float K_0_012 = 0.012f;
static const float K_0_08  = 0.08f;
static const float K_1_256 = 0.00390625f;

static uint32_t fbits(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* 0x4379c0 Snd_SetCtrlBits(v): control word 0x4d0198 (u16): bits set in the low half of v are set, bits set in the high half are cleared first. */
void __cdecl re_Snd_SetCtrlBits(uint32_t v)
{
    MEM(uint32_t, 0x4d0198) = ((~(v >> 16) & MEM(uint32_t, 0x4d0198)) | v) & 0xffff;
}

/* 0x437a70 Snd_SetRect(x0, y0, x1, y1): store the rectangle and its width / height (4d0188/8a/1ce/1f4, w 4d0218, h 4d0180). */
void __cdecl re_Snd_SetRect(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    MEM(int16_t, 0x4d0188) = x0;
    MEM(int16_t, 0x4d018a) = y0;
    MEM(int16_t, 0x4d01ce) = x1;
    MEM(int16_t, 0x4d01f4) = y1;
    MEM(int16_t, 0x4d0218) = (int16_t)(x1 - x0);
    MEM(int16_t, 0x4d0180) = (int16_t)(y1 - y0);
}

/* 0x437b00 Snd_SetParam(which, val): 0..3 and 5 select one of five 16-bit parameters (4 and anything else do nothing). */
void __cdecl re_Snd_SetParam(uint16_t which, uint16_t val)
{
    switch (which) {
    case 0: MEM(uint16_t, 0x4d015c) = val; break;
    case 1: MEM(uint16_t, 0x4d01f2) = val; break;
    case 2: MEM(uint16_t, 0x4d0216) = val; break;
    case 3: MEM(uint16_t, 0x4d01a0) = val; break;
    case 5: MEM(uint16_t, 0x4d0164) = val; break;
    default: break;
    }
}

/* 0x437bc0 Gfx_SetLight(r, g, b): sign-extend to a 4-dword block {r, b, g, <stale>} and call HGL slot 14 (stdcall, 1 arg). */
void __cdecl re_Gfx_SetLight(int16_t r, int16_t g, int16_t b)
{
    int32_t blk[4];
    blk[1] = b;
    blk[2] = g;
    blk[0] = r;
    (*(void (__stdcall **)(int32_t *))(uintptr_t)0x52b878)(blk);
}

/* 0x437c10 Obj_CountSteps(o, step): with step > 0, count how many extra `step`s still fit below the limit (s16 +0x46) starting from the
 * running value (s16 +0x4da); the count goes to +0x4d9, the value just before the last add back to +0x4da. */
void __cdecl re_Obj_CountSteps(uint8_t *o, int16_t step)
{
    if (step > 0) {
        uint8_t n = 0;
        int16_t v = (int16_t)(S16(o, 0x4da) + step);
        int16_t lim = S16(o, 0x46);
        while (v < lim) {
            v = (int16_t)(v + step);
            n++;
        }
        U8(o, 0x4d9) = n;
        S16(o, 0x4da) = (int16_t)(v - step);
    }
}

/* 0x437c60 Snd_Init(hwnd): (re)create DirectSound, cooperative level 1, a primary buffer, the 0x1e0-byte mix scratch and clear the
 * 8-byte channel slots (0x4cfc90..) and 5-dword voice records (0x4cfbf0.., vol 0x7f, pan 0x40, 1). Returns 1 on success. */
int __cdecl re_Snd_Init(HWND hwnd)
{
    uint32_t *ds;
    uint32_t desc[5];
    uint32_t *q;

    if (MEM(uint32_t, 0x4b40f0)) Snd_Shutdown();
    if (CALL(int, __stdcall, 0x44878e, (void *, void *, void *))(0, (void *)0x4b40f0, 0) != 0) {
        MEM(uint32_t, 0x4b40f0) = 0;
        return 0;
    }
    ds = (uint32_t *)MEM(uint32_t, 0x4b40f0);
    ((int (__stdcall *)(void *, HWND, uint32_t))(uintptr_t)((uint32_t *)ds[0])[6])(ds, hwnd, 1);     /* SetCooperativeLevel */
    desc[0] = desc[1] = desc[2] = desc[3] = desc[4] = 0;
    desc[0] = 0x14;
    desc[1] = 1;                                                                                     /* DSBCAPS_PRIMARYBUFFER */
    ds = (uint32_t *)MEM(uint32_t, 0x4b40f0);
    if (((int (__stdcall *)(void *, void *, void *, void *))(uintptr_t)((uint32_t *)ds[0])[3])(ds, desc, (void *)0x4b40f4, 0) != 0) {
        Snd_Shutdown();
        return 0;
    }
    MEM(uint32_t, 0x4b40f8) = (uint32_t)X_GlobalLock(X_GlobalAlloc(0x42, 0x1e0));
    for (q = (uint32_t *)0x4cfc90; q < (uint32_t *)0x4d0158; q += 2) *q = 0;
    for (q = (uint32_t *)0x4cfbf0; q < (uint32_t *)0x4cfc90; q += 5) {
        q[0] = 0;
        q[1] = 0x7f;
        q[2] = 0x40;
        q[3] = 0;
        q[4] = 1;
    }
    MEM(uint32_t, 0x4b4104) = 0;
    return 1;
}

/* 0x437de0 Snd_LoadStageBanks(stage): load (and for the middle stages free) the SE\*.WVP banks a stage needs. */
void __cdecl re_Snd_LoadStageBanks(uint8_t stage)
{
    switch (stage) {
    case 0:  Snd_LoadWvp(0x11); break;
    case 1:  Snd_FreeAllBanks(0); Snd_LoadWvp(0x13); break;
    case 2:  Snd_LoadWvp(0x15); break;
    case 3:  Snd_LoadWvp(0x20); Snd_LoadWvp(0x12); break;
    case 4:  Snd_LoadWvp(0x14); break;
    case 5:  Snd_FreeAllBanks(0); Snd_LoadWvp(0x13); Snd_LoadWvp(0x16); Snd_LoadWvp(0x17); Snd_LoadWvp(0x23); Snd_LoadWvp(0x27); break;
    case 6:  Snd_FreeWvp(0x13); Snd_FreeWvp(0x23); Snd_LoadWvp(0x24); break;
    case 7:  Snd_FreeWvp(0x17); Snd_FreeWvp(0x23); Snd_LoadWvp(0x18); Snd_LoadWvp(0x24); break;
    case 8:  Snd_FreeAllBanks(0); Snd_LoadWvp(0x19); Snd_LoadWvp(0x25); Snd_LoadWvp(0x26); break;
    case 9:  Snd_LoadWvp(0x1a); Snd_LoadWvp(0x13); Snd_LoadWvp(0x15); break;
    case 10: Snd_FreeAllBanks(0); Snd_LoadWvp(0x13); Snd_LoadWvp(0x1c); Snd_LoadWvp(0x27); break;
    case 11: Snd_FreeAllBanks(0); Snd_LoadWvp(0x1b); break;
    case 0x14: Snd_FreeAllBanks(0); Snd_LoadWvp(0x13); Snd_LoadWvp(0x15); Snd_LoadWvp(0x16); Snd_LoadWvp(0x18); Snd_LoadWvp(0x29); break;
    default: break;
    }
}

/* 0x43ab00 Intro_InitPlayers(): for each active player (state byte 2 at 0x4cf1c1 / 0x4cf205) pick a random start command list from the
 * per-course tables (0x4b5bf0 / 0x4b5c08 {list, count} pairs) and arm the player actor; the chosen course indices 0x4d42a4/5 become -1 for
 * inactive players. Player 1 not active: player 2 takes actor 0. */
void __cdecl re_Intro_InitPlayers(void)
{
    int8_t keep1 = -1;
    int8_t keep2;
    int8_t idx;
    uint8_t *lst;
    uint8_t *tbl;
    uint32_t r;

    if (MEM(uint8_t, 0x4cf1c1) == 2) {
        keep1 = MEM(int8_t, 0x4d42a4);
        idx = keep1;
        tbl = (uint8_t *)MEM(uint32_t, 0x4b5cc0 + (int32_t)(int8_t)STAGE_CUR[0xb] * 4);
        lst = (uint8_t *)MEM(uint32_t, 0x4b5bf0 + idx * 8);
        r = Rng16() % MEM(uint32_t, 0x4b5bf4 + idx * 8);
        MEM(uint16_t, 0x4cfb98) = *(uint16_t *)(lst + r * 2);
        MEM(uint16_t, 0x4cfb9a) = 0xffff;
        Player_InitX(0, MEM(int8_t, 0x4d42a4), tbl + S16(STAGE_CUR, 0x18) * 12, (uint16_t *)0x4cfb98);
        if (MEM(uint8_t, 0x4cf205) == 2) {
            keep2 = MEM(int8_t, 0x4d42a5);
            idx = keep2;
            tbl = (uint8_t *)MEM(uint32_t, 0x4b5cc8 + (int32_t)(int8_t)STAGE_CUR[0xb] * 4);
            lst = (uint8_t *)MEM(uint32_t, 0x4b5c08 + idx * 8);
            r = Rng16() % MEM(uint32_t, 0x4b5c0c + idx * 8);
            MEM(uint16_t, 0x4cfb94) = *(uint16_t *)(lst + r * 2);
            MEM(uint16_t, 0x4cfb96) = 0xffff;
            Player_InitX(1, MEM(int8_t, 0x4d42a5), tbl + S16(STAGE_CUR, 0x18) * 12, (uint16_t *)0x4cfb94);
        } else {
            keep2 = -1;
        }
    } else {
        keep2 = MEM(int8_t, 0x4d42a5);
        idx = keep2;
        lst = (uint8_t *)MEM(uint32_t, 0x4b5c08 + idx * 8);
        r = Rng16() % MEM(uint32_t, 0x4b5c0c + idx * 8);
        MEM(uint16_t, 0x4cfb94) = *(uint16_t *)(lst + r * 2);
        MEM(uint16_t, 0x4cfb96) = 0xffff;
        tbl = (uint8_t *)MEM(uint32_t, 0x4b5cc8 + (int32_t)(int8_t)STAGE_CUR[0xb] * 4);
        Player_InitX(0, MEM(int8_t, 0x4d42a5), tbl + S16(STAGE_CUR, 0x18) * 12, (uint16_t *)0x4cfb94);
    }
    Players_TickX();
    MEM(int8_t, 0x4d42a5) = keep2;
    MEM(int8_t, 0x4d42a4) = keep1;
}

/* 0x43ac90 Intro_DrawScene(): the intro backdrop: counters 0x4cfb9c / 0x4cfb9e step while the intro timer (s16 0x4d42a2) < 0x15, then the
 * base object set (list 0x4b5ad0 with positions 0x4b5b18..) and two rotated pairs (0x4b5b78 / 0x4b5b88). */
void __cdecl re_Intro_DrawScene(void)
{
    uint32_t *t;
    uint32_t *objs;
    int i;

    if (MEM(int16_t, 0x4d42a2) < 0x15) {
        MEM(uint16_t, 0x4cfb9e) -= 0x300;
        if (MEM(uint8_t, 0x4d42a0) == 1) MEM(uint16_t, 0x4cfb9c) += 0x300;
    }
    Mat_PushX();
    t = (uint32_t *)(MEM(uint8_t, 0x4d42a0) == 1 ? 0x4b5b08 : 0x4b5af8);
    Mat_TranslateX(t[0], t[1], t[2]);
    objs = (uint32_t *)0x4b5ad0;
    if (objs[0]) {
        t = (uint32_t *)0x4b5b18;
        do {
            Mat_PushX();
            Mat_RotYX((int16_t)0xba00);
            Mat_TranslateX(t[0], t[1], t[2]);
            DrawObjectX((const void *)*objs);
            Mat_PopX();
            t += 3;
            objs++;
        } while (*objs);
    }
    for (i = 0; i < 2; i++) {
        uint32_t *pr = (uint32_t *)(0x4b5b78 + i * 8);
        t = (uint32_t *)(0x4b5b88 + i * 12);
        Mat_PushX();
        Mat_RotYX((int16_t)0xba00);
        Mat_TranslateX(t[0], t[1], t[2]);
        Mat_RotYX((int16_t)*(uint16_t *)pr[0]);
        DrawObjectX((const void *)pr[1]);
        Mat_PopX();
    }
    Mat_PopX();
}

/* 0x43cdb0 Rec_ApplyDef(r): copy the definition record (pointer table 0x786aa4, indexed by r[0]) into the run record r. */
void __cdecl re_Rec_ApplyDef(uint8_t *r)
{
    uint8_t *d = (uint8_t *)MEM(uint32_t, 0x786aa4 + (int32_t)(int8_t)r[0] * 4);
    U16(r, 0x24) = U16(d, 10);
    U16(r, 0x26) = U16(d, 12);
    if (r[1] == 2 || r[1] == 0xe3 || r[1] == 0x16) U16(r, 0x34) = U16(d, 4);
    else U16(r, 0x34) = 0x400;
    U16(r, 0x36) = U16(d, 6);
    U16(r, 0x38) = U16(d, 8);
    F32(r, 0x30) = (float)d[2];
}

/* 0x43cd10 Rec_InitFromDef(r): r[2] = definition byte +1, then apply the definition to the linked record r+0xc. */
void __cdecl re_Rec_InitFromDef(uint8_t *r)
{
    uint8_t *d = (uint8_t *)MEM(uint32_t, 0x786aa4 + (int32_t)(int8_t)r[0] * 4);
    r[2] = d[1];
    re_Rec_ApplyDef((uint8_t *)U32(r, 0xc));
}

/* 0x43cd40 Opt_ApplyConfig(): copy the working option records (0x786aa0 / 0x7869f0 / 0x786aa8 / 0x786aac) into the stage context and players. */
void __cdecl re_Opt_ApplyConfig(void)
{
    uint8_t *c;
    MEM(uint8_t, 0x4db981) = U8(MEM(uint32_t, 0x786aa0), 8);
    c = (uint8_t *)MEM(uint32_t, 0x7869f0);
    STAGE_CUR[0xc] = c[0];
    STAGE_CUR[0xd] = ((uint8_t *)MEM(uint32_t, 0x7869f0))[1];
    STAGE_CUR[0xe] = ((uint8_t *)MEM(uint32_t, 0x7869f0))[2];
    STAGE_CUR[0xf] = ((uint8_t *)MEM(uint32_t, 0x7869f0))[3];
    MEM(uint8_t, 0x52bbd0) = U8(MEM(uint32_t, 0x786aa8), 3);
    MEM(uint8_t, 0x52bbd1) = U8(MEM(uint32_t, 0x786aac), 3);
}

/* 0x43f4c0 Obj_TestTrigger(o): if the asset is ready (0x41b770) fire the trigger (0x41bfa0, tail jump: it sees the caller's frame). */
#ifdef VC2_WASM
void __cdecl re_Obj_TestTrigger(uint32_t a)
{
    if (CALL(uint32_t, __cdecl, 0x41b770, (uint32_t))(a) & 0xff) CALL(void, __cdecl, 0x41bfa0, (uint32_t))(a);
}
#else
__attribute__((naked)) void __cdecl re_Obj_TestTrigger(void)
{
    __asm__ volatile("movl 4(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x41b770)
                     "addl $4, %esp\n\t"
                     "testb %al, %al\n\t"
                     "je 1f\n\t"
                     "movl $0x41bfa0, %edx\n\t"
                     "jmp *%edx\n"
                     "1:\tret");
}
#endif

/* 0x43f4e0 Actor_DrawPartList(p, a): draw the (part, pose) byte-pair list at the animation cursor's data, each part through the course's
 * model table (0x471f28 / 0x472210 / 0x472500), posed with the 4725c0 table; bit i of 0x4cf848 marks the parts that were drawn.
 * `ptr` is left stale when a[0x4f] > 2 (as in the original, which never sees that). */
void __cdecl re_Actor_DrawPartList(uint8_t *p, uint8_t *a)
{
    struct { void *ptr; float x, y, z; uint16_t w; uint16_t pad; } s;
    uint8_t *pb;
    uint8_t cnt;
    uint16_t ang;

    if (U16((uint8_t *)U32(a, 0x48), 4) == G_STAGE_TIMER) U32(a, 0x48) += 8;
    pb = (uint8_t *)*(uint32_t *)U32(a, 0x48);
    Mat_PushX();
    Mat_TranslateX(U32(p, 0x8c), U32(p, 0x90), U32(p, 0x94));
    ang = U16(p, 0x27a);
    if (U8(a, 0x4e) & 0x20) ang = (uint16_t)(ang - 0x8000);
    Mat_RotYX((int16_t)ang);
    Mat_RotXX((int16_t)U16(p, 0x278));
    Mat_RotZX((int16_t)U16(p, 0x27c));
    Mat_GetCurrentX(p + 0x370);
    cnt = 0;
    MEM(uint32_t, 0x4cf848) = 0;
    while (*pb != 0xff) {
        uint32_t k = U8(a, 0x4f);
        uint32_t e = (uint32_t)pb[1] * 8;
        if (k == 0) s.ptr = (void *)MEM(uint32_t, 0x471f28 + *pb * 4);
        else if (k == 1) s.ptr = (void *)MEM(uint32_t, 0x472210 + *pb * 4);
        else if (k == 2) s.ptr = (void *)MEM(uint32_t, 0x472500 + *pb * 4);
        s.w = MEM(uint16_t, 0x4725c6 + e);
        s.x = (float)MEM(int16_t, 0x4725c0 + e) * K_1_256;
        s.y = (float)MEM(int16_t, 0x4725c2 + e) * K_1_256;
        s.z = (float)MEM(int16_t, 0x4725c4 + e) * K_1_256;
        if (Part_Clip(&s) == 0) {
            if (s.ptr) DrawObjectX(s.ptr);
            MEM(uint32_t, 0x4cf848) |= 1u << (cnt & 31);
        }
        pb += 2;
        cnt++;
    }
    if (!(U32(p, 0) & 0x40)) DrawParts(p, 1, (uint8_t)(U8(p, 6) - 1));
    Mat_PopX();
}

/* 0x43f6a0 Actor_StageTimeline(p, a): per-tick scripted behaviour of the five/six scripted actors (p+7 = which), keyed on g_stageTimer:
 * the model angles (+0x278 / +0x27c) first, then flag (+0x18 / +0), position and mirror-bit (a+0x4e & 0x20) edits at fixed ticks for
 * course 0 (a+0x4f == 0) and course 1. */
void __cdecl re_Actor_StageTimeline(uint8_t *p, uint8_t *a)
{
    int8_t which = (int8_t)p[7];
    uint32_t t;
#define T()  (MEM(uint16_t, 0x4db8d8))
#define P18  U32(p, 0x18)
#define PF   U32(p, 0)
#define F90  F32(p, 0x90)
#define F98  F32(p, 0x98)
#define A4E  U8(a, 0x4e)

    switch (which) {
    case 0:
    case 1: {
        uint32_t off = (uint32_t)which * 0x48;
        Part_Prep((void *)(0x4cf850 + off));
        U16(p, 0x278) = (uint16_t)MulFtol(0x4622f983, MEM(uint32_t, 0x4cf868 + off));
        U16(p, 0x27c) = (uint16_t)MulFtol(0x4622f983, MEM(uint32_t, 0x4cf870 + off));
        break;
    }
    case 2:
    case 4:
        U16(p, 0x278) = MEM(uint16_t, 0x4dd3d8);
        U16(p, 0x27c) = MEM(uint16_t, 0x4dd3dc);
        break;
    case 3:
    case 5:
        U16(p, 0x278) = MEM(uint16_t, 0x4ddc30);
        U16(p, 0x27c) = MEM(uint16_t, 0x4ddc34);
        break;
    default:
        break;
    }

    if (U8(a, 0x4f) == 0) {
        switch (which) {
        case 0:
            if (T() == 3000) P18 |= 0xc;
            if (T() == 0xc80) P18 &= ~0xcu;
            if (T() >= 0x7a3 && T() <= 0x7bc) F90 = F90 - K_0_012;
            if (T() >= 0x8fc && T() <= 0x915) F90 = F90 + K_0_012;
            if (T() == 0x7b2) P18 &= ~2u;
            if (T() == 0xa20) P18 |= 2;
            if (T() == 0xbb3) Event_Post(0xa01901ff);
            if (T() >= 0xbb3 && T() <= 0xbc2) F98 = F98 + K_0_08;
            if (T() == 0xbc2) P18 &= ~2u;
            if (T() == 0xbae) P18 |= 1;
            if (T() == 0xe9b) Event_Post(0xa01901ff);
            break;
        case 1:
            if (T() >= 0x7a3 && T() <= 0x7bc) F90 = F90 - K_0_012;
            if (T() >= 0x8fc && T() <= 0x915) F90 = F90 + K_0_012;
            if (T() == 0xb54) P18 |= 0xc;
            if (T() == 0xb6d) P18 &= ~0xcu;
            if (T() == 0x5dc) P18 |= 1;
            break;
        case 2:
            if (T() == 0x12c) Event_Post(0xa01901ff);
            if (T() >= 0x12c && T() <= 0x13b) F98 = F98 + K_0_08;
            if (T() == 0x13b) P18 &= ~2u;
            if (T() >= 0x7a3 && T() <= 0x7bc) F90 = F90 - K_0_012;
            if (T() >= 0x8fc && T() <= 0x915) F90 = F90 + K_0_012;
            if (T() == 0xb7c) P18 &= ~1u;
            break;
        case 3:
            if (T() >= 0x226 && T() <= 0x2a3) PF &= ~0x40u;
            if (T() == 0x403) A4E |= 0x20;
            if (T() == 0x4e4) A4E &= 0xdf;
            if (T() == 0x546) P18 &= ~1u;
            if (T() == 0x5a0) PF &= ~0x80u;
            break;
        case 4:
            if (T() == 0x4f6) PF &= ~0x80u;
            break;
        default:
            break;
        }
        return;
    }
    if (U8(a, 0x4f) != 1) return;

    switch (which) {
    case 0:
        if (T() == 0x1518) { U32(p, 0x8c) = 0x43b6a666; U32(p, 0x94) = 0x43575b64; }
        break;
    case 1:
        if (T() == 0x123e) P18 &= ~2u;
        if (T() == 0x1518) { U32(p, 0x8c) = 0x43b6a666; U32(p, 0x94) = 0x4369c1cb; }
        break;
    case 2:
        if (T() == 0x107d) P18 |= 0xc;
        if (T() == 0x10d1) P18 &= ~0xcu;
        if (T() == 0x1518) { U32(p, 0x8c) = 0x43b6a666; U32(p, 0x94) = 0x437c2831; }
        if (T() == 0x1108) P18 &= ~1u;
        break;
    case 3:
        if (T() == 0x101d) Event_Post(0xa01901ff);
        if (T() == 0x113a) A4E |= 0x20;
        if (T() == 0x1194) A4E &= 0xdf;
        if (T() == 0x1518) { U32(p, 0x8c) = 0x43b6a666; U32(p, 0x94) = 0x4387474c; }
        break;
    case 4:
        if (T() == 0x1142) A4E &= 0xdf;
        if (T() == 0x1239) A4E |= 0x20;
        if (T() == 0x12a4) A4E &= 0xdf;
        if (T() == 0x153c) A4E |= 0x20;
        U16(p, 0x27a) = (uint16_t)(U16(p, 0x27a) - 0x8000);
        if (T() == 0x1144) P18 |= 1;
        t = T();
        if (t >= 0x1144 && t <= 0x1239) PF &= ~0x40u;
        t = T();
        if (t > 0x1239 && t < 0x12a0) PF |= 0x40;
        t = T();
        if (t >= 0x12a0 && t <= 0x14f0) PF &= ~0x40u;
        break;
    case 5:
        if (T() == 0x1504) PF &= ~0x80u;
        if (T() == 0x1144) P18 |= 1;
        break;
    default:
        break;
    }
#undef T
#undef P18
#undef PF
#undef F90
#undef F98
#undef A4E
}

/* 0x43fc70 AnimCmd_WaitDist(p, a): "wait until the actor has moved far enough": first call latches the command's velocity (+0xc / +0x14 -> a+0x14 / 0x1c),
 * the distance limit (+0x1c -> a+0x44) and the start position (a+0x38 / 0x40); then once |dx| + |dz| >= limit the velocity is cleared and the
 * cursor moves on 0x20. */
void __cdecl re_AnimCmd_WaitDist(uint8_t *p, uint8_t *a)
{
    uint8_t fl = U8(a, 0x4e);
    float dx, dz;

    if (!(fl & 0x80)) {
        uint8_t *c = (uint8_t *)U32(a, 0);
        U32(a, 0x14) = U32(c, 0xc);
        U32(a, 0x1c) = U32(c, 0x14);
        U32(a, 0x44) = U32(c, 0x1c);
        U32(a, 0x38) = U32(p, 0x8c);
        U32(a, 0x40) = U32(p, 0x94);
        U8(a, 0x4e) = fl | 0x80;
        return;
    }
    dx = F32(p, 0x8c) - F32(a, 0x38);
    if (dx <= 0.0f) dx = -dx;
    dz = F32(p, 0x94) - F32(a, 0x40);
    if (dz <= 0.0f) dz = -dz;
    if (!(dx + dz < F32(a, 0x44))) {
        U32(a, 0x1c) = 0;
        U32(a, 0x14) = 0;
        U32(a, 0) += 0x20;
        U8(a, 0x4e) = (uint8_t)((fl & 0x7f) | 0x10);
    }
}

/* 0x43fd50 AnimCmd_Turn(p, a): move along the heading given by the (scaled) velocity a+0x20 / 0x28 while the turn counter (s16 a+4)
 * runs down by a+6 per tick; first call sets the speed (a+0x44), the per-tick decrement (a+6) and the start counter (cmd +0x10). */
void __cdecl re_AnimCmd_Turn(uint8_t *p, uint8_t *a)
{
    long double zx;
    float xf, zf, len;
    uint8_t fl;
    (void)p;

    xf = (float)((long double)F32(a, 0x20) * K_0_1);
    zx = (long double)F32(a, 0x28) * K_0_1;
    zf = (float)zx;
    len = (float)Sqrtf_((float)(xf * xf + zx * zf));
    fl = U8(a, 0x4e);
    if (!(fl & 0x80)) {
        uint8_t *c = (uint8_t *)U32(a, 0);
        float v, s;
        F32(a, 0x44) = len / F32(c, 0xc);
        if ((int32_t)U32(a, 0x44) > 0) v = F32(a, 0x44);
        else v = -F32(a, 0x44);
        U16(a, 6) = (uint16_t)MulFtol(fbits(v), 0x42d09b8a);
        s = (float)((long double)F32(a, 0x44) * len);
        F32(a, 0x44) = s;
        U16(a, 4) = U16(c, 0x10);
        U8(a, 0x4e) = fl | 0x80;
        return;
    }
    {
        int16_t n = (int16_t)(S16(a, 4) - S16(a, 6));
        S16(a, 4) = n;
        F32(a, 0x14) = (float)((-zf / len) * F32(a, 0x44) * K_0_1);
        F32(a, 0x1c) = (float)((xf / len) * F32(a, 0x44) * K_0_1);
        if (n <= 0) {
            U32(a, 0) += 0x18;
            U32(a, 0x1c) = 0;
            U32(a, 0x14) = 0;
            U8(a, 0x4e) = (uint8_t)((fl & 0x7f) | 0x10);
        }
    }
}

/* 0x43fe60 AnimCmd_Curve(p, a): follow a curve: a rotated (by the actor's +0x27a) offset is applied once at the start; every tick the actor's
 * angle moves by the remaining-turn / remaining-ticks (s16 a+0x4c) and the position is re-derived from the start point a+0x2c / 0x34 plus the
 * rotated offset; the velocity a+0x20 / 0x28 is the per-tick delta * 1000. Done when the tick counter hits 0 (cursor += 0x20). */
void __cdecl re_AnimCmd_Curve(uint8_t *p, uint8_t *a)
{
    float v[3];
    uint8_t *c = (uint8_t *)U32(a, 0);
    uint16_t ang;
    int16_t cnt;
    int32_t q;

    v[0] = (float)((long double)F32(a, 0x20) * K_0_1);
    v[2] = (float)((long double)F32(a, 0x28) * K_0_1);
    if (!(U8(a, 0x4e) & 0x80)) {
        uint8_t fl;
        S16(a, 4) = 0;
        S16(a, 0x4c) = S16(c, 0x18);
        Mat_PushUnitX();
        Mat_RotYX((int16_t)U16(p, 0x27a));
        Mat_TransformPointX(-F32(c, 0xc), 0.0f, 0.0f, v);
        Mat_PopX();
        F32(a, 0x2c) = F32(p, 0x8c) + v[0];
        fl = U8(a, 0x4e);
        U8(a, 0x4e) = fl | 0x80;
        F32(a, 0x34) = F32(p, 0x94) + v[2];
    }
    cnt = S16(a, 0x4c);
    S16(a, 0x4c) = (int16_t)(cnt - 1);
    q = ((int32_t)S16(c, 0x10) - (int32_t)S16(a, 4)) / (int32_t)cnt;
    S16(a, 6) = (int16_t)q;
    S16(a, 4) = (int16_t)(S16(a, 4) + (int16_t)q);
    Mat_PushUnitX();
    if ((int32_t)U32(c, 0xc) > 0) ang = (uint16_t)(U16(p, 0x27a) - U16(a, 6));
    else ang = (uint16_t)(U16(a, 6) + U16(p, 0x27a));
    U16(p, 0x27a) = ang;
    Mat_RotYX((int16_t)ang);
    Mat_TransformPointX(F32(c, 0xc), 0.0f, 0.0f, v);
    Mat_PopX();
    U8(a, 0x4e) |= 0x10;
    F32(a, 0x20) = (float)((F32(a, 0x2c) - F32(p, 0x8c) + v[0]) * K_1000);
    F32(a, 0x28) = (float)((F32(a, 0x34) - F32(p, 0x94) + v[2]) * K_1000);
    F32(p, 0x8c) = F32(a, 0x2c) + v[0];
    F32(p, 0x94) = F32(a, 0x34) + v[2];
    if ((U32(a, 0x20) & 0x7fffffff) || (U32(a, 0x28) & 0x7fffffff)) {
        U32(a, 8) = U32(a, 0x20);
        U32(a, 0x10) = U32(a, 0x28);
    }
    if (S16(a, 0x4c) == 0) {
        uint8_t fl;
        U32(a, 0x1c) = 0;
        U32(a, 0x14) = 0;
        fl = U8(a, 0x4e);
        U32(a, 0) += 0x20;
        U8(a, 0x4e) = (uint8_t)((fl & 0x7f) | 0x10);
    }
}

/* 0x440da0 Stage_RunScriptA(): run the stage script (0x440a20) with the timer forced to 0 and the stage-record index (s16 0x4cf148) offset by 7. */
void __cdecl re_Stage_RunScriptA(void)
{
    MEM(int16_t, 0x4cf148) += 7;
    G_STAGE_TIMER = 0;
    Stage_Run1();
    MEM(int16_t, 0x4cf148) -= 7;
}

/* 0x440dc0 Stage_RunScriptB(): same with the timer = intro timer (0x4d42a2) and 0x440cd0; timer back to 0 afterwards. */
void __cdecl re_Stage_RunScriptB(void)
{
    MEM(int16_t, 0x4cf148) += 7;
    G_STAGE_TIMER = MEM(uint16_t, 0x4d42a2);
    Stage_Run2();
    MEM(int16_t, 0x4cf148) -= 7;
    G_STAGE_TIMER = 0;
}
