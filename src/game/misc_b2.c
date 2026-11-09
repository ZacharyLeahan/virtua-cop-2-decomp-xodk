/* Lane MISC batch misc-b2 (coverage-driven): generic memory/lerp helpers, the camera scroll
 * setup, the shot/effect ("shot") record helpers and the stage-object post-spawn helpers.
 * Address range 0x418ad0-0x41b640.  See docs/decomp-act.md section 1 (stage objects) and
 * docs/harness.md section 2.  The Shot record is the 0xac-byte effect/bullet block allocated by
 * 0x419e70/Event_Alloc: +0x0c pos, +0x18 vel, +0x24 acc, +0x30 rot (int16 x3), +0x36 rot vel,
 * +0x3c scale (1.0), +0x7c owner, +0x88 floor y. */
#include "sys.h"
#include "act.h"

/* x87: the original stores a float to memory and reloads it (rounded) before using it again; GCC would
 * otherwise keep forwarding the unrounded extended value.  VF() forces the rounded reload. */
#define VF(x) (*(volatile float *)&(x))

/* ---------------------------------------------------------------------------------------------------
 * 0x418ad0 Game_FrameEndHook: run the registered frame-end callback (0x470e6c, installed by 0x418ac0
 * from Game_Init), then reset both HGL w-word priority layer bases to 0xc0000. */
