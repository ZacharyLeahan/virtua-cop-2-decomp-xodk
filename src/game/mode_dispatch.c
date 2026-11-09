/* Top-level game-mode state machine: Game_ModeDispatch and the mode handlers (g_gameMode 0..12).
 *
 * Game_ModeDispatch at 0x436e30 is only a dispatcher; the handler bodies are code chunks elsewhere
 * in the EXE which the original reaches through the jump table at 0x4afcb0 (Ghidra folds them all
 * into one 6 KB "function").  They are implemented here as separate functions and each is hooked at
 * its own address.  Names are guesses from what the code does (marked [G] in names.csv).
 *
 *   mode  address   name              what it does
 *     0   0x446390  Mode_Boot         load the common assets once, then -> 1
 *     1   0x42e7e0  Mode_LogoInit     set up the logo/attract screen -> 2
 *     2   0x42e8b0  Mode_Logo         draw logo pictures with a countdown, -> 3 (title) / 5 (demo)
 *     3   0x4109e0  Mode_TitleInit    reset title state, build the playfield list -> 4
 *     4   0x410a90  Mode_Title        title menu, via the sub-state table at 0x45fc08
 *     5   0x4326d0  Mode_DemoInit     start the attract demo -> 6
 *     6   0x432740  Mode_Demo         attract demo, via the sub-state table at 0x48f4d0
 *     7   0x425240  Mode_Arcade       arcade game; sub-state table at 0x47ff70 (course select, stages)
 *     8   0x43ae50  Mode_MenuInit     options / ranking menus: set up -> 9
 *     9   0x43b000  Mode_Menu          menu pages via the table at 0x4b6420
 *    10   0x4318d0  (nothing)
 *    11   0x42bd80  Mode_StageLoad    load the proving-ground stage assets -> 12
 *    12   0x42bdf0  Mode_StagePlay    stage play, via the sub-state table at 0x489cc8
 * g_gameMode and the sub-state (0x4cf120) are 16-bit values; the original writes only the low word. */
#include "sys.h"

#define GAME_MODE16 M16(0x4cf1b4)
#define SUBSTATE16 M16(0x4cf120)
#define PORT_EDGE16(n) M16(0x52b8fe + (n) * 0x50)   /* InputPort.edge of port n */
typedef void (__cdecl *VoidFn)(void);
#define CALLPTR(addr) ((VoidFn)(uintptr_t)(addr))

/* True when the port shows A+B+C held (0x0700 in the held word) with Start newly pressed: the Saturn soft reset. */
int __cdecl re_Port_SoftResetCombo(const uint8_t *port)
{
    SYS_COV();
    if (port[0xf] & 0x08) {
        uint16_t held = *(const uint16_t *)(port + 0xc);
        if (((held >> 8) & 7) == 7) return 1;
    }
    return 0;
}

/* On the soft-reset combo from either pad, run the per-mode reset action (table 0x4afce8) if the
 * current mode has one.  Returns 1 if the mode handler must be skipped this tick. */
int __cdecl re_Mode_CheckSoftReset(void)
{
    SYS_COV();
    if (Port_SoftResetCombo((const uint8_t *)0x52b8f0) || Port_SoftResetCombo((const uint8_t *)0x52b940)) {
        uint32_t fn = M32(0x4afce8 + (GAME_MODE16 & 0xff) * 4);
        if (fn != 0) {
            CALLPTR(fn)();
            return 1;
        }
    }
    return 0;
}

/* The soft-reset action: back to the title (mode 3). */
void __cdecl re_Mode_SoftReset(void)
{
    SYS_COV();
    M8(0x52b760) = 0;
    CALL(void, __cdecl, 0x425270, (void))();
    CALL(void, __cdecl, 0x412710, (void))();
    CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa00001ff);
    CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa00240ff);
    CALL(void, __cdecl, 0x429b20, (void))();
    Gfx_SetBackColor(0, 0, 0);
    GAME_MODE16 = 3;
}

