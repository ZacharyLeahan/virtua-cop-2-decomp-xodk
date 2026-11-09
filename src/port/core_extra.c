/* VC2_PORT: exe code entry points that are not whole functions in the decomp (jump-table / chunk entries reached through function-pointer
 * tables in .data, so the hook build runs the original bytes). The port plants `jmp` stubs for these at startup (core.c). Owner: port-replay. */
#include "port.h"
#include "../game/game.h"

#define V0(va) CALL(void, __cdecl, va, (void))()

/* 0x427260: tail of Pg_EnterModeB (its mode-0x13 per-tick chain). Same body as the inline copy in re_Pg_EnterModeB (misc_b44.c). */
static void __cdecl port_Pg_ModeTickB(void)
{
    int32_t t;
    V0(0x40c7d0); V0(0x429810); V0(0x440cd0); V0(0x41ad60); V0(0x41af70); V0(0x440df0);
    V0(0x401f10); V0(0x431920); V0(0x401000); V0(0x40d300); V0(0x41e410);
    t = MEM(int32_t, 0x4d45e0);
    MEM(int32_t, 0x4d45e0) = t - 1;
    if (t <= 0) {
        V0(0x410770);
        MEM(uint8_t, 0x4cf90f) = 0;
        MEM(uint16_t, 0x4cf120) = 6;
    }
    V0(0x418ad0);
}

/* 0x4095b0: tail of Pg_Mode_Countdown (misc_b43.c re_Pg_Mode_Countdown after the entry stores): the mode-0x11 per-tick chain. */
static void __cdecl port_Pg_CountdownTick(void)
{
    MEM(int32_t, 0x4dcdb4)++;
    V0(0x40c7d0);
    if (MEM(int32_t, 0x4d4648) == 0 || (MEM(uint32_t, 0x4dcdb4) & 1) != 0) {
        uint32_t p = MEM(uint32_t, 0x4d4610);
        MEM(uint16_t, 0x4db8b2) = MEM(uint16_t, p);
        MEM(uint32_t, 0x4d4610) = p + 2;
        MEM(int32_t, 0x4d4640) = MEM(int32_t, 0x4d4640) - 1;
    }
    V0(0x42c190); V0(0x4013b0); V0(0x41e410);
    if (MEM(int32_t, 0x4d4640) <= 0) {
        MEM(uint16_t, 0x4db8b2) = 0xc0b7;
        V0(0x410770);
        MEM(uint8_t, 0x4cf90f) = 0;
        MEM(uint16_t, 0x4cf120) = (MEM(uint32_t, 0x4d4648) != 0) ? 0x14 : 0x12;
    }
    V0(0x418ad0);
}

/* 0x42aad0: Pg result page tick (a whole small function; misc_b44.c tail-calls it from re_Pg_ResultInit). */
static void __cdecl port_Pg_ResultTick(void)
{
    if (MEM(int32_t, 0x4d48b4) != 0) {
        uint32_t fn = MEM(uint32_t, 0x4899a8 + MEM(int32_t, 0x4d48b8) * 4);
        uint32_t a = CALL(uint32_t, __cdecl, 0x43a780, (uint32_t))(0x52b8f0);
        uint32_t b = CALL(uint32_t, __cdecl, 0x41e230, (uint32_t))(a);
        ((void (__cdecl *)(uint32_t))(uintptr_t)fn)(b);
    } else {
        V0(0x42acf0);
        MEM(uint32_t, 0x4d48b4) = CALL(uint32_t, __cdecl, 0x41e6f0, (void))();
    }
}

