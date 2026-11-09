/* Lane MISC batch misc-b32 (coverage-driven): the pre-stage "intro" player set-up and cutscene steppers, 0x432030-0x432620, DirectInput /
 * joystick start-up glue, 0x433310 / 0x4334e0, and a few HUD sprite-cache wrappers, 0x436680-0x436720.
 *
 *  - Players are 0x5d0-byte actors at 0x52bbe0 (two of them). Player_Init fills one from the per-stage tables, Players_Tick advances both.
 *  - The stage intro runs off a s16 timer at 0x4d42a2 (stage-intro tick) and a per-course camera script: three steppers (A 0x432200,
 *    B 0x4322f0, C 0x432420) are chosen through the table at 0x48f498 by Intro_Dispatch (0x432530), which also increments the timer.
 *    The camera state (pos 0x4db8b8.., angles 0x4db8b2..) is moved here; the fixed-point camera helpers do the work.
 *  - DInput_PollKeyboard (0x433270) and DInput_PollMouse (0x4332c0) are owned by the harness input layer (src/harness/input.c): not replaced.
 *  - Joy_Init / DInput_Init run once at start-up. Every Win32 call goes through the EXE's own IAT slot (the harness wraps APIs there).
 * Float code keeps the original x87 order: float stores are casts, intermediate sums stay long double. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))

#define STAGE_CUR   MEM(uint8_t *, 0x4cf164)       /* current stage record: +0x18 s16 stage index */
#define ACTOR(p)    ((uint8_t *)(0x52bbe0 + (int32_t)(p) * 0x5d0))
#define INTRO_T     MEM(int16_t, 0x4d42a2)         /* stage-intro timer */
#define CAM_POS_X   MEM(uint32_t, 0x4db8b8)
#define CAM_POS_Y   MEM(float, 0x4db8bc)
#define CAM_POS_Z   MEM(uint32_t, 0x4db8c0)
#define CAM_ANG_X   MEM(uint16_t, 0x4db8b2)
#define CAM_ANG_Y   MEM(uint16_t, 0x4db8b4)

#define Sfx_Play(v, f)        CALL(void, __cdecl, 0x412690, (uint32_t, uint32_t))(v, f)    /* Music_PlayTrack-style cue */
#define Event_Post(code)      CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)
#define Cam_Start(a, b, c)    CALL(void, __cdecl, 0x418cb0, (uint32_t, uint32_t, int32_t))(a, b, c)
#define Cam_Hold()            CALL(void, __cdecl, 0x418c30, (void))()
#define Cam_Step()            CALL(void, __cdecl, 0x418d40, (void))()
#define Cam_Text(t, n)        CALL(void, __cdecl, 0x418b60, (const void *, uint32_t))(t, n)

/* "call X" with the call target in edx (never touches eax/ecx beyond what the original does) */
#define CALLA(a) "movl $" #a ",%edx\n\t" "call *%edx\n\t"

/* 0x432030 Pad_FlagsToSlot(pad, out): map the pad's selection bits (+0xd: 4, 2, 8) to a slot 0 / 1 / 2 (later bits win). */
void __cdecl re_Pad_FlagsToSlot(uint8_t *pad, uint8_t *out)
{
    if (pad[0xd] & 4) *out = 0;
    if (pad[0xd] & 2) *out = 1;
    if (pad[0xd] & 8) *out = 2;
}

/* 0x432060 Player_Init(p, kind, tbl, seq): arm player actor p from the per-stage tables; run the per-mode init (table 0x48f480[0x470fcc]),
 * start the command list `seq` (u16 words) and pick the start vector / weapon word for this stage. */
void __cdecl re_Player_Init(int8_t p, int8_t kind, void *tbl, uint16_t *seq)
{
    uint8_t *a = ACTOR(p);
    a[0] = 1;
    U32(a, 0xd8) = MEM(uint32_t, 0x4927f0 + (int32_t)MEM(int16_t, 0x48f420 + (int32_t)kind * 2) * 4);
    CALL(void, __cdecl, MEM(uint32_t, 0x48f480 + (uint32_t)MEM(uint8_t, 0x470fcc) * 4), (int32_t, void *))(p, tbl);
    U32(a, 0x4bc) = (uint32_t)seq;
    U16(a, 0x4a) = *seq;
    U32(a, 0x4bc) += 2;
    U32(a, 0x4dc) = U32(tbl, (int32_t)S16(STAGE_CUR, 0x18) * 12 + 4);
    U8(a, 0x500) = 0xff;
    U32(a, 0x450) = MEM(uint32_t, 0x48f488 + (kind & 3) * 4);
}