/* Written as naked asm because the original is a plain call + tail jump: the handlers run at Game_Frame's stack depth, and
 * the game logic below them reads stale stack bytes (docs/decomp-sys.md section 6), so no frame may be added here.
 * C equivalent:  if (Mode_CheckSoftReset() == 0) ModeHandlers[g_gameMode & 0xff](); */
#ifdef VC2_WASM
void __cdecl re_Game_ModeDispatch(void)
{
    if (CALL(int, __cdecl, 0x436e70, (void))() == 0) {
        uint32_t fn = M32(0x4afcb0 + (uint32_t)(M16(0x4cf1b4) & 0xff) * 4);
        ((void (*)(void))(uintptr_t)fn)();
    }
}
#else
__attribute__((naked)) void __cdecl re_Game_ModeDispatch(void)
{
    __asm__ volatile(
        "movl $0x436e70, %eax\n\t"       /* Mode_CheckSoftReset */
        "call *%eax\n\t"
        "testl %eax, %eax\n\t"
        "jne 1f\n\t"
        "movzwl 0x4cf1b4, %eax\n\t"
        "andl $0xff, %eax\n\t"
        "jmp *0x4afcb0(,%eax,4)\n"         /* tail jump into the mode handler */
        "1:\n\t"
        "ret");
}
#endif

/* mode 0: first tick.  (0x41a6c0, 0x41a6a0 and 0x426aa0 are empty stubs and are skipped.) */
void __cdecl re_Mode_Boot(void)
{
    SYS_COV();
    if (CALL(int, __cdecl, 0x40eaa0, (void))() == 0) {
        Asset_LoadCommon();
        CALL(void, __cdecl, 0x41a3d0, (void))();
    }
    GAME_MODE16 = 1;
}

/* mode 1: attract/logo setup */
void __cdecl re_Mode_LogoInit(void)
{
    SYS_COV();
    Asset_LoadTexPack(0x12);
    Gfx_SetBackColor(0, 0, 0);
    CALL(void, __cdecl, 0x401760, (void))();
    CALL(void, __cdecl, 0x436680, (void))();
    Gfx_SetLight(0xff, 0xff, 0xff);
    CALL(void, __cdecl, 0x4366a0, (int, int))(1, 0);
    CALL(void, __cdecl, 0x4366a0, (int, int))(1, 1);
    CALL(void, __cdecl, 0x4366a0, (int, int))(1, 3);
    CALL(void, __cdecl, 0x4379c0, (uint32_t))(0x15000a);
    M8(0x4d42b0) = 0;
    M8(0x4d42c0) = 0;
    M16(0x4d42b8) = 0x54;
    M8(0x46c450) = 0;
    M16(0x4d42ba) = 0x24;
    M16(0x4d42bc) = 0x4e;
    GAME_MODE16 = 2;
    M16(0x4d42be) = 0x24;
    CALL(void, __cdecl, 0x40ece0, (int))(0x40);
    CALL(void, __cdecl, 0x418b40, (void))();
    CALL(void, __cdecl, 0x412690, (int, int))(2, 1);
}

/* mode 2: three timed logo screens (countdowns at 0x4d42b8[stage]), skippable with Start/A/C;
 * 0x4d42b0 = "skipped" flag, 0x4d42c0 = current screen */
