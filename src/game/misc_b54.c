/* Lane MISC batch misc-b54 (rec7-a / rec7-b / rec7-d pokes): 20 stage-object callbacks that only the unused stage spawn lists reach.
 *
 *  - 0x418e30..0x419130: a follower object (draws via Follower_UpdatePos) and a child that copies the pose of the stage object
 *    at +0x34 (g_stageObjs[variant]) and its matrix.
 *  - 0x41fba0..0x420a30: timed swinging gates.  Per-object tick: state byte at +8 steps through 0 (wait for a stage-timer value)
 *    -> 2 (swing the u16 angle at +0x27a down) -> 4 (swing it back) -> 6; state 6 either clears the active flag (0x80) or
 *    re-arms (state 0) and installs the next tick function.  Some wait in state 1/3 for the player slot (0x52bbe8 + slot*0x5d0)
 *    to reach phase 9.  Every one ends in Obj_DrawRotated (0x420d60).
 *  - 0x420c90: a gate that turns +-0x800 per tick between timer 0x927 and 0x92d.
 *  - 0x420df0/0x420e00/0x420eb0/0x420ee0/0x421040: init stubs and the "kicked body" object (0x420ee0): waits for the player phase,
 *    plays a sound, queues one force on the RigidBody (variants 0/1 only) and then runs Body_Update / facing / draw.
 * Timer compares: the stage timer is a u16.  Everything is clean C. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))

#define STAGE_TIMER  MEM(uint16_t, 0x4db8d8)
#define SOUND(c)         CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define DRAW_ROTATED(e)  CALL(void, __cdecl, 0x420d60, (void *))(e)
#define SET_FN(e, va)    (U32(e, 0x38) = (va))
#define SND_GATE         0xa01700ffu
/* player slot byte: [0x52bbe8 + (int8)[slotAddr] * 0x5d0] */
#define PLAYER_PHASE(slotAddr)  MEM(uint8_t, 0x52bbe8 + (int32_t)MEM(int8_t, slotAddr) * 0x5d0)
#define ACTIVE_OFF(e)    (U32(e, 0) &= 0xffffff7f)

/* 0x418e30 Obj_FollowerTick: follower position update */
void __cdecl re_Obj_FollowerTick(uint8_t *e)
{
    CALL(void, __cdecl, 0x438db0, (void *))(e);
}

/* 0x418e40 Obj_FollowerInit: type byte 0x2e, tick = Obj_FollowerTick, run it once */
void __cdecl re_Obj_FollowerInit(uint8_t *e)
{
    U8(e, 0xb) = 0x2e;
    SET_FN(e, 0x418e30);
    CALL(void, __cdecl, 0x418e30, (void *))(e);
}

/* 0x4190a0 Obj_CopyParentTick: copy pos (0x8c..0x94) and angles (0x278..0x27c) from the parent at +0x34, then push, load the
 * parent's matrix (+0x370), store it into ours, pop */
void __cdecl re_Obj_CopyParentTick(uint8_t *e)
{
    uint8_t *p = (uint8_t *)(uintptr_t)U32(e, 0x34);
    U32(e, 0x8c) = U32(p, 0x8c);
    U32(e, 0x90) = U32(p, 0x90);
    U32(e, 0x94) = U32(p, 0x94);
    U16(e, 0x278) = U16(p, 0x278);
    U16(e, 0x27a) = U16(p, 0x27a);
    U16(e, 0x27c) = U16(p, 0x27c);
    CALL(int, __cdecl, 0x441a90, (void))();                       /* Mat_Push */
    CALL(void, __cdecl, 0x441840, (void *))((uint8_t *)(uintptr_t)U32(e, 0x34) + 0x370);
    CALL(void, __cdecl, 0x4417c0, (void *))(e + 0x370);           /* Mat_GetCurrent */
    CALL(int, __cdecl, 0x441a70, (void))();                       /* Mat_Pop */
}

/* 0x419130 Obj_CopyParentInit: type byte 0x2a, parent = g_stageObjs[variant] (0x858 bytes each), tick = Obj_CopyParentTick */
void __cdecl re_Obj_CopyParentInit(uint8_t *e)
{
    SET_FN(e, 0x4190a0);
    U8(e, 0xb) = 0x2a;
    U32(e, 0x34) = 0x4dd160 + (int32_t)S8(e, 7) * 0x858;
    CALL(void, __cdecl, 0x4190a0, (void *))(e);
}

