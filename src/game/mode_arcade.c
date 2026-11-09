/* Mode 7 (Arcade Game) sub-state handlers.  Mode_Arcade (mode_dispatch.c) calls the handler in the
 * table at 0x47ff70 for the sub-state in 0x4cf120; each handler runs once per tick and sets the next
 * sub-state itself.  Sub-states (names are guesses):
 *   0 init   1 course-select setup   2 course select   3 course intro   4 intro wait   5 stage setup
 *   6 start players  7 pre-roll  8/9 gameplay init / gameplay tick (the per-tick frame skeleton)
 *  10/11 stage end   12/13 continue? countdown   14/15 game over   16/17 name entry   18/19 ranking
 *  20 pause?  21 exit to mode 1   22/23 background load   24 results   25 results/ranking check   26 end card
 * Players: 0x4cf1c0 and 0x4cf204 (0x44 bytes each; byte 1 = state, 2 = playing).  0x4cf164 -> the
 * game profile (byte 7 = "screen on", word +0x18 = course 0..3, +0x1a, +0x1c), 0x786aa0 -> settings.
 * Callees that are not replaced are called by address. */
#include "sys.h"

#define SUBSTATE M16(0x4cf120)
#define PROFILE ((uint8_t *)M32(0x4cf164))
#define SETTINGS ((uint8_t *)M32(0x786aa0))
#define TIMER32 M32(0x4cf1b0)
#define PLAYER1 0x4cf1c0u
#define PLAYER2 0x4cf204u
#define PLAYER_STATE(p) M8((p) + 1)

/* Calls to original functions. With constant arguments they are pushed inline, like MSVC does, so the function keeps no
 * outgoing-argument area (see PUSHCALL1 in sys.h); otherwise they are normal calls. */
#define C0(addr) CALL(void, __cdecl, addr, (void))()
#define C1(addr, a) do { if (__builtin_constant_p(a)) { PUSHCALL1(addr, (uint32_t)(a)); } \
    else CALL(void, __cdecl, addr, (uint32_t))((uint32_t)(a)); } while (0)
#ifdef VC2_WASM
#define PUSHCALL2(addr, a, b) CALL(void, __cdecl, addr, (uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b))
#else
#define PUSHCALL2(addr, a, b) \
    __asm__ volatile("pushl %2\n\tpushl %1\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $8, %%esp" :: "i"(addr), "i"(a), "i"(b) : "eax", "ecx", "edx", "memory", "cc")
#endif
#ifdef VC2_WASM
#define PUSHCALL3(addr, a, b, c) CALL(void, __cdecl, addr, (uint32_t, uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b), (uint32_t)(c))
#else
#define PUSHCALL3(addr, a, b, c) \
    __asm__ volatile("pushl %3\n\tpushl %2\n\tpushl %1\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $12, %%esp" :: "i"(addr), "i"(a), "i"(b), "i"(c) : "eax", "ecx", "edx", "memory", "cc")
#endif
#define C2(addr, a, b) do { if (__builtin_constant_p(a) && __builtin_constant_p(b)) { PUSHCALL2(addr, (uint32_t)(a), (uint32_t)(b)); } \
    else CALL(void, __cdecl, addr, (uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b)); } while (0)
#define C3(addr, a, b, c) do { if (__builtin_constant_p(a) && __builtin_constant_p(b) && __builtin_constant_p(c)) { PUSHCALL3(addr, (uint32_t)(a), (uint32_t)(b), (uint32_t)(c)); } \
    else CALL(void, __cdecl, addr, (uint32_t, uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b), (uint32_t)(c)); } while (0)
#define C4(addr, a, b, c, d) CALL(void, __cdecl, addr, (uint32_t, uint32_t, uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b), (uint32_t)(c), (uint32_t)(d))

/* tick-count phase 0..15 as computed by the original (abs / sign-restore trick) */
static inline int tick_phase(void)
{
    int32_t t = (int32_t)M32(0x4cf168);
    int32_t s = t >> 31;
    return (((((t ^ s) - s) & 0xf) ^ s) - s);
}

/* ---- shared per-tick update used by most sub-states: camera, tasks, timed events, HUD ---- */
void __cdecl re_Arc_CommonTick(void)
{
    /* (no SYS_COV(): the probe's cold call makes the compiler reserve a stack slot) */
    M8(0x4dcdae) = 1;
    C0(0x403730);
    PUSHCALL1_M16(0x442060, 0x4db8c4);
    PUSHCALL1(0x4084b0, 0x4db8b0);
    C0(0x440cd0);
    C0(0x41b340);
    C0(0x40b510);
    C0(0x42a940);
    Task_RunPhase10();
    C0(0x440d50);
    C0(0x401f10);                         /* Stage_TimedEvents */
    Task_RunPhase20();
    C0(0x440df0);
    C0(0x431990);
    C0(0x42e250);
    C0(0x40d540);
    if (SETTINGS[7] == 1 && M16(0x4cf1b4) == 7) {
        if (PLAYER_STATE(PLAYER1) == 2) PUSHCALL1(0x413fa0, PLAYER1);
        if (PLAYER_STATE(PLAYER2) == 2) PUSHCALL1(0x413fa0, PLAYER2);
    }
    if (M8(0x44f3e8) != 0) PUSHCALL1_M32(0x4037b0, 0x44f3e4);
    M8(0x4dcdae) = 0;
}