void __cdecl re_Mode_Logo(void)
{
    SYS_COV();
    Gfx_SetBackColor(0xe0, 0xe0, 0xe0);
    float rect[4];
    const uint16_t *spr;
    rect[0] = 64.0f;
    if (M8(0x4d42c0) >= 2) {
        rect[1] = 112.0f; rect[2] = 576.0f; rect[3] = 368.0f;
        spr = (const uint16_t *)0x4888e0;
    } else {
        rect[1] = 176.0f; rect[2] = 576.0f; rect[3] = 304.0f;
        spr = (const uint16_t *)0x4888d0;
    }
    Gfx_DrawSprite(rect, spr, 0x4fffff);
    CALL(void, __cdecl, 0x412d00, (void))();
    if ((PORT_EDGE16(0) & 0xa00) || (PORT_EDGE16(1) & 0xa00)) M8(0x4d42b0) = 1;
    uint8_t screen = M8(0x4d42c0);
    uint16_t *timer = &M16(0x4d42b8 + screen * 2);
    uint16_t t = *timer;
    *timer = (uint16_t)(t - 1);
    if (t != 0) return;
    if (M8(0x52b8fc) & 8) { GAME_MODE16 = 5; return; }
    if (M8(0x4d42b0) == 1) { GAME_MODE16 = 3; return; }
    if (screen == 0) {
        CALL(void, __cdecl, 0x40ed30, (int))(0x20);
        M8(0x4d42c0)++;
    } else if (screen == 1) {
        CALL(void, __cdecl, 0x429b70, (int))(1);
        CALL(void, __cdecl, 0x40ece0, (int))(0x40);
        M8(0x4d42c0)++;
    } else if (screen == 2) {
        CALL(void, __cdecl, 0x40ed30, (int))(0x20);
        M8(0x4d42c0)++;
    } else {
        GAME_MODE16 = 5;
    }
}

/* mode 3: title/menu setup (0x4cf164 -> player profile, 0x786aa0 -> settings) */
void __cdecl re_Mode_TitleInit(void)
{
    SYS_COV();
    uint8_t *profile = (uint8_t *)M32(0x4cf164);
    Gfx_SetLight(0, 0, 0);
    SUBSTATE16 = 0;
    M8(0x44f3e8) = 0;
    M32(0x4cf1b0) = 0x384;               /* title idle timeout, ticks */
    GAME_MODE16 = 4;
    M8(0x46c450) = 0;
    profile[7] = 0;
    M8(0x52b480) = 2;
    M8(0x52b482) = 0;
    CALL(void, __cdecl, 0x418b50, (void))();
    CALL(void, __cdecl, 0x401980, (void))();
    CALL(void, __cdecl, 0x418b40, (void))();
    M16(0x45fbf8) = 0;
    M32(0x4cebc8) = 0;
    M16(0x45fbfc) = 0;
    uint32_t v = M32(0x459640);
    M16(0x45fc00) = 0;
    M32(0x4cebcc) = 0;
    M16(0x45fc04) = 0;
    if (v == 0) M8(0x52b482) = 1;
    PgStg_BuildList();
    CALL(void, __cdecl, 0x42d0b0, (void))();
    Game_FrameEndHook();
}

/* mode 4: title menu.  Sub-state handlers at 0x45fc08[substate]; times out into the logo (mode 1). */
void __cdecl re_Mode_Title(void)
{
    SYS_COV();
    M8(0x4c8940) = *(uint8_t *)(M32(0x786aa0) + 3);
    CALL(void, __cdecl, 0x410ce0, (uint32_t))(0x52b8f0);
    CALL(void, __cdecl, 0x410ce0, (uint32_t))(0x52b940);
    uint32_t fn = M32(0x45fc08 + (int16_t)SUBSTATE16 * 4);
    if (fn != 0) CALLPTR(fn)();
    if (M8(0x52b8fe) & 8) M32(0x4cf1b0) = 1;
    int32_t left = (int32_t)M32(0x4cf1b0) - 1;
    M32(0x4cf1b0) = (uint32_t)left;
    if (left > 0) return;
    if (M32(0x459640) != 0) GAME_MODE16 = 1;
}