/* 0x41fba0 Obj_Gate41fba0: 0 -> 2 at timer 0x5a0 (sound), 2: angle -0x500 until <= 0x2000 (signed) -> 4, 4: +0x150 until >= 0x8000
 * -> 5, 5 -> 6 at 0x5c8, 6 clears the active flag */
void __cdecl re_Obj_Gate41fba0(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x5a0) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        int16_t a = (int16_t)(S16(e, 0x27a) - 0x500);
        S16(e, 0x27a) = a;
        if (a < 0x2001) U8(e, 8) = 4;
        break; }
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0x7fff) U8(e, 8) = 5;
        break; }
    case 5:
        if (STAGE_TIMER == 0x5c8) U8(e, 8) = 6;
        break;
    case 6:
        ACTIVE_OFF(e);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x41fc90 Obj_Gate41fc90: like 0x41fba0 with timer 0x5a2, -700 down, +0x500 back, 6 re-arms (state 0) and installs 0x41fd60 */
void __cdecl re_Obj_Gate41fc90(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x5a2) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        int16_t a = (int16_t)(S16(e, 0x27a) - 700);
        S16(e, 0x27a) = a;
        if (a < 0x2001) U8(e, 8) = 4;
        break; }
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x500);
        U16(e, 0x27a) = a;
        if (a > 0x7fff) U8(e, 8) = 6;
        break; }
    case 6:
        U8(e, 8) = 0;
        SET_FN(e, 0x41fd60);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x41fe60 Obj_Gate41fe60: 0 -> 1 at 0x5aa, 1 waits for player slot [0x52b339] phase 9 (sound) -> 2, 2: -0x500 to <= 0x2000 -> 3,
 * 3 -> 4 at 0x5ab, 4: +0x150 to >= 0x8000 -> 6, 6 re-arms and installs 0x41ff80 */
void __cdecl re_Obj_Gate41fe60(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x5aa) U8(e, 8)++;
        break;
    case 1:
        if (PLAYER_PHASE(0x52b339) == 9) { SOUND(SND_GATE); U8(e, 8)++; }
        break;
    case 2: {
        int16_t a = (int16_t)(S16(e, 0x27a) - 0x500);
        S16(e, 0x27a) = a;
        if (a < 0x2001) U8(e, 8)++;
        break; }
    case 3:
        if (STAGE_TIMER == 0x5ab) U8(e, 8)++;
        break;
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0x7fff) U8(e, 8) = 6;
        break; }
    case 6:
        U8(e, 8) = 0;
        SET_FN(e, 0x41ff80);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x420170 Obj_Gate420170: 0 -> 2 at 0x7a8 (sound), 2: -0x500 to <= 0x2000 -> 3, 3 -> 4 at 0x7e9, 4: +0x150 to >= 0x8000 -> 6,
 * 6 re-arms and installs 0x420260 */
void __cdecl re_Obj_Gate420170(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x7a8) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        int16_t a = (int16_t)(S16(e, 0x27a) - 0x500);
        S16(e, 0x27a) = a;
        if (a < 0x2001) U8(e, 8)++;
        break; }
    case 3:
        if (STAGE_TIMER == 0x7e9) U8(e, 8)++;
        break;
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0x7fff) U8(e, 8) = 6;
        break; }
    case 6:
        U8(e, 8) = 0;
        SET_FN(e, 0x420260);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x4203b0 Obj_Gate4203b0: 0 -> 2 at 0x7f0 (sound), 2: -0x500 to <= 0x2000 -> 3, 3 -> 4 at 0x82f, 4: +0x150 to >= 0x8000 -> 5,
 * 5 -> 6 at 0x852, 6 clears the active flag */
void __cdecl re_Obj_Gate4203b0(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x7f0) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        int16_t a = (int16_t)(S16(e, 0x27a) - 0x500);
        S16(e, 0x27a) = a;
        if (a < 0x2001) U8(e, 8)++;
        break; }
    case 3:
        if (STAGE_TIMER == 0x82f) U8(e, 8)++;
        break;
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0x7fff) U8(e, 8)++;
        break; }
    case 5:
        if (STAGE_TIMER == 0x852) U8(e, 8)++;
        break;
    case 6:
        ACTIVE_OFF(e);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x4204b0 Obj_Gate4204b0: 0 -> 1 at 0x76c, 1 waits for slot [0x52b341] phase 9 (sound) -> 2, 2: -0x500 until (u16) <= 0x6000 -> 3,
 * 3 waits for slot [0x52b349] phase 9 -> 4, 4: +0x150 until (u16) >= 0xc000 -> 5, 5 -> 6 at 0x780, 6 clears the active flag */
