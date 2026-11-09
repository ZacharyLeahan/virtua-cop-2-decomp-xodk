/* Lane MISC batch misc-b25 (coverage-driven): stage-object update callbacks in 0x420b20..0x422b b0.
 *
 * All of these are per-object tick functions: `e` is a stage object (bytes: +0 u32 flags, +6 part count, +7 variant (0/1/2),
 * +8 state byte, +9 counter byte, +0x18 u32 phase mask, +0x24/+0x8c/+0x90/+0x94 floats, +0x27a/+0x27c u16 rotation angles,
 * +0x370 matrix, +0x730 animation record).  The stage timer is the u16 at 0x4db8d8 (g_stageTimer).  Flag bit 7 (0x80) of the
 * object is "active": state 6 of the timed gates clears it.  Several of the scripted ones end with the common draw/update tail
 * Obj_DrawRotated (0x420d60).
 * x87: the originals compute `float = float op float` in extended precision and round once at the store, which is what
 * excess-precision=standard gives for plain C float expressions; the compare-before-store patterns use long double. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)     MEM(float, a)

#define STAGE_TIMER  MEM(uint16_t, 0x4db8d8)
#define STAGE_PTR    MEM(uint8_t *, 0x4cf164)
#define STAGE_IS7()  (*(uint16_t *)(STAGE_PTR + 0x18) == 7)

#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_ROTY(a)       CALL(void, __cdecl, 0x441c00, (uint32_t))(a)
#define MAT_ROTX(a)       CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define MAT_ROTZ(a)       CALL(void, __cdecl, 0x441d00, (uint32_t))(a)
#define MAT_APPLY(m)      CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define DRAW_OBJECT(p)    CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define SOUND(c)          CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)

#define OBJ_UPDATE(e)     CALL(void, __cdecl, 0x41b030, (void *))(e)        /* integrate / animate the object */
#define OBJ_READY(e)      CALL(uint8_t, __cdecl, 0x41b770, (void *))(e)      /* per-tick "asset ready" test */
#define OBJ_AFTER(e)      CALL(void, __cdecl, 0x41bfa0, (void))()
#define OBJ_TAIL(e)       CALL(void, __cdecl, 0x41aec0, (void *))(e)
#define DRAW_ROTATED(e)   CALL(void, __cdecl, 0x420d60, (void *))(e)

/* player slot byte used by the "wait until the player reaches this phase" states: [0x52bbe8 + slot * 0x5d0] == 9 */
#define PLAYER_PHASE(slotAddr)  MEM(uint8_t, 0x52bbe8 + (int32_t)MEM(int8_t, slotAddr) * 0x5d0)

/* 0x420b20 Obj_SwingTimed_A: 0 -> 2 at stage timer 0x6ce, 2 -> 5 at 0x6e2 (turning -0x400 per tick), 5 -> 6 at 0x6f4, 6 clears
 * the active flag; always rotates by the angle at +0x27a and draws the object. */