/* mode 5: start the attract demo */
void __cdecl re_Mode_DemoInit(void)
{
    SYS_COV();
    uint8_t *settings = (uint8_t *)M32(0x786aa0);
    Gfx_SetLight(0, 0, 0);
    CALL(void, __cdecl, 0x4019d0, (void))();
    CALL(void, __cdecl, 0x418b40, (void))();
    Game_FrameEndHook();
    Game_FrameEndHook();
    CALL(void, __cdecl, 0x4107a0, (void))();
    CALL(void, __cdecl, 0x426040, (void))();
    settings = (uint8_t *)M32(0x786aa0);
    uint8_t *settings2 = (uint8_t *)M32(0x786aa0);
    M8(0x45fc10) = 1;
    M32(0x4d509c) = 0;
    M8(0x4db981) = settings[8];
    uint8_t cam = settings2[3];
    GAME_MODE16 = 6;
    SUBSTATE16 = 0;
    M8(0x4c8940) = cam;
}

/* mode 6: attract demo.  Any start/fire press sends it to sub-state 4 (exit); every 16 ticks a
 * "PUSH START" style text is drawn for ticks 2..11.
 * Naked asm on purpose: the original has a 0x10-byte frame and the sub-state handlers it calls read stale stack slots, so
 * the frame depth must match exactly (a C version with the usual frame breaks the draw stream with FREE PLAY settings).
 * C equivalent:
 *   ++g_demoTicks;  if (any start/fire edge) substate = 4;  table[substate]();
 *   phase = |tick & 15| (sign-folded);  if (phase in 2..11) { pos = {0, substate-of-course==6 ? 96 : 72, ?, 1};
 *   if (substate != 4) Text_DrawCentered(pos, 0x4c8ec8, 0x12e, 0x1d); } */
#ifdef VC2_WASM
void __cdecl re_Mode_Demo(void)
{
    float v[4] = {0, 0, 0, 0};
    uint32_t phase;
    int32_t t;
    M32(0x4dcdb4)++;
    if ((M16(0x52b8fe) & 0x800) || (M16(0x52b94e) & 0x800) || (M16(0x52b8fe) & 0x400) || (M16(0x52b94e) & 0x400)) M16(0x4cf120) = 4;
    ((void (*)(void))(uintptr_t)M32(0x48f4d0 + (uint32_t)(int32_t)(int16_t)M16(0x4cf120) * 4))();
    t = (int32_t)M32(0x4cf168);
    phase = (uint32_t)(t < 0 ? -t : t) & 0xf;
    if (t < 0) phase = (uint32_t)(-(int32_t)phase) & 0xff;
    if (phase >= 2 && phase < 12) {
        v[1] = 72.0f;
        if (*(int16_t *)(M32(0x4cf164) + 0x18) == 6) v[1] = 96.0f;
        v[3] = 1.0f;
        if ((int16_t)M16(0x4cf120) != 4)
            CALL(void, __cdecl, 0x4248b0, (void *, uint32_t, uint32_t, uint32_t))(v, 0x4c8ec8, 0x12e, 0x1d);
    }
}
#else
__attribute__((naked)) void __cdecl re_Mode_Demo(void)
{
    __asm__ volatile(
        "subl $0x10, %esp\n\t"
        "incl 0x4dcdb4\n\t"
        "movl $0x800, %eax\n\t"
        "testw %ax, 0x52b8fe\n\t"
        "jne 2f\n\t"
        "testw %ax, 0x52b94e\n\t"
        "jne 2f\n\t"
        "movl $0x400, %eax\n\t"
        "testw %ax, 0x52b8fe\n\t"
        "jne 2f\n\t"
        "testw %ax, 0x52b94e\n\t"
        "je 3f\n"
        "2:\n\t"
        "movw $4, 0x4cf120\n"
        "3:\n\t"
        "movswl 0x4cf120, %eax\n\t"
        "call *0x48f4d0(,%eax,4)\n\t"
        "movl 0x4cf168, %eax\n\t"
        "cltd\n\t"
        "xorl %edx, %eax\n\t"
        "subl %edx, %eax\n\t"
        "andl $0xf, %eax\n\t"
        "xorl %edx, %eax\n\t"
        "subl %edx, %eax\n\t"
        "cmpb $0xc, %al\n\t"
        "jae 5f\n\t"
        "cmpb $1, %al\n\t"
        "jbe 5f\n\t"
        "movl $0, (%esp)\n\t"
        "movl $0x42900000, 4(%esp)\n\t"
        "movl 0x4cf164, %eax\n\t"
        "cmpw $6, 0x18(%eax)\n\t"
        "jne 4f\n\t"
        "movl $0x42c00000, 4(%esp)\n"
        "4:\n\t"
        "movl $0x3f800000, 12(%esp)\n\t"
        "cmpw $4, 0x4cf120\n\t"
        "je 5f\n\t"
        "leal (%esp), %eax\n\t"
        "pushl $0x1d\n\t"
        "pushl $0x12e\n\t"
        "pushl $0x4c8ec8\n\t"
        "pushl %eax\n\t"
        "movl $0x4248b0, %eax\n\t"
        "call *%eax\n\t"
        "addl $0x10, %esp\n"
        "5:\n\t"
        "addl $0x10, %esp\n\t"
        "ret");
}
#endif