/* 0x432110 Player_SetStartPos(p, tbl): hand the stage's start vector (tbl + stage*12: x, y, z) and the word 0x48f380[stage] to 0x40a9b0.
 * The original pushes the byte p merged into the upper bytes of tbl[stage*3] (al load), and the word merged into the stage index's
 * sign extension; both are reproduced. */
void __cdecl re_Player_SetStartPos(uint8_t p, uint8_t *tbl)
{
    int32_t st = S16(STAGE_CUR, 0x18);
    uint32_t w = ((uint32_t)st & 0xffff0000u) | MEM(uint16_t, 0x48f380 + st * 2);
    uint8_t *e = tbl + st * 12;
    uint32_t x = U32(e, 0), y = U32(e, 4), z = U32(e, 8);
    CALL(void, __cdecl, 0x40a9b0, (void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))
        (ACTOR((int8_t)p), (x & 0xffffff00u) | p, x, y, z, w);
}

/* 0x432160 Players_Tick(): per active player actor: the three state steppers, the fire/aux pair when +0xa0 is set, then advance the
 * command list (+0x4bc) by one word into +0x4a unless +0x3c is set or the list ends (0xffff). */
void __cdecl re_Players_Tick(void)
{
    for (int8_t p = 0; p < 2; p++) {
        uint8_t *a = ACTOR(p);
        if (a[0] != 1) continue;
        CALL(void, __cdecl, 0x40ac10, (void *))(a);
        CALL(void, __cdecl, 0x426e50, (void *))(a);
        CALL(void, __cdecl, 0x426f40, (void *))(a);
        if (a[0xa0]) {
            CALL(void, __cdecl, 0x40acc0, (void *))(a);
            CALL(void, __cdecl, 0x40b3a0, (void *))(a);
        }
        if (U32(a, 0x3c) == 0) {
            uint16_t w = *(uint16_t *)U32(a, 0x4bc);
            if (w != 0xffff) {
                U16(a, 0x4a) = w;
                U32(a, 0x4bc) += 2;
            }
        }
    }
}

/* music cue pushed by the steppers: movsx ax, byte [table + idx] leaves the upper half of eax = the sign-extended index (stale) */
static inline uint32_t intro_cue(uint32_t tbl)
{
    int32_t idx = MEM(int8_t, 0x4d42a1);
    return ((uint32_t)idx & 0xffff0000u) | (uint16_t)(int16_t)MEM(int8_t, tbl + idx);
}

/* 0x432200 Intro_StepA(): intro stepper A (timer 0x4d42a2): music at 0x2d, cue event at 0, camera start at 0x14, a slow pan until 0x54,
 * caption at 0x54, then hold; ends the intro (0x4cf120 = 8) at 0x6e. */
void __cdecl re_Intro_StepA(void)
{
    if (INTRO_T == 0x2d) Sfx_Play(intro_cue(0x48f468), 1);
    if (INTRO_T == 0) Event_Post(0xa0130eff);
    if (INTRO_T < 0x14) return;
    if (INTRO_T == 0x14) {
        uint32_t i = (uint32_t)(int32_t)MEM(int8_t, 0x4d42a0) * 8;
        MEM(uint32_t, 0x470ef4) = MEM(uint32_t, 0x48f428 + i);
        MEM(uint32_t, 0x470ef8) = MEM(uint32_t, 0x48f42c + i);
        Cam_Start(0x7800, 0x40, 1);
        return;
    }
    if (INTRO_T < 0x54) {
        Cam_Step();
        CAM_POS_Y = (float)((long double)CAM_POS_Y + (long double)MEM(float, 0x44da90));
        CAM_ANG_X += 0x34;
        return;
    }
    if (INTRO_T == 0x54) {
        Cam_Text((const void *)0x470f58, 0x1a);
        return;
    }
    Cam_Hold();
    if (INTRO_T == 0x6e) {
        MEM(int16_t, 0x4cf120) = 8;
        Event_Post(0xa0130fff);
    }
}

