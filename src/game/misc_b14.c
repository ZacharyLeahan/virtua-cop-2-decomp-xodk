/* Lane MISC batch misc-b14 (coverage-driven): the 0x42e0f0..0x42ec40 cluster = the two-player "gun target" cursor
 * records (7 x 16 = 0x70-byte records at 0x4d42d0, 2 slots of 0x38 each) and three small stage-object state machines.
 *
 * Cursor record R (0x38 bytes): +1 s8 state (3 = hidden, 4 = tween to target, 5 = at target), +3 s8 player,
 * +4 s16 tick counter, +6 s16 tween length, +8 float3 shown pos, +0x14 float3 target pos,
 * +0x20/+0x24/+0x28 pointers to the three floats the target follows. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define PU32(p, o) (*(uint32_t **)((uint8_t *)(p) + (o)))

#define MAT_PUSH()            CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()             CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(a, b, c)
#define MAT_ROTZ(a)           CALL(void, __cdecl, 0x441d00, (uint32_t))(a)
#define MAT_SETDIAG(a, b, c)  CALL(void, __cdecl, 0x40ea40, (uint32_t, uint32_t, uint32_t))(a, b, c)
#define DRAW_MODEL(p)         CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define SO_UPDATE(o, p)       CALL(void, __cdecl, 0x41b2b0, (void *, void *))(o, p)
#define SO_POSTSTEP(o)        CALL(void, __cdecl, 0x41aec0, (void *))(o)
#define SO_INIT(o, p)         CALL(void, __cdecl, 0x41b2a0, (void *, void *))(o, p)

#define G_PLAYERS_MASK MEM(int8_t, 0x48ab7c)
#define G_FRAME        MEM(uint32_t, 0x4dcdb4)

/* 0x42e0f0: shown position = the global anchor point (0x4db8b8..0x4db8c0). */
void __cdecl re_Cursor_SetPosFromAnchor(uint8_t *r)
{
    U32(r, 8) = MEM(uint32_t, 0x4db8b8);
    U32(r, 0xc) = MEM(uint32_t, 0x4db8bc);
    U32(r, 0x10) = MEM(uint32_t, 0x4db8c0);
}

/* 0x42e120: target position = the floats the three follow pointers point at. */
void __cdecl re_Cursor_LoadTarget(uint8_t *r)
{
    U32(r, 0x14) = *PU32(r, 0x20);
    U32(r, 0x18) = *PU32(r, 0x24);
    U32(r, 0x1c) = *PU32(r, 0x28);
}

/* 0x42e140: tween length = (int16)G_CC / 3, at least 2. */
void __cdecl re_Cursor_SetTweenLen(uint8_t *r)
{
    int16_t v = (int16_t)((int32_t)MEM(int16_t, 0x4db8cc) / 3);
    S16(r, 6) = v;
    if (!(v > 1))
        S16(r, 6) = 2;
}

/* 0x42e170: point the three follow pointers at base+0x70/+0x74/+0x78 (arg 1 = record, arg 2 = base). */
void __cdecl re_Cursor_SetFollowPtrs(uint8_t *r, uint8_t *base)
{
    U32(r, 0x20) = (uint32_t)(base + 0x70);
    U32(r, 0x24) = (uint32_t)(base + 0x74);
    U32(r, 0x28) = (uint32_t)(base + 0x78);
}

#ifdef VC2_PORT   /* port: the lock-on rings' quads carry tag 3 (render.h r_quad_tag), so debug dumps can leave them out (VC2_DUMP_NOHUD) */
extern int r_quad_tag;
#define RING_TAG_ON() (r_quad_tag = 3)
#define RING_TAG_OFF() (r_quad_tag = 0)
#else
#define RING_TAG_ON() ((void)0)
#define RING_TAG_OFF() ((void)0)
#endif

