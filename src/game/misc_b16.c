/* Lane MISC batch misc-b16 (coverage-driven): the 0x43d5e0..0x43df80 cluster = a stage boss's (stage-object with a
 * 0x4bc state-record pointer) init, phase counter, state selectors and gauge helpers.
 *
 * Boss object fields used: +8 cmd, +9 saved cmd, +0xb flag, +0x18/+0x1c/+0x20 float3 (set by raw bits), +0x3c "busy" dword
 * (state functions advance only when 0), +0x44 s16 event, +0x4a s16 anim, +0x4c s16 anim frame, +0x98 float (compared as
 * INTEGER bits by 0x43d8e0/0x43d960), +0x450/+0x490 draw/model pointers, +0x4bc state-record pointer (0x4b9cxx..0x4b9exx,
 * run by 0x415da0), +0x4cd/+0x4e5 s8 hit counter / hit limit, +0x514 s32 phase counter, +0x519 flag.
 * Globals: 0x4cf90d phase (0..4), 0x4cf90e s8 gauge, 0x4cf912/0x4cf914/0x4cf915 u8 gauge helpers. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define S32(p, o) (*(int32_t *)((uint8_t *)(p) + (o)))

#define B_PHASE   MEM(uint8_t, 0x4cf90d)
#define B_GAUGE   MEM(int8_t, 0x4cf90e)
#define B_G912    MEM(uint8_t, 0x4cf912)
#define B_G914    MEM(uint8_t, 0x4cf914)
#define B_G915    MEM(uint8_t, 0x4cf915)
#define B_CAMSEL  MEM(uint8_t, 0x4c8940)

#define RUN_STATE(o)      CALL(void, __cdecl, 0x415da0, (void *))(o)
#define SET_STATE_FN(o)   CALL(void, __cdecl, 0x415e30, (void *))(o)
#define FOLD_FLAG(o)      CALL(void, __cdecl, 0x437bf0, (void *))(o)
#define PLAY_CUE(c)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define SHOW_GAUGE(o)     CALL(void, __cdecl, 0x43dea0, (void *))(o)
#define PICK_MOVE(o)      CALL(void, __cdecl, 0x43d8e0, (void *))(o)
#define PICK_DODGE(o)     CALL(void, __cdecl, 0x43d960, (void *))(o)
#define SPAWN_FX(o, v)    CALL(void, __cdecl, 0x43df80, (void *, uint32_t))(o, v)
#define THROW(o)          CALL(void, __cdecl, 0x419fd0, (void *))(o)

/* 0x43d5e0: boss init. */
void __cdecl re_Boss_Init(uint8_t *o)
{
    U8(o, 0xb) = 0;
    B_G914 = 0;
    B_PHASE = 0;
    U32(o, 0x450) = 0x607610;
    U32(o, 0x490) = 0x607610;
    U8(o, 0x4e5) = 0x1e;
    B_G912 = 0xa0;
    B_G915 = 0xff;
    B_GAUGE = 0x1e;
}

/* 0x43d630: bump the phase counter (+0x514), derive the phase 0..4 from its thresholds, refresh the gauge. */
void __cdecl re_Boss_PhaseTick(uint8_t *o)
{
    int32_t c = S32(o, 0x514) + 1;
    S32(o, 0x514) = c;
    if (c < 0x12c)      B_PHASE = 0;
    else if (c < 0x384) B_PHASE = 1;
    else if (c < 0x5dc) B_PHASE = 2;
    else if (c < 0xa8c) B_PHASE = 3;
    else if (c < 0x1194) B_PHASE = 4;
    SHOW_GAUGE(o);
}

/* 0x43d6c0: boss main update: zoom the camera fov down, handle events 0x64 (start), 1 and 0x2d. */
void __cdecl re_Boss_Update(uint8_t *o)
{
    if (MEM(int16_t, 0x4db8c4) > 0xccc) {
        MEM(int16_t, 0x4db8c4) -= 0x91;
        MEM(int16_t, 0x4db8c6) = MEM(int16_t, 0x4db8c4);
    }
    CALL(void, __cdecl, 0x442060, (int16_t))(MEM(int16_t, 0x4db8c4));
    FOLD_FLAG(o);
    CALL(void, __cdecl, 0x410720, (void))();
    if (S16(o, 0x44) == 0x64) {
        B_G915 = 1;
        U32(o, 0x4bc) = 0x4b9dd8;
        U8(o, 0xb) = 1;
        RUN_STATE(o);
        CALL(void, __cdecl, 0x410770, (void))();
        CALL(void, __cdecl, 0x403950, (void))();
    }
    if (S16(o, 0x44) == 1) {
        CALL(void, __cdecl, 0x403940, (int, int))(0, 0);
        PLAY_CUE(U8(g_stageCtx, 0xb) == 0 ? 0xa01200ff : 0xa01401ff);
    }
    if (S16(o, 0x44) == 0x2d) {
        CALL(void, __cdecl, 0x403940, (int, int))(0, 1);
        PLAY_CUE(U8(g_stageCtx, 0xb) == 0 ? 0xa01201ff : 0xa01402ff);
    }
}