/* ---- 0: arcade start ---- */
void __cdecl re_Arc_Init(void)
{
    SYS_COV();
    uint32_t *counter = (uint32_t *)M32(0x786a98);
    SUBSTATE = 1;
    (*counter)++;
    M16(0x4dcdba) = 0;
    M8(0x4dcdaf) = 0;
    M16(0x4dcdda) = 0;
    M16(0x4dcdb2) = 0;
    M32(0x4dcdb4) = 0;
    M8(0x4dcdd9) = 0xff;
    M8(0x4d42a4) = 0xff;
    M8(0x4d42a5) = 0xff;
    C0(0x40eed0);
    PROFILE[7] = 1;
    *(uint16_t *)(PROFILE + 0x18) = 0;
    *(uint16_t *)(PROFILE + 0x1a) = 0;
    *(uint16_t *)(PROFILE + 0x1c) = 0;
    C0(0x40a990);
    Input_ResetPorts();
    C0(0x4252e0);
    C0(0x425350);
    C0(0x429180);
    C0(0x42dab0);
    C0(0x419a70);
    C0(0x43cd40);
}

/* ---- 1: course-select setup.  All three courses already chosen (bits 0-2 of 0x4dcdaf): go straight to 3 ---- */
void __cdecl re_Arc_MenuInit(void)
{
    SYS_COV();
    Gfx_SetBackColor(0, 0, 0);
    C0(0x418b50);
    C0(0x4019d0);
    Gfx_SetLight(0, 0, 0);
    if ((M8(0x4dcdaf) & 7) == 7) {
        SUBSTATE = 3;
        *(uint16_t *)(PROFILE + 0x18) = 3;
        Asset_LoadTexPack(6);
        Asset_LoadModelPack(6);
        C0(0x418b40);
        return;
    }
    SUBSTATE = 2;
    EvNode *task = (EvNode *)Event_Alloc(0x28);
    task->fn = (void (__cdecl *)(EvNode *))0x4239e0;       /* the course-select screen task */
    uint8_t *body = task->data;
    C0(0x40eed0);
    C0(0x418b30);
    C0(0x403650);
    M32((uintptr_t)body + 0xc) = 0;
    M32((uintptr_t)body + 8) = 0;
    M32((uintptr_t)body + 4) = 0;
    M16((uintptr_t)body + 0x14) = 0;
    M16((uintptr_t)body + 0x12) = 0;
    M16((uintptr_t)body + 0x10) = 0;
    M32((uintptr_t)body + 0x18) = 0xc0800000;               /* -4.0f */
    body[0] = 0xff;
    body[1] = 0;
    M16((uintptr_t)body + 2) = 0x149;
    M32((uintptr_t)body + 0x1c) = 0x3f800000;               /* 1.0f */
    M32((uintptr_t)body + 0x20) = 0;
    M32((uintptr_t)body + 0x24) = 0xbf800000;               /* -1.0f */
    Asset_LoadTexPack(6);
    Asset_LoadModelPack(6);
    C2(0x412690, 5, 0xf);
    PROFILE[7] = 1;
    C1(0x442060, 0x1b05);
    C0(0x418b40);
}

/* ---- 2: course select, per tick ---- */
void __cdecl re_Arc_Menu(void)
{
    SYS_COV();
    if (PLAYER_STATE(PLAYER1) == 2) C1(0x424040, 0x52b8f0);
    if (PLAYER_STATE(PLAYER2) == 2) C1(0x424040, 0x52b940);
    uint8_t a = M8(0x52b8f3), b = M8(0x52b943);
    M8(0x52b8e5) = 1;
    if ((a & b) == 0) M8(0x52b8e5) = 0;
    Task_RunPhase20();
    C0(0x440df0);
    C0(0x40d300);
    C0(0x425670);
}

