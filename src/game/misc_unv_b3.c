/* Lane UNV batch unv-b3: 25 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x41dcf0, 0x422430..0x422bc0: stage objects with a RigidBody at +0x730 (debris / launch / ring-burst objects),
 *    0x41fd60..0x4206d0: five timed "door swing" state machines (angle +0x27a stepped by 0x100..0x800, gated by stage timer
 *    0x4db8d8 or by a player-slot state byte), all ending in Obj_DrawRotated (0x420d60).
 *  - 0x4234d0..0x4237f0: track-script commands of the second script engine (cursor at ctx+4, 0x10 or 0x20 bytes per command).
 *  - 0x4244e0, 0x424560: sparks spawn + the object that emits them (Effect_SpawnA / D).
 *  - 0x425640, 0x425a80: gun-lock menu toggle, HUD state 8 -> 0x10 cleanup.
 *  - 0x425d10, 0x425db0, 0x425e50: stage asset load sequences (CAMMOV, sound set, scene/texture/model pack queue).
 *  - 0x4273e0: draw a 20-part object, 0x4275d0..0x427770: tiny object states.
 *
 * Float code keeps the x87 grouping of the disassembly: expressions are evaluated in long double (excess-precision=standard)
 * and rounded to float only where the original stores.  Float constants are the exact bit patterns of the .rdata words (bitsf).
 * __ftol is the 64-bit fistp truncation, written as an (int64_t) cast.  Raw dwords that the original pushes without touching
 * the FPU (positions passed to Mat_Translate / Fx_SpawnRingBurst) are passed as uint32.  All 25 are real entries (16-aligned). */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include "sys.h"

#define P8(p, o)   MEM(uint8_t,  (uintptr_t)(p) + (o))
#define PS8(p, o)  MEM(int8_t,   (uintptr_t)(p) + (o))
#define P16(p, o)  MEM(uint16_t, (uintptr_t)(p) + (o))
#define PS16(p, o) MEM(int16_t,  (uintptr_t)(p) + (o))
#define P32(p, o)  MEM(uint32_t, (uintptr_t)(p) + (o))
#define PF(p, o)   MEM(float,    (uintptr_t)(p) + (o))

#define SND(code)  CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                    /* Snd_PlayCode */
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((a), (b), (c))
#define MAT_XFORM(x, y, z, out) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))((x), (y), (z), (out))
#define MAT_PUSH()  CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()   CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_ROTX(a) CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define MAT_ROTY(a) CALL(void, __cdecl, 0x441c00, (uint32_t))(a)
#define MAT_ROTZ(a) CALL(void, __cdecl, 0x441d00, (uint32_t))(a)
#define MAT_GETCUR(dst) CALL(void, __cdecl, 0x4417c0, (void *))(dst)
#define MAT_MULT(m)     CALL(void, __cdecl, 0x4418a0, (void *))(m)
#define DRAW_OBJECT(o)  CALL(void, __cdecl, 0x4421c0, (uint32_t))((uint32_t)(uintptr_t)(o)) /* R3d_DrawObject */
#define BODY_INIT(o, b, params) CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))((o), (b), (params))
#define BODY_UPDATE(o, b)       CALL(void, __cdecl, 0x404640, (void *, void *))((o), (b))
#define BODY_ADDFORCE(b, f, r)  CALL(void, __cdecl, 0x4041b0, (void *, const void *, const void *))((b), (f), (r))
#define OBJ_UPDATE_FACING(o)    CALL(void, __cdecl, 0x41b030, (void *))(o)
#define OBJ_DRAW_ROTATED(o)     CALL(void, __cdecl, 0x420d60, (void *))(o)
#define STAGEOBJ_DRAW(o)        CALL(void, __cdecl, 0x41aec0, (void *))(o)
#define FTOL(x) ((uint32_t)(int64_t)(x))   /* __ftol (0x448808): 64-bit truncating fistp, low dword */

static inline float bitsf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* ---------------------------------------------------------------- body objects */

/* 0x41dcf0: object with a RigidBody at +0x730 that "bursts" when the camera anchor (0x4db8b8/0x4db8c0 = x/z) gets within 5.0
 * (squared distance < 25.0): state 0 init (body from params 0x480f28, velocity *1.1 on x/z, random angular velocity from
 * 0x4ea204/0x4ea208, negated on odd ticks), state 1 waits for the burst (flag 0x80000000: part offsets + part velocities
 * from the 3-float step of the camera path 0x4db8d4[0..2] - [-4..-2], then debris falling 0x41b160 on parts 2..5),
 * state 2 clears flag 0x80.  Tail: swing pair, body update, facing flag, draw with parts. */