/* Draw the cursor model twice, spun by +-angle about Z, at the position the follow pointers give. */
static inline __attribute__((always_inline)) void cursor_draw_spin(uint8_t *r, int16_t di)
{
    uint8_t tbl = *(uint8_t *)(MEM(uintptr_t, 0x786aa0) + 7);
    uint32_t fr = G_FRAME;
    uint32_t model;
    if (tbl == 0)
        model = (fr & 1) ? 0x607e10 : 0x607e00;
    else
        model = (fr & 1) ? 0x608200 : 0x6081f0;
    RING_TAG_ON();
    MAT_PUSH();
    {
        uint32_t z = *PU32(r, 0x28), y = *PU32(r, 0x24), x = *PU32(r, 0x20);
        MAT_TRANSLATE(x, y, z);
    }
    MAT_SETDIAG(0xc3300000u, 0xc3200000u, 0x43200000u);
    MAT_ROTZ((uint32_t)(int32_t)di);
    DRAW_MODEL(model);
    MAT_ROTZ((uint32_t)(int32_t)(int16_t)(-(int16_t)(di * 2)));
    DRAW_MODEL(model);
    MAT_POP();
    RING_TAG_OFF();
}

/* 0x42e190: draw the "locked" cursor, spin angle = (G_CE << 14) / G_CC. */
void __cdecl re_Cursor_DrawLocked(uint8_t *r)
{
    int16_t di = (int16_t)(((int32_t)MEM(int16_t, 0x4db8ce) << 14) / (int32_t)MEM(int16_t, 0x4db8cc));
    cursor_draw_spin(r, di);
}

/* 0x42e250: per-frame cursor update for both slots (or the idle path when the stage flag is set). */
void __cdecl re_Cursors_Update(void)
{
    uint8_t *ctx = MEM(uint8_t *, 0x4cf164);
    if (ctx[0xe])
        return;
    if (*(int16_t *)(ctx + 0x18) == 7)
        return;
    if (!ctx[5]) {
        CALL(void, __cdecl, 0x42e330, (void))();
        return;
    }
    for (int i = 0; i < 2; i++)
        CALL(void, __cdecl, 0x42e2a0, (int))(i);
}

/* 0x42e2a0: draw one player's two cursor slots; first the "locked" cursor if it applies. */
void __cdecl re_Cursor_DrawPlayer(int16_t idx)
{
    uint8_t *r = (uint8_t *)0x4d42d0 + idx * 0x70;
    int8_t pl = S8(r, 3);
    if (pl == -1)
        return;
    uint8_t *p = (uint8_t *)0x52bbe0 + pl * 0x5d0;
    if (U8(p, 0x4ce) & 0xc0)
        return;
    uint8_t st = U8(r, 1);
    if (st == 3)
        return;
    if (MEM(uint8_t, 0x4db8b0) == 1 && (int32_t)MEM(int8_t, 0x4cf131) - 1 >= (int32_t)idx && st != 0 &&
        (U32(p, 0xc) & 0xf) == 0)
        CALL(void, __cdecl, 0x42e190, (void *))(r);
    uint16_t n = 2;
    do {
        CALL(void, __cdecl, 0x42de60, (void *))(r);
        r += 0x38;
        n--;
    } while (n != 0);
}

/* 0x42e330: step both cursor slots. */
void __cdecl re_Cursors_StepAll(void)
{
    for (int i = 0; i < 2; i++)
        CALL(void, __cdecl, 0x42e350, (int))(i);
}

/* 0x42e350: cursor slot state machine (3 = init, 4 = tween, 5 = at target), then draw both parts. */
void __cdecl re_Cursor_Step(int16_t slot)
{
    uint8_t *r = (uint8_t *)0x4d42d0 + (int32_t)slot * 0x70;
    if (!(((uint32_t)1 << ((uint8_t)slot & 31)) & (uint32_t)(int32_t)G_PLAYERS_MASK)) {
        U8(r, 1) = 3;
        return;
    }
    if (!MEM(uint8_t, 0x4dcdae)) {
        int st = S8(r, 1);
        if (st == 3) {
            S16(r, 6) = 0x28;
            CALL(void, __cdecl, 0x42e0f0, (void *))(r);
            CALL(void, __cdecl, 0x42e7a0, (void *, int16_t))(r, slot);
            S16(r, 4) = 0;
            U8(r, 1) = 4;
        } else if (st == 4) {
            U32(r, 0x14) = *PU32(r, 0x20);
            U32(r, 0x18) = *PU32(r, 0x24);
            U32(r, 0x1c) = *PU32(r, 0x28);
            int16_t len = S16(r, 6), cur = S16(r, 4);
            int32_t n = (int32_t)len - (int32_t)cur;
            if (cur < len) {
                static const float one = 1.0f;
                long double t = (long double)one / (long double)n;
                FL(r, 8) = (float)(((long double)FL(r, 0x14) - FL(r, 8)) * t + FL(r, 8));
                FL(r, 0xc) = (float)(((long double)FL(r, 0x18) - FL(r, 0xc)) * t + FL(r, 0xc));
                FL(r, 0x10) = (float)(((long double)FL(r, 0x1c) - FL(r, 0x10)) * t + FL(r, 0x10));
                S16(r, 4)++;
            } else {
                U8(r, 1) = 5;
                S16(r, 4) = 0;
            }
        } else if (st == 5) {
            U32(r, 8) = *PU32(r, 0x20);
            U32(r, 0xc) = *PU32(r, 0x24);
            U32(r, 0x10) = *PU32(r, 0x28);
        }
    }
    CALL(void, __cdecl, 0x42e4a0, (void *))(r);
    CALL(void, __cdecl, 0x42e6d0, (void *))(r);
}