/* ---- 3: course intro screen setup ---- */
void __cdecl re_Arc_CourseIntro(void)
{
    SYS_COV();
    PROFILE[7] = 0;
    C2(0x4366a0, 2, 1);
    C2(0x4366a0, 2, 2);
    C2(0x4366a0, 2, 3);
    C0(0x418b30);
    C0(0x412710);
    int16_t course = *(int16_t *)(PROFILE + 0x18);
    C2(0x412690, (int16_t)(int8_t)M8(0x4866cc + course), 1);
    course = *(int16_t *)(PROFILE + 0x18);
    SUBSTATE = 4;
    M32(0x4db984) = (uint32_t)(int32_t)(int8_t)M8(0x4866d0 + course);
    C3(0x429900, 0, 0, 3);
    C2(0x429a20, 0x48b418, 0);
    C3(0x429900, 0xf, 6, 2);
    C2(0x429a20, 0x48b408, (int16_t)*(int16_t *)(PROFILE + 0x18));
    uint8_t alt = SETTINGS[1];
    course = *(int16_t *)(PROFILE + 0x18);
    if (alt == 0) {
        C3(0x429900, M8(0x4866d4 + course), 0xd, 2);
        C2(0x429a20, 0x48b420, (uint16_t)(*(uint16_t *)(PROFILE + 0x18) * 2));
    } else {
        C3(0x429900, M8(0x4866d8 + course), 0xd, 2);
        C2(0x429a20, 0x48b420, (uint16_t)(*(uint16_t *)(PROFILE + 0x18) * 2 + 1));
    }
}

/* ---- 4: course intro screen, count down then -> 5 ---- */
void __cdecl re_Arc_CourseIntroWait(void)
{
    SYS_COV();
    int32_t old = (int32_t)M32(0x4db984);
    M32(0x4db984) = (uint32_t)(old - 1);
    if (old > 0) return;
    C0(0x412710);
    C0(0x429b20);
    SUBSTATE = 5;
    PROFILE[7] = 1;
}

/* ---- 5: stage setup by course (0..3) ---- */
void __cdecl re_Arc_StageSetup(void)
{
    SYS_COV();
    SUBSTATE = 6;
    C0(0x412710);
    M8(0x44f2d4) = 0xff;
    uint32_t course = (uint32_t)(int32_t)*(int16_t *)(PROFILE + 0x18);
    switch (course) {
    case 0: C0(0x425ea0); break;
    case 1: C0(0x425f00); break;
    case 2: C0(0x425f60); break;
    case 3: C0(0x425fc0); SUBSTATE = 8; break;
    default: break;
    }
    C0(0x4253d0);
    M8(0x44f2d4) = 2;
    C1(0x40f6c0, 0);
    C1(0x4379c0, 0x1f);
    C0(0x418b40);
}

/* ---- 6: place the players' guns/characters on the stage (calls the enemy-slot setup 0x432060) ---- */
void __cdecl re_Arc_PlayersStart(void)
{
    SYS_COV();
    uint8_t p1 = PLAYER_STATE(PLAYER1), p2 = PLAYER_STATE(PLAYER2);
    int16_t course = *(int16_t *)(PROFILE + 0x18);
    M8(0x470fcc) = 0;
    M8(0x4d42a0) = (uint8_t)(PROFILE[4] - 1);
    if (p1 == 2) {
        if (p2 == 2) {                       /* two players */
            uint32_t t0 = M32(0x4b5ba0 + (int8_t)M8(0x4d42a4) * 4);
            C4(0x432060, 0, M8(0x4d42a4), 0x48f330, M32(t0 + course * 4));
            uint32_t t1 = M32(0x4b5bb0 + (int8_t)M8(0x4d42a5) * 4);
            C4(0x432060, 1, M8(0x4d42a5), 0x48f358, M32(t1 + (int16_t)*(int16_t *)(PROFILE + 0x18) * 4));
            M8(0x4d42a1) = (M32(0x4cf168) & 1) ? M8(0x4d42a4) : M8(0x4d42a5);
        } else {                             /* player 1 only */
            uint32_t t0 = M32(0x4b5ba0 + (int8_t)M8(0x4d42a4) * 4);
            C4(0x432060, 0, M8(0x4d42a4), 0x48f308, M32(t0 + course * 4));
            M8(0x52c1b0) = 0;
            M8(0x4d42a1) = M8(0x4d42a4);
        }
    } else if (p2 == 2) {                    /* player 2 only */
        uint32_t t1 = M32(0x4b5ba0 + (int8_t)M8(0x4d42a5) * 4);
        C4(0x432060, 0, M8(0x4d42a5), 0x48f308, M32(t1 + course * 4));
        M8(0x52c1b0) = 0;
        M8(0x4d42a1) = M8(0x4d42a5);
    } else {
        for (;;) {}                          /* nobody is playing: the original spins */
    }
    C0(0x429230);
    C0(0x431f70);
    C0(0x425450);
    C0(0x440da0);
    M16(0x4d42a2) = 0;
    M8(0x470fd0) = 0;
    M16(0x4cfb9e) = 0;
    M16(0x4cfb9c) = 0;
    C1(0x4379c0, 0x1001e);
    C0(0x418b40);
    SUBSTATE = 7;
}

