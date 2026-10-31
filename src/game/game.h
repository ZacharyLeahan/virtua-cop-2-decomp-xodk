/* Common include for replacement game code: typed access to the original EXE's functions and
 * globals (generated), plus the structs we have recovered so far. */
#ifndef VC2_GAME_H
#define VC2_GAME_H
#include <stdint.h>
#include "../generated/symbols.h"

/* Task list node (g_taskList 0x4dcda8). Only the fields the runners touch are known. */
typedef struct Task {
    uint8_t state;                       /* low nibble: 1 = active, 2 = dead (freed by Task_RunPhase20);
                                            bit 0x10 / 0x20: run in phase 10 / 20 */
    uint8_t _unk01[7];
    void (__cdecl *fn)(struct Task *);   /* +0x08 per-tick callback */
    struct Task *next;                   /* +0x0c */
} Task;

#endif