/* 0x4322f0 Intro_StepB(): intro stepper B: caption + two cue events at 0, camera set-up from table 0x48f448 (16 bytes/course) at 0x3c,
 * caption at 0x79, ends the intro at 0x97. */
void __cdecl re_Intro_StepB(void)
{
    if (INTRO_T == 0x3c) Sfx_Play(((uint32_t)(int32_t)MEM(int8_t, 0x4d42a1) & 0xffff0000u) |
                                  (uint16_t)(int16_t)MEM(int8_t, 0x48f470 + (int32_t)MEM(int8_t, 0x4d42a1)), 1);
    if (INTRO_T == 0) {
        Cam_Text((const void *)0x470f70, 0x3c);
        Event_Post(0xa01600ff);
        Event_Post(0xa01605ff);
        return;
    }
    if (INTRO_T < 0x3c) {
        Cam_Hold();
        return;
    }
    if (INTRO_T == 0x3c) {
        int32_t c = MEM(int8_t, 0x4d42a0);
        MEM(uint32_t, 0x470ef4) = MEM(uint32_t, 0x48f438 + c * 8);
        MEM(uint32_t, 0x470ef8) = MEM(uint32_t, 0x48f43c + c * 8);
        uint32_t o = (uint32_t)c << 4;
        CAM_POS_X = MEM(uint32_t, 0x48f448 + o);
        CAM_ANG_Y = MEM(uint16_t, 0x48f454 + o);
        CAM_ANG_X = MEM(uint16_t, 0x48f456 + o);
        MEM(uint32_t, 0x4db8bc) = MEM(uint32_t, 0x48f44c + o);
        CAM_POS_Z = MEM(uint32_t, 0x48f450 + o);
        Cam_Start(0x6000, 0x3c, 1);
        return;
    }
    if (INTRO_T < 0x79) {
        Cam_Step();
        return;
    }
    if (INTRO_T == 0x79) {
        Cam_Text((const void *)0x470f88, 0x1e);
        return;
    }
    Cam_Hold();
    if (INTRO_T == 0x97) {
        MEM(int16_t, 0x4cf120) = 8;
        Event_Post(0xa01606ff);
    }
}

/* 0x432420 Intro_StepC(): intro stepper C: music at 0, caption at 0x19, hold to 0x40, fixed camera pose + start at 0x41, a pan to 0x6e
 * (+0x48 on the pitch), caption at 0x6f, hold until the intro ends at 0x8d. */
void __cdecl re_Intro_StepC(void)
{
    if (INTRO_T == 0) Sfx_Play(((uint32_t)(int32_t)MEM(int8_t, 0x4d42a1) & 0xffff0000u) |
                               (uint16_t)(int16_t)MEM(int8_t, 0x48f478 + (int32_t)MEM(int8_t, 0x4d42a1)), 1);
    if (INTRO_T < 0x19) return;
    if (INTRO_T == 0x19) {
        Cam_Text((const void *)0x470fa0, 0x28);
        return;
    }
    if (INTRO_T < 0x41) {
        Cam_Hold();
        return;
    }
    if (INTRO_T == 0x41) {
        MEM(uint32_t, 0x470ef8) = 0x42040d50;
        MEM(uint32_t, 0x4db8bc) = 0x40cd1687;
        MEM(uint32_t, 0x470ef4) = 0xc22ea5e3;
        CAM_POS_X = 0xc22ea5e3;
        CAM_POS_Z = 0x421772b0;
        CAM_ANG_Y = 0x8000;
        CAM_ANG_X = 0xfc00;
        Cam_Start(0x4000, 0x2d, -1);
        return;
    }
    if (INTRO_T <= 0x6e) {
        Cam_Step();
        CAM_POS_Y = (float)((long double)CAM_POS_Y + (long double)MEM(float, 0x44daa4));
        CAM_ANG_X += 0x48;
        return;
    }
    if (INTRO_T == 0x6f) {
        Cam_Text((const void *)0x470fb8, 0x1e);
        return;
    }
    if (INTRO_T <= 0x8d) {
        Cam_Hold();
        if (INTRO_T == 0x8d) MEM(int16_t, 0x4cf120) = 8;
    }
}