/* mode 7: arcade game.  The sub-state selects a handler from 0x47ff70 (jumped to, like the original); a null entry
 * leaves the mode.  Naked for the same reason as Game_ModeDispatch.
 * C equivalent:  fn = Table[substate & 0x1f]; if (fn) fn(); else { g_gameMode = 0; substate = 0; } */
#ifdef VC2_WASM
void __cdecl re_Mode_Arcade(void)
{
    uint32_t fn = M32(0x47ff70 + (uint32_t)(M16(0x4cf120) & 0x1f) * 4);
    if (fn) ((void (*)(void))(uintptr_t)fn)();
    else { M16(0x4cf1b4) = 0; M16(0x4cf120) = 0; }
}
#else
__attribute__((naked)) void __cdecl re_Mode_Arcade(void)
{
    __asm__ volatile(
        "movzwl 0x4cf120, %eax\n\t"
        "xorl %ecx, %ecx\n\t"
        "andl $0x1f, %eax\n\t"
        "movl 0x47ff70(,%eax,4), %eax\n\t"
        "testl %eax, %eax\n\t"
        "jne 1f\n\t"
        "movw %cx, 0x4cf1b4\n\t"
        "movw %cx, 0x4cf120\n\t"
        "ret\n"
        "1:\n\t"
        "jmp *%eax");
}
#endif

/* mode 8: set up the menu block at the start of event RAM (0x4dbda0) from the settings at 0x4cf944..0x4cfa0d */
void __cdecl re_Mode_MenuInit(void)
{
    SYS_COV();
    CALL(void, __cdecl, 0x418b50, (void))();
    Asset_LoadTexPack(5);
    Asset_LoadModelPack(5);
    M32(0x4cfb80) = 0x4dbda0;
    memcpy((void *)0x4dbda0, (void *)0x4cf948, 14);
    uint8_t *base = (uint8_t *)M32(0x4cfb80);
    memcpy(base + 0xe, (void *)0x4cf956, 14);
    M32((uintptr_t)M32(0x4cfb80) + 0x1c) = M32(0x4cf944);
    memcpy((uint8_t *)M32(0x4cfb80) + 0x20, (void *)0x4cfa04, 10);
    base = (uint8_t *)M32(0x4cfb80);
    M32(0x4cfb70) = (uint32_t)(uintptr_t)base;
    M32(0x4cfb74) = (uint32_t)(uintptr_t)(base + 0xe);
    M32(0x4cfb7c) = (uint32_t)(uintptr_t)(base + 0x1c);
    uint8_t *flag = base + 0x20;
    M32(0x4cfb68) = (uint32_t)(uintptr_t)flag;
    uint8_t v = *flag;
    GAME_MODE16 = 9;
    M8(0x4cfb8e) = (v != 0);
    SUBSTATE16 = 0;
    M16(0x4cfb8c) = 0;
    M8(0x4cfb78) = 0;
    CALL(void, __cdecl, 0x437b00, (int, int))(1, 2);
    CALL(void, __cdecl, 0x437b00, (int, int))(3, 3);
    CALL(void, __cdecl, 0x40eab0, (int))(5);
    CALL(void, __cdecl, 0x4125f0, (int, int))(3, 3);
    CALL(void, __cdecl, 0x43afe0, (void))();
    *(uint8_t *)(M32(0x4cf164) + 7) = 1;
    CALL(void, __cdecl, 0x403650, (void))();
    CALL(void, __cdecl, 0x418b40, (void))();
}