/* 0x42e4a0: draw a cursor slot: model index 0..10 from the tween progress (6 or 10 alternating once at target). */
void __cdecl re_Cursor_DrawSlot(uint8_t *r)
{
    float local = 1.0f;
    if (U8(r, 1) == 3)
        return;
    RING_TAG_ON();
    MAT_PUSH();
    MAT_TRANSLATE(U32(r, 8), U32(r, 0xc), U32(r, 0x10));
    MAT_SETDIAG(0xc3200000u, 0xc3200000u, 0x43200000u);
    uint32_t idx;
    if (U8(r, 1) == 5) {
        idx = (G_FRAME & 1) ? 10 : 6;
    } else {
        long double q = (long double)(int32_t)S16(r, 4) / (long double)(int32_t)S16(r, 6);
        static const float k0 = 0.05f;
        local = (float)q;
        if (q < (long double)k0) {
            idx = 0;
        } else {
            static const uint32_t th[9] = { 0x3e19999a, 0x3e800000, 0x3eb33333, 0x3ee66666, 0x3f0ccccd,
                                            0x3f266666, 0x3f400000, 0x3f59999a, 0x3f733333 };
            int32_t bits;
            __builtin_memcpy(&bits, &local, 4);
            idx = 10;
            for (uint32_t i = 0; i < 9; i++) {
                if (bits < (int32_t)th[i]) {
                    idx = i + 1;
                    break;
                }
            }
        }
    }
    if (*(uint8_t *)(MEM(uintptr_t, 0x786aa0) + 7) == 0) {
        uint32_t *e = (uint32_t *)(0x48aaa0 + idx * 16);
        DRAW_MODEL(e[0]);
        DRAW_MODEL(e[1]);
        MAT_SETDIAG(0xc3300000u, 0xc3200000u, 0x43200000u);
        static const float k16384 = 16384.0f;
        float a = (float)((long double)local * (long double)k16384);
        int16_t di = (int16_t)(int32_t)(int64_t)a;
        MAT_ROTZ((uint32_t)(int32_t)di);
        DRAW_MODEL(e[2]);
        MAT_ROTZ((uint32_t)(int32_t)(int16_t)(-(int16_t)(di * 2)));
        DRAW_MODEL(e[3]);
        MAT_POP();
        RING_TAG_OFF();
        return;
    }
    MAT_SETDIAG(0xc3300000u, 0xc3200000u, 0x43200000u);
    DRAW_MODEL(*(uint32_t *)(0x48ab50 + idx * 4));
    MAT_POP();
    RING_TAG_OFF();
}

/* 0x42e6d0: draw the spinning cursor for a slot; spin = (tick << 14) / length (0x4000 once at target). */
void __cdecl re_Cursor_DrawSpin(uint8_t *r)
{
    int16_t di;
    if (U8(r, 1) == 5)
        di = 0x4000;
    else
        di = (int16_t)(((int32_t)S16(r, 4) << 14) / (int32_t)S16(r, 6));
    cursor_draw_spin(r, di);
}

/* 0x42e7a0: follow pointers = &0x4dd8f0[idx*3] (three consecutive floats). */
void __cdecl re_Cursor_SetFollowTable(uint8_t *r, int16_t idx)
{
    uint8_t *e = (uint8_t *)0x4dd8f0 + (int32_t)idx * 12;
    U32(r, 0x20) = (uint32_t)e;
    U32(r, 0x24) = (uint32_t)(e + 4);
    U32(r, 0x28) = (uint32_t)(e + 8);
}

/* ---- stage-object state machines (o+0x730 = track cursor, o+8 = state byte) ---- */