/* ---- 7: pre-roll before gameplay: scripted events and the players' first frames ---- */
void __cdecl re_Arc_PreRoll(void)
{
    SYS_COV();
    C0(0x432530);
    C0(0x432550);
    C0(0x440dc0);
    C0(0x401f10);                            /* Stage_TimedEvents */
    C0(0x432160);
    if (M16(0x4cf148) == 0) {
        C0(0x43ac90);
        C1(0x43adc0, 0x67b980);
        M8(0x470fd0)++;
    }
    C1(0x4325d0, PLAYER1);
    C1(0x4325d0, PLAYER2);
    C0(0x425670);
}

/* ---- 8: gameplay init, falls into 9 ---- */
void __cdecl re_Arc_PlayInit(void)
{
    SYS_COV();
    SUBSTATE = 9;
    C0(0x425450);
    C0(0x4254b0);
    C0(0x429220);
    C0(0x440a20);
    C0(0x4175c0);
    C0(0x41a8d0);
    C0(0x413950);
    C0(0x417420);
    C0(0x42a160);
    M8(0x4dcdd8) = 1;
    M8(0x4dcdb9) = 0;
    M8(0x4dcdae) = 0;
    M8(0x4cf8e0) = 0;
    Arc_Play();
}

/* ---- 9: the gameplay tick.  Order matters: input -> camera -> enemies -> scene events -> tasks ---- */
void __cdecl re_Arc_Play(void)
{
    SYS_COV();
    M32(0x4dcdb4)++;                         /* stage timer */
    C0(0x40c7d0);                            /* player input / guns */
    C0(0x4296d0);                            /* Camera_Update */
    C0(0x440cd0);
    C0(0x41ad60);
    C0(0x41af70);
    C0(0x4178c0);
    C0(0x4146b0);
    C0(0x414b10);                            /* Enemy_UpdateAll */
    C0(0x42a2f0);                            /* SceneEvent_Update */
    C0(0x42a940);
    Task_RunPhase10();
    C0(0x440d50);
    C0(0x416920);
    C0(0x425b10);
    C0(0x414590);
    Task_RunPhase20();
    C0(0x440df0);
    C0(0x431920);
    C0(0x42db10);
    C0(0x40d300);
    C0(0x40d540);
    C0(0x401f10);                            /* Stage_TimedEvents */
    C0(0x425890);
    C0(0x425ae0);
    C0(0x425610);
    Arc_PlayerTick();
    C0(0x425670);
    C0(0x4258b0);
    C0(0x417440);
    C0(0x4260b0);                            /* (empty) */
    C0(0x429780);
}

/* per-player life/energy refresh for players that are not in state 2 */
void __cdecl re_Arc_PlayerTick(void)
{
    SYS_COV();
    if (PLAYER_STATE(PLAYER1) != 2) {
        if (M16(0x4dcdda) == 0 && PROFILE[0xd] != 0) C1(0x410600, PLAYER1);
        else C1(0x4105d0, PLAYER1);
    }
    if (PLAYER_STATE(PLAYER2) != 2) {
        if (M16(0x4dcdda) == 0 && PROFILE[0xd] != 0) C1(0x410600, PLAYER2);
        else C1(0x4105d0, PLAYER2);
    }
}

/* ---- 10: stage cleared / ended: reset pad edges, decide between results (11) and end card (26) ---- */
void __cdecl re_Arc_EndInit(void)
{
    SYS_COV();
    M8(0x52b481) = 1;
    M8(0x52b8f2) = 0;
    M8(0x52b942) = 0;
    M8(0x4cf1c7) = 0;
    M8(0x4cf20b) = 0;
    C2(0x4366a0, 2, 2);
    C2(0x4366a0, 2, 1);
    C0(0x418b30);
    C1(0x40ebc0, 0x52b8f0);
    C1(0x40ebc0, 0x52b940);
    Input_ClearTable();
    TIMER32 = 0;
    C1(0x431ee0, 0xa00001ff);
    uint8_t cleared = M8(0x4dcdaf) & 0xf;
    M8(0x44f3e8) = 0;
    if (cleared == 0xf) {
        SUBSTATE = 0x1a;
        C2(0x4366a0, 2, 0);
        C0(0x418b30);
        C0(0x403960);
        Arc_EndCard();
        return;
    }
    M8(0x470fcc) = 1;
    SUBSTATE = 0xb;
    C1(0x40edb0, 0x20);
}

/* ---- 11: timeline of the stage-end screen (ticks 0x20, 0x40, 0xd6, 0x126) ---- */
void __cdecl re_Arc_End(void)
{
    SYS_COV();
    Arc_CommonTick();
    TIMER32++;
    C0(0x414590);
    int32_t t = (int32_t)TIMER32;
    if (t < 0x20) return;
    if (t == 0x20) {
        C0(0x41e090);
        C0(0x43ab00);
        C0(0x40b510);
        C2(0x4366a0, 2, 0);
        C1(0x40ed70, 0x20);
        return;
    }
    if (t < 0x40) { C0(0x40b510); return; }
    if (t == 0x40) {
        C0(0x40b510);
        M16(0x4dcdb2) = 0x96;
        C1(0x431ee0, 0xa00360ff);
        return;
    }
    if (t < 0xd6) { C0(0x40b510); return; }
    C0(0x432160);
    if ((int32_t)TIMER32 == 0x126) {
        C0(0x412710);
        C1(0x431ee0, 0xa00240ff);
        SUBSTATE = 1;
    }
}