void __cdecl re_Obj_SwingTimed_A(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        if (STAGE_TIMER == 0x6ce) e[8] = 2;
        break;
    case 2:
        if (STAGE_TIMER == 0x6e2) e[8] = 5;
        U16(e, 0x27a) -= 0x400;
        break;
    case 5:
        if (STAGE_TIMER == 0x6f4) e[8] = 6;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    MAT_PUSH();
    MAT_TRANS(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
    /* the original pushes ecx = (y bits & 0xffff0000) | angle */
    MAT_ROTY((U32(e, 0x90) & 0xffff0000u) | U16(e, 0x27a));
    MAT_APPLY(e + 0x370);
    DRAW_OBJECT(U32(e, 0x3c));
    MAT_POP();
}

/* 0x420bf0 Obj_SwingTimed_B: 0 -> 2 at timer 0x55a; 2 swings by -0x150 (variant 0) or +0x150 (variant 1) per tick and goes to 6
 * once the timer reaches 0x574; 6 clears the active flag.  Ends in Obj_DrawRotated. */
void __cdecl re_Obj_SwingTimed_B(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        if (STAGE_TIMER == 0x55a) e[8] = 2;
        break;
    case 2:
        if (STAGE_TIMER >= 0x574) e[8] = 6;
        if (S8(e, 7) == 0) U16(e, 0x27a) -= 0x150;
        else if (S8(e, 7) == 1) U16(e, 0x27a) += 0x150;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x420d60 Obj_DrawRotated: common tail of the swinging gates: update the object, draw it translated and rotated about Y by +0x27a
 * (unless hidden by flag 0x40 or bit 0 of +0x18 is clear), then run the ready-test follow-up 0x41bfa0. */
void __cdecl re_Obj_DrawRotated(uint8_t *e)
{
    OBJ_UPDATE(e);
    if (!(U32(e, 0) & 0x40) && (U32(e, 0x18) & 1)) {
        MAT_PUSH();
        MAT_TRANS(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
        MAT_ROTY((U32(e, 0x90) & 0xffff0000u) | U16(e, 0x27a));
        MAT_APPLY(e + 0x370);
        DRAW_OBJECT(U32(e, 0x3c));
        MAT_POP();
    }
    if (OBJ_READY(e))
        OBJ_AFTER(e);
}

/* 0x420e10 Obj_SlideTimed: 0 -> 1 at timer 0x339; 1 slides x -= K, z -= K per tick until 0x34d (-> 2).  For timers 0x313..0x356
 * the hidden flag 0x40 is forced clear (object shown, not updated); otherwise the normal update runs.  Draws via 0x41bb90 unless hidden. */
void __cdecl re_Obj_SlideTimed(uint8_t *e)
{
    if (e[8] == 0) {
        if (STAGE_TIMER == 0x339) e[8]++;
    } else if (e[8] == 1) {
        if (STAGE_TIMER == 0x34d) e[8]++;
        FL(e, 0x8c) = FL(e, 0x8c) - KF(0x44d654);
        FL(e, 0x94) = FL(e, 0x94) - KF(0x44d618);
    }
    if (STAGE_TIMER >= 0x313 && STAGE_TIMER < 0x357)
        U32(e, 0) &= 0xffffffbf;
    else
        OBJ_UPDATE(e);
    if (!(U32(e, 0) & 0x40))
        CALL(void, __cdecl, 0x41bb90, (void *, uint32_t))(e, 0);
}

/* 0x4211e0 Obj_Gate_A: wait for timer 0x5a5, count 10 ticks (sound), spin -0x800/tick until the angle is <= 0x3000, wait for the
 * player-slot (0x52b369) phase byte to hit 9 (sound), spin +0x100/tick until >= 0x8000, wait for timer 0x780, then deactivate. */
void __cdecl re_Obj_Gate_A(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        if (STAGE_TIMER == 0x5a5) { e[9] = 0; e[8]++; }
        break;
    case 1: {
        uint8_t c = e[9];
        e[9] = c + 1;
        if (c == 10) { SOUND(0xa01805ff); e[8]++; }
        break;
    }
    case 2: {
        uint16_t v = U16(e, 0x27a) - 0x800;
        U16(e, 0x27a) = v;
        if (v <= 0x3000) e[8]++;
        break;
    }
    case 3:
        if (PLAYER_PHASE(0x52b369) == 9) { SOUND(0xa01805ff); e[8]++; }
        break;
    case 4: {
        uint16_t v = U16(e, 0x27a) + 0x100;
        U16(e, 0x27a) = v;
        if (v >= 0x8000) e[8]++;
        break;
    }
    case 5:
        if (STAGE_TIMER >= 0x780) e[8]++;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x421330 Obj_Gate_B: wait timer 0x5a5; wait slot 0x52b341 phase 9 (sound); angle +0x800/tick until >= 0x2000; wait slot 0x52b351
 * phase 9 (sound); angle -0x100/tick until <= 0 (signed); wait timer 0x615; deactivate. */
void __cdecl re_Obj_Gate_B(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        if (STAGE_TIMER == 0x5a5) e[8]++;
        break;
    case 1:
        if (PLAYER_PHASE(0x52b341) == 9) { SOUND(0xa01805ff); e[8]++; }
        break;
    case 2: {
        uint16_t v = U16(e, 0x27a) + 0x800;
        U16(e, 0x27a) = v;
        if (v >= 0x2000) e[8]++;
        break;
    }
    case 3:
        if (PLAYER_PHASE(0x52b351) == 9) { SOUND(0xa01805ff); e[8]++; }
        break;
    case 4: {
        int16_t v = (int16_t)(U16(e, 0x27a) - 0x100);
        U16(e, 0x27a) = (uint16_t)v;
        if (v <= 0) e[8]++;
        break;
    }
    case 5:
        if (STAGE_TIMER == 0x615) e[8]++;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x421490 Obj_Gate_C: like Obj_Gate_B without sounds: wait 0x5a5; slot 0x52b341 phase 9; angle -0x800/tick until <= 0xe000; slot
 * 0x52b351 phase 9; angle +0x100/tick until non-negative; wait 0x615; deactivate. */
void __cdecl re_Obj_Gate_C(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        if (STAGE_TIMER == 0x5a5) e[8]++;
        break;
    case 1:
        if (PLAYER_PHASE(0x52b341) == 9) e[8]++;
        break;
    case 2: {
        uint16_t v = U16(e, 0x27a) - 0x800;
        U16(e, 0x27a) = v;
        if (v <= 0xe000) e[8]++;
        break;
    }
    case 3:
        if (PLAYER_PHASE(0x52b351) == 9) e[8]++;
        break;
    case 4: {
        int16_t v = (int16_t)(U16(e, 0x27a) + 0x100);
        U16(e, 0x27a) = (uint16_t)v;
        if (v >= 0) e[8]++;
        break;
    }
    case 5:
        if (STAGE_TIMER == 0x615) e[8]++;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    DRAW_ROTATED(e);
}

/* 0x421710 Obj_Scroll_421710: scripted drift.  0 -> 1; 1 -> 2 at timer 0x16d; 2 -> 3 at timer >= 0x186 (drifting x += K, z -= K
 * every tick of state 2); 3 -> 4 -> 5; 5 -> 6 at timer >= 0x186; 6 deactivates.  Then the ready follow-up and the tail 0x41aec0. */
void __cdecl re_Obj_Scroll_421710(uint8_t *e)
{
    switch (e[8]) {
    case 0:
        e[8]++;
        break;
    case 1:
        if (STAGE_TIMER == 0x16d) e[8]++;
        break;
    case 2:
        if (STAGE_TIMER >= 0x186) e[8]++;
        FL(e, 0x8c) = FL(e, 0x8c) + KF(0x44d5fc);
        FL(e, 0x98) = FL(e, 0x98) - KF(0x44d600);
        break;
    case 3:
    case 4:
        e[8]++;
        break;
    case 5:
        if (STAGE_TIMER >= 0x186) e[8]++;
        break;
    case 6:
        U32(e, 0) &= 0xffffff7f;
        break;
    }
    if (OBJ_READY(e))
        OBJ_AFTER(e);
    OBJ_TAIL(e);
}

/* 0x4217e0 Obj_Scroll_4217e0: per-variant (index +7) trigger times.  State 0 waits for t[v]; state 1 waits t[2+v] while drifting
 * (x += K618, z -= K5fc each tick); state 2 waits t[4+v], then restarts at state 0 with the next-phase handler 0x4218c0. */
void __cdecl re_Obj_Scroll_4217e0(uint8_t *e)
{
    uint16_t t[6] = { 0x90f, 0x9a1, 0x91a, 0x9b5, 0x924, 0x9ba };
    int v = S8(e, 7);
    switch (e[8]) {
    case 0:
        if (!(t[v] > STAGE_TIMER)) e[8]++;
        break;
    case 1:
        if (!(t[2 + v] > STAGE_TIMER)) e[8]++;
        FL(e, 0x8c) = FL(e, 0x8c) + KF(0x44d618);
        FL(e, 0x98) = FL(e, 0x98) - KF(0x44d5fc);
        break;
    case 2:
        if (!(t[4 + v] > STAGE_TIMER)) {
            e[8] = 0;
            U32(e, 0x38) = 0x4218c0;
        }
        break;
    }
    if (OBJ_READY(e))
        OBJ_AFTER(e);
    OBJ_TAIL(e);
}

/* 0x4218c0 Obj_Scroll_4218c0: second phase of the above, with its own trigger table.  State 0 waits t[v] (variant 0 also snaps z
 * to -42.7); 1 drifts x -= K618, z += K5fc until t[2+v]; 2 waits t[4+v]; 3 drifts the opposite way for 30 ticks, then deactivates.
 * Finally y follows the camera value 0x4db8bc - K67c. */
void __cdecl re_Obj_Scroll_4218c0(uint8_t *e)
{
    uint16_t t[6] = { 0x92f, 0x9c9, 0x93a, 0x9dd, 0x97e, 0xa0a };
    int v = S8(e, 7);
    switch (e[8]) {
    case 0:
        if (!(t[v] > STAGE_TIMER)) {
            if (e[7] == 0) U32(e, 0x94) = 0xc22b851f;
            e[8]++;
        }
        break;
    case 1:
        if (!(t[2 + v] > STAGE_TIMER)) e[8]++;
        FL(e, 0x8c) = FL(e, 0x8c) - KF(0x44d618);
        FL(e, 0x98) = FL(e, 0x98) + KF(0x44d5fc);
        break;
    case 2:
        if (!(t[4 + v] > STAGE_TIMER)) {
            e[9] = 0;
            e[8]++;
        }
        break;
    case 3: {
        uint8_t c = e[9];
        e[9] = c + 1;
        if (c > 0x1e) U32(e, 0) &= 0xffffff7f;
        FL(e, 0x8c) = FL(e, 0x8c) + KF(0x44d618);
        FL(e, 0x98) = FL(e, 0x98) - KF(0x44d5fc);
        break;
    }
    }
    if (OBJ_READY(e))
        OBJ_AFTER(e);
    FL(e, 0x90) = KF(0x4db8bc) - KF(0x44d67c);
    OBJ_TAIL(e);
}

/* 0x421a10 Obj_ClampPos_A(e): keep the object's x/z near its anchor.  On stage 7 x is clamped to anchor(+0x98) +- K608 and z to
 * anchor(+0xa0) +- K608 (compares in extended precision, stores rounded); otherwise x is clamped by raw float bits to
 * [0x4059999a, 0x40933333] and +0x24 is set to -2.67 when |z + K688| (sign-flipped when above K604) bits exceed 2.0f.
 * (the original is called with a second, unused argument.) */
static void clamp_pos(uint8_t *e, int32_t lo, int32_t hi)
{
    if (STAGE_IS7()) {
        long double t;
        t = (long double)FL(e, 0x98) + (long double)KF(0x44d608);
        if (t < (long double)FL(e, 0x8c)) FL(e, 0x8c) = (float)t;
        t = (long double)FL(e, 0x98) - (long double)KF(0x44d608);
        if (t > (long double)FL(e, 0x8c)) FL(e, 0x8c) = (float)t;
        t = (long double)FL(e, 0xa0) + (long double)KF(0x44d608);
        if (t < (long double)FL(e, 0x94)) FL(e, 0x94) = (float)t;
        t = (long double)FL(e, 0xa0) - (long double)KF(0x44d608);
        if (t > (long double)FL(e, 0x94)) FL(e, 0x94) = (float)t;
    } else {
        if ((int32_t)U32(e, 0x8c) < lo) U32(e, 0x8c) = (uint32_t)lo;
        if ((int32_t)U32(e, 0x8c) > hi) U32(e, 0x8c) = (uint32_t)hi;
        long double t = (long double)FL(e, 0x94) + (long double)KF(0x44d688);
        float r;
        if (t <= (long double)KF(0x44d604)) r = (float)t;
        else r = -(float)t;
        union { float f; int32_t i; } u = { r };
        if (u.i > 0x40000000) U32(e, 0x24) = 0xc02ae148;
    }
}

#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Obj_ClampPos_A(uint8_t *e) { clamp_pos(e, 0x4059999a, 0x40933333); }
#endif


/* 0x421b40 Obj_ClampPos_B: same with the x window [0x40eccccd, 0x4109999a]. */
void __cdecl re_Obj_ClampPos_B(uint8_t *e) { clamp_pos(e, 0x40eccccd, 0x4109999a); }

/* 0x421c70 Obj_MultiPart_Update: a multi-part scenery object (+6 parts).  State 0 waits for the asset; state 1 (once) builds the
 * animation record at +0x730 (a random pick among 8 keyframes), the per-part transform table at +0xa4/+0x2fc from the part
 * table at 0x48b010 (20-byte rows), plays a sound and selects the model (+0x3c) by variant/stage; state 2 runs 0x41b160 until the
 * mask +0x18 reaches 3; state 3 resets to 0 and selects the idle models.  Each tick then clamps (variant 1: B; variant 0/2: A),
 * updates and draws. */
#ifdef VC2_WASM /* native: disabled; C version diverges on proving-ground-f2 t5290 (needs both this and 0x41fa20 to be verbatim; body rot[4] low mantissa, stack residue) */
/* (stack residue seen by the Body_* callees); replaced by the verbatim naked port below (fix-b5). */
void __cdecl re_Obj_MultiPart_Update(uint8_t *e)
{
    uint8_t *rec = e + 0x730;
    switch (e[8]) {
    case 0:
        if (OBJ_READY(e)) e[8]++;
        break;
    case 1: {
        uint32_t k = (uint32_t)(int32_t)(int64_t)((long double)KF(0x4ea200) * (long double)KF(0x44d5f8));
        CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(rec, rec + 0xe4, rec + 0x84 + (k & 7) * 12);
        uint8_t i = 2;
        uint8_t *m = e + 0x194;
        MAT_PUSH();
        CALL(void, __cdecl, 0x441840, (void *))(rec);
        if (e[6] > 2) {
            uint8_t *a = e + 0xa4;
            uint8_t *w = e + 0x2fc;
            uint8_t *tb = (uint8_t *)(uintptr_t)0x48b010;
            do {
                U32(a, 0) = U32(e, 0x8c);
                U32(a, 4) = U32(e, 0x90);
                U32(a, 8) = U32(e, 0x94);
                CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(U32(tb, 0), U32(tb, 4), U32(tb, 8), m);
                U16(w, 0) = U16(tb, 0xc);
                U16(w, 2) = U16(tb, 0xe);
                U16(w, 4) = U16(tb, 0x10);
                m += 12;
                i++;
                a += 12;
                w += 6;
                tb += 20;
            } while (i < e[6]);
        }
        MAT_POP();
        SOUND(0xa01801ff);
        U32(e, 0x18) = 0xfffff;
        e[8]++;
        switch (S8(e, 7)) {
        case 0: U32(e, 0x3c) = STAGE_IS7() ? 0x656c60 : 0x676a50; break;
        case 1: U32(e, 0x3c) = STAGE_IS7() ? 0x656c90 : 0x657570; break;
        case 2: U32(e, 0x3c) = STAGE_IS7() ? 0x656cc0 : 0x678500; break;
        }
        break;
    }
    case 2:
        CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(e, 0xc02ae148, 2, (uint8_t)(e[6] - 1));
        if (U32(e, 0x18) == 3) e[8]++;
        break;
    case 3: {
        e[8] = 0;
        switch (S8(e, 7)) {
        case 0: { uint32_t x = STAGE_IS7() ? 0x656c70 : 0x676a60; U32(e, 0x44) = x; U32(e, 0x48) = x; break; }
        case 1: U32(e, 0x44) = STAGE_IS7() ? 0x656ca0 : 0x657580; break;
        case 2: { uint32_t x = STAGE_IS7() ? 0x656cd0 : 0x6784f0; U32(e, 0x44) = x; U32(e, 0x48) = x; break; }
        }
        break;
    }
    }
    if (S8(e, 7) == 1)
        CALL(void, __cdecl, 0x421b40, (void *, void *))(e, rec);
    else if (S8(e, 7) == 0 || S8(e, 7) == 2)
        CALL(void, __cdecl, 0x421a10, (void *, void *))(e, rec);
    CALL(void, __cdecl, 0x404640, (void *, void *))(e, rec);
    OBJ_UPDATE(e);
    CALL(void, __cdecl, 0x41bc40, (void *, void *))(e, rec);
    if (!(U32(e, 0) & 0x40)) {
        /* the original pushes eax = flags with its low byte replaced by (parts - 1) */
        CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(e, 2, (U32(e, 0) & 0xffffff00u) | (uint8_t)(e[6] - 1));
        CALL(void, __cdecl, 0x41bd40, (void *, void *, uint32_t))(e, rec, 1);
    }
}
#endif

/* verbatim naked port of 0x421c70 (generated from the disassembly like misc_fix3.c: absolute callees via mpu_ slots, dead return slot kept) */
/* absolute call targets in the EXE (indirect calls keep every register untouched) */
#ifndef VC2_WASM
__asm__(".data\n\t"
    ".align 4\n\tmpu_4041b0: .long 0x4041b0\n\t"
    ".align 4\n\tmpu_404640: .long 0x404640\n\t"
    ".align 4\n\tmpu_404ea0: .long 0x404ea0\n\t"
    ".align 4\n\tmpu_41b030: .long 0x41b030\n\t"
    ".align 4\n\tmpu_41b160: .long 0x41b160\n\t"
    ".align 4\n\tmpu_41b770: .long 0x41b770\n\t"
    ".align 4\n\tmpu_41bab0: .long 0x41bab0\n\t"
    ".align 4\n\tmpu_41bc40: .long 0x41bc40\n\t"
    ".align 4\n\tmpu_41bd40: .long 0x41bd40\n\t"
    ".align 4\n\tmpu_421a10: .long 0x421a10\n\t"
    ".align 4\n\tmpu_421b40: .long 0x421b40\n\t"
    ".align 4\n\tmpu_431ee0: .long 0x431ee0\n\t"
    ".align 4\n\tmpu_441840: .long 0x441840\n\t"
    ".align 4\n\tmpu_441a70: .long 0x441a70\n\t"
    ".align 4\n\tmpu_441a90: .long 0x441a90\n\t"
    ".align 4\n\tmpu_448808: .long 0x448808\n\t"
    ".text\n\t");
#endif

/* verbatim port of the original at 0x00421c70 */
#ifndef VC2_WASM
__attribute__((naked)) void re_Obj_MultiPart_Update(void)
{
    __asm__ volatile(
        "sub    $0xc,%esp\n\t"
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "mov    0x18(%esp),%ebx\n\t"
        "push   %edi\n\t"
        "push   %ebp\n\t"
        "xor    %eax,%eax\n\t"
        "lea    0x730(%ebx),%ecx\n\t"
        "mov    0x8(%ebx),%al\n\t"
        "mov    %ecx,0x14(%esp)\n\t"
        "cmp    $0x3,%eax\n\t"
        "ja .L421ed7\n\t"
        "test %eax,%eax\n\tje .L421c9a\n\t"
        "cmp $1,%eax\n\tje .L421cb8\n\t"
        "cmp $2,%eax\n\tje .L421e41\n\t"
        "jmp .L421e69\n\t"
        ".L421c9a:\n\tpush   %ebx\n\t"
        "call *mpu_41b770\n\t"
        "movl $0x421ca0,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "test   %al,%al\n\t"
        "je .L421ed7\n\t"
        "mov    0x8(%ebx),%al\n\t"
        "inc    %al\n\t"
        "mov    %al,0x8(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421cb8:\n\tflds   0x4ea200\n\t"
        "fmuls  0x44d5f8\n\t"
        "call *mpu_448808\n\t"
        "movl $0x421cc9,-4(%esp)\n\t"
        "and    $0x7,%eax\n\t"
        "mov    0x14(%esp),%ecx\n\t"
        "lea    (%eax,%eax,2),%edx\n\t"
        "lea    (%ecx,%edx,4),%eax\n\t"
        "add    $0x84,%eax\n\t"
        "push   %eax\n\t"
        "mov    0x18(%esp),%eax\n\t"
        "add    $0xe4,%eax\n\t"
        "lea    0xa4(%ebx),%ebp\n\t"
        "push   %eax\n\t"
        "mov    0x1c(%esp),%eax\n\t"
        "lea    0x2fc(%ebx),%esi\n\t"
        "push   %eax\n\t"
        "mov    $0x48b010,%edi\n\t"
        "call *mpu_4041b0\n\t"
        "movl $0x421d01,-4(%esp)\n\t"
        "movb   $0x2,0x1f(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "lea    0x194(%ebx),%ecx\n\t"
        "mov    %ecx,0x18(%esp)\n\t"
        "call *mpu_441a90\n\t"
        "movl $0x421d18,-4(%esp)\n\t"
        "mov    0x14(%esp),%ecx\n\t"
        "push   %ecx\n\t"
        "call *mpu_441840\n\t"
        "movl $0x421d22,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    0x6(%ebx),%al\n\t"
        "cmp    $0x2,%al\n\t"
        "jbe .L421d9d\n\t"
        ".L421d2c:\n\tmov    0x8c(%ebx),%eax\n\t"
        "add    $0xc,%ebp\n\t"
        "add    $0x6,%esi\n\t"
        "add    $0x14,%edi\n\t"
        "mov    %eax,-0xc(%ebp)\n\t"
        "mov    0x18(%esp),%eax\n\t"
        "mov    0x90(%ebx),%ecx\n\t"
        "push   %eax\n\t"
        "mov    %ecx,-0x8(%ebp)\n\t"
        "mov    0x94(%ebx),%edx\n\t"
        "mov    %edx,-0x4(%ebp)\n\t"
        "mov    -0x10(%edi),%edx\n\t"
        "mov    -0xc(%edi),%ecx\n\t"
        "mov    -0x14(%edi),%eax\n\t"
        "push   %ecx\n\t"
        "push   %edx\n\t"
        "push   %eax\n\t"
        "call *mpu_404ea0\n\t"
        "movl $0x421d66,-4(%esp)\n\t"
        "mov    -0x8(%edi),%cx\n\t"
        "add    $0x10,%esp\n\t"
        "mov    %cx,-0x6(%esi)\n\t"
        "mov    -0x6(%edi),%dx\n\t"
        "mov    %dx,-0x4(%esi)\n\t"
        "mov    -0x4(%edi),%ax\n\t"
        "mov    %ax,-0x2(%esi)\n\t"
        "mov    0x18(%esp),%eax\n\t"
        "add    $0xc,%eax\n\t"
        "mov    0x6(%ebx),%cl\n\t"
        "mov    %eax,0x18(%esp)\n\t"
        "mov    0x13(%esp),%al\n\t"
        "inc    %al\n\t"
        "mov    %al,0x13(%esp)\n\t"
        "cmp    %al,%cl\n\t"
        "ja .L421d2c\n\t"
        ".L421d9d:\n\tcall *mpu_441a70\n\t"
        "movl $0x421da2,-4(%esp)\n\t"
        "push   $0xa01801ff\n\t"
        "call *mpu_431ee0\n\t"
        "movl $0x421dac,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    0x8(%ebx),%al\n\t"
        "movl   $0xfffff,0x18(%ebx)\n\t"
        "inc    %al\n\t"
        "mov    %al,0x8(%ebx)\n\t"
        "movsbl 0x7(%ebx),%eax\n\t"
        "test   %eax,%eax\n\t"
        "je .L421dd5\n\t"
        "cmp    $0x1,%eax\n\t"
        "je .L421df9\n\t"
        "cmp    $0x2,%eax\n\t"
        "je .L421e1d\n\t"
        "jmp .L421ed7\n\t"
        ".L421dd5:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421ded\n\t"
        "movl   $0x656c60,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421ded:\n\tmovl   $0x676a50,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421df9:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421e11\n\t"
        "movl   $0x656c90,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421e11:\n\tmovl   $0x657570,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421e1d:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421e35\n\t"
        "movl   $0x656cc0,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421e35:\n\tmovl   $0x678500,0x3c(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421e41:\n\tmov    0x6(%ebx),%al\n\t"
        "dec    %al\n\t"
        "push   %eax\n\t"
        "push   $0x2\n\t"
        "push   $0xc02ae148\n\t"
        "push   %ebx\n\t"
        "call *mpu_41b160\n\t"
        "movl $0x421e54,-4(%esp)\n\t"
        "add    $0x10,%esp\n\t"
        "mov    0x18(%ebx),%ecx\n\t"
        "cmp    $0x3,%ecx\n\t"
        "jne .L421ed7\n\t"
        "mov    0x8(%ebx),%al\n\t"
        "inc    %al\n\t"
        "mov    %al,0x8(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421e69:\n\tmovb   $0x0,0x8(%ebx)\n\t"
        "movsbl 0x7(%ebx),%eax\n\t"
        "test   %eax,%eax\n\t"
        "je .L421e81\n\t"
        "cmp    $0x1,%eax\n\t"
        "je .L421e9b\n\t"
        "cmp    $0x2,%eax\n\t"
        "je .L421eb9\n\t"
        "jmp .L421ed7\n\t"
        ".L421e81:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421e94\n\t"
        "mov    $0x656c70,%eax\n\t"
        "jmp .L421ed1\n\t"
        ".L421e94:\n\tmov    $0x676a60,%eax\n\t"
        "jmp .L421ed1\n\t"
        ".L421e9b:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421eb0\n\t"
        "movl   $0x656ca0,0x44(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421eb0:\n\tmovl   $0x657580,0x44(%ebx)\n\t"
        "jmp .L421ed7\n\t"
        ".L421eb9:\n\tmov    0x4cf164,%eax\n\t"
        "cmpw   $0x7,0x18(%eax)\n\t"
        "jne .L421ecc\n\t"
        "mov    $0x656cd0,%eax\n\t"
        "jmp .L421ed1\n\t"
        ".L421ecc:\n\tmov    $0x6784f0,%eax\n\t"
        ".L421ed1:\n\tmov    %eax,0x44(%ebx)\n\t"
        "mov    %eax,0x48(%ebx)\n\t"
        ".L421ed7:\n\tmovsbl 0x7(%ebx),%eax\n\t"
        "test   %eax,%eax\n\t"
        "je .L421ef8\n\t"
        "cmp    $0x1,%eax\n\t"
        "je .L421eeb\n\t"
        "cmp    $0x2,%eax\n\t"
        "je .L421ef8\n\t"
        "jmp .L421f06\n\t"
        ".L421eeb:\n\tmov    0x14(%esp),%ecx\n\t"
        "push   %ecx\n\t"
        "push   %ebx\n\t"
        "call *mpu_421b40\n\t"
        "movl $0x421ef6,-4(%esp)\n\t"
        "jmp .L421f03\n\t"
        ".L421ef8:\n\tmov    0x14(%esp),%ecx\n\t"
        "push   %ecx\n\t"
        "push   %ebx\n\t"
        "call *mpu_421a10\n\t"
        "movl $0x421f03,-4(%esp)\n\t"
        ".L421f03:\n\tadd    $0x8,%esp\n\t"
        ".L421f06:\n\tmov    0x14(%esp),%ecx\n\t"
        "push   %ecx\n\t"
        "push   %ebx\n\t"
        "call *mpu_404640\n\t"
        "movl $0x421f11,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %ebx\n\t"
        "call *mpu_41b030\n\t"
        "movl $0x421f1a,-4(%esp)\n\t"
        "mov    0x18(%esp),%ecx\n\t"
        "add    $0x4,%esp\n\t"
        "push   %ecx\n\t"
        "push   %ebx\n\t"
        "call *mpu_41bc40\n\t"
        "movl $0x421f28,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "mov    (%ebx),%eax\n\t"
        "test   $0x40,%al\n\t"
        "jne .L421f52\n\t"
        "mov    0x6(%ebx),%al\n\t"
        "dec    %al\n\t"
        "push   %eax\n\t"
        "push   $0x2\n\t"
        "push   %ebx\n\t"
        "call *mpu_41bab0\n\t"
        "movl $0x421f3f,-4(%esp)\n\t"
        "mov    0x20(%esp),%ecx\n\t"
        "add    $0xc,%esp\n\t"
        "push   $0x1\n\t"
        "push   %ecx\n\t"
        "push   %ebx\n\t"
        "call *mpu_41bd40\n\t"
        "movl $0x421f4f,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        ".L421f52:\n\tpop    %ebp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "add    $0xc,%esp\n\t"
        "ret\n\t"
    );
}
#endif

/* 0x422130 Obj_Debris_Update: state 0: when ready, count the +0xf life down (switch on the new value: 0 -> model 0x657540 and
 * rec+4 = 0xf; 1 -> model 0x657530, parts +0x40..0x48 = 0x657540; 2 -> model 0x657590, angle +0x27a += 0x500), state 1; state 3:
 * restart via 0x41ab40 while life remains, else deactivate; other states run 0x41b2b0.  Always ends in 0x41aec0. */
void __cdecl re_Obj_Debris_Update(uint8_t *e)
{
    uint8_t *rec = e + 0x730;
    if (e[8] == 0) {
        if (OBJ_READY(e)) {
            uint8_t life = e[0xf] - 1;
            e[0xf] = life;
            switch ((int8_t)life) {
            case 0:
                U32(e, 0x3c) = 0x657540;
                U32(rec, 4) = 0xf;
                break;
            case 1:
                U32(e, 0x3c) = 0x657530;
                U32(e, 0x40) = 0x657540;
                U32(e, 0x44) = 0x657540;
                U32(e, 0x48) = 0x657540;
                break;
            case 2:
                U32(e, 0x3c) = 0x657590;
                U16(e, 0x27a) += 0x500;
                break;
            }
            e[8]++;
        }
    } else if (e[8] == 3) {
        if (e[0xf] != 0) {
            CALL(void, __cdecl, 0x41ab40, (void *))(e);
            e[8] = 0;
        } else {
            U32(e, 0) &= 0xffffff7f;
        }
    } else {
        CALL(void, __cdecl, 0x41b2b0, (void *, void *))(e, rec);
    }
    OBJ_TAIL(e);
}

/* 0x4221f0 Obj_Debris_Init: set up the animation record (flags bytes = 1, mask 0xfffff, data 0x48affc, tag 0xa0112bff) via 0x41b2a0,
 * life +0xf = 3, install Obj_Debris_Update and run it once. */
void __cdecl re_Obj_Debris_Init(uint8_t *e)
{
    uint8_t *rec = e + 0x730;
    rec[0] = 1;
    U32(rec, 4) = 0xfffff;
    rec[2] = 1;
    rec[1] = 1;
    U32(rec, 8) = 0x48affc;
    U32(rec, 0xc) = 0xa0112bff;
    CALL(void, __cdecl, 0x41b2a0, (void *, void *))(e, rec);
    e[0xf] = 3;
    U32(e, 0x38) = 0x422130;
    CALL(void, __cdecl, 0x422130, (void *))(e);
}

/* 0x422250 Obj_Spin_Init: init the spin record via 0x410820(rec, &{0x3e431697, 0x3ca3d70a, 0x3e28f38e}, 0x3f7f8020), life +0xf = 3,
 * install Obj_Spin_Update (0x4222b0) and run it once. */
void __cdecl re_Obj_Spin_Init(uint8_t *e)
{
    uint32_t v[3];
    v[0] = 0x3e431697;
    v[1] = 0x3ca3d70a;
    v[2] = 0x3e28f38e;
    CALL(void, __cdecl, 0x410820, (void *, void *, uint32_t))(e + 0x730, v, 0x3f7f8020);
    e[0xf] = 3;
    U32(e, 0x38) = 0x4222b0;
    CALL(void, __cdecl, 0x4222b0, (void *))(e);
}

/* 0x4222b0 Obj_Spin_Update: each ready tick counts life down; while it lasts a random kick vector (from the tick random 0x4ea200..8)
 * is applied to the spin record via 0x410870, at 0 the object switches to 0x422430; plays a sound either way.  Then steps the
 * record (0x4108b0), updates, and draws with the three record angles converted by __ftol(K * angle) as X/Y/Z rotations. */
void __cdecl re_Obj_Spin_Update(uint8_t *e)
{
    uint8_t *rec = e + 0x730;
    if (OBJ_READY(e)) {
        uint8_t life = e[0xf] - 1;
        e[0xf] = life;
        if (life != 0) {
            float v[3];
            v[0] = KF(0x4ea200) * KF(0x44d600) - KF(0x44d5fc);
            v[1] = KF(0x4ea204) * KF(0x44d630) - KF(0x44d600);
            v[2] = KF(0x4ea208) * KF(0x44d600) - KF(0x44d5fc);
            CALL(void, __cdecl, 0x410870, (void *, void *, void *))(rec, rec + 0x18, v);
        } else {
            U32(e, 0x38) = 0x422430;
        }
        SOUND(0xa01800ff);
    }
    CALL(void, __cdecl, 0x4108b0, (void *))(rec);
    OBJ_UPDATE(e);
    MAT_PUSH();
    MAT_TRANS(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
    MAT_ROTY(0x4000);
    int32_t a = CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(0x4622f983, U32(rec, 0x20));
    U16(e, 0x27c) = (uint16_t)a;
    MAT_ROTZ((uint32_t)a);
    a = CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(0x4622f983, U32(rec, 0x18));
    U16(e, 0x278) = (uint16_t)a;
    MAT_ROTX((uint32_t)a);
    a = CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(0x4622f983, U32(rec, 0x1c));
    U16(e, 0x27a) = (uint16_t)a;
    MAT_ROTY((uint32_t)a);
    MAT_TRANS(0, 0xbf147ae1, 0);
    MAT_APPLY(e + 0x370);
    if (!(U32(e, 0) & 0x40) && (U32(e, 0x18) & 1))
        DRAW_OBJECT(U32(e, 0x3c));
    MAT_POP();
}

/* 0x4229b0 Obj_Launch_Update: state 0 waits for the asset; state 1 loads the launch row (12 bytes at 0x475d30 + 12 * variant:
 * +1 first part, +2 last part, +4 mask, +8 data) into +0x18 and 0x41b0e0, plays a sound; state 2 runs 0x41b160 (arg: z - y) on the row's
 * parts until the mask +0x18 equals the row's last-part byte; state 3 deactivates.  Ends in 0x41aec0. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Obj_Launch_Update(uint8_t *e)
{
    uint8_t *row = (uint8_t *)0x475d30 + (int32_t)(int8_t)e[7] * 12;
    switch (e[8]) {
    case 0:
        if (CALL(uint8_t, __cdecl, 0x41b770, (void *))(e)) e[8]++;
        break;
    case 1:
        U32(e, 0x18) = U32(row, 4);
        CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(e, U32(row, 8), U8(row, 1), (uint8_t)(e[6] - 1));
        SOUND(0xa01609ff);
        e[8]++;
        break;
    case 2: {
        float d = (float)((long double)FL(e, 0x24) - (long double)FL(e, 0x90));
        uint32_t db;
        memcpy(&db, &d, 4);
        CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(e, db, U8(row, 1), (uint8_t)(e[6] - 1));
        if (U32(e, 0x18) == U8(row, 2)) e[8]++;
        break;
    }
    case 3:
        U32(e, 0) &= 0xffffff7fu;
        break;
    default:
        break;
    }
    CALL(void, __cdecl, 0x41aec0, (void *))(e);
}
#else
__attribute__((naked)) void __cdecl re_Obj_Launch_Update(uint8_t *e)
{
    /* Naked asm with the original frame (push ebx, push esi, then each callee called at that depth): 0x41aec0 reads stale stack
     * slots that earlier callees' frames leave behind (an object pointer at rec+0x70 diverged in freeplay-all with a C version). */

    __asm__ volatile(
        "pushl %ebx\n\t" "xorl %eax, %eax\n\t" "pushl %esi\n\t" "movl 12(%esp), %esi\n\t" "movb 8(%esi), %al\n\t"
        "cmpl $3, %eax\n\t" "ja 9f\n\t"
        "testl %eax, %eax\n\t" "je 0f\n\t" "cmpl $1, %eax\n\t" "je 1f\n\t" "cmpl $2, %eax\n\t" "je 2f\n\t" "jmp 3f\n"
        "0:\n\t"
        "pushl %esi\n\t" "movl $0x41b770, %ecx\n\t" "call *%ecx\n\t" "addl $4, %esp\n\t" "testb %al, %al\n\t" "je 9f\n\t"
        "movb 8(%esi), %al\n\t" "incb %al\n\t" "movb %al, 8(%esi)\n\t" "jmp 9f\n"
        "1:\n\t"
        "movsbl 7(%esi), %eax\n\t" "leal (%eax,%eax,2), %eax\n\t" "shll $2, %eax\n\t"
        "movl 0x475d34(%eax), %ecx\n\t" "movl %ecx, 0x18(%esi)\n\t"
        "movb 6(%esi), %cl\n\t" "decb %cl\n\t" "movb 0x475d31(%eax), %dl\n\t"
        "pushl %ecx\n\t" "movl 0x475d38(%eax), %eax\n\t" "pushl %edx\n\t" "pushl %eax\n\t" "pushl %esi\n\t"
        "movl $0x41b0e0, %ecx\n\t" "call *%ecx\n\t" "addl $16, %esp\n\t"
        "pushl $0xa01609ff\n\t" "movl $0x431ee0, %ecx\n\t" "call *%ecx\n\t" "addl $4, %esp\n\t"
        "movb 8(%esi), %cl\n\t" "incb %cl\n\t" "movb %cl, 8(%esi)\n\t" "jmp 9f\n"
        "2:\n\t"
        "movsbl 7(%esi), %eax\n\t" "movb 6(%esi), %cl\n\t" "decb %cl\n\t" "leal (%eax,%eax,2), %eax\n\t"
        "flds 0x24(%esi)\n\t" "fsubs 0x90(%esi)\n\t" "shll $2, %eax\n\t" "pushl %ecx\n\t"
        "movb 0x475d32(%eax), %bl\n\t" "movb 0x475d31(%eax), %al\n\t" "pushl %eax\n\t" "subl $4, %esp\n\t" "fstps (%esp)\n\t"
        "pushl %esi\n\t" "movl $0x41b160, %ecx\n\t" "call *%ecx\n\t" "addl $16, %esp\n\t"
        "xorl %eax, %eax\n\t" "movb %bl, %al\n\t" "movl 0x18(%esi), %ecx\n\t" "cmpl %ecx, %eax\n\t" "jne 9f\n\t"
        "movb 8(%esi), %al\n\t" "incb %al\n\t" "movb %al, 8(%esi)\n\t" "jmp 9f\n"
        "3:\n\t"
        "andl $0xffffff7f, (%esi)\n"
        "9:\n\t"
        "pushl %esi\n\t" "movl $0x41aec0, %ecx\n\t" "call *%ecx\n\t" "addl $4, %esp\n\t"
        "popl %esi\n\t" "popl %ebx\n\t" "ret");
}
#endif

/* 0x422aa0 Obj_Fall_Update: ballistic fall.  When anchor z(+0x24) + K6c0 is above y(+0x90): damp the velocity (+0x17c..0x184 *=
 * K6c4/K6c8/K6c4), snap y to that height and count +9 down (at zero switch to 0x422e90).  Then velocity += gravity (+0x26c..0x274),
 * position += velocity, both extra angles (+0x286, +0x28a) advance by 0x2000, update and run 0x41d6e0. */
void __cdecl re_Obj_Fall_Update(uint8_t *e)
{
    long double t = (long double)FL(e, 0x24) + (long double)KF(0x44d6c0);
    if (t > (long double)FL(e, 0x90)) {
        FL(e, 0x17c) = FL(e, 0x17c) * KF(0x44d6c4);
        FL(e, 0x180) = FL(e, 0x180) * KF(0x44d6c8);
        FL(e, 0x184) = FL(e, 0x184) * KF(0x44d6c4);
        FL(e, 0x90) = (float)t;
        uint8_t c = e[9];
        e[9] = c - 1;
        if (c == 0) U32(e, 0x38) = 0x422e90;
    }
    FL(e, 0x17c) = FL(e, 0x26c) + FL(e, 0x17c);
    FL(e, 0x180) = FL(e, 0x270) + FL(e, 0x180);
    FL(e, 0x184) = FL(e, 0x274) + FL(e, 0x184);
    FL(e, 0x8c) = FL(e, 0x17c) + FL(e, 0x8c);
    FL(e, 0x90) = FL(e, 0x180) + FL(e, 0x90);
    FL(e, 0x94) = FL(e, 0x184) + FL(e, 0x94);
    U16(e, 0x286) += 0x2000;
    U16(e, 0x28a) += 0x2000;
    OBJ_UPDATE(e);
    CALL(void, __cdecl, 0x41d6e0, (void *))(e);
}