/* 0x432530 Intro_Dispatch(): run the stepper for this course (table 0x48f498[stage]), then advance the intro timer.
 * Verbatim: the original keeps ebx pushed across the call, which fixes the stack depth the steppers' callees see. */
#ifdef VC2_WASM
void __cdecl re_Intro_Dispatch(void)
{
    int16_t s = *(int16_t *)(M32(0x4cf164) + 0x18);
    ((void (*)(void))(uintptr_t)M32(0x48f498 + (uint32_t)(int32_t)s * 4))();
    (*(uint16_t *)(uintptr_t)0x4d42a2)++;
}
#else
__attribute__((naked)) void __cdecl re_Intro_Dispatch(void)
{
    __asm__ volatile("pushl %ebx\n\t"
                     "movl 0x4cf164, %eax\n\t"
                     "movswl 0x18(%eax), %ebx\n\t"
                     "call *0x48f498(,%ebx,4)\n\t"
                     "incw 0x4d42a2\n\t"
                     "popl %ebx\n\t"
                     "ret");
}
#endif

/* 0x432550 Intro_Render(): set up the camera for the intro: 0x403730, model/scale set-up (0x442060 gets the stale-upper-half word 0x4db8c4),
 * the camera pose matrix from the intro angles, then a rotation by +-45 degrees and a tail jump to 0x441a70. Verbatim (stale eax uppers
 * are pushed; the final jmp keeps the caller's return address). */
#ifdef VC2_WASM
void __cdecl re_Intro_Render(void)
{
#define IC(a) CALL(void, __cdecl, a, (void))()
#define IC1(a, x) CALL(void, __cdecl, a, (uint32_t))((uint32_t)(x))
    IC(0x403730);
    IC1(0x442060, *(uint16_t *)(uintptr_t)0x4db8c4);
    IC1(0x4084b0, 0x4db8b0);
    IC(0x441ac0);
    IC1(0x441af0, *(uint16_t *)(uintptr_t)0x4db8b2);
    IC1(0x441c00, *(uint16_t *)(uintptr_t)0x4db8b4);
    IC1(0x441d00, *(uint16_t *)(uintptr_t)0x4db8b6);
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, uint32_t))(0xbf3504f3, 0xbf3504f3, 0, 0x4cf270);
    IC(0x441a70);
#undef IC
#undef IC1
}
#else
__attribute__((naked)) void __cdecl re_Intro_Render(void)
{
    __asm__ volatile(CALLA(0x403730)
                     "movw 0x4db8c4, %ax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x442060)
                     "addl $4, %esp\n\t"
                     "pushl $0x4db8b0\n\t"
                     CALLA(0x4084b0)
                     "addl $4, %esp\n\t"
                     CALLA(0x441ac0)
                     "movw 0x4db8b2, %ax\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x441af0)
                     "movw 0x4db8b4, %ax\n\t"
                     "addl $4, %esp\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x441c00)
                     "movw 0x4db8b6, %ax\n\t"
                     "addl $4, %esp\n\t"
                     "pushl %eax\n\t"
                     CALLA(0x441d00)
                     "addl $4, %esp\n\t"
                     "pushl $0x4cf270\n\t"
                     "pushl $0\n\t"
                     "pushl $0xbf3504f3\n\t"
                     "pushl $0xbf3504f3\n\t"
                     CALLA(0x404ea0)
                     "addl $0x10, %esp\n\t"
                     "movl $0x441a70, %edx\n\t"
                     "jmp *%edx");
}
#endif

/* 0x4325d0 Intro_CheckSkip(obj): if obj+1 == 2 and the object's owner record (+0xc) has flag 8 at +0xf and a bit in common between +0xc and
 * +0x34 (a button press), end the intro (0x4cf120 = 8) and post the two skip events. */