void __cdecl re_StageObj_BurstRun(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint32_t st = P8(o, 8);
    if (st == 0) {
        BODY_INIT(o, body, 0x480f28);
        PF(o, 0x17c) = PF(o, 0x17c) * bitsf(0x3f8ccccd);        /* 1.1f */
        PF(o, 0x184) = PF(o, 0x184) * bitsf(0x3f8ccccd);
        P32(body, 0x60) = 0xbb03126f;
        PF(body, 0x64) = MEM(float, 0x4ea204) * bitsf(0x3ca3d70a) + bitsf(0x3cf5c28f);   /* *0.02f + 0.03f */
        PF(body, 0x68) = MEM(float, 0x4ea208) * bitsf(0x3ca3d70a) + bitsf(0x3cf5c28f);
        if (MEM(uint32_t, 0x4cf168) & 1) {
            PF(body, 0x64) = -PF(body, 0x64);
            PF(body, 0x68) = -PF(body, 0x68);
        }
        SND(0xa01108ff);
        P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 1) {
        long double dx = (long double)PF(o, 0x8c) - MEM(float, 0x4db8b8);
        long double dz = (long double)PF(o, 0x94) - MEM(float, 0x4db8c0);
        long double d2 = dx * dx + dz * dz;
        int fall = (P32(o, 0) & 0x80000000u) != 0;
        if (d2 < (long double)bitsf(0x41c80000)) {            /* < 25.0 */
            if (!fall) {
                CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, 2, 5);           /* StageObj_ApplyPartOffsets */
                CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(o, 0x48b010, 2, 5); /* Obj_SetPartVel */
                P32(o, 0x1c) &= 0xfffffffbu;
                P32(o, 0) |= 0x80000000u;
                float *cam = (float *)(uintptr_t)MEM(uint32_t, 0x4db8d4);
                PF(o, 0x17c) = cam[0] - cam[-4];
                PF(o, 0x180) = cam[1] - cam[-3];
                PF(o, 0x184) = cam[2] - cam[-2];
                for (uint8_t i = 2; i <= 5; i++) {
                    uint32_t k = (uint32_t)i * 12;
                    PF(o, 0x17c + k) = PF(o, 0x17c + k) + PF(o, 0x17c);
                    PF(o, 0x180 + k) = PF(o, 0x180 + k) + PF(o, 0x180);
                    PF(o, 0x184 + k) = PF(o, 0x184 + k) + PF(o, 0x184);
                }
                SND(0xa01108ff);
            }
            fall = 1;     /* flag is set now: the original falls into the 0x41deba test */
        }
        if (fall)
            CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, P32(o, 0x24), 2, 5); /* Obj_PartsFall */
        if (P32(o, 0) & 0x40)
            P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 2) {
        P32(o, 0) &= 0xffffff7fu;
    }
    CALL(void, __cdecl, 0x41c670, (void *, uint32_t, uint32_t))(o, 2, 3);    /* StageObj_SwingPair */
    BODY_UPDATE(o, body);
    OBJ_UPDATE_FACING(o);
    CALL(void, __cdecl, 0x41d870, (void *, void *))(o, body);                /* StageObj_DrawWithParts */
}

/* ---------------------------------------------------------------- door swing state machines */
/* All five: state byte +8, sub-timer +9, swing angle (u16) +0x27a, stage timer = low word of 0x4db8d8.  Every path ends
 * in Obj_DrawRotated (0x420d60).  A cell test reads byte 0x52bbe8 + slot*0x5d0, slot = signed byte at the given address. */

static inline uint8_t cell_state(uint32_t slot_addr)
{
    int32_t slot = MEM(int8_t, slot_addr);
    return MEM(uint8_t, 0x52bbe8 + slot * 0x5d0);
}

/* 0x41fd60: timer 0x618 -> sound, swing -0x300/tick until <= 0x2000 (signed), wait 16 ticks, swing +0x100/tick until >= 0x8000,
 * timer 0x852, then clear flag 0x80. */
