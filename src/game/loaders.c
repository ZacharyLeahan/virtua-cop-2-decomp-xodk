/* Asset relocation helpers (called by the loaders in 0x41a400-0x41a900). */
#include "game.h"

/* P_xxx.BIN model pack: a zero-terminated array of 16-byte entries whose first three dwords are
 * offsets from the start of the pack; turn them into pointers in place. */
void __cdecl re_Model_RelocatePack(int32_t *pack)
{
    int32_t base = (int32_t)(uintptr_t)pack;
    for (int32_t *e = pack; e[0] != 0; e += 4) {
        e[0] += base;
        e[1] += base;
        e[2] += base;
    }
}

/* SCENExx.BIN, loaded at g_sceneBuf (0x556020). It starts with 6 offsets to event lists. Each event
 * list is a sequence of {offset, x} pairs terminated by {0, -1} ({0, other} is an empty slot).
 * Each offset points at an array of 20-byte records whose first dword is an offset into the scene
 * data (g_sceneDataBase, 0x6069f0) and which ends with a negative value (replaced by 0). */
void __cdecl re_Scene_Relocate(void)
{
    uint8_t *const base = (uint8_t *)VA_g_sceneBuf;
    for (int32_t *grp = (int32_t *)base; grp < (int32_t *)(base + 0x18); grp++) {
        for (int32_t *ev = (int32_t *)(base + *grp);; ev += 2) {
            if (ev[0] == 0) {
                if (ev[1] == -1) break;
                continue;
            }
            int32_t *r = (int32_t *)(base + ev[0]);
            for (; *r >= 0; r += 5) *r += (int32_t)VA_g_sceneDataBase;
            *r = 0;
            ev[0] += (int32_t)(uintptr_t)base;
        }
    }
}

/* Select the active motion pointer table (0x274 entries) from one of the per-mode tables;
 * index 6 means "keep the current one". */
void __cdecl re_Mot_SelectTable(uint8_t index)
{
    if (index == 6) return;
    const uint32_t *src = g_motTables[index];
    for (int i = 0; i < 0x274; i++) g_motTable[i] = src[i];
}