void __cdecl re_Intro_CheckSkip(uint8_t *obj)
{
    if (obj[1] == 2) {
        uint8_t *o = (uint8_t *)U32(obj, 0xc);
        if ((o[0xf] & 8) && (U16(o, 0xc) & U16(o, 0x34))) {
            MEM(int16_t, 0x4cf120) = 8;
            CALL(void, __cdecl, 0x412710, (void))();
            Event_Post(0xa0130fff);
            Event_Post(0xa01606ff);
        }
    }
}

/* 0x432620 Players_ChooseChars(): after 0x41a5e0(6), give each player slot whose character byte (0x4d42a4/a5) is still 0xff its default
 * from table 0x4b5cf0[stage*2 + slot]; when both slots end up equal the new one (or slot 0) becomes 2; then apply via 0x432030. */
void __cdecl re_Players_ChooseChars(void)
{
    uint8_t set = 0;
    CALL(void, __cdecl, 0x41a5e0, (int32_t))(6);
    if (MEM(uint8_t, 0x4d42a4) == 0xff) {
        set = 1;
        MEM(uint8_t, 0x4d42a4) = MEM(uint8_t, 0x4b5cf0 + (int32_t)S16(STAGE_CUR, 0x18) * 2);
    }
    if (MEM(uint8_t, 0x4d42a5) == 0xff) {
        set |= 2;
        MEM(uint8_t, 0x4d42a5) = MEM(uint8_t, 0x4b5cf1 + (int32_t)S16(STAGE_CUR, 0x18) * 2);
    }
    if (MEM(uint8_t, 0x4d42a5) == MEM(uint8_t, 0x4d42a4)) {
        if (set & 2) MEM(uint8_t, 0x4d42a5) = 2;
        else MEM(uint8_t, 0x4d42a4) = 2;
    }
    if (set & 1) CALL(void, __cdecl, 0x432030, (void *, void *))((void *)0x52b8f0, (void *)0x4d42a4);
    if (set & 2) CALL(void, __cdecl, 0x432030, (void *, void *))((void *)0x52b940, (void *)0x4d42a5);
}

/* ---- DirectInput / joystick start-up (all Win32 calls through the EXE's IAT) ---- */
typedef int (WINAPI *F_1)(uint32_t);
typedef int (WINAPI *F_2)(uint32_t, uint32_t);
typedef int (WINAPI *F_3)(uint32_t, uint32_t, uint32_t);
typedef int (WINAPI *F_4)(uint32_t, uint32_t, uint32_t, uint32_t);
typedef int (WINAPI *F_7)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
typedef int (WINAPI *F_8)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#define X_joyGetPosEx     MEM(F_2, 0x8074a4)
#define X_joyGetDevCapsA  MEM(F_3, 0x8074a0)
#define X_lstrcmpA        MEM(F_2, 0x8072d4)
#define X_CreateFileA     MEM(F_7, 0x8072e8)
#define X_DeviceIoControl MEM(F_8, 0x807320)
#define X_CloseHandle     MEM(F_1, 0x8072d8)
#define X_SetForeground   MEM(F_1, 0x807414)
/* COM vtable call: slot at byte offset `off` of the interface's table; the interface pointer is the first (this) argument */
#define VT(obj, off) (*(uint32_t *)(*(uint32_t *)(obj) + (off)))

/* 0x433310 Joy_Init(): init DirectInput, then probe joystick 0 and 1 (joyGetPosEx): on success read its caps and, unless the device name
 * equals the string at 0x48fd8c, store its axis / button counts (0x4cee70/68/ced88 and 0x4cee74/6c/ced8c, buttons clamped to 9). A
 * matching name marks the Saturn pad (esi=1): open \\.\segajoy.vxd (0x48fd7c) and query it with DeviceIoControl 0x1000. Returns 1. */