void __cdecl re_StageObj_DoorSeqA(uint8_t *o)
{
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0x618) { SND(0xa01700ff); P8(o, 8) = 2; }
        break;
    case 2: {
        int16_t v = (int16_t)(P16(o, 0x27a) - 0x300);
        P16(o, 0x27a) = (uint16_t)v;
        if (v <= 0x2000) { P8(o, 9) = 0; P8(o, 8) = (uint8_t)(st + 1); }
        break; }
    case 3: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t + 1);
        if (t >= 0xf) P8(o, 8) = 4;
        break; }
    case 4: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) + 0x100);
        P16(o, 0x27a) = v;
        if (v >= 0x8000) P8(o, 8) = (uint8_t)(st + 1);
        break; }
    case 5:
        if (MEM(uint16_t, 0x4db8d8) == 0x852) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 6:
        P32(o, 0) &= 0xffffff7fu;
        break;
    }
    OBJ_DRAW_ROTATED(o);
}

/* 0x41ff80: timer 0x705 -> sound, swing -0x500 until <= 0x2000 (signed), +0x100 until >= 0x8000, then state 0 and the
 * object's update pointer (+0x38) becomes StageObj_DoorSeqC (0x420050). */
void __cdecl re_StageObj_DoorSeqB(uint8_t *o)
{
    switch (P8(o, 8)) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0x705) { SND(0xa01700ff); P8(o, 8) = 2; }
        break;
    case 2: {
        int16_t v = (int16_t)(P16(o, 0x27a) - 0x500);
        P16(o, 0x27a) = (uint16_t)v;
        if (v <= 0x2000) P8(o, 8) = 4;
        break; }
    case 4: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) + 0x100);
        P16(o, 0x27a) = v;
        if (v >= 0x8000) P8(o, 8) = 6;
        break; }
    case 6:
        P8(o, 8) = 0;
        P32(o, 0x38) = 0x420050;
        break;
    }
    OBJ_DRAW_ROTATED(o);
}

/* 0x420050: timer 0x836, then wait until slot cell (slot byte 0x52b331) is 9 -> sound, swing -0x500 until <= 0x2000 (signed),
 * +0x150 until >= 0x8000, timer 0x852, clear flag 0x80. */
void __cdecl re_StageObj_DoorSeqC(uint8_t *o)
{
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0x836) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 1:
        if (cell_state(0x52b331) == 9) { SND(0xa01700ff); P8(o, 8) = (uint8_t)(P8(o, 8) + 1); }
        break;
    case 2: {
        int16_t v = (int16_t)(P16(o, 0x27a) - 0x500);
        P16(o, 0x27a) = (uint16_t)v;
        if (v <= 0x2000) P8(o, 8) = 4;
        break; }
    case 4: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) + 0x150);
        P16(o, 0x27a) = v;
        if (v >= 0x8000) P8(o, 8) = (uint8_t)(st + 1);
        break; }
    case 5:
        if (MEM(uint16_t, 0x4db8d8) == 0x852) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 6:
        P32(o, 0) &= 0xffffff7fu;
        break;
    }
    OBJ_DRAW_ROTATED(o);
}

/* 0x420260: like DoorSeqC with two cell waits (slot bytes 0x52b359 then 0x52b361) around the swing-down. */
void __cdecl re_StageObj_DoorSeqD(uint8_t *o)
{
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0x836) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 1:
        if (cell_state(0x52b359) == 9) { SND(0xa01700ff); P8(o, 8) = (uint8_t)(P8(o, 8) + 1); }
        break;
    case 2: {
        int16_t v = (int16_t)(P16(o, 0x27a) - 0x500);
        P16(o, 0x27a) = (uint16_t)v;
        if (v <= 0x2000) P8(o, 8) = (uint8_t)(st + 1);
        break; }
    case 3:
        if (cell_state(0x52b361) == 9) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 4: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) + 0x150);
        P16(o, 0x27a) = v;
        if (v >= 0x8000) P8(o, 8) = (uint8_t)(st + 1);
        break; }
    case 5:
        if (MEM(uint16_t, 0x4db8d8) == 0x852) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 6:
        P32(o, 0) &= 0xffffff7fu;
        break;
    }
    OBJ_DRAW_ROTATED(o);
}

/* 0x4206d0: wait for cell (slot byte 0x52b341) == 9, 8-tick delay (timer +9 > 6) -> sound, swing -0x800 until <= 0x7b00
 * (unsigned), +0x800 until >= 0xc000, timer 0x780, clear flag 0x80.  State 3 is unused. */