/* ---- 12/13: "continue?" screen: 300 ticks if the profile allows it, else 0 ---- */
void __cdecl re_Arc_ContinueInit(void)
{
    SYS_COV();
    uint8_t allow = PROFILE[0xd];
    SUBSTATE = 0xd;
    M16(0x4dcdba) = 0;
    if (allow) M16(0x4dcdba) = 0x12c;
    C1(0x40ebc0, 0x52b8f0);
    C1(0x40ebc0, 0x52b940);
    Arc_Continue();
}

/* Naked asm (frameless, like the original): the callees read stale stack, so no compiler frame may be added. */
#define NK_CALL(a) "movl $" #a ", %eax\n\tcall *%eax\n\t"
#ifdef VC2_WASM
void __cdecl re_Arc_Continue(void)
{
#define AC(a, x) CALL(void, __cdecl, a, (uint32_t))((uint32_t)(x))
    CALL(void, __cdecl, 0x424ea0, (void))();
    (*(uint16_t *)(uintptr_t)0x4dcdba)--;
    AC(0x425a10, 0x4cf1c0); AC(0x425a10, 0x4cf204);
    CALL(void, __cdecl, 0x40f4a0, (uint32_t, uint32_t))(0, (uint16_t)((int16_t)*(uint16_t *)(uintptr_t)0x4dcdba / 30));
    CALL(void, __cdecl, 0x424bc0, (void))();
    AC(0x40f6c0, 1);
    if ((int16_t)*(uint16_t *)(uintptr_t)0x4dcdba <= 0) *(uint16_t *)(uintptr_t)0x4cf120 = 0xe;
    AC(0x425750, 0x4cf1c0); AC(0x425750, 0x4cf204);
#undef AC
}
#else
__attribute__((naked)) void __cdecl re_Arc_Continue(void)
{
    __asm__ volatile(
        NK_CALL(0x424ea0)                   /* Arc_CommonTick */
        "decw 0x4dcdba\n\t"
        "pushl $0x4cf1c0\n\t"
        NK_CALL(0x425a10)
        "addl $4, %esp\n\t"
        "pushl $0x4cf204\n\t"
        NK_CALL(0x425a10)
        "movw $0x1e, %cx\n\t"
        "addl $4, %esp\n\t"
        "movw 0x4dcdba, %ax\n\t"
        "cwtd\n\t"
        "idivw %cx\n\t"
        "pushl %eax\n\t"
        "pushl $0\n\t"
        NK_CALL(0x40f4a0)
        "addl $8, %esp\n\t"
        NK_CALL(0x424bc0)                   /* Arc_PlayerTick */
        "pushl $1\n\t"
        NK_CALL(0x40f6c0)
        "addl $4, %esp\n\t"
        "cmpw $0, 0x4dcdba\n\t"
        "jg 1f\n\t"
        "movw $0xe, 0x4cf120\n"
        "1:\n\t"
        "pushl $0x4cf1c0\n\t"
        NK_CALL(0x425750)
        "addl $4, %esp\n\t"
        "pushl $0x4cf204\n\t"
        NK_CALL(0x425750)
        "addl $4, %esp\n\t"
        "ret");
}
#endif

/* ---- 14/15: game over ---- */
void __cdecl re_Arc_GameOverInit(void)
{
    SYS_COV();
    M8(0x44f3e8) = 0;
    TIMER32 = 0x96;
    SUBSTATE = 0xf;
    C2(0x4366a0, 2, 2);
    C2(0x4366a0, 2, 3);
    C2(0x4366a0, 2, 1);
    C1(0x431ee0, 0xa00001ff);
    C1(0x431ee0, 0xa01105ff);
    C2(0x412690, 0x16, 1);
    Arc_GameOver();
}

void __cdecl re_Arc_GameOver(void)
{
    SYS_COV();
    Arc_CommonTick();
    C1(0x40f410, 0);
    TIMER32--;
    if (TIMER32 == 0) {
        C0(0x412710);
        SUBSTATE = 0x18;
    }
}

/* ---- 16/17: name entry ---- */
void __cdecl re_Arc_NameEntryInit(void)
{
    SYS_COV();
    C2(0x412690, 0x17, 1);
    Gfx_SetLight(0, 0, 0);
    M16(0x52b836) = 0;
    C1(0x437bb0, 0x5b);
    C1(0x401ca0, 0xffffffffu);
    C2(0x4366a0, 2, 0);
    if (PLAYER_STATE(PLAYER1) == 2) PLAYER_STATE(PLAYER1) = 8;
    if (PLAYER_STATE(PLAYER2) == 2) PLAYER_STATE(PLAYER2) = 8;
    *(uint16_t *)(PROFILE + 0x18) = 4;
    *(uint16_t *)(PROFILE + 0x1c) = 0;
    C0(0x424750);
}