int __cdecl re_Joy_Init(void)
{
    uint32_t sega = 0;
    CALL(int, __cdecl, 0x4334e0, (void))();
    MEM(uint32_t, 0x4cee20) = 0x34;
    MEM(uint32_t, 0x4cee24) = 0x8ff;
    if (X_joyGetPosEx(0, 0x4cee20) == 0) {
        X_joyGetDevCapsA(0, 0x4cebf0, 0x194);
        if (X_lstrcmpA(0x4cec80, 0x48fd8c) == 0) {
            MEM(uint32_t, 0x4cee70) = 0;
            MEM(uint32_t, 0x4cee68) = 0;
            sega = 1;
        } else {
            MEM(uint32_t, 0x4cee70) = MEM(uint32_t, 0x4cee28);
            MEM(uint32_t, 0x4cee68) = MEM(uint32_t, 0x4cee2c);
            int32_t n = MEM(int32_t, 0x4cec2c);
            MEM(int32_t, 0x4ced88) = n;
            if (n > 9) MEM(int32_t, 0x4ced88) = 9;
        }
    } else {
        MEM(uint32_t, 0x4cee70) = 0;
        MEM(uint32_t, 0x4cee68) = 0;
    }
    MEM(uint32_t, 0x4cee20) = 0x34;
    MEM(uint32_t, 0x4cee24) = 0x8ff;
    if (X_joyGetPosEx(1, 0x4cee20) == 0) {
        X_joyGetDevCapsA(1, 0x4cebf0, 0x194);
        if (X_lstrcmpA(0x4cec80, 0x48fd8c) == 0) {
            sega = 1;
            MEM(uint32_t, 0x4cee74) = 0;
            MEM(uint32_t, 0x4cee6c) = 0;
        } else {
            MEM(uint32_t, 0x4cee74) = MEM(uint32_t, 0x4cee28);
            MEM(uint32_t, 0x4cee6c) = MEM(uint32_t, 0x4cee2c);
            int32_t n = MEM(int32_t, 0x4cec2c);
            MEM(int32_t, 0x4ced8c) = n;
            if (n > 9) MEM(int32_t, 0x4ced8c) = 9;
        }
    } else {
        MEM(uint32_t, 0x4cee74) = 0;
        MEM(uint32_t, 0x4cee6c) = 0;
    }
    if (sega) {
        uint32_t h = X_CreateFileA(0x48fd7c, 0, 0, 0, 1, 0x4000000, 0);
        MEM(uint32_t, 0x4cee88) = h;
        if (h == 0xffffffffu) {
            MEM(uint32_t, 0x4cee88) = 0;
            return 1;
        }
        X_DeviceIoControl(h, 0x1000, 0x4cee80, 6, 0, 0, 0, 0);
        if (MEM(uint16_t, 0x4cee82) == 0) {
            X_CloseHandle(MEM(uint32_t, 0x4cee88));
            MEM(uint32_t, 0x4cee88) = 0;
        }
    }
    return 1;
}

/* 0x4334e0 DInput_Init(): DirectInputCreateA(hinst 0x52b8c0, 0x500) into 0x4cee5c; create the mouse (IID 0x44dee0 -> 0x4ced84) and the
 * keyboard (IID 0x44ded0 -> 0x4cee54) devices, set their data formats (0x448770 / 0x4486e0), cooperative level (mouse 5, keyboard 6, on
 * the game window 0x52b87c) and acquire. HRESULTs go to 0x4cee18 (mouse) / 0x4cebe8 (keyboard). Returns the DirectInputCreate HRESULT if that fails, 0 if a SetDataFormat fails, else 1. */