void __cdecl re_StageObj_DoorSeqE(uint8_t *o)
{
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0:
        if (cell_state(0x52b341) == 9) { P8(o, 9) = 0; P8(o, 8) = (uint8_t)(st + 1); }
        break;
    case 1: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t + 1);
        if (t > 6) { SND(0xa01700ff); P8(o, 8) = (uint8_t)(P8(o, 8) + 1); }
        break; }
    case 2: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) - 0x800);
        P16(o, 0x27a) = v;
        if (v <= 0x7b00) P8(o, 8) = 4;
        break; }
    case 4: {
        uint16_t v = (uint16_t)(P16(o, 0x27a) + 0x800);
        P16(o, 0x27a) = v;
        if (v >= 0xc000) P8(o, 8) = (uint8_t)(st + 1);
        break; }
    case 5:
        if (MEM(uint16_t, 0x4db8d8) == 0x780) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 6:
        P32(o, 0) &= 0xffffff7fu;
        break;
    }
    OBJ_DRAW_ROTATED(o);
}

/* ---------------------------------------------------------------- launch object (0x422430 / 0x422590 / 0x422660) */

/* 0x422430: init: body from params 0x46b1d0; matrix chain RotY(0x4000), RotZ(+0x27c), RotX(+0x278), RotY(+0x27a) is used to
 * transform the offset (0, -0.58, 0) into world space (added to the position), body +0 / +0x30 get the matrix and its inverse
 * rotation; then a random force (4ea200..208 * 0.2 - 0.1, z uses 4ea208) is applied at body point (ftol(4ea200 * 65536) & 7),
 * update pointer +0x38 = 0x422590 and run it. */
void __cdecl re_StageObj_LaunchInit(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    float v[3];
    BODY_INIT(o, body, 0x46b1d0);
    CALL(int, __cdecl, 0x441ac0, (void))();                    /* Mat_PushUnit */
    MAT_ROTY(0x4000);
    MAT_ROTZ(P16(o, 0x27c));
    MAT_ROTX(P16(o, 0x278));
    MAT_ROTY(P16(o, 0x27a));
    MAT_PUSH();
    MAT_XFORM(0, 0xbf147ae1, 0, v);
    MAT_POP();
    MAT_GETCUR(body);
    CALL(void, __cdecl, 0x441f00, (void))();                   /* Mat_InvertRotation */
    MAT_GETCUR(body + 0x30);
    MAT_POP();
    PF(o, 0x8c) = PF(o, 0x8c) + v[0];
    PF(o, 0x90) = PF(o, 0x90) + v[1];
    PF(o, 0x94) = PF(o, 0x94) + v[2];
    v[0] = MEM(float, 0x4ea200) * bitsf(0x3e4ccccd) - bitsf(0x3dcccccd);       /* *0.2f - 0.1f */
    v[1] = MEM(float, 0x4ea204) * bitsf(0x3e4ccccd) - bitsf(0x3dcccccd);
    v[2] = MEM(float, 0x4ea208) * bitsf(0x3e4ccccd) - bitsf(0x3dcccccd);
    uint32_t idx = FTOL(MEM(float, 0x4ea200) * bitsf(0x47800000));            /* 65536.0f */
    BODY_ADDFORCE(body, v, body + 0x84 + (idx & 7) * 12);
    P32(o, 0x38) = 0x422590;
    CALL(void, __cdecl, 0x422590, (void *))(o);
}

/* 0x422590: when the asset test 0x41b770 succeeds: random kick (ftol(4ea200 * 65536) & 7 body point, force = body+0xe4) and
 * sound; then bounds clamp 0x422660, body update, facing flag, and draw (translate to position, body matrix, +0x370 saved,
 * model unless flag 0x40 / mode bit 1 clear). */
void __cdecl re_StageObj_LaunchRun(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint8_t ready = CALL(uint8_t, __cdecl, 0x41b770, (void *))(o);            /* Obj_Test41b770 */
    if (ready) {
        uint32_t idx = FTOL(MEM(float, 0x4ea200) * bitsf(0x47800000));
        BODY_ADDFORCE(body, body + 0xe4, body + 0x84 + (idx & 7) * 12);
        SND(0xa01800ff);
    }
    CALL(void, __cdecl, 0x422660, (void *, void *))(o, body);
    BODY_UPDATE(o, body);
    OBJ_UPDATE_FACING(o);
    MAT_PUSH();
    MAT_TRANSLATE(P32(o, 0x8c), P32(o, 0x90), P32(o, 0x94));
    MAT_MULT(body);
    MAT_GETCUR(o + 0x370);
    if (!(P32(o, 0) & 0x40) && (P32(o, 0x18) & 1))
        DRAW_OBJECT(P32(o, 0x3c));
    MAT_POP();
}

/* 0x422660: clamp/bounce.  All compares are on the raw float bit patterns (unsigned), as the original does:
 * x (+0x8c) kept between bits 0xbf800000 and 0xc0800000; z (+0x94) below bits 0xc24d7ae1 sets +0x24 = 0xc02ae148; above
 * 0xc26b1eb8 clamps z, halves velocity x/y and flips+halves velocity z, and flips+doubles the body angular rates +0x60..0x68. */