void __cdecl re_Obj_Gate4204b0(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x76c) U8(e, 8)++;
        break;
    case 1:
        if (PLAYER_PHASE(0x52b341) == 9) { SOUND(SND_GATE); U8(e, 8)++; }
        break;
    case 2: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) - 0x500);
        U16(e, 0x27a) = a;
        if (a < 0x6001) U8(e, 8)++;
        break; }
    case 3:
        if (PLAYER_PHASE(0x52b349) == 9) U8(e, 8)++;
        break;
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0xbfff) U8(e, 8)++;
        break; }
    case 5:
        if (STAGE_TIMER == 0x780) U8(e, 8)++;
        break;
    case 6:
        ACTIVE_OFF(e);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x420600 Obj_Gate420600: 0 -> 2 at 0x76c (sound), 2: -0x500 to (u16) <= 0x6000 -> 4, 4: +0x150 to >= 0xc000 -> 6,
 * 6 re-arms and installs 0x4206d0 */
void __cdecl re_Obj_Gate420600(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x76c) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) - 0x500);
        U16(e, 0x27a) = a;
        if (a < 0x6001) U8(e, 8) = 4;
        break; }
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0xbfff) U8(e, 8) = 6;
        break; }
    case 6:
        U8(e, 8) = 0;
        SET_FN(e, 0x4206d0);
        break;
    }
    DRAW_ROTATED(e);
}

/* Shared shape of 0x4207f0 / 0x420910: 0 -> 1 at 0x76c, 1 waits for the player slot byte at slotAddr (sound) -> 2, 2: -step to
 * (u16) <= 0x6000 -> 4, 4: +0x150 to >= 0xc000 -> 5, 5 -> 6 at 0x780, 6 clears the active flag */
static void gate_wait_slot(uint8_t *e, uint32_t slotAddr, uint16_t step)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x76c) U8(e, 8)++;
        break;
    case 1:
        if (PLAYER_PHASE(slotAddr) == 9) { SOUND(SND_GATE); U8(e, 8)++; }
        break;
    case 2: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) - step);
        U16(e, 0x27a) = a;
        if (a < 0x6001) U8(e, 8) = 4;
        break; }
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0xbfff) U8(e, 8)++;
        break; }
    case 5:
        if (STAGE_TIMER == 0x780) U8(e, 8)++;
        break;
    case 6:
        ACTIVE_OFF(e);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x4207f0 Obj_Gate4207f0: gate_wait_slot, slot [0x52b331], step 0x800 */
void __cdecl re_Obj_Gate4207f0(uint8_t *e) { gate_wait_slot(e, 0x52b331, 0x800); }

/* 0x420910 Obj_Gate420910: gate_wait_slot, slot [0x52b339], step 0x900 */
void __cdecl re_Obj_Gate420910(uint8_t *e) { gate_wait_slot(e, 0x52b339, 0x900); }

/* 0x420a30 Obj_Gate420a30: 0 -> 2 at 0x66a (sound), 2: -0x300 to (u16) <= 0x6000 -> 4, 4: +0x150 to >= 0xc000 -> 5,
 * 5 -> 6 once the timer is past 0x68a, 6 clears the active flag */
void __cdecl re_Obj_Gate420a30(uint8_t *e)
{
    switch (U8(e, 8)) {
    case 0:
        if (STAGE_TIMER == 0x66a) { SOUND(SND_GATE); U8(e, 8) = 2; }
        break;
    case 2: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) - 0x300);
        U16(e, 0x27a) = a;
        if (a < 0x6001) U8(e, 8) = 4;
        break; }
    case 4: {
        uint16_t a = (uint16_t)(U16(e, 0x27a) + 0x150);
        U16(e, 0x27a) = a;
        if (a > 0xbfff) U8(e, 8)++;
        break; }
    case 5:
        if (STAGE_TIMER > 0x68a) U8(e, 8)++;
        break;
    case 6:
        ACTIVE_OFF(e);
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x420c90 Obj_Gate420c90: 0 -> 2 at timer 0x927 (sound only when the variant byte is non-zero); 2: -> 6 once the timer is
 * >= 0x92d, and turns +0x800 (variant 0) or -0x800 (variant 1) per tick; 6 clears the active flag once the timer is >= 0x960 */