void __cdecl re_Arc_NameEntry(void)
{
    SYS_COV();
    C0(0x4247b0);
}

/* ---- 20: debug/pause-like stage: pads, common tick ---- */
void __cdecl re_Arc_State20(void)
{
    SYS_COV();
    C1(0x40c8c0, PLAYER1);
    C1(0x40c8c0, PLAYER2);
    Arc_CommonTick();
    C0(0x431f60);
    C0(0x425610);
    C0(0x425640);
    C0(0x40eef0);
    C0(0x4260b0);
}

/* ---- 21: leave arcade: players back to state 1, mode 1 (logo) ---- */
void __cdecl re_Arc_Exit(void)
{
    SYS_COV();
    C0(0x418b50);
    for (uint32_t p = PLAYER1, q = 0x52b934; p <= 0x4cf205; p += 0x44, q += 0x50) {
        M8(p + 1) = 1;
        M8(q) = 0;
    }
    M8(0x44f3e8) = 0;
    M16(0x4cf1b4) = 1;
}

/* ---- 22/23: load the stage's second half in the background (queue pump) ---- */
#ifdef VC2_WASM
void __cdecl re_Arc_BgLoadInit(void)
{
    uint8_t *p;
    *(uint16_t *)(uintptr_t)0x4cf120 = 0x17;
    CALL(void, __cdecl, 0x424ea0, (void))();
    CALL(void, __cdecl, 0x4107a0, (void))();
    *(uint8_t *)(uintptr_t)0x52b760 = 1;
    CALL(void, __cdecl, 0x424ea0, (void))();
    p = (uint8_t *)(uintptr_t)*(uint32_t *)(uintptr_t)0x4cf164;
    ((void (*)(void))(uintptr_t)*(uint32_t *)(uintptr_t)(0x480048 + (uint32_t)((int32_t)(int8_t)p[0xb] + 2 * (int32_t)*(int16_t *)(p + 0x18)) * 4))();
    CALL(void, __cdecl, 0x424fb0, (void))();
}
#else
__attribute__((naked)) void __cdecl re_Arc_BgLoadInit(void)
{
    __asm__ volatile(
        "movw $0x17, 0x4cf120\n\t"
        NK_CALL(0x424ea0)                   /* Arc_CommonTick */
        NK_CALL(0x4107a0)
        "movb $1, 0x52b760\n\t"
        NK_CALL(0x424ea0)
        "movl 0x4cf164, %eax\n\t"
        "movsbl 0xb(%eax), %edx\n\t"
        "movswl 0x18(%eax), %ecx\n\t"
        "leal (%edx,%ecx,2), %ecx\n\t"
        "call *0x480048(,%ecx,4)\n\t"       /* per-course/profile loader */
        "movl $0x424fb0, %eax\n\t"
        "jmp *%eax");                       /* falls into Arc_BgLoad */
}
#endif

void __cdecl re_Arc_BgLoad(void)
{
    SYS_COV();
    C0(0x40c7d0);
    Arc_CommonTick();
    if (tick_phase() < 8) C0(0x4107a0);
    else C0(0x4107c0);
    if (Asset_QueuePump() == 0) {
        M8(0x52b760) = 0;
        SUBSTATE = 9;
        C0(0x4107c0);
    }
}

/* ---- 24: stage results: accumulate play time into the profile stats and choose the screen layout ---- */
void __cdecl re_Arc_ResultsInit(void)
{
    SYS_COV();
    M8(0x4dcdb1) = 0xff;
    M8(0x4dcdb0) = 0xff;
    uint32_t *stats = (uint32_t *)M32(0x786a98);
    stats[1] += M32(0x4dcdb4);
    stats = (uint32_t *)M32(0x786a98);
    if (stats[3] < M32(0x4dcdb4)) stats[3] = M32(0x4dcdb4);       /* longest */
    stats = (uint32_t *)M32(0x786a98);
    if (stats[4] == 0 || M32(0x4dcdb4) < stats[4]) stats[4] = M32(0x4dcdb4);   /* shortest */
    M8(0x4dcdb8) = 0;
    TIMER32 = 0x96;
    C0(0x4413b0);
    if (PLAYER_STATE(PLAYER1) & 0x1c) M8(0x4dcdb8) |= 1;
    if (PLAYER_STATE(PLAYER2) & 0x1c) {
        if (M8(0x4dcdb8) == 1) TIMER32 += 0x3c;
        M8(0x4dcdb8) |= 2;
    }
    SUBSTATE = 0x19;
    PROFILE[7] = 0;
}