void __cdecl re_StageObj_LaunchClamp(uint8_t *o, uint8_t *body)
{
    if (P32(o, 0x8c) > 0xc0800000u) P32(o, 0x8c) = 0xc0800000u;
    if (P32(o, 0x8c) < 0xbf800000u) P32(o, 0x8c) = 0xbf800000u;
    if (P32(o, 0x94) < 0xc24d7ae1u) P32(o, 0x24) = 0xc02ae148u;
    if (P32(o, 0x94) > 0xc26b1eb8u) {
        PF(o, 0x17c) = PF(o, 0x17c) * bitsf(0x3f000000);
        PF(o, 0x180) = PF(o, 0x180) * bitsf(0x3f000000);
        P32(o, 0x94) = 0xc26b1eb8u;
        PF(o, 0x184) = -(PF(o, 0x184) * bitsf(0x3f000000));
        PF(body, 0x60) = -(PF(body, 0x60) * bitsf(0x40000000));
        PF(body, 0x68) = -(PF(body, 0x68) * bitsf(0x40000000));
        PF(body, 0x64) = -(PF(body, 0x64) * bitsf(0x40000000));
    }
}

/* 0x422bc0: ring-burst debris object.  State 0: body from params 0x46bac0, flip velocity y, body angular rates = the three
 * u16 angle rates (+0x2f0/+0x2f2/+0x2f4, as signed) * 2pi/65536, Fx_SpawnRingBurst(x, +0x24, z), two sounds (the first is
 * table 0x476708[(int16)stage[0x18]]), update pointer +0x40 = 0x678d20.  State 1 (193 ticks): spin parts (flag 0x80000000
 * set: +0x286 += 0x1000 or 0x4000 depending on the sign of y of point (0,2,6) in camera space; else +0x28a += 0x4000) and
 * run Obj_PartsFall on part 3 or 2; from tick 0xa1 on, blink flag word +0x18 = (tick&1)*7.  State 2 clears flag 0x80.
 * Always: byte 0x52b468 = 0, body update, facing flag, draw with parts. */
void __cdecl re_StageObj_BurstFall(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint32_t st = P8(o, 8);
    if (st == 0) {
        BODY_INIT(o, body, 0x46bac0);
        PF(o, 0x180) = -PF(o, 0x180);
        PF(body, 0x60) = (float)(int32_t)PS16(o, 0x2f0) * bitsf(0x38c90fdb);
        PF(body, 0x64) = (float)(int32_t)PS16(o, 0x2f2) * bitsf(0x38c90fdb);
        PF(body, 0x68) = (float)(int32_t)PS16(o, 0x2f4) * bitsf(0x38c90fdb);
        CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(P32(o, 0x8c), P32(o, 0x24), P32(o, 0x94));  /* Fx_SpawnRingBurst */
        uint32_t stage = MEM(uint32_t, 0x4cf164);
        SND(MEM(uint32_t, 0x476708 + (int32_t)PS16(stage, 0x18) * 4));
        SND(0xa01108ff);
        P32(o, 0x40) = 0x678d20;
        P8(o, 9) = 0;
        P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 1) {
        uint32_t part;
        if (P32(o, 0) & 0x80000000u) {
            float v[3];
            MAT_PUSH();
            CALL(void, __cdecl, 0x441840, (const void *))((const void *)0x4db940);     /* Camera_CopyToRender */
            MAT_MULT(o + 0x3a0);
            MAT_XFORM(0, 0x40000000, 0x40c00000, v);
            MAT_POP();
            uint32_t yb;
            memcpy(&yb, &v[1], 4);
            if (yb > 0x80000000u) P16(o, 0x286) = (uint16_t)(P16(o, 0x286) + 0x1000);
            else                  P16(o, 0x286) = (uint16_t)(P16(o, 0x286) + 0x4000);
            part = 3;
        } else {
            P16(o, 0x28a) = (uint16_t)(P16(o, 0x28a) + 0x4000);
            part = 2;
        }
        CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, P32(o, 0x24), part, part);
        uint8_t t = P8(o, 9);
        if (t > 0xa0) P32(o, 0x18) = (uint32_t)(t & 1) * 7;
        P8(o, 9) = (uint8_t)(t + 1);
        if (t > 0xbe) P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
    } else if (st == 2) {
        P32(o, 0) &= 0xffffff7fu;
    }
    MEM(uint8_t, 0x52b468) = 0;
    BODY_UPDATE(o, body);
    OBJ_UPDATE_FACING(o);
    CALL(void, __cdecl, 0x41d870, (void *, void *))(o, body);                /* StageObj_DrawWithParts */
}