void __cdecl re_Obj_Gate420c90(uint8_t *e)
{
    uint8_t st = U8(e, 8);
    if (st == 0) {
        if (STAGE_TIMER == 0x927) {
            if (U8(e, 7) != 0) SOUND(SND_GATE);
            U8(e, 8) = 2;
        }
    } else if (st == 2) {
        if (STAGE_TIMER > 0x92c) U8(e, 8) = 6;
        if (S8(e, 7) == 0) U16(e, 0x27a) += 0x800;
        else if (S8(e, 7) == 1) U16(e, 0x27a) -= 0x800;
    } else if (st == 6) {
        if (STAGE_TIMER > 0x95f) ACTIVE_OFF(e);
    }
    DRAW_ROTATED(e);
}

/* 0x420df0 Obj_Init420df0: tick = 0x420e00 */
void __cdecl re_Obj_Init420df0(uint8_t *e)
{
    SET_FN(e, 0x420e00);
}

/* 0x420e00 Obj_Tick420e00: draw only (StageObj_Draw) */
void __cdecl re_Obj_Tick420e00(uint8_t *e)
{
    CALL(void, __cdecl, 0x41aec0, (void *))(e);
}

/* 0x420eb0 / 0x421040 Obj_InitBody*: RigidBody at +0x730 from a parameter block, tick = 0x420ee0 / 0x421070 */
void __cdecl re_Obj_InitBody420eb0(uint8_t *e)
{
    CALL(void, __cdecl, 0x404560, (void *, void *, const void *))(e, e + 0x730, (const void *)0x46b8a0);
    SET_FN(e, 0x420ee0);
}

void __cdecl re_Obj_InitBody421040(uint8_t *e)
{
    CALL(void, __cdecl, 0x404560, (void *, void *, const void *))(e, e + 0x730, (const void *)0x46b968);
    SET_FN(e, 0x421070);
}

/* 0x420ee0 Obj_KickBody: 0 waits for slot [0x52b339] phase 9 -> 1; 1 plays a sound and queues one force (+ application point) on
 * the body, which depends on the variant (0: sound 0xa01701ff, 1: 0xa01601ff; other variants play nothing and the original
 * passes uninitialised stack to Body_AddForce -- zeros here), resets +9 and -> 2; 2 counts +9 up and moves on when it exceeds 300
 * (+9 is a byte: never); 3 zeroes the three dwords at +0x17c..0x184.  Then Body_Update, facing flag, draw. */
void __cdecl re_Obj_KickBody(uint8_t *e)
{
    uint8_t *body = e + 0x730;
    switch (U8(e, 8)) {
    case 0:
        if (PLAYER_PHASE(0x52b339) == 9) U8(e, 8)++;
        break;
    case 1: {
        float force[3] = { 0, 0, 0 }, point[3] = { 0, 0, 0 };
        if (S8(e, 7) == 0) {
            const uint32_t f[3] = { 0xbe4ccccd, 0x40400000, 0xbfa66666 };
            const uint32_t p[3] = { 0x3f200000, 0x00000000, 0x3f400000 };
            __builtin_memcpy(force, f, 12); __builtin_memcpy(point, p, 12);
            SOUND(0xa01701ffu);
        } else if (S8(e, 7) == 1) {
            const uint32_t f[3] = { 0x3f99999a, 0x40400000, 0x3e99999a };
            const uint32_t p[3] = { 0x3f200000, 0xbdcccccd, 0x3f400000 };
            __builtin_memcpy(force, f, 12); __builtin_memcpy(point, p, 12);
            SOUND(0xa01601ffu);
        }
        CALL(void, __cdecl, 0x4041b0, (void *, const float *, const float *))(body, force, point);
        U8(e, 9) = 0;
        U8(e, 8)++;
        break; }
    case 2: {
        uint8_t n = U8(e, 9);
        U8(e, 9) = (uint8_t)(n + 1);
        if ((uint32_t)n > 300) U8(e, 8)++;
        break; }
    case 3:
        U32(e, 0x184) = 0;
        U32(e, 0x180) = 0;
        U32(e, 0x17c) = 0;
        break;
    }
    CALL(void, __cdecl, 0x404640, (void *, void *))(e, body);        /* Body_Update */
    CALL(void, __cdecl, 0x41b030, (void *))(e);                      /* StageObj_UpdateFacingFlag */
    CALL(void, __cdecl, 0x41bc40, (void *, void *))(e, body);        /* Obj_Draw41bc40 */
}
