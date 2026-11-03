/* Lane MISC batch misc-b8 (coverage-driven): the object-script opcode handlers at 0x4231c0-0x4237c0.
 * Each handler is cdecl (obj, script): script+4 is the op pointer (op words are 16 bytes, or 32 for the vector ops),
 * the operand sits at op+8/+0xc/+0x14/+0x1c, and the handler stores it into the object and advances the op pointer.
 * See docs/harness.md section 2. */
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define OP(s)     U32(s, 4)                 /* current op pointer of script context s */
#define STAGE_TIMER MEM(uint16_t, 0x4db8d8) /* g_stageTimer */

/* Generic "store op word at op+8 into a 16-bit object field, advance 0x10" handler. */
#define SET16(name, off) \
    void __cdecl re_##name(uint8_t *obj, uint8_t *scr) \
    { SYS_COV(); S16(obj, off) = (int16_t)U32(OP(scr), 8); OP(scr) += 0x10; }

/* Store three floats from op+0xc/+0x14/+0x1c into obj at off, off+4, off+8; advance 0x20. */
#define SET_VEC3(name, off) \
    void __cdecl re_##name(uint8_t *obj, uint8_t *scr) \
    { SYS_COV(); \
      U32(obj, off) = U32(OP(scr), 0xc); U32(obj, (off) + 4) = U32(OP(scr), 0x14); \
      U32(obj, (off) + 8) = U32(OP(scr), 0x1c); OP(scr) += 0x20; }

/* 0x4231c0 Scr_ClearMotionBits(obj, arr): arr bytes [2..3] = 0 and [6..7] = 1 (at +0x30/+0x34 plus index);
 * clear bit 1 of obj+0x1c. */
void __cdecl re_Scr_ClearMotionBits(uint8_t *obj, uint8_t *arr)
{
    uint8_t i;
    SYS_COV();
    for (i = 2; i <= 3; i++) {
        arr[0x30 + i] = 0;
        arr[0x34 + i] = 1;
    }
    U32(obj, 0x1c) &= ~2u;
}

/* 0x423200 Scr_AddScrollKick(obj, scr): bump the two 16-bit counters at obj+0x286/+0x28a by 0x4000, plus 0x100 each
 * under a condition: +0x286 when scr+0x2c <= 0x80000000 (unsigned), +0x28a when (float)(short)obj[0x36a] >= 0. */
void __cdecl re_Scr_AddScrollKick(uint8_t *obj, uint8_t *scr)
{
    uint16_t dx = 0, si = 0;
    float v;
    SYS_COV();
    if (U32(scr, 0x2c) <= 0x80000000u)
        dx = 0x100;
    v = (float)(int)S16(obj, 0x36a);
    if (!(v < 0.0f))
        si = 0x100;
    dx += 0x4000;
    si += 0x4000;
    U16(obj, 0x286) += dx;
    U16(obj, 0x28a) += si;
}

/* 0x423410 Scr_SetFace(obj, scr): op+8 -> obj+0x27a and op+0x10 -> obj+0x278 (16-bit) unless -1; advance 0x18. */
void __cdecl re_Scr_SetFace(uint8_t *obj, uint8_t *scr)
{
    uint32_t v;
    SYS_COV();
    v = U32(OP(scr), 8);
    if (v != 0xffffffffu) U16(obj, 0x27a) = (uint16_t)v;
    v = U32(OP(scr), 0x10);
    if (v != 0xffffffffu) U16(obj, 0x278) = (uint16_t)v;
    OP(scr) += 0x18;
}

/* 0x423450 / 0x423490: set a vec3 field of the object from the op; advance 0x20. */
SET_VEC3(Scr_SetPos,   0x8c)    /* 0x423450 */
SET_VEC3(Scr_SetOfs,   0x17c)   /* 0x423490 */

/* 0x423510.. : 16-bit field setters. */
SET16(Scr_Set368, 0x368)  /* 0x423510 */
SET16(Scr_Set278, 0x278)  /* 0x423550 */
SET16(Scr_Set36c, 0x36c)  /* 0x423570 */
SET16(Scr_Set2f4, 0x2f4)  /* 0x423590 */
SET16(Scr_Set27c, 0x27c)  /* 0x4235b0 */
SET16(Scr_Set36a, 0x36a)  /* 0x4235d0 */
SET16(Scr_Set2f2, 0x2f2)  /* 0x4235f0 */