/* ---------------------------------------------------------------- track script commands (second engine: cursor = ctx+4) */

/* 0x4234d0: +0x26c/+0x270/+0x274 = dwords at cursor+0xc, +0x14, +0x1c; cursor += 0x20. */
void __cdecl re_TrackCmd2_SetAccel(uint8_t *o, uint8_t *ctx)
{
    P32(o, 0x26c) = P32(P32(ctx, 4), 0xc);
    P32(o, 0x270) = P32(P32(ctx, 4), 0x14);
    P32(o, 0x274) = P32(P32(ctx, 4), 0x1c);
    P32(ctx, 4) += 0x20;
}

/* 0x423530: u16 +0x2f0 = low word of the dword at cursor+8; cursor += 0x10. */
void __cdecl re_TrackCmd2_SetAngRateX(uint8_t *o, uint8_t *ctx)
{
    P16(o, 0x2f0) = (uint16_t)P32(P32(ctx, 4), 8);
    P32(ctx, 4) += 0x10;
}

/* 0x423610: u16 +0x27a (heading) = low word of the dword at cursor+8; cursor += 0x10. */
void __cdecl re_TrackCmd2_SetHeading(uint8_t *o, uint8_t *ctx)
{
    P16(o, 0x27a) = (uint16_t)P32(P32(ctx, 4), 8);
    P32(ctx, 4) += 0x10;
}

/* 0x4237f0: stop: velocity (+0x17c..0x184), +0x26c..0x274 and ctx+0x2c cleared; angles +0x278/+0x27c, rates +0x2f0..0x2f4 and
 * +0x368..0x36c zeroed (the u16 at +0x27a is NOT cleared); cursor += 8. */
void __cdecl re_TrackCmd2_Stop(uint8_t *o, uint8_t *ctx)
{
    P32(o, 0x180) = 0;
    P32(o, 0x184) = 0;
    P32(o, 0x17c) = 0;
    P32(o, 0x274) = 0;
    P32(o, 0x270) = 0;
    P32(o, 0x26c) = 0;
    P32(ctx, 0x2c) = 0;
    P16(o, 0x27c) = 0;
    P16(o, 0x278) = 0;
    P16(o, 0x2f4) = 0;
    P16(o, 0x2f2) = 0;
    P16(o, 0x2f0) = 0;
    P16(o, 0x36c) = 0;
    P16(o, 0x36a) = 0;
    P16(o, 0x368) = 0;
    P32(ctx, 4) += 8;
}

/* ---------------------------------------------------------------- spark emitter */

/* 0x4244e0: if the player block pointer 0x4db984 is non-zero: vector (0, 0.61, rand*5.3-2.65) (rand = float 0x4ea200) and,
 * by object state (+8) 2 -> Effect_SpawnA(o, arg, &vec, 0x10), 3 -> Effect_SpawnD(o, arg, &vec, 0x10). */
void __cdecl re_StageObj_EmitSparks(uint8_t *o, uint32_t arg)
{
    float vec[3];
    if (MEM(uint32_t, 0x4db984) == 0) return;
    vec[0] = 0;
    vec[1] = bitsf(0x3f1c28f6);
    vec[2] = MEM(float, 0x4ea200) * bitsf(0x40a9999a) - bitsf(0x4029999a);   /* *5.3f - 2.65f */
    uint8_t st = P8(o, 8);
    if (st == 2)      CALL(void, __cdecl, 0x413260, (void *, uint32_t, void *, uint32_t))(o, arg, vec, 0x10);
    else if (st == 3) CALL(void, __cdecl, 0x413780, (void *, uint32_t, void *, uint32_t))(o, arg, vec, 0x10);
}

/* 0x424560: spark-shower object (4 states).  State 0: count up to (o[4]*2+2)*15 ticks (drawing), 1: setup (flags 3, part
 * offsets, body from params 0x4b6d58, model 0x656e40; o[7]==3 / 4 pick the initial force + sound, any other value passes
 * UNINITIALISED stack to Body_AddForce in the original, written here as zeros; then velocity cleared, ring burst, timer 0x8a),
 * 2: flag |= 2, sparks every 8 ticks, on flag 0x40 clear velocity + body rates and advance, then FALLS THROUGH into 3:
 * sparks every 16 ticks, body update, draw with shadow. */