/* ---- 25: results screen; at the end either high-score check (18) or leave (21) ---- */
void __cdecl re_Arc_Results(void)
{
    SYS_COV();
    uint8_t who = M8(0x4dcdb8);
    if (who & 1) {
        if (TIMER32 == 0xd2 || (TIMER32 == 0x96 && M8(0x4dcdb8) == 1)) C1(0x441520, 0);
        M8(0x4dcdb0) = CALL(uint8_t, __cdecl, 0x441450, (uint32_t))(0);
    }
    if (M8(0x4dcdb8) & 2) {
        int32_t v = (int32_t)TIMER32;
        if (v == 0x96) {
            C1(0x441520, 1);
            v = (int32_t)TIMER32;
        }
        if (!(v > 0x96)) M8(0x4dcdb1) = CALL(uint8_t, __cdecl, 0x441450, (uint32_t))(1);
    }
    if ((int32_t)TIMER32 <= 0x5a) {
        C1(0x4250c0, 0);
        C1(0x4250c0, 1);
    }
    TIMER32--;
    if (TIMER32 != 0) return;
    uint8_t *settings = SETTINGS;
    uint32_t table = (settings[7] == 1) ? M32(0x786a94) : M32(0x786a90);
    if (M32(0x489d8c) != 1) {
        int8_t both = (int8_t)(settings[5] | settings[6]);
        uint8_t other = (uint8_t)(M32(0x455760) ^ 1);
        if ((uint32_t)(int32_t)both == 0 && other == 0) {
            if ((PLAYER_STATE(PLAYER1) & 0x1c) && (int32_t)M32(table + 0x48) < (int32_t)M32(0x4cf1d0)) {
                SUBSTATE = 0x12;
                return;
            }
            if ((PLAYER_STATE(PLAYER2) & 0x1c) && (int32_t)M32(table + 0x48) < (int32_t)M32(0x4cf214)) {
                SUBSTATE = 0x12;
                return;
            }
        }
    }
    Arc_Exit();
}

/* ---- 26: end card after clearing all three courses; then -> 16 (name entry) ---- */
void __cdecl re_Arc_EndCard(void)
{
    SYS_COV();
    Arc_CommonTick();
    TIMER32++;
    if ((int32_t)TIMER32 == 0x3c) C1(0x40edb0, 0x20);
    if ((int32_t)TIMER32 == 0x5c) {
        C0(0x412710);
        C1(0x431ee0, 0xa00240ff);
        uint8_t *s = SETTINGS;
        SUBSTATE = 0x10;
        s[9]++;
        s = SETTINGS;
        if (s[0] == 0) s[0] = 1;
        if (*(uint8_t *)M32(0x7869f0) == 2) SETTINGS[0] = 2;
    }
}

/* ---- 0x424750: name-entry setup (sub-state 16 callee) ---- */
void __cdecl re_Arc_NameEntrySetup(void)
{
    SYS_COV();
    TIMER32 = 0;
    M8(0x4dcddc) = 0;
    M8(0x4dcdd9) = 0xff;
    PROFILE[7] = 0;
    M8(0x52b15f) = 0xff;
    M8(0x52b15e) = 0xff;
    C0(0x40eed0);
    C0(0x4175c0);
    C0(0x41a8d0);
    C0(0x413950);
    C0(0x446640);
    C1(0x4379c0, 0x1f);
    C0(0x418b40);
    SUBSTATE++;
}

/* ---- 0x4247b0: name-entry per-tick body (sub-state 17 callee) ---- */
void __cdecl re_Arc_NameEntryTick(void)
{
    SYS_COV();
    TIMER32++;
    uint8_t step = M8(0x4dcddc);
    int16_t course = (int16_t)*(uint16_t *)(PROFILE + 0x18);
    if (step & 1) {
        int32_t idx = (int8_t)(step & 0xfe) + (course == 4 ? 24 : 0);
        ((void (__cdecl *)(void))M32(0x47ff10 + (uint32_t)idx * 2))();
    } else {
        C0(0x424070);
        C0(0x41a910);
        M32(0x4ea1f8) += 8;
        C0(0x4243c0);
        C0(0x424190);
        M8(0x4dcddc)++;
    }
    C0(0x441ac0);
    C1(0x441af0, M16(0x4db8b2));
    C1(0x441c00, M16(0x4db8b4));
    C1(0x441d00, M16(0x4db8b6));
    C4(0x404ea0, 0xbf3504f3u, 0xbf3504f3u, 0, 0x4cf270);
    C0(0x441a70);
    C0(0x440cd0);
    C0(0x4243c0);
    C0(0x414b10);
    C0(0x41bfe0);
    C0(0x41c010);
    C0(0x440df0);
    C0(0x401f10);
    if (M8(0x52b454) != 0 || (uint16_t)course == 4)
        C2(0x446650, TIMER32, (uint32_t)(uint16_t)course);
}