void __cdecl re_Game_FrameEndHook(void)
{
    SYS_COV();
    void (__cdecl *hook)(void) = (void (__cdecl *)(void))MEM(uint32_t, 0x470e6c);
    if (hook != NULL)
        hook();
    MEM(uint32_t, 0x4cf830) = 0xc0000u;
    g_priorityBase = 0xc0000;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x418af0 / 0x418b10: forward byte copies (compiler-generated memcpy variants).  arg1 = source,
 * arg2 = destination, arg3 = byte count.  A count of 0 copies nothing. */
void __cdecl re_Mem_CopyStruct(uint8_t *src, uint8_t *dst, int n)
{
    SYS_COV();
    if (n != 0) {
        do {
            *dst++ = *src++;
        } while (--n != 0);
    }
}

void __cdecl re_Mem_CopyBlock(uint8_t *src, uint8_t *dst, int n)
{
    SYS_COV();
    if (n != 0) {
        do {
            *dst++ = *src++;
        } while (--n != 0);
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x418b60 Camera_ScrollBegin: start a pan of the view origin (0x4db8b8/bc/c0) and the screen centre
 * (0x4db8b2/b4) to the 5-float target p over `ticks` frames, storing the per-frame deltas that
 * Camera_ScrollStep (0x418c30) adds.  p[3]/p[4] are the target screen-centre x/y.  All divisions run
 * in x87 extended precision and are stored rounded to float, exactly as the original does. */
void __cdecl re_Camera_ScrollBegin(float *p, uint32_t ticks)
{
    SYS_COV();
    long double f = (long double)(int64_t)(uint32_t)ticks;
    MEM(float, 0x4db904) = p[0];
    MEM(float, 0x4db908) = p[1];
    MEM(float, 0x4db90c) = p[2];
    MEM(float, 0x4db91c) = (float)f;
    MEM(float, 0x4db910) = (float)(((long double)p[0] - (long double)MEM(float, 0x4db8b8)) / f);
    MEM(float, 0x4db914) = (float)(((long double)p[1] - (long double)MEM(float, 0x4db8bc)) / f);
    MEM(float, 0x4db918) = (float)(((long double)p[2] - (long double)MEM(float, 0x4db8c0)) / f);
    MEM(float, 0x4db92c) = (float)(int16_t)MEM(uint16_t, 0x4db8b2);
    MEM(float, 0x4db920) =
        (float)(((long double)p[3] - (long double)(int16_t)MEM(uint16_t, 0x4db8b2)) / f);
    MEM(float, 0x4db930) = (float)(int16_t)MEM(uint16_t, 0x4db8b4);
    MEM(float, 0x4db924) =
        (float)(((long double)p[4] - (long double)(int16_t)MEM(uint16_t, 0x4db8b4)) / f);
}

/* ---------------------------------------------------------------------------------------------------
 * 0x419a70: allocate a type-5 event whose per-tick callback is 0x419b20 (the shot/hit sphere scan
 * over the task list).  Called once from Game_ModeDispatch's setup. */
void __cdecl re_Scene_AllocHitEvent(void)
{
    SYS_COV();
    uint8_t *e = Event_Alloc(0);
    if (e != NULL) {
        *(void **)(e + 8) = (void *)(uintptr_t)0x419b20u;
        *(uint8_t *)(e + 1) = 5;
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x419d80 Math_Lerp3: out = a + (b - a) * t, componentwise. */
void __cdecl re_Math_Lerp3(float *a, float *b, float *out, float t)
{
    SYS_COV();
    out[0] = (b[0] - a[0]) * t + a[0];
    out[1] = (b[1] - a[1]) * t + a[1];
    out[2] = (b[2] - a[2]) * t + a[2];
}

/* ---------------------------------------------------------------------------------------------------
 * 0x419ec0 Shot_CopyOwnerPos: set the shot's position (shot+0xc) from its owner (shot+0x7c).  If the
 * owner is not "attached" (owner+0xa0 == 0) use the owner world position (owner+0x70..0x78);
 * otherwise pick one of the owner's 0x30-byte attach points at owner+0x160 + idx*0x30.  idx is 4 or
 * 5 (owner+0x4f1 == 1) / 7 or 8 (== 2) depending on owner+0xa3.  For any other owner+0x4f1 the
 * original reads the uninitialised stack byte at its frame top (entry esp - 1); the naked entry
 * below passes that exact byte through. */
void __cdecl re_Shot_CopyOwnerPos_body(uint8_t *shot, uint8_t stale)
{
    uint8_t *owner = *(uint8_t **)(shot + 0x7c);
    if (owner[0xa0] == 0) {
        *(uint32_t *)(shot + 0xc) = *(uint32_t *)(owner + 0x70);
        *(uint32_t *)(shot + 0x10) = *(uint32_t *)(owner + 0x74);
        *(uint32_t *)(shot + 0x14) = *(uint32_t *)(owner + 0x78);
        return;
    }
    int8_t idx;
    if (owner[0x4f1] == 1)
        idx = (int8_t)(((int8_t)owner[0xa3] < 2) + 4);
    else if (owner[0x4f1] == 2)
        idx = (int8_t)(((int8_t)owner[0xa3] < 2) + 7);
    else
        idx = (int8_t)stale;
    uint8_t *p = owner + (int)idx * 0x30;
    *(uint32_t *)(shot + 0xc) = *(uint32_t *)(p + 0x160);
    *(uint32_t *)(shot + 0x10) = *(uint32_t *)(p + 0x164);
    *(uint32_t *)(shot + 0x14) = *(uint32_t *)(p + 0x168);
}

#ifdef VC2_WASM
void re_Shot_CopyOwnerPos(void *a0)
{
    re_Shot_CopyOwnerPos_body(a0, 0);
}
#else
__attribute__((naked)) void re_Shot_CopyOwnerPos(void)
{
    __asm__ volatile(
        "movzbl -1(%esp), %ecx\n\t"
        "pushl %ecx\n\t"
        "pushl 8(%esp)\n\t"
        "call _re_Shot_CopyOwnerPos_body\n\t"
        "addl $8, %esp\n\t"
        "ret\n\t");
}
#endif

/* ---------------------------------------------------------------------------------------------------
 * 0x41a0b0 Shot_InitMotion: set the shot's acceleration to 0, its velocity (and the +0x3c scale) and
 * its rotation rate from the 4-entry, 0x14-byte-per-entry table at 0x472e40 indexed by tick & 3.
 * On stage 2 (STAGE_NUM == 2) the velocity is biased by the owner's motion (owner+0x64..0x6c). */
void __cdecl re_Shot_InitMotion(uint8_t *shot)
{
    SYS_COV();
    int32_t idx = (g_tickCounter & 3) * 0x14;
    *(uint32_t *)(shot + 0x2c) = 0;
    *(uint32_t *)(shot + 0x28) = 0;
    *(uint32_t *)(shot + 0x24) = 0;
    *(uint32_t *)(shot + 0x18) = MEM(uint32_t, 0x472e40u + idx);
    *(uint32_t *)(shot + 0x1c) = MEM(uint32_t, 0x472e44u + idx);
    *(uint32_t *)(shot + 0x20) = MEM(uint32_t, 0x472e48u + idx);
    *(uint16_t *)(shot + 0x36) = MEM(uint16_t, 0x472e4cu + idx);
    *(uint16_t *)(shot + 0x38) = MEM(uint16_t, 0x472e4eu + idx);
    *(uint16_t *)(shot + 0x3a) = MEM(uint16_t, 0x472e50u + idx);
    *(uint32_t *)(shot + 0x3c) = 0x3f800000u;
    *(uint32_t *)(shot + 0x40) = 0x3f800000u;
    *(uint32_t *)(shot + 0x44) = 0x3f800000u;
    if (STAGE_NUM == 2) {
        uint8_t *owner = *(uint8_t **)(shot + 0x7c);
        if (owner[0x500] != 0xff) {
            *(float *)(shot + 0x18) = *(float *)(owner + 0x64) + *(float *)(shot + 0x18);
            *(float *)(shot + 0x1c) = *(float *)(owner + 0x68) + *(float *)(shot + 0x1c);
            *(float *)(shot + 0x20) = *(float *)(owner + 0x6c) + *(float *)(shot + 0x20);
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41a1f0 Shot_IntegrateMotion: per-tick integration.  vel += acc (with a fixed y gravity
 * 0x44d4d0), pos += vel, and the int16 rotation += rotation rate. */
void __cdecl re_Shot_IntegrateMotion(uint8_t *shot)
{
    SYS_COV();
    float *pos = (float *)(shot + 0xc);
    float *vel = (float *)(shot + 0x18);
    float *acc = (float *)(shot + 0x24);
    vel[0] = acc[0] + vel[0];
    vel[1] = (acc[1] + vel[1]) - MEM(float, 0x44d4d0);
    vel[2] = acc[2] + vel[2];
    pos[0] = VF(vel[0]) + pos[0];
    pos[1] = VF(vel[1]) + pos[1];
    pos[2] = VF(vel[2]) + pos[2];
    *(int16_t *)(shot + 0x30) = (int16_t)(*(int16_t *)(shot + 0x30) + *(int16_t *)(shot + 0x36));
    *(int16_t *)(shot + 0x32) = (int16_t)(*(int16_t *)(shot + 0x32) + *(int16_t *)(shot + 0x38));
    *(int16_t *)(shot + 0x34) = (int16_t)(*(int16_t *)(shot + 0x34) + *(int16_t *)(shot + 0x3a));
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41aae0 StageObj_InitPartModels: copy the object's part-model pointer list (typeInfo[0]) into
 * obj+0x3c, count them into nParts (+6) and build the presence bitmask into mode (+0x18).  The
 * original seeds the mask from the uninitialised stack dword at entry esp - 4 and only clears its
 * low byte, so the high 24 bits come from the stack; the naked entry passes that dword through. */
void __cdecl re_StageObj_InitPartModels_body(StageObj *obj, uint32_t stale)
{
    uint32_t *parts = *(uint32_t **)obj->typeInfo;
    uint32_t *dst = (uint32_t *)((uint8_t *)obj + 0x3c);
    uint32_t mask = stale & 0xffffff00u;
    uint8_t n = 0;
    while (parts[n] != 0) {
        mask |= 1u << n;
        dst[n] = parts[n];
        n++;
    }
    obj->nParts = (int8_t)n;
    obj->mode = mask;
}

#if defined(VC2_WASM) || defined(VC2_PORTC)
void re_StageObj_InitPartModels(void *a0)
{
    /* wasm-render: the stale dword at entry esp-4 is the dead return-address slot that StageObj_SpawnBatch's skeleton leaves ($0x41a93e after the
     * 0x41a9d0 call); Wine has that constant (wasm-replay oracle), 0 gave other high mask bits. */
    re_StageObj_InitPartModels_body(a0, 0x41a93e);
}
#else
__attribute__((naked)) void re_StageObj_InitPartModels(void)
{
    __asm__ volatile(
        "movl -4(%esp), %ecx\n\t"
        "pushl %ecx\n\t"
        "pushl 8(%esp)\n\t"
        "call _re_StageObj_InitPartModels_body\n\t"
        "addl $8, %esp\n\t"
        "ret\n\t");
}
#endif

/* ---------------------------------------------------------------------------------------------------
 * 0x41ab40 StageObj_InitPartOffsets: copy the object's nParts-1 part offset vec3s from typeInfo[1]
 * (+0) into obj+0x98, or zero them when there is no offset table. */
void __cdecl re_StageObj_InitPartOffsets(StageObj *obj)
{
    SYS_COV();
    uint8_t nParts = (uint8_t)obj->nParts;
    uint32_t *src = *(uint32_t **)((uint8_t *)obj->typeInfo + 4);
    if (src == NULL) {
        if (nParts > 1) {
            uint32_t *dst = (uint32_t *)((uint8_t *)obj + 0x98);
            for (int8_t c = (int8_t)(nParts - 1); c != 0; c--) {
                dst[2] = 0; dst[1] = 0; dst[0] = 0;
                dst += 3;
            }
        }
    } else if (nParts > 1) {
        uint32_t *dst = (uint32_t *)((uint8_t *)obj + 0x98);
        for (int8_t c = (int8_t)(nParts - 1); c != 0; c--) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
            dst += 3; src += 3;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41ac60 StageObj_InitRotTracks: zero the object's part rotation entries 1..nParts-1, then apply
 * the per-part rotation overrides listed at typeInfo[2] (8-byte records: int8 part index, int16 x3,
 * ended by index -1). */
void __cdecl re_StageObj_InitRotTracks(StageObj *obj)
{
    SYS_COV();
    int8_t nParts = obj->nParts;
    if (nParts > 1) {
        int16_t *p = (int16_t *)((uint8_t *)obj + 0x27e);
        int8_t c = 1;
        do {
            p[2] = 0; c++; p[1] = 0; p[0] = 0;
            p += 3;
        } while ((int)c < (int)nParts);
    }
    int8_t *src = *(int8_t **)((uint8_t *)obj->typeInfo + 8);
    if (src != NULL) {
        int8_t idx = src[0];
        while (idx != -1) {
            int16_t *p = (int16_t *)((uint8_t *)obj + 0x278 + idx * 6);
            p[0] = *(int16_t *)(src + 2);
            p[1] = *(int16_t *)(src + 4);
            p[2] = *(int16_t *)(src + 6);
            idx = src[8];
            src += 8;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41ace0 StageObj_CountTrackLists: count the object's typeInfo[3] track list (0x14-byte records
 * ended by a -1 first byte) into +0xd, the typeInfo[4] list (0x1c-byte records ended by a -1 first
 * dword) into +0xe, and set the "has lists" byte +0xc (bit 0 = list 3 present, bit 1 = list 4). */
void __cdecl re_StageObj_CountTrackLists(StageObj *obj)
{
    SYS_COV();
    uint8_t *info = (uint8_t *)obj->typeInfo;
    uint8_t hasA = 0;
    int8_t *pA = *(int8_t **)(info + 0xc);
    if (pA == NULL) {
        *(uint8_t *)((uint8_t *)obj + 0xd) = 0;
    } else {
        hasA = 1;
        int8_t count = 0;
        int8_t c = pA[0];
        while (c != -1) {
            int8_t *next = pA + 0x14;
            count++;
            pA += 0x14;
            c = *next;
        }
        *(int8_t *)((uint8_t *)obj + 0xd) = count;
    }
    int32_t *pB = *(int32_t **)(info + 0x10);
    if (pB == NULL) {
        *(uint8_t *)((uint8_t *)obj + 0xe) = 0;
        *(uint8_t *)((uint8_t *)obj + 0xc) = hasA;
        return;
    }
    int8_t count = 0;
    int32_t v = pB[0];
    while (v != -1) {
        int32_t *next = pB + 7;
        count++;
        pB += 7;
        v = *next;
    }
    *(int8_t *)((uint8_t *)obj + 0xe) = count;
    *(uint8_t *)((uint8_t *)obj + 0xc) = hasA | 2;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41af70 StageObj_SelectTarget: scan the active stage objects (g_stageObjs, g_stageObjCount of
 * them) for the ones flagged 0x10.  Clear 0x10; the nearest by obj+0x20 (strict <, starting at
 * 200.0) becomes the primary target (globals 0x4ea218 / 0x4ea21c, flag 0x20); an object that also
 * has flag 4 is a secondary target, kept if it is nearer than the primary (or if there is none). */
void __cdecl re_StageObj_SelectTarget(void)
{
    SYS_COV();
    float best = 200.0f;
    uint8_t count = g_stageObjCount;
    int8_t slotA = -1, slotB = -1;
    StageObj *objA = NULL, *objB = NULL;
    uint8_t i = 0;
    StageObj *o = STAGE_OBJS;
    if (count != 0) {
        do {
            uint32_t flags = *(uint32_t *)o;
            if ((flags & 0x80) && (flags & 0x10)) {
                uint32_t f = flags & ~0x10u;
                o->flags = f;
                if ((f & 4) == 0) {
                    float d = *(float *)((uint8_t *)o + 0x20);
                    if (d < best) {
                        objA = o;
                        slotA = (int8_t)o->slot;
                        best = d;
                    }
                } else {
                    o->flags = f & ~4u;
                    objB = o;
                    slotB = (int8_t)o->slot;
                }
            }
            i++;
            o = (StageObj *)((uint8_t *)o + 0x858);
        } while (i < count);
    }
    if (slotA != -1) {
        MEM(void *, 0x4ea218) = objA;
        MEM(uint8_t, 0x4ea21c) = (uint8_t)slotA;
        objA->flags |= 0x20;
    }
    if (slotB != -1) {
        if (slotA == -1)
            objB->flags |= 0x20;
        else if (*(float *)((uint8_t *)objB + 0x20) < *(float *)((uint8_t *)objA + 0x20))
            objB->flags |= 0x20;
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41b590 StageObj_CheckTaskZone: when 0x52b468 is set, walk the task list; for the first type-3
 * task whose XZ distance from the object (obj+0x8c/+0x94) is within the task's radius (data+0x10),
 * set flag 8 and return the flags.  Returns 0 otherwise.  Distances and the radius are compared in
 * x87 extended precision (NaN/unordered falls through as "not hit"). */
uint32_t __cdecl re_StageObj_CheckTaskZone(uint32_t *obj)
{
    SYS_COV();
    if (MEM(uint8_t, 0x52b468) == 0)
        return 0;
    long double px = (long double)MEM(float, (uintptr_t)obj + 0x8c);
    long double pz = (long double)MEM(float, (uintptr_t)obj + 0x94);
    uint8_t *node = g_taskList;
    while (node != NULL) {
        if ((int8_t)node[1] == 3) {
            uint8_t *data = *(uint8_t **)(node + 4);
            long double dx = (long double)MEM(float, (uintptr_t)data + 4) - px;
            long double dz = (long double)MEM(float, (uintptr_t)data + 0xc) - pz;
            long double dist2 = dx * dx + dz * dz;
            if (dist2 >= 0.0L) {
                long double r = (long double)MEM(float, (uintptr_t)data + 0x10);
                if (r * r >= dist2) {
                    obj[0] |= 8;
                    return obj[0];
                }
            }
        }
        node = *(uint8_t **)(node + 0xc);
    }
    return 0;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x41b640 StageObj_DistCheck: 1 if b is active (b[0] & 0x80) and the XZ distance from a
 * (a+0x8c/+0x94) to b (b+0x8c/+0x94) is less than (radius1 + radius2)^2; 0 otherwise.  dist2 and
 * the sum are rounded to float, then the square and the comparison run in x87 extended precision. */
uint32_t __cdecl re_StageObj_DistCheck(uint8_t *a, float radius1, uint32_t *b, float radius2)
{
    SYS_COV();
    if ((b[0] & 0x80) == 0)
        return 0;
    long double dx = (long double)MEM(float, (uintptr_t)a + 0x8c) -
                     (long double)MEM(float, (uintptr_t)b + 0x8c);
    long double dz = (long double)MEM(float, (uintptr_t)a + 0x94) -
                     (long double)MEM(float, (uintptr_t)b + 0x94);
    long double dist2 = dx * dx + dz * dz;
    if (dist2 < 0.0L)
        return 0;
    float dist2f = (float)dist2;
    float s = radius2 + radius1;
    long double s2 = (long double)s * (long double)s;
    return (s2 > (long double)dist2f) ? 1u : 0u;
}