/* mode 9: menu pages (table 0x4b6420[substate]); while M8(0x4cfb78) counts down only the page runs.
 * On the CD-audio pages 4..6 it also tracks the CD mode and resets two cached bytes. */
void __cdecl re_Mode_Menu(void)
{
    SYS_COV();
    int8_t cnt = (int8_t)M8(0x4cfb78);
    if (cnt > 0) {
        M8(0x4cfb78) = (uint8_t)(cnt - 1);
        Game_FrameEndHook();
        CALLPTR(M32(0x4b6420 + (int16_t)SUBSTATE16 * 4))();
        return;
    }
    int16_t sub = (int16_t)SUBSTATE16;
    if (sub >= 4 && sub <= 6) {
        uint32_t mode = CALL(uint32_t, __cdecl, 0x412bb0, (void))();
        sub = (int16_t)SUBSTATE16;
        M32(0x4cf928) = mode;
        if (mode != 3 && mode != 4) {
            M16(0x4cfb90) = 0;
            M8(0x4cf934) = 0xff;
            M8(0x4cfb79) = 0xff;
        }
    }
    CALLPTR(M32(0x4b6420 + sub * 4))();
}

void __cdecl re_Mode_Nothing(void)
{
    SYS_COV();
}

/* mode 11: load the proving-ground stage assets */
void __cdecl re_Mode_StageLoad(void)
{
    SYS_COV();
    Gfx_SetBackColor(0x30, 0x30, 0x30);
    Gfx_SetLight(0, 0, 0);
    CALL(void, __cdecl, 0x429b20, (void))();
    Asset_LoadMot(3);
    Asset_LoadModelPack(0x12);
    Tex_LoadPack(0x14);
    CALL(void, __cdecl, 0x40a990, (void))();
    SUBSTATE16 = 0;
    M32(0x4d4574) = 0;
    M32(0x4d459c) = 0;
    M8(0x4dcdb9) = 0;
    GAME_MODE16 = 0xc;
}

/* mode 12: stage play, table 0x489cc8[substate] (naked tail jump, see Game_ModeDispatch) */
#ifdef VC2_WASM
void __cdecl re_Mode_StagePlay(void)
{
    ((void (*)(void))(uintptr_t)M32(0x489cc8 + (uint32_t)(int32_t)(int16_t)M16(0x4cf120) * 4))();
}
#else
__attribute__((naked)) void __cdecl re_Mode_StagePlay(void)
{
    __asm__ volatile(
        "movswl 0x4cf120, %eax\n\t"
        "jmp *0x489cc8(,%eax,4)");
}
#endif

/* ---------------------------------------------------------------------------------------------
 * Sub-state handlers of the title (mode 4: table 0x45fc08) and the attract demo (mode 6: table 0x48f4d0)
 * ------------------------------------------------------------------------------------------- */
#define MC0(addr) CALL(void, __cdecl, addr, (void))()
#define MC1(addr, a) CALL(void, __cdecl, addr, (uint32_t))((uint32_t)(a))
#define MC2(addr, a, b) CALL(void, __cdecl, addr, (uint32_t, uint32_t))((uint32_t)(a), (uint32_t)(b))