/* 0x42c000: second half of Pk_StageEndCheck (0x42bfd0): sync, charge a life to whoever lost, then the common end checks. */
extern void __cdecl re_Pk_CheckEnd(void);
static void __cdecl port_Pk_StageEndTail(void)
{
    V0(0x41e410);
    if (MEM(uint32_t, 0x4dd148) & 0x400000) {
        MEM(int32_t, 0x4d458c)--; MEM(int32_t, 0x4d45a0)++;
        MEM(uint8_t, 0x4dcdae) = 0;
        MEM(uint16_t, 0x4cf120) = 0xb;
    }
    if (MEM(uint32_t, 0x4dd14c) & 0x400000) {
        MEM(int32_t, 0x4d4564)--; MEM(int32_t, 0x4d4578)++;
        MEM(uint16_t, 0x4cf120) = 0x10;
    }
    if ((MEM(uint32_t, 0x4dd148) & 0x300000) == 0x300000) { MEM(int32_t, 0x4d4564)--; MEM(int32_t, 0x4d4578)++; }
    if ((MEM(uint32_t, 0x4dd14c) & 0x300000) == 0x300000) { MEM(int32_t, 0x4d458c)--; MEM(int32_t, 0x4d45a0)++; }
    if (MEM(int32_t, 0x4d4564) <= 0 || MEM(int32_t, 0x4d458c) <= 0) { MEM(uint32_t, 0x4d4648) = 1; MEM(uint32_t, 0x4d4550) = 1; }
    re_Pk_CheckEnd();
}

/* 0x436530: tick half of Pk_ContinueScreen (split out of re_Pk_ContinueScreen under VC2_PORT in misc_b46.c). */
extern void __cdecl re_Pk_ContinueTick(void);

/* 0x448808: the exe's CRT __ftol (naked asm in src/game calls it through a pointer to the original address): truncating fistp, edx:eax result. */
#ifdef VC2_WASM
/* wasm: the naked asm that called this is replaced by C; keep the table slot callable (value passed as a double, 64-bit truncation). */
int64_t port_crt_ftol(double x) { return (int64_t)x; }
#else
extern char port_crt_ftol[];
__asm__(".text\n.globl port_crt_ftol\nport_crt_ftol:\n\tpush %ebp\n\tmov %esp,%ebp\n\tadd $-12,%esp\n\tfnstcw -2(%ebp)\n\tfwait\n\tmov -2(%ebp),%ax\n\tor $0xc,%ah\n\tmov %ax,-4(%ebp)\n"
        "\tfldcw -4(%ebp)\n\tfistpll -12(%ebp)\n\tfldcw -2(%ebp)\n\tmov -12(%ebp),%eax\n\tmov -8(%ebp),%edx\n\tleave\n\tret\n");
#endif

/* 0x411900: task init (table entry at 0x461670, missing from the function list): copy the template 0x452858 into the object's +0x730 block,
 * then switch the object's state function to 0x411960. cdecl(o). */
static void __cdecl port_Task_Init411900(uint8_t *o)
{
    CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, o + 0x730, 0x452858);
    MEM(uint32_t, (uintptr_t)o + 0x38) = 0x411960;
}
/* 0x4318d0: a bare `ret` reached through a function-pointer table */
static void __cdecl port_Nop4318d0(void) {}

const struct { uint32_t va; void *fn; } port_extra_fns[] = {
    { 0x411900, (void *)port_Task_Init411900 },
    { 0x4318d0, (void *)port_Nop4318d0 },
    { 0x427260, (void *)port_Pg_ModeTickB },
    { 0x448808, (void *)port_crt_ftol },
    { 0x4095b0, (void *)port_Pg_CountdownTick },
    { 0x42aad0, (void *)port_Pg_ResultTick },
    { 0x42c000, (void *)port_Pk_StageEndTail },
    { 0x436530, (void *)re_Pk_ContinueTick },
    { 0, 0 }
};

/* exe code bytes that C reaches through a pushed return address (naked asm: `push $ret; jmp fn`), copied verbatim from the exe's .text */
const struct { uint32_t va; uint32_t n; uint8_t b[8]; } port_extra_code[] = {
    { 0x438f1a, 4, { 0x83, 0xc4, 0x04, 0xc3 } },   /* add esp,4 / ret : tail of StageObj_State438f10 (misc_b18.c) */
    { 0, 0, { 0 } }
};