/* 0x43d7b0: idle state: when not busy, install state 0x4b9cf8 and run it. */
void __cdecl re_Boss_State_D7B0(uint8_t *o)
{
    if (U32(o, 0x3c) == 0) {
        U32(o, 0x4bc) = 0x4b9cf8;
        RUN_STATE(o);
    }
}

/* 0x43d7d0: event 1 -> flag 0, event 8 -> flag 1; then pick a state (idle) or attack (busy). */
void __cdecl re_Boss_State_D7D0(uint8_t *o)
{
    int16_t ev = S16(o, 0x44);
    if (ev == 1) U8(o, 0xb) = 0;
    if (ev == 8) U8(o, 0xb) = 1;
    if (U32(o, 0x3c) == 0) {
        PICK_DODGE(o);
        RUN_STATE(o);
    } else {
        CALL(void, __cdecl, 0x43d820, (void *))(o);
    }
}

/* 0x43d820: attack selection by phase on event 1; event 0xf adds a table throw count; then throw that many times. */
void __cdecl re_Boss_AttackSelect(uint8_t *o)
{
    int32_t n = 0;
    if (S16(o, 0x44) == 1) {
        if (B_PHASE == 0) {
            if (MEM(uint8_t, 0x4eb145) == 0) {
                n = 1;
            } else {
                PICK_MOVE(o);
                RUN_STATE(o);
            }
        } else {
            int32_t ph = (int8_t)B_PHASE;
            if ((int8_t)MEM(uint8_t, 0x4b73a0 + ph) > (int8_t)B_G914) {
                n = (int8_t)MEM(uint8_t, 0x4b73c0 + ph);
            } else {
                uint32_t st = MEM(uint32_t, 0x4b73a8 + ph * 4);
                B_G914 = 0;
                U32(o, 0x4bc) = st;
                RUN_STATE(o);
            }
        }
    }
    if (S16(o, 0x44) == 0xf) {
        n = (int8_t)MEM(uint8_t, 0x4b73c8 + (int8_t)B_PHASE);
        B_G914++;
    }
    while (n-- != 0) {
        THROW(o);
        if (n == 0) PLAY_CUE(0xa01132ff);
    }
}

/* 0x43d8e0: pick a move state from the float at +0x98, compared as raw integer bits (0x42b00000 = 88.0f). */
void __cdecl re_Boss_PickMoveState(uint8_t *o)
{
    uint32_t v = U32(o, 0x98);
    if (B_CAMSEL == 0) {
        if ((int32_t)v > 0x42b00000) U32(o, 0x4bc) = 0x4b9d28;
        else if (v > 0xc2b00000u)    U32(o, 0x4bc) = 0x4b9d48;
        else                         U32(o, 0x4bc) = 0x4b9d08;
    } else {
        if (v >= 0xc2b00000u)                U32(o, 0x4bc) = 0x4b9d28;
        else if ((int32_t)v >= 0x42b00000)   U32(o, 0x4bc) = 0x4b9d48;
        else                                 U32(o, 0x4bc) = 0x4b9d08;
    }
}

/* 0x43d960: pick a dodge state from +0x98 (raw float bits, sign handled as integer) and the parity of +0x514. */
void __cdecl re_Boss_PickDodgeState(uint8_t *o)
{
    uint32_t v = U32(o, 0x98);
    int32_t r = S32(o, 0x514) % 2;
    uint32_t st;
    if (B_CAMSEL == 0) {
        if (v > 0x80000000u) {
            if (r == 1 || v > 0xc2b00000u) st = 0x4b9cb8;
            else st = (v > 0xc2300000u) ? 0x4b9ca8 : 0x4b9cc8;
        } else {
            if (r == 0 || (int32_t)v > 0x42b00000) st = 0x4b9cd8;
            else st = ((int32_t)v > 0x42300000) ? 0x4b9ca8 : 0x4b9cc8;
        }
    } else {
        if (v <= 0x80000000u) {
            if (r == 1 || (int32_t)v >= 0x42b00000) st = 0x4b9cb8;
            else st = ((int32_t)v >= 0x42300000) ? 0x4b9ca8 : 0x4b9cc8;
        } else {
            if (r == 0 || v >= 0xc2b00000u) st = 0x4b9cd8;
            else st = (v >= 0xc2300000u) ? 0x4b9ca8 : 0x4b9cc8;
        }
    }
    U32(o, 0x4bc) = st;
}