/* title sub-state 0: "PUSH START" screen; Start/fire advances to sub-state 1 and joins the pressing player */
void __cdecl re_Title_State0(void)
{
    SYS_COV();
    MC0(0x412d70);
    MC0(0x40ee70);
    if ((int32_t)M32(0x4cf1b0) > 0x37f) return;
    if ((PORT_EDGE16(0) & 0x800) || (PORT_EDGE16(1) & 0x800) || (PORT_EDGE16(0) & 0x400) || (PORT_EDGE16(1) & 0x400)) {
        CALL(void, __cdecl, 0x429900, (uint32_t, uint32_t, uint32_t))(0xa, 0x17, 0);
        MC0(0x429ac0);
        SUBSTATE16++;
        Gfx_SetLight(-0x30, -0x30, -0x30);
        M32(0x4cf1b0) = 0x384;
        MC1(0x431ee0, 0xa01129ff);
        if ((M8(0x52b8ff) & 0xc) && M8(0x4cf1c1) == 1) M8(0x4cf1c1) = 2;
        if ((M8(0x52b94f) & 0xc) && M8(0x4cf205) == 1) M8(0x4cf205) = 2;
    }
}

/* title sub-state 1: second player join / mode choice; back to sub-state 0 when the choice is cancelled (0xff) */
void __cdecl re_Title_State1(void)
{
    SYS_COV();
    MC0(0x410fa0);
    if (M32(0x459640) != 0) {
        MC1(0x4111d0, 0x52b488);
        MC1(0x4111d0, 0x52b48c);
    }
    if (M8(0x52b48b) != 0xff && M8(0x52b48f) != 0xff) {
        MC1(0x411250, 0x52b488);
        MC1(0x411250, 0x52b48c);
        return;
    }
    SUBSTATE16--;
    MC2(0x4366a0, 1, 0);
    MC0(0x418b30);
    MC0(0x401930);
    Gfx_SetLight(0, 0, 0);
}

/* demo sub-state 0: start the demo run (course 5 profile, player 1 playing) */
void __cdecl re_Demo_State0(void)
{
    SYS_COV();
    uint8_t *profile;
    MC2(0x412690, 0xb, 0xf);
    Input_ResetPorts();
    MC0(0x4252e0);
    MC0(0x425450);
    profile = (uint8_t *)M32(0x4cf164);
    *(uint16_t *)(profile + 0x18) = 5;
    M8(0x4cf1c1) = 2;
    MC0(0x425350);
    MC0(0x4254b0);
    MC0(0x429220);
    MC0(0x42dab0);
    MC0(0x40a990);
    MC0(0x440a20);
    MC0(0x424750);
    M8(0x4cf1c2) = 5;
    M16(0x52b450) = 0;
    M8(0x4cf206) = 0;
    profile = (uint8_t *)M32(0x4cf164);
    M8(0x52b453) = 0;
    M8(0x52b452) = 0;
    M8(0x52b448) = 0;
    M8(0x52b454) = 0;
    profile[0xc] = 1;
    profile = (uint8_t *)M32(0x4cf164);
    profile[0xe] = 0;
    M32(0x52b920) = 0x41100000;
    uint8_t id1 = M8(0x52b8f1), id2 = M8(0x52b941);
    if (id1 == 0x25 || id2 == 0x25 || (id1 == 0xff && id2 == 0xff)) M8(0x52b449) = 1;
    else M8(0x52b449) = 0;
    M32(0x52b440) = 0xc3140000;
    M32(0x52b444) = 0x426c0000;
    M32(0x52b44c) = 0x3f800000;
}

/* demo sub-state 1: one tick of the demo (the gameplay skeleton without input/HUD parts).
 * Naked asm: the original has no frame, and its callees read stale stack, so no compiler frame may be added.
 * C equivalent: see the call list below (0x416dc0, 0x417150, then either 0x416e10 or the per-tick skeleton, then
 * 0x4171d0, 0x4172b0, 0x446600). */