/* ---- 18: ranking screen setup (0x417db0) ---- */
void __cdecl re_Arc_RankInit(void)
{
    SYS_COV();
    C0(0x418b50);
    C0(0x4019d0);
    M8(0x52b481) = 1;
    C1(0x4379c0, 0x11000e);
    C1(0x437bb0, 2);
    C3(0x437bc0, 0, 0, 0);
    M8(0x52b8f3) = 1;
    M8(0x52b943) = 1;
    TIMER32 = 0x708;
    PROFILE[7] = 1;
    C0(0x429180);
    PUSHCALL1_M16(0x442060, 0x4db8c4);
    C1(0x41a650, 0x10);
    C1(0x41a610, 0x11);
    M8(0x52b15d) = 0;
    M8(0x52b15c) = 0;
    M8(0x52b153) = 0;
    M8(0x52b152) = 0;
    M32(0x52b158) = 0x437a0000;
    for (uint32_t i = 0; i <= 1; i++) {
        M16(0x52b168 + i * 3) = 0x1c1c;
        M8(0x52b16a + i * 3) = 0x1c;
    }
    C0(0x4186b0);
    C3(0x429900, 0x11, 3, 2);
    for (uint32_t i = 0; i <= 1; i++) {
        if (M8(0x52b15e + i) == 0xff) continue;
        M32(0x52b920 + i * 0x50) = 0x41200000;
        uint16_t x = (uint16_t)(i * 0x16);
        C3(0x429900, (uint16_t)(x + 4), 0x1b, 2);
        C3(0x429900, (uint16_t)(x + 9), 0x1b, 2);
        C3(0x429900, (uint16_t)(x + 0xe), 0x1b, 2);
        x += 2;
        C3(0x429900, x, 0x15, 2);
    }
    SUBSTATE = 0x13;
    C0(0x418b40);
    C2(0x412690, 0x18, 0xf);
}

/* ---- 19: ranking screen tick (0x417f50) ---- */
void __cdecl re_Arc_RankTick(void)
{
    SYS_COV();
    float rect[4] = { 0.0f, 0.0f, 640.0f, 480.0f };
    uint8_t n = 0;
    C3(0x4459d0, (uint32_t)(uintptr_t)rect, 0x4c92b8, 0x4fffff);
    C1(0x441840, 0x4c8948);
    for (uint32_t i = 0; i <= 1; i++) {
        uint32_t pl = PLAYER1 + i * 0x44;
        if ((PLAYER_STATE(pl) & 0x1c) && M8(0x52b15e + i) != 0xff) {
            C1(0x424040, 0x52b8f0 + i * 0x50);
            uint32_t arg = M32(pl + 0xc);
            M8(0x52b8f3 + i * 0x50) = 1;
            C1(0x40d330, arg);
            M8(0x52b152 + i) = 1;
            n++;
        } else {
            PLAYER_STATE(pl) = 1;
        }
    }
    M8(0x52b8e5) = (n == 2);
    if (PLAYER_STATE(PLAYER1) != 1 || PLAYER_STATE(PLAYER2) != 1) {
        C0(0x4181d0);
        return;
    }
    uint8_t cl = M8(0x52b164);
    if (cl != 1) {
        C0(0x418ad0);
        C0(0x418ad0);
        C0(0x418ad0);
        cl = M8(0x52b164);
    }
    if ((M16(0x52b8fe) & 0xc00) || (M16(0x52b94e) & 0xc00)) {
        int32_t v = (int32_t)M32(0x4db984);
        if (v > 0 && v <= 0x78) M32(0x4db984) = 1;
        else if (v > 0x96 && v <= 0x10e) M32(0x4db984) = 0x96;
    }
    uint32_t sel;
    int have = 1;
    switch (M8(0x52b198)) {
    case 0:
        if (cl != 1) C1(0x4188a0, 0);
        sel = 0x52b150;
        break;
    case 1:
        if (cl != 1) C1(0x4188a0, 1);
        sel = 0x52b151;
        break;
    case 2:
        if (cl != 1) { C1(0x4188a0, 0); C1(0x4188a0, 1); }
        sel = ((int32_t)M32(0x4db984) > 0x96) ? 0x52b150 : 0x52b151;
        break;
    case 3:
        if (cl != 1) { C1(0x4188a0, 1); C1(0x4188a0, 0); }
        sel = ((int32_t)M32(0x4db984) <= 0x96) ? 0x52b150 : 0x52b151;
        break;
    default:
        have = 0;
        sel = 0;
        break;
    }
    if (have) {
        C1(0x4463d0, (uint32_t)(int32_t)(int8_t)M8(sel));
        cl = M8(0x52b164);
    }
    if (cl != 1 && M32(0x4b63d8) != 3) {
        C1(0x4318c0, 1);
        if (M32(0x4b63d8) == 3) return;
    }
    M8(0x52b164) = 1;
    M32(0x4db984)--;
    if (M32(0x4db984) == 0) {
        C0(0x429b20);
        SUBSTATE = 0x15;
        C0(0x412710);
    }
}