void __cdecl re_StageObj_SparkShower(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0: {
        uint8_t t = (uint8_t)(P8(o, 9) + 1);
        P8(o, 9) = t;
        if ((int32_t)(((uint32_t)P8(o, 4) * 2 + 2) * 15) < (int32_t)t)
            P8(o, 8) = (uint8_t)(st + 1);
        STAGEOBJ_DRAW(o);
        return; }
    case 1: {
        uint32_t f[3] = { 0, 0, 0 };     /* force; original leaves f[0], f[2] stale unless o[7] is 3 or 4 */
        uint32_t r[3] = { 0, 0x3f333333, 0x3fe66666 };   /* application point; r[0] is stale in the same cases */
        P32(o, 0x18) = 3;
        CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, 2, 7);    /* StageObj_ApplyPartOffsets */
        BODY_INIT(o, body, 0x4b6d58);
        P32(o, 0x3c) = 0x656e40;
        int32_t kind = PS8(o, 7);
        if (kind == 3) {
            f[0] = 0x4377c396; f[2] = 0x4328ea7f; r[0] = 0xbefae148;
            SND(0xa01108ff);
        } else if (kind == 4) {
            f[0] = 0xc38ea937; f[2] = 0xc2b873b6; r[0] = 0x3efae148;
            SND(0xa01108ff);
        }
        BODY_ADDFORCE(body, f, r);
        P32(o, 0x17c) = 0;
        P32(o, 0x180) = 0;
        P32(o, 0x184) = 0;
        CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(P32(o, 0x8c), 0xc1200000, P32(o, 0x94));
        P8(o, 9) = 0x8a;
        P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
        STAGEOBJ_DRAW(o);
        return; }
    case 2: {
        P32(o, 0x18) |= 2;
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t + 1);
        if ((t & 7) == 0)
            CALL(void, __cdecl, 0x4244e0, (void *, void *))(o, body);
        if (P32(o, 0) & 0x40) {
            for (int i = 0; i < 3; i++) {
                P32(o, 0x17c + i * 4) = 0;
                P32(body, 0x60 + i * 4) = 0;
            }
            P8(o, 8)++;
        }
    }   /* fall through */
    case 3: {
        uint8_t t = P8(o, 9);
        P8(o, 9) = (uint8_t)(t + 1);
        if ((t & 0xf) == 0)
            CALL(void, __cdecl, 0x4244e0, (void *, void *))(o, body);
        BODY_UPDATE(o, body);
        CALL(void, __cdecl, 0x41ba70, (void *, void *))(o, body);                /* StageObj_DrawWithShadow2 */
        return; }
    default:
        return;
    }
}

/* ---------------------------------------------------------------- misc UI / loaders */

/* 0x425640: if the gun-lock bit 0x80 of byte 0x52b8fe is set and the signed byte g_gunLockMask (0x4dcdb9) is > 0: negate it
 * and set mode word 0x4cf120 = 9. */
void __cdecl re_Mode_GunLockToggle(void)
{
    if ((MEM(uint8_t, 0x52b8fe) & 0x80) && MEM(int8_t, 0x4dcdb9) > 0) {
        int8_t v = MEM(int8_t, 0x4dcdb9);
        MEM(uint16_t, 0x4cf120) = 9;
        MEM(int8_t, 0x4dcdb9) = (int8_t)-v;
    }
}

/* 0x425a80: HUD record p (byte +1 == 8 only): when word 0x4dcdda == 0: p[1] = 0x10, blank the player's text column, stage
 * number icon 1, clear the weapon icon cell p+0x3c; when == 0x59: port menu rows + stage number icon 1. */
void __cdecl re_Hud_StateEightStep(uint8_t *p)
{
    if (P8(p, 1) == 8) {
        uint16_t w = MEM(uint16_t, 0x4dcdda);
        if (w == 0) {
            P8(p, 1) = 0x10;
            CALL(void, __cdecl, 0x410660, (void *))(p);                  /* Hud_ClearPlayerText */
            CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);                /* Hud_StageNumber */
            CALL(void, __cdecl, 0x4104e0, (uint32_t))(P32(p, 0x3c));     /* Hud_WeaponIconClear */
        } else if (w == 0x59) {
            CALL(void, __cdecl, 0x40f430, (void *))(p);                  /* Hud_DrawPortMenuRows */
            CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
        }
    }
}

#define QUEUE_PUSH(fn, arg) CALL(void, __cdecl, 0x41a7c0, (uint32_t, uint32_t))((fn), (arg))   /* Asset_QueuePush */

