/* Code and IAT patching primitives. */
#include "vc2re.h"
#include <string.h>

/* Overwrite the first 5 bytes at 'from' with JMP rel32 to 'to'. The original bytes go to saved[]. */
int re_write_jmp(uint32_t from, const void *to, uint8_t saved[5])
{
    uint8_t *p = (uint8_t *)(uintptr_t)from;
    DWORD old;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    if (saved) memcpy(saved, p, 5);
    int32_t rel = (int32_t)((uintptr_t)to - (from + 5));
    p[0] = 0xE9;
    memcpy(p + 1, &rel, 4);
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}

/* Replace the pointer in an IAT slot of PPJ2DD.EXE; returns the previous target. */
void *re_patch_iat(uint32_t iat_slot, void *replacement)
{
    void **slot = (void **)(uintptr_t)iat_slot;
    DWORD old;
    void *prev = *slot;
    VirtualProtect(slot, 4, PAGE_READWRITE, &old);
    *slot = replacement;
    VirtualProtect(slot, 4, old, &old);
    return prev;
}