/* 0x43dab0: boss takes a hit: advance the hit counter (+0x4cd), drain the gauge, then die / stagger / flinch. */
void __cdecl re_Boss_Hit(uint8_t *o)
{
    int8_t cnt = S8(o, 0x4cd);
    if (U8(g_stageCtx, 4) != 2 && S8(o, 0x4e5) > (int8_t)(cnt + 4)) {
        U8(o, 0x4cd) = (uint8_t)(cnt + 2);
        B_GAUGE = (int8_t)(B_GAUGE - 2);
    } else {
        U8(o, 0x4cd)++;
        B_GAUGE--;
    }
    CALL(void, __cdecl, 0x43de50, (uint32_t))(0x40aaaaab);
    int8_t lim = S8(o, 0x4e5);
    int8_t cur = S8(o, 0x4cd);
    U8(o, 0xb) = 0;
    if (lim > cur) {
        if ((int32_t)lim - (int32_t)cur == 1) {
            CALL(void, __cdecl, 0x419ae0, (void))();
            U8(o, 0xb) = 0;
            U8(o, 8) = 0x2d;
            S16(o, 0x4a) = 0x86;
            SET_STATE_FN(o);
            return;
        }
        uint8_t saved = U8(o, 9);
        if (saved == 0x26 || saved == 0x27) {
            U8(o, 8) = 0x2a;
            S16(o, 0x4a) = 0x98;
        } else {
            U8(o, 8) = saved;
        }
        SET_STATE_FN(o);
        PLAY_CUE(0xa01130ff);
        return;
    }
    U8(o, 0xb) = 0;
    U8(o, 8) = 0xa;
    S16(o, 0x4a) = 0x53;
    SET_STATE_FN(o);
    PLAY_CUE(0xa01131ff);
    CALL(void, __cdecl, 0x414650, (int))(0x1388);
    MEM(uint16_t, 0x4db8d8)++;
    MEM(uint8_t, 0x4dcdd8) = 0;
    CALL(void, __cdecl, 0x415840, (void *))(o);
}

/* 0x43dbd0: when not busy: set the float3 at +0x18 by bits, install state 0x4b9de8. */
void __cdecl re_Boss_State_DBD0(uint8_t *o)
{
    if (U32(o, 0x3c) == 0) {
        U32(o, 0x18) = 0x43d6cccd;
        U32(o, 0x1c) = 0x400ccccd;
        U32(o, 0x20) = 0xc45c0000;
        U32(o, 0x4bc) = 0x4b9de8;
        RUN_STATE(o);
    }
}

/* 0x43dc10: when not busy: hit counter mod 3 selects the next state (0 -> move picker). */
void __cdecl re_Boss_State_DC10(uint8_t *o)
{
    U8(o, 0xb) = 0;
    if (U32(o, 0x3c) == 0) {
        if (S8(o, 0x4cd) % 3 != 0) {
            U32(o, 0x4bc) = (B_PHASE == 2) ? 0x4b9cf8 : 0x4b9ce8;
        } else {
            U32(o, 0x18) = 0x43d36666;
            PICK_MOVE(o);
        }
        U8(o, 0xb) = 1;
        RUN_STATE(o);
    }
}

/* 0x43dc70: event 6 swaps the model pointer; when not busy install state 0x4b9cf8. */
void __cdecl re_Boss_State_DC70(uint8_t *o)
{
    if (S16(o, 0x44) == 6) U32(o, 0x450) = 0x6569f0;
    if (U32(o, 0x3c) == 0) {
        U32(o, 0x4bc) = 0x4b9cf8;
        RUN_STATE(o);
    }
}

/* 0x43dca0: event 1 clears the flag; otherwise when not busy set it and run the state. */
void __cdecl re_Boss_State_DCA0(uint8_t *o)
{
    if (S16(o, 0x44) == 1) {
        U8(o, 0xb) = 0;
        return;
    }
    if (U32(o, 0x3c) == 0) {
        U8(o, 0xb) = 1;
        RUN_STATE(o);
    }
}

/* 0x43dcd0: event 1 clears the flag, event 0xc runs 0x43e010; else loop the state record at its 0xffff end marker. */
void __cdecl re_Boss_State_DCD0(uint8_t *o)
{
    int16_t ev = S16(o, 0x44);
    if (ev == 1) {
        U8(o, 0xb) = 0;
        return;
    }
    if (ev == 0xc) {
        U8(o, 0xb) = 1;
        CALL(void, __cdecl, 0x43e010, (void *))(o);
        return;
    }
    if (U32(o, 0x3c) == 0) {
        if (*(uint16_t *)U32(o, 0x4bc) == 0xffff) U32(o, 0x4bc) = 0x4b9dd8;
        RUN_STATE(o);
    }
}