/* 0x425d10: stage load sequence: CAMMOV 2, sound set 4, queue scene 2 / texture pack 4 / model pack 4. */
void __cdecl re_Stage_QueueLoadsA(void)
{
    CALL(void, __cdecl, 0x41a660, (uint32_t))(2);                        /* Asset_LoadCamMov */
    CALL(void, __cdecl, 0x41a690, (uint32_t))(4);                        /* Asset_LoadSoundSet */
    QUEUE_PUSH(0x41a6d0, 2);                                             /* Asset_LoadScene */
    QUEUE_PUSH(0x40a630, 4);                                             /* Tex_LoadPack */
    QUEUE_PUSH(0x41a610, 4);                                             /* Asset_LoadModelPack */
}

/* 0x425db0: CAMMOV 4, sound set 6, queue scene 4 / texture pack 9 / model pack 9. */
void __cdecl re_Stage_QueueLoadsB(void)
{
    CALL(void, __cdecl, 0x41a660, (uint32_t))(4);
    CALL(void, __cdecl, 0x41a690, (uint32_t))(6);
    QUEUE_PUSH(0x41a6d0, 4);
    QUEUE_PUSH(0x40a630, 9);
    QUEUE_PUSH(0x41a610, 9);
}

/* 0x425e50: CAMMOV 8, sound set 9, queue scene 8 / texture pack 0xe, Scene_SwitchSimple(4), queue model pack 0xe. */
void __cdecl re_Stage_QueueLoadsC(void)
{
    CALL(void, __cdecl, 0x41a660, (uint32_t))(8);
    CALL(void, __cdecl, 0x41a690, (uint32_t))(9);
    QUEUE_PUSH(0x41a6d0, 8);
    QUEUE_PUSH(0x40a630, 0xe);
    CALL(void, __cdecl, 0x401eb0, (uint32_t))(4);                        /* Scene_SwitchSimple */
    QUEUE_PUSH(0x41a610, 0xe);
}

/* 0x4273e0: draw an object with up to 20 attached parts: push, translate to (+0x8c,+0x90,+0x94), RotX(+0x278) RotY(+0x27a)
 * RotZ(+0x27c), save the matrix to +0x370, draw the model +0x3c; then for part i = 1..20 whose bit i is set in the flag word
 * +0x18: push, translate to the part offset (+0x98 + 12*(i-1)), RotX(u16 at +0x27e + 6*(i-1)), draw model +0x40 + 4*(i-1), pop. */
void __cdecl re_StageObj_DrawPartsRot(uint8_t *o)
{
    MAT_PUSH();
    MAT_TRANSLATE(P32(o, 0x8c), P32(o, 0x90), P32(o, 0x94));
    MAT_ROTX(P16(o, 0x278));
    MAT_ROTY(P16(o, 0x27a));
    MAT_ROTZ(P16(o, 0x27c));
    MAT_GETCUR(o + 0x370);
    DRAW_OBJECT(P32(o, 0x3c));
    for (uint32_t i = 1; i <= 0x14; i++) {
        if (P32(o, 0x18) & (1u << i)) {
            MAT_PUSH();
            MAT_TRANSLATE(P32(o, 0x98 + (i - 1) * 12), P32(o, 0x9c + (i - 1) * 12), P32(o, 0xa0 + (i - 1) * 12));
            MAT_ROTX(P16(o, 0x27e + (i - 1) * 6));
            DRAW_OBJECT(P32(o, 0x40 + (i - 1) * 4));
            MAT_POP();
        }
    }
    MAT_POP();
}

/* 0x4275d0: flags +0x18 = 0x1ec3, update pointer +0x38 = StageObj_ZDrift19 (0x4275f0), sound 0xa01b04ff. */
void __cdecl re_StageObj_ZDriftInit(uint8_t *o)
{
    P32(o, 0x18) = 0x1ec3;
    P32(o, 0x38) = 0x4275f0;
    SND(0xa01b04ff);
}

/* 0x4275f0: z (+0x94) += 1.9f, StageObj_Draw. */
void __cdecl re_StageObj_ZDrift19(uint8_t *o)
{
    PF(o, 0x94) = PF(o, 0x94) + bitsf(0x3ff33333);
    STAGEOBJ_DRAW(o);
}

/* 0x427770: z (+0x94) += 0.9f, StageObj_Draw. */
void __cdecl re_StageObj_ZDrift09(uint8_t *o)
{
    PF(o, 0x94) = PF(o, 0x94) + bitsf(0x3f666666);
    STAGEOBJ_DRAW(o);
}
