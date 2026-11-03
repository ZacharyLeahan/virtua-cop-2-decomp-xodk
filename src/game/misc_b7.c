/* Lane MISC batch misc-b7 (coverage-driven): the HGL render-parameter setter block at 0x4377a0-0x437bb0 (each
 * setter stores its arguments straight into the 0x4d0158-0x4d0248 parameter area; word args are stored as 16-bit),
 * the enemy-ready flag nibble fold at 0x437bf0 and the 0x4371f0 enemy hit-reaction picker (random 0-5 / 6-7
 * state transition table).  See docs/harness.md section 2. */
#include "sys.h"
#include "act.h"

#define W(a) M16(a)
#define D(a) M32(a)

/* 0x4377a0: W[4d01c8] = a; W[4d01cc] = b. */
void __cdecl re_Gfx_Set4377a0(uint16_t a, uint16_t b) { SYS_COV(); W(0x4d01c8) = a; W(0x4d01cc) = b; }
/* 0x4377c0 */
void __cdecl re_Gfx_Set4377c0(uint16_t a, uint16_t b) { SYS_COV(); W(0x4d0212) = a; W(0x4d0186) = b; }
/* 0x4377e0 */
void __cdecl re_Gfx_Set4377e0(uint16_t a, uint16_t b) { SYS_COV(); W(0x4d01ca) = a; W(0x4d0214) = b; }
/* 0x437800 */
void __cdecl re_Gfx_Set437800(uint16_t a, uint16_t b) { SYS_COV(); W(0x4d021c) = a; W(0x4d019e) = b; }

/* 0x437960..0x437990: single word stores. */
void __cdecl re_Gfx_Set437960(uint16_t a) { SYS_COV(); W(0x4d01a2) = a; }
void __cdecl re_Gfx_Set437970(uint16_t a) { SYS_COV(); W(0x4d0208) = a; }
void __cdecl re_Gfx_Set437980(uint16_t a) { SYS_COV(); W(0x4d01dc) = a; }
void __cdecl re_Gfx_Set437990(uint16_t a) { SYS_COV(); W(0x4d0210) = a; }

/* 0x4379a0: OR mask into the flag dword 0x4d0198; returns 1. */
int __cdecl re_Gfx_SetFlags4379a0(uint32_t mask)
{
    uint32_t v;
    SYS_COV();
    v = D(0x4d0198) | mask;
    D(0x4d0198) = v;
    return 1;
}

/* 0x4379f0 .. 0x437a50, 0x437ac0, 0x437ae0: two-dword stores. */
void __cdecl re_Gfx_Set4379f0(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d0244) = a; D(0x4d0248) = b; }
void __cdecl re_Gfx_Set437a10(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d0190) = a; D(0x4d0194) = b; }
void __cdecl re_Gfx_Set437a30(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d0234) = a; D(0x4d0238) = b; }
void __cdecl re_Gfx_Set437a50(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d01d8) = a; D(0x4d01d4) = b; }
void __cdecl re_Gfx_Set437ac0(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d0158) = a; D(0x4d0240) = b; }
void __cdecl re_Gfx_Set437ae0(uint32_t a, uint32_t b) { SYS_COV(); D(0x4d018c) = a; D(0x4d020c) = b; }

/* 0x437b2c: body of case 3 of the switch at 0x437b00 (entered by the jump table with the caller's frame, so the
 * word is the 2nd argument); W[4d015c] = b. */
void __cdecl re_Gfx_Set437b2c(uint32_t sel, uint16_t b) { SYS_COV(); (void)sel; W(0x4d015c) = b; }

void __cdecl re_Gfx_Set437ba0(uint16_t a) { SYS_COV(); W(0x4d01f0) = a; }
void __cdecl re_Gfx_Set437bb0(uint16_t a) { SYS_COV(); W(0x4d019c) = a; }

/* 0x437bf0 Enemy_FoldFlag4e7(task): if byte +0x4e7 has either of bits 2-3 set, OR in itself >> 2 (arithmetic). */
void __cdecl re_Enemy_FoldFlag4e7(uint8_t *task)
{
    uint8_t c;
    SYS_COV();
    c = task[0x4e7];
    if (c & 0xc)
        task[0x4e7] = (uint8_t)(((int8_t)c >> 2) | c);
}

/* 0x4371f0 Enemy_PickReaction(task): choose the next reaction index 0-7 (previous one in byte 0x4cf900, copied to
 * 0x4cf8f0), never the same as the previous; pick a descriptor (ptr -> task+0x4bc, 3 dwords from the 12-byte table
 * 0x4afd20 -> task+0x504..0x50c) and start it with 0x43ebe0(task, len); clear 0x4d024c, task[0xb] = 1.
 * The original reads one uninitialised stack slot into edi, but never uses it on any reachable path. */
void __cdecl re_Enemy_PickReaction(uint8_t *task)
{
    int8_t prev;
    int32_t idx, d;
    uint32_t desc = 0, len;
    SYS_COV();
    prev = (int8_t)M8(0x4cf900);
    M8(0x4cf8f0) = (uint8_t)prev;
    len = 0;
    if (prev >= 6) {
        len = 0x2a;
        task[0xb] = 0;
        desc = 0x4b97d8;
        idx = (int32_t)Rng_Next16() % 6;
    } else {
        if ((int8_t)task[0x4cd] <= 0x16)
            idx = (int32_t)Rng_Next16() % 6;
        else
            idx = (g_tickCounter & 1) ? 6 : 7;
    }
    prev = (int8_t)M8(0x4cf8f0);
    if (prev == idx) {
        idx++;
        if (idx >= 7) idx = 0;
    }
    M8(0x4cf900) = (uint8_t)idx;
    if ((int8_t)idx < 6) {
        d = (int8_t)idx - prev;
        if (d == 3)       { desc = 0x4b96b8; len = 0x2a; }
        else if (d == -3) { desc = 0x4b96d8; len = 0x2a; }
        else if (d < 0)   { desc = 0x4b96f8; len = 0x23; }
        else if (d > 0)   { desc = 0x4b9740; len = 0x23; }
    } else {
        len = 0x1e;
        desc = 0x4b9788;
        task[0xb] = 1;
    }
    D((uintptr_t)task + 0x4bc) = desc;
    D((uintptr_t)task + 0x504) = D(0x4afd20 + idx * 12);
    D((uintptr_t)task + 0x508) = D(0x4afd24 + idx * 12);
    D((uintptr_t)task + 0x50c) = D(0x4afd28 + idx * 12);
    CALL(void, __cdecl, 0x43ebe0, (void *, uint32_t))(task, len);
    M8(0x4d024c) = 0;
    task[0xb] = 1;
}