/* 0x42ea10: wait until 0x41b590/0x41b770 report, then two sound/effect calls at o+0x8c and advance. */
void __cdecl re_StageObj_State_EA10(uint8_t *o)
{
    uint8_t *p = o + 0x730;
    uint32_t s = U8(o, 8);
    if (s == 0) {
        uint8_t a = (uint8_t)CALL(uint32_t, __cdecl, 0x41b590, (void *))(o);
        uint8_t b = (uint8_t)CALL(uint32_t, __cdecl, 0x41b770, (void *))(o);
        if ((uint8_t)(a | b)) {
            CALL(void, __cdecl, 0x446890, (uint32_t, uint32_t, uint32_t))(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
            CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
            U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
        }
    } else if (s == 3) {
        U32(o, 0) &= 0xffffff7fu;
    }
    SO_UPDATE(o, p);
    SO_POSTSTEP(o);
}

/* 0x42eab0: init the track cursor (type 1, limit 0xffe, track table 0x48af0c, flags 0xa01107ff). */
void __cdecl re_StageObj_InitTrack_AB0(uint8_t *o)
{
    uint8_t *p = o + 0x730;
    U8(p, 0) = 1;
    U32(p, 4) = 0xffe;
    U8(p, 2) = 0;
    U8(p, 1) = 1;
    U32(p, 8) = 0x48af0c;
    U32(p, 0xc) = 0xa01107ffu;
    SO_INIT(o, p);
}

/* 0x42eaf0: init then install 0x42ea10 as the per-tick state and run it once. */
void __cdecl re_StageObj_Init_AF0(uint8_t *o)
{
    CALL(void, __cdecl, 0x42eab0, (void *))(o);
    U32(o, 0x38) = 0x42ea10;
    CALL(void, __cdecl, 0x42ea10, (void *))(o);
}

/* 0x42eb10: advance from state 0 when the stage timer reaches 0x5c8. */
void __cdecl re_StageObj_State_EB10(uint8_t *o)
{
    uint8_t *p = o + 0x730;
    uint32_t s = U8(o, 8);
    if (s == 0) {
        if (MEM(uint16_t, 0x4db8d8) == 0x5c8)
            U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
    } else if (s == 3) {
        U32(o, 0) &= 0xffffff7fu;
    }
    SO_UPDATE(o, p);
    SO_POSTSTEP(o);
}

/* 0x42eb60: init the track cursor (limit 0x1fe, track table 0x48affc, flags 0xa0130aff). */
void __cdecl re_StageObj_InitTrack_B60(uint8_t *o)
{
    uint8_t *p = o + 0x730;
    U8(p, 0) = 1;
    U32(p, 4) = 0x1fe;
    U8(p, 2) = 0;
    U8(p, 1) = 1;
    U32(p, 8) = 0x48affc;
    U32(p, 0xc) = 0xa0130affu;
    SO_INIT(o, p);
}

/* 0x42eba0: init then install 0x42eb10 as the per-tick state. */
void __cdecl re_StageObj_Init_BA0(uint8_t *o)
{
    CALL(void, __cdecl, 0x42eb60, (void *))(o);
    U32(o, 0x38) = 0x42eb10;
}

/* 0x42ebc0: when 0x41b460 reports, fire effect 0x412060(type o+0xa, pos o+0x8c) once and advance. */
void __cdecl re_StageObj_State_EBC0(uint8_t *o)
{
    uint8_t *p = o + 0x730;
    uint32_t s = U8(o, 8);
    if (s == 0) {
        if (CALL(uint32_t, __cdecl, 0x41b460, (void *))(o)) {
            uint8_t t = U8(o, 0xa);
            if (t) {
                CALL(void, __cdecl, 0x412060, (uint32_t, uint32_t, uint32_t, uint32_t))(t, U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
                U8(o, 0xa) = 0;
            }
            U8(o, 8) = (uint8_t)(U8(o, 8) + 1);
        }
    } else if (s == 3) {
        U32(o, 0) &= 0xffffff7fu;
    }
    SO_UPDATE(o, p);
    SO_POSTSTEP(o);
}

/* 0x42ec40: init then install 0x42ebc0 as the per-tick state. */
void __cdecl re_StageObj_Init_C40(uint8_t *o)
{
    CALL(void, __cdecl, 0x42eb60, (void *))(o);
    U32(o, 0x38) = 0x42ebc0;
}