/* 0x43dd20: spawn the effect task (0x43df80) on anim frames 0x91 / 0x9b, then run the state. */
void __cdecl re_Boss_State_DD20(uint8_t *o)
{
    int16_t ev = S16(o, 0x44);
    if (ev == 1) U8(o, 0xb) = 0;
    if (S16(o, 0x4c) == 0x91 && ev == 1) {
        U32(o, 0x18) = 0x43d6e666;
        int32_t last = (int32_t)S8(o, 0x4e5) - 1;
        uint8_t kind = 0;
        if (!(last > (int32_t)S8(o, 0x4cd))) {
            U32(o, 0x1c) = 0x400ccccd;
            U32(o, 0x20) = 0xc45c0000;
            kind = 2;
        }
        SPAWN_FX(o, kind);
        U32(o, 0x450) = 0x606c00;
    }
    if (S16(o, 0x4c) == 0x9b && S16(o, 0x44) == 0x11) {
        SPAWN_FX(o, (uint32_t)g_tickCounter & 1);
        U32(o, 0x450) = 0x606c00;
    }
    if (U32(o, 0x3c) == 0) RUN_STATE(o);
}

/* 0x43ddc0: event 0xc runs 0x43e010; when not busy switch to cmd 0x30 (death anim) with model 0x607960. */
void __cdecl re_Boss_State_DDC0(uint8_t *o)
{
    if (S16(o, 0x44) == 0xc) CALL(void, __cdecl, 0x43e010, (void *))(o);
    if (U32(o, 0x3c) == 0) {
        U8(o, 0x4f2) = 0xb;
        U32(o, 0x450) = 0x607960;
        U8(o, 8) = 0x30;
        S16(o, 0x4a) = 0xa1;
        SET_STATE_FN(o);
    }
}

/* 0x43de10: fold flags; if +0x519 set, flag 1 and install state 0x4b9e10. */
void __cdecl re_Boss_State_DE10(uint8_t *o)
{
    FOLD_FLAG(o);
    if (U8(o, 0x519) != 0) {
        U8(o, 0xb) = 1;
        U32(o, 0x4bc) = 0x4b9e10;
        RUN_STATE(o);
    }
}

/* 0x43de50: gauge update: clamp the s8 gauge at 0, scale by the float arg, and move the helper bytes. */
void __cdecl re_Boss_GaugeUpdate(float scale)
{
    int8_t g = B_GAUGE;
    if (g < 0) g = 0;
    B_GAUGE = g;
    float t = (float)(int32_t)g * scale;
    uint32_t bits;
    memcpy(&bits, &t, 4);
    int32_t n = CALL(int32_t, __cdecl, 0x40e990, (uint32_t))(bits);
    uint8_t h = B_G912;
    if (!((int32_t)h < n)) {
        B_G912 = (uint8_t)n;
        B_G915 = (uint8_t)(B_G915 + (uint8_t)(h - (uint8_t)n));
    }
}

/* 0x43dea0: gauge display: 0xff = hidden, else count the helper byte down and pass (+0x4cf912) to 0x4037b0. */
void __cdecl re_Boss_ShowGauge(uint8_t *o)
{
    (void)o;
    uint8_t a = B_G915;
    if (a == 0xff) {
        MEM(uint8_t, 0x44f3e8) = 0;
        return;
    }
    MEM(uint8_t, 0x44f3e8) = 1;
    if (a != 0) a--;
    B_G915 = a;
    CALL(void, __cdecl, 0x4037b0, (int))((int)(int8_t)a + (int)B_G912);
}

/* 0x43df80: allocate a 0x64-byte event task (callback 0x43e030) carrying table record idx (12 bytes at 0x4b7420). */
void __cdecl re_Boss_SpawnEffect(uint8_t *obj, uint32_t idx_)
{
    uint8_t cl = (uint8_t)idx_;
    int32_t idx = (int8_t)cl;
    uint8_t *p = CALL(uint8_t *, __cdecl, 0x426770, (uint32_t))(0x64);
    if (!p) return;
    uint8_t *q = (uint8_t *)U32(p, 4);
    U32(p, 8) = 0x43e030;
    p[0] = (uint8_t)((p[0] & 0xf) | 0x10);
    p[1] = 0xa;
    S16(q, 0) = 0;
    S16(q, 2) = 0;
    U8(q, 0x5c) = cl;
    S16(q, 0x58) = MEM(int16_t, 0x4b7426 + idx * 12);
    S16(q, 0x5a) = MEM(int16_t, 0x4b7424 + idx * 12);
    U32(q, 4) = MEM(uint32_t, 0x4b7420 + idx * 12);
    U32(q, 0x60) = MEM(uint32_t, 0x4b7428 + idx * 12);
    U32(q, 8) = (uint32_t)obj;
    U32(obj, 0x5cc) = (uint32_t)p;
}