int __cdecl re_DInput_Init(void)
{
    uint32_t hwnd;
    X_SetForeground(MEM(uint32_t, 0x52b87c));
    int r = CALL(int, __stdcall, 0x448788, (uint32_t, uint32_t, uint32_t, uint32_t))(MEM(uint32_t, 0x52b8c0), 0x500, 0x4cee5c, 0);
    if (r != 0) return r;
    uint32_t di = MEM(uint32_t, 0x4cee5c);
    if (((F_4)VT(di, 0xc))(di, 0x44dee0, 0x4ced84, 0) == 0) {
        uint32_t m = MEM(uint32_t, 0x4ced84);
        if (((F_2)VT(m, 0x2c))(m, 0x448770) != 0) return 0;
        m = MEM(uint32_t, 0x4ced84);
        hwnd = MEM(uint32_t, 0x52b87c);
        if (((F_3)VT(m, 0x34))(m, hwnd, 5) == 0) {
            m = MEM(uint32_t, 0x4ced84);
            MEM(uint32_t, 0x4cee18) = ((F_1)VT(m, 0x1c))(m);
        }
    } else {
        MEM(uint32_t, 0x4ced84) = 0;
    }
    di = MEM(uint32_t, 0x4cee5c);
    if (((F_4)VT(di, 0xc))(di, 0x44ded0, 0x4cee54, 0) == 0) {
        uint32_t k = MEM(uint32_t, 0x4cee54);
        if (((F_2)VT(k, 0x2c))(k, 0x4486e0) != 0) return 0;
        k = MEM(uint32_t, 0x4cee54);
        hwnd = MEM(uint32_t, 0x52b87c);
        if (((F_3)VT(k, 0x34))(k, hwnd, 6) == 0) {
            k = MEM(uint32_t, 0x4cee54);
            MEM(uint32_t, 0x4cebe8) = ((F_1)VT(k, 0x1c))(k);
        }
    } else {
        MEM(uint32_t, 0x4cee54) = 0;
    }
    return 1;
}

/* 0x436680 Hud_CacheReset(): clear the whole sprite cache (0x4298b0), mark the HUD cache valid (0x4929f4 = 1) and tail-jump to 0x418b30. */
#ifdef VC2_WASM
void __cdecl re_Hud_CacheReset(void)
{
    CALL(void, __cdecl, 0x4298b0, (void))();
    *(uint8_t *)(uintptr_t)0x4929f4 = 1;
    CALL(void, __cdecl, 0x418b30, (void))();
}
#else
__attribute__((naked)) void __cdecl re_Hud_CacheReset(void)
{
    __asm__ volatile(CALLA(0x4298b0)
                     "movb $1, 0x4929f4\n\t"
                     "movl $0x418b30, %edx\n\t"
                     "jmp *%edx");
}
#endif

/* 0x4366a0 Hud_ClearLayer(unused, layer): SprCache_ClearLayer(low byte of the 2nd argument). The original keeps the upper half of eax
 * (stale), but the callee masks the argument to 16 bits, so only the byte matters. */
void __cdecl re_Hud_ClearLayer(uint32_t unused, uint8_t layer)
{
    (void)unused;
    CALL(void, __cdecl, 0x429b70, (uint32_t))(layer);
}

/* 0x4366c0 / 0x4366f0 Hud_SetCursor(x, y): when the HUD cache is valid (0x4929f4) and the HUD is enabled (0x44f2d4), set the sprite
 * cursor to (x, y, layer 3). Two identical copies in the binary. */
void __cdecl re_Hud_SetCursor(int16_t x, int16_t y)
{
    if (MEM(uint8_t, 0x4929f4) && MEM(uint8_t, 0x44f2d4))
        CALL(void, __cdecl, 0x429900, (uint16_t, uint16_t, uint16_t))(x, y, 3);
}
void __cdecl re_Hud_SetCursor2(int16_t x, int16_t y)
{
    if (MEM(uint8_t, 0x4929f4) && MEM(uint8_t, 0x44f2d4))
        CALL(void, __cdecl, 0x429900, (uint16_t, uint16_t, uint16_t))(x, y, 3);
}

/* 0x436720 Hud_PrintChars(x, y, str, layer): when the HUD is enabled, walk str: for character i set the cursor to (x + i, y, layer)
 * and call 0x429ac0 (clear-cell). */
void __cdecl re_Hud_PrintChars(uint16_t x, uint16_t y, const char *str, uint16_t layer)
{
    if (!MEM(uint8_t, 0x44f2d4)) return;
    uint16_t i = 0;
    if (strlen(str) == 0) return;
    do {
        CALL(void, __cdecl, 0x429900, (uint16_t, uint16_t, uint16_t))((uint16_t)(x + i), y, layer);
        i++;
        CALL(void, __cdecl, 0x429ac0, (void))();
    } while (strlen(str) > i);
}