/* 0x423630 Scr_SetU2c(obj, scr): scr+0x2c = op+0xc (the script context, not the object), advance 0x10. */
void __cdecl re_Scr_SetU2c(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    U32(scr, 0x2c) = U32(OP(scr), 0xc);
    OP(scr) += 0x10;
}

/* 0x423650 Scr_SetOfsY... obj+0x180 = op+0xc, advance 0x10. */
void __cdecl re_Scr_SetOfsZ(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    U32(obj, 0x180) = U32(OP(scr), 0xc);
    OP(scr) += 0x10;
}

/* 0x423670 Scr_WaitFrames(obj, scr): script flag 0x80 = waiting. First call latches the count (op+8) into scr+2;
 * each call decrements it, and when it was <= 0 the wait ends: flag cleared and op advances 0x10. */
void __cdecl re_Scr_WaitFrames(uint8_t *obj, uint8_t *scr)
{
    int16_t n;
    SYS_COV();
    if (!(scr[0] & 0x80)) {
        uint8_t f = scr[0] | 0x80;
        S16(scr, 2) = (int16_t)U32(OP(scr), 8);
        scr[0] = f;
    }
    n = S16(scr, 2);
    S16(scr, 2) = (int16_t)(n - 1);
    if (!(n > 0)) {
        scr[0] &= 0x7f;
        OP(scr) += 0x10;
    }
}

/* 0x4236b0 Scr_WaitUntil(obj, scr): like the wait above but the latched value is an absolute stage time;
 * ends when it is <= g_stageTimer. */
void __cdecl re_Scr_WaitUntil(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    if (!(scr[0] & 0x80)) {
        uint8_t f = scr[0] | 0x80;
        S16(scr, 2) = (int16_t)U32(OP(scr), 8);
        scr[0] = f;
    }
    if (!((int)S16(scr, 2) > (int)STAGE_TIMER)) {
        scr[0] &= 0x7f;
        OP(scr) += 0x10;
    }
}

/* 0x4236f0 Scr_SetStateFn(obj, scr): obj state function (+0x38) = 0x422aa0; op advances 8. */
void __cdecl re_Scr_SetStateFn(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    U32(obj, 0x38) = 0x422aa0;
    OP(scr) += 8;
}

/* 0x423710 Scr_ClearMotion(obj, scr): zero the motion fields (0x17c/0x180/0x184, 0x26c/0x270/0x274 vectors and the
 * words 0x2f0/0x2f2/0x2f4/0x368/0x36a/0x36c); op advances 8. */
void __cdecl re_Scr_ClearMotion(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    U32(obj, 0x180) = 0; U32(obj, 0x184) = 0; U16(obj, 0x2f4) = 0; U32(obj, 0x17c) = 0;
    U16(obj, 0x2f2) = 0; U32(obj, 0x274) = 0; U16(obj, 0x2f0) = 0; U32(obj, 0x270) = 0;
    U16(obj, 0x36c) = 0; U16(obj, 0x36a) = 0; U32(obj, 0x26c) = 0; U16(obj, 0x368) = 0;
    OP(scr) += 8;
}

/* 0x423780 Scr_WaitUntilLatch: as Scr_WaitUntil but sets flag bits 0xc0 on latch and clears with 0x3f on finish. */
void __cdecl re_Scr_WaitUntilLatch(uint8_t *obj, uint8_t *scr)
{
    SYS_COV();
    if (!(scr[0] & 0x80)) {
        uint8_t f = scr[0] | 0xc0;
        S16(scr, 2) = (int16_t)U32(OP(scr), 8);
        scr[0] = f;
    }
    if (!((int)S16(scr, 2) > (int)STAGE_TIMER)) {
        scr[0] &= 0x3f;
        OP(scr) += 0x10;
    }
}

/* 0x4237c0 Scr_ClearBit7(scr): clear bit 7 of the dword at scr (the "waiting" flag). */
void __cdecl re_Scr_ClearBit7(uint32_t *scr)
{
    SYS_COV();
    *scr &= 0xffffff7fu;
}