#define NK_CALL(a) "movl $" #a ", %eax\n\tcall *%eax\n\t"
#ifdef VC2_WASM
void __cdecl re_Demo_State1(void)
{
#define DC(a) CALL(void, __cdecl, a, (void))()
    DC(0x416dc0); DC(0x417150);
    if (M8(0x52b453) == 1) DC(0x416e10);
    else {
        M32(0x4cf1b0)++;
        DC(0x4296d0); DC(0x416e80);
        CALL(void, __cdecl, 0x40f770, (uint32_t))(0x52b8f0);
        DC(0x440cd0); DC(0x41ad60); DC(0x4178c0); DC(0x4146b0); DC(0x414b10); DC(0x41bfe0); DC(0x440d50); DC(0x416920);
        DC(0x425b10); DC(0x41c010); DC(0x440df0); DC(0x431920); DC(0x42db10); DC(0x40d300); DC(0x401f10);
    }
    DC(0x4171d0); DC(0x4172b0); DC(0x446600);
#undef DC
}
#else
__attribute__((naked)) void __cdecl re_Demo_State1(void)
{
    __asm__ volatile(
        NK_CALL(0x416dc0)
        NK_CALL(0x417150)
        "cmpb $1, 0x52b453\n\t"
        "jne 1f\n\t"
        NK_CALL(0x416e10)
        "jmp 2f\n"
        "1:\n\t"
        "incl 0x4cf1b0\n\t"
        NK_CALL(0x4296d0)                   /* Camera_Update */
        NK_CALL(0x416e80)
        "pushl $0x52b8f0\n\t"
        NK_CALL(0x40f770)
        "addl $4, %esp\n\t"
        NK_CALL(0x440cd0)
        NK_CALL(0x41ad60)
        NK_CALL(0x4178c0)
        NK_CALL(0x4146b0)
        NK_CALL(0x414b10)                   /* Enemy_UpdateAll */
        NK_CALL(0x41bfe0)                   /* Task_RunPhase10 */
        NK_CALL(0x440d50)
        NK_CALL(0x416920)
        NK_CALL(0x425b10)
        NK_CALL(0x41c010)                   /* Task_RunPhase20 */
        NK_CALL(0x440df0)
        NK_CALL(0x431920)
        NK_CALL(0x42db10)
        NK_CALL(0x40d300)
        NK_CALL(0x401f10)                   /* Stage_TimedEvents */
        "2:\n\t"
        NK_CALL(0x4171d0)
        NK_CALL(0x4172b0)
        NK_CALL(0x446600)
        "ret");
}
#endif

/* demo sub-state 2: next demo stage (3 of them, 0x536012 cycles 0..2) */
void __cdecl re_Demo_State2(void)
{
    SYS_COV();
    MC2(0x412690, 3, 1);
    MC2(0x4366a0, 2, 1);
    MC0(0x4252e0);
    MC0(0x425450);
    M16(0x4db8d8) = 0x54;
    *(uint16_t *)(M32(0x4cf164) + 0x18) = 6;
    MC0(0x424750);
    int8_t n = (int8_t)(M8(0x536012) + 1);
    M8(0x470fd0) = 0;
    M8(0x536012) = (uint8_t)n;
    if (n >= 3) M8(0x536012) = 0;
}

/* demo sub-state 3 */
void __cdecl re_Demo_State3(void)
{
    SYS_COV();
    MC0(0x4247b0);
    MC1(0x43adc0, 0x659340);
    M8(0x470fd0)++;
    uint16_t w = *(uint16_t *)(M32(0x4cf164) + 0x1c);
    if (w == 0 || w == 8) MC0(0x446620);
}

/* demo sub-state 4: leave the demo, back to the title (mode 3) */
void __cdecl re_Demo_State4(void)
{
    SYS_COV();
    MC0(0x418b50);
    M8(0x4cf1c1) = 1;
    MC0(0x412710);
    MC1(0x431ee0, 0xa00001ff);
    Gfx_SetBackColor(0, 0, 0);
    MC0(0x429b20);
    GAME_MODE16 = 3;
}
