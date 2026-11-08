/* Lane UNV batch unv-b6: 29 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x43c4f0..0x43cbe0: option-menu (Mn_*) key handlers, sub-menu counter, snapshot copy and option defaults.
 *  - 0x43cf80, 0x43cfe0, 0x43d040: Proving Ground results screen states 2/3/4 (see Pk_ResultsState0/1, misc_b47.c).
 *  - 0x43e430, 0x43e620: boss-2 debris burst spawn + per-tick debris model.
 *  - 0x440450..0x441110: stage-object helpers that key off the stage timer 0x4db984 (animation id picks) and a script op.
 *  - 0x4463d0..0x446620: ranking (high score) screen: header, 5 rows of score + 3 initials, caption.
 *  - 0x447640: resume the current MIDS song (counterpart of Midi_PauseCurrent).
 * 0x447470 Midi_StreamPause (already named) is also in this batch.
 *
 * Skipped: none; all 29 are real 16-byte aligned entries.
 * Notes: 0x43ca80 pushes edx with only DL set (upper bits stale) as the argument of 0x426a90; C passes the zero-extended byte.
 * The RotX/RotZ angle args of 0x43e620 are pushed from CX with stale upper bits in the original; C passes the zero-extended word.
 * Float constants are read from the .rdata words of the EXE (KF). */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include <windows.h>
#include <string.h>
#include "sys.h"

#define P8(p, o)   MEM(uint8_t,  (uintptr_t)(p) + (o))
#define P16(p, o)  MEM(uint16_t, (uintptr_t)(p) + (o))
#define PS16(p, o) MEM(int16_t,  (uintptr_t)(p) + (o))
#define P32(p, o)  MEM(uint32_t, (uintptr_t)(p) + (o))
#define PF(p, o)   MEM(float,    (uintptr_t)(p) + (o))
#define KF(a)      MEM(float, a)
#define M32(a)     MEM(uint32_t, a)
#define G8(a)      MEM(uint8_t, a)
#define G16(a)     MEM(uint16_t, a)

#define SND(code)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                 /* Snd_PlayCode */
#define V0(a)           CALL(void, __cdecl, a, (void))()
#define SET_CURSOR(x, y, l) CALL(void, __cdecl, 0x429900, (uint32_t, uint32_t, uint32_t))((x), (y), (l))
#define SHOW(t, i)      CALL(void, __cdecl, 0x429a20, (uint32_t, uint32_t))((t), (i))
#define NUMBER(t, v, f) CALL(void, __cdecl, 0x429c30, (uint32_t, uint32_t, uint32_t))((t), (v), (f))
#define CLEAR_LAYER(a, l) CALL(void, __cdecl, 0x4366a0, (uint32_t, uint32_t))((a), (l))
#define MAT_TRANS(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((x), (y), (z))

static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

/* ---------------------------------------------------------------- option menu (Mn_*) */

/* 0x43c4f0 Mn_OptBackToTop: cue 0xa01102ff, reset pads, page word 0x4cf120 = 0, 0x43afa0 (Mn_ResetPadsAB), byte 0x4cfb78 = 0,
 * cursor word 0x4cfb8c = 5. */
void __cdecl re_Mn_OptBackToTop(void)
{
    SND(0xa01102ff);
    V0(0x412710);
    G16(0x4cf120) = 0;
    V0(0x43afa0);
    G8(0x4cfb78) = 0;
    G16(0x4cfb8c) = 5;
}

/* 0x43c6b0 Mn_SubMenuNext: cue, Hud_ClearLayer(1, 3), sub-menu index byte 0x4cfb86++ */
void __cdecl re_Mn_SubMenuNext(void)
{
    SND(0xa01102ff);
    CLEAR_LAYER(1, 3);
    G8(0x4cfb86)++;
}

/* 0x43c6d0 Mn_SubMenuPrev: same with 0x4cfb86-- */
void __cdecl re_Mn_SubMenuPrev(void)
{
    SND(0xa01102ff);
    CLEAR_LAYER(1, 3);
    G8(0x4cfb86)--;
}

/* 0x43c840 Mn_OptKeyA: cursor 9 -> back to top; 10 -> prev sub-menu, page 4, cursor stays 10; 11 -> next sub-menu, cursor 10;
 * else Mn_PlayEntry (0x43ca10). */
void __cdecl re_Mn_OptKeyA(void)
{
    uint16_t c = G16(0x4cfb8c);
    if (c == 9) { re_Mn_OptBackToTop(); return; }
    if (c == 10) {
        re_Mn_SubMenuPrev();
        G16(0x4cf120) = 4;
        G16(0x4cfb8c) = 10;
        return;
    }
    if (c == 11) {
        re_Mn_SubMenuNext();
        G16(0x4cfb8c) = 10;
        return;
    }
    V0(0x43ca10);
}

/* 0x43c890 Mn_OptKeyB: cursor 9 -> back to top; 10 -> prev sub-menu, cursor 11; 11 -> next sub-menu, cursor 10; else 0x43ca10 */
void __cdecl re_Mn_OptKeyB(void)
{
    uint16_t c = G16(0x4cfb8c);
    if (c == 9) { re_Mn_OptBackToTop(); return; }
    if (c == 10) {
        re_Mn_SubMenuPrev();
        G16(0x4cfb8c) = 11;
        return;
    }
    if (c == 11) {
        re_Mn_SubMenuNext();
        G16(0x4cfb8c) = 10;
        return;
    }
    V0(0x43ca10);
}

/* 0x43c8d0 Mn_OptKeyC: cursor 9 -> back to top; 10 -> prev sub-menu, cursor 11; 11 -> next sub-menu, page 6, cursor 7; else 0x43ca10 */
void __cdecl re_Mn_OptKeyC(void)
{
    uint16_t c = G16(0x4cfb8c);
    if (c == 9) { re_Mn_OptBackToTop(); return; }
    if (c == 10) {
        re_Mn_SubMenuPrev();
        G16(0x4cfb8c) = 11;
        return;
    }
    if (c == 11) {
        re_Mn_SubMenuNext();
        G16(0x4cf120) = 6;
        G16(0x4cfb8c) = 7;
        return;
    }
    V0(0x43ca10);
}

/* 0x43c9d0 Mn_OptKeyD: cursor 7 -> prev sub-menu, page 5, cursor 11; cursor 6 -> back to top; else 0x43ca10 */
void __cdecl re_Mn_OptKeyD(void)
{
    uint16_t c = G16(0x4cfb8c);
    if (c == 7) {
        re_Mn_SubMenuPrev();
        G16(0x4cf120) = 5;
        G16(0x4cfb8c) = 11;
        return;
    }
    if (c == 6) { re_Mn_OptBackToTop(); return; }
    V0(0x43ca10);
}

/* 0x43cb60 Mn_OptSnapshot: copy 14 bytes 0x4cfb80+0x00 -> 0x4cf948, 14 bytes +0x0e -> 0x4cf956, dword +0x1c -> 0x4cf944,
 * 10 bytes +0x20 -> 0x4cfa04 (dword, dword, word each), then 0x4318c0(1).  The source pointer is the dword at 0x4cfb80. */
void __cdecl re_Mn_OptSnapshot(void)
{
    uint32_t s = M32(0x4cfb80);
    P32(0x4cf948, 0) = P32(s, 0);
    P32(0x4cf948, 4) = P32(s, 4);
    P32(0x4cf948, 8) = P32(s, 8);
    P16(0x4cf948, 0xc) = P16(s, 0xc);
    P32(0x4cf956, 0) = P32(s, 0xe);
    P32(0x4cf956, 4) = P32(s, 0x12);
    P32(0x4cf956, 8) = P32(s, 0x16);
    P16(0x4cf956, 0xc) = P16(s, 0x1a);
    s = M32(0x4cfb80);
    M32(0x4cf944) = P32(s, 0x1c);
    P32(0x4cfa04, 0) = P32(s, 0x20);
    P32(0x4cfa04, 4) = P32(s, 0x24);
    P16(0x4cfa04, 8) = P16(s, 0x28);
    CALL(void, __cdecl, 0x4318c0, (uint32_t))(1);
}

/* 0x43ca80 Mn_OptApplyExit: clear flag 0x470e68, Mn_OptSnapshot, then unless the mode word 0x4cf1b4 is already 10: mode word = 4,
 * page word = 1, Snd_SetParam(1,5), Snd_SetParam(3,6), 0x40eab0(0xd), Snd_SetRect(0,0,0x2c0,0xf0), reset pads, 0x401950,
 * byte [*0x4cf164 + 7] = 0, timer 0x4cf1b0 = 900, 0x426a90(byte [*0x7869f0 + 3]), 0x426ab0(0xd), cue table 0x48d5d8[signed byte], then
 * set flag 0x470e68 (tail jump to 0x418b40). */
void __cdecl re_Mn_OptApplyExit(void)
{
    V0(0x418b50);
    re_Mn_OptSnapshot();
    if (G16(0x4cf1b4) == 0xa) return;
    G16(0x4cf1b4) = 4;
    G16(0x4cf120) = 1;
    CALL(void, __cdecl, 0x437b00, (uint32_t, uint32_t))(1, 5);
    CALL(void, __cdecl, 0x437b00, (uint32_t, uint32_t))(3, 6);
    CALL(void, __cdecl, 0x40eab0, (uint32_t))(0xd);
    CALL(void, __cdecl, 0x437a70, (uint32_t, uint32_t, uint32_t, uint32_t))(0, 0, 0x2c0, 0xf0);
    V0(0x43afc0);
    V0(0x401950);
    P8(M32(0x4cf164), 7) = 0;
    M32(0x4cf1b0) = 0x384;
    CALL(void, __cdecl, 0x426a90, (uint32_t))(P8(M32(0x7869f0), 3));
    CALL(void, __cdecl, 0x426ab0, (uint32_t))(0xd);
    SND(M32(0x48d5d8 + (int32_t)(int8_t)P8(M32(0x7869f0), 3) * 4));
    V0(0x418b40);
}

/* 0x43cbe0 Mn_OptSetDefaults: option records referenced by 0x4cfb7c (4 bytes), 0x4cfb68 (9 bytes), and the pair 0x4cfb74 -> 0x4cfb70
 * (defaults written to the first, mirrored into the second). */
void __cdecl re_Mn_OptSetDefaults(void)
{
    P8(M32(0x4cfb7c), 0) = 1;
    P8(M32(0x4cfb7c), 1) = 5;
    P8(M32(0x4cfb7c), 2) = 0;
    P8(M32(0x4cfb7c), 3) = G8(0x4cfb7a);
    P8(M32(0x4cfb68), 1) = 1;
    P8(M32(0x4cfb68), 2) = 0;
    P8(M32(0x4cfb68), 3) = 0;
    P8(M32(0x4cfb68), 4) = 1;
    P8(M32(0x4cfb68), 5) = 0;
    P8(M32(0x4cfb68), 6) = 0;
    P8(M32(0x4cfb68), 7) = 0;
    P8(M32(0x4cfb68), 8) = 0;
    P8(M32(0x4cfb74), 1) = 4;
    P8(M32(0x4cfb70), 1) = P8(M32(0x4cfb74), 1);
    P8(M32(0x4cfb74), 2) = 9;
    P8(M32(0x4cfb70), 2) = P8(M32(0x4cfb74), 2);
    P16(M32(0x4cfb74), 4) = 0x400;
    P16(M32(0x4cfb70), 4) = P16(M32(0x4cfb74), 4);
    P16(M32(0x4cfb74), 8) = 0x100;
    P16(M32(0x4cfb70), 8) = P16(M32(0x4cfb74), 8);
    P16(M32(0x4cfb74), 6) = 0x200;
    P16(M32(0x4cfb70), 6) = P16(M32(0x4cfb74), 6);
    P8(M32(0x4cfb74), 3) = 3;
    P8(M32(0x4cfb70), 3) = P8(M32(0x4cfb74), 3);
}

/* ---------------------------------------------------------------- Proving Ground results states 2..4 */

/* common tail: any of the two button bits (0x1010) in the pad word -> countdown 0x4cf920 = 150, state 0x4cf924 = 4;
 * otherwise decrement the countdown and when it is not positive load (reload, next). */
static void pk_tail(uint32_t pad, uint32_t reload, uint32_t next)
{
    int32_t n;
    if (pad & 0x1010) {
        M32(0x4cf920) = 0x96;
        M32(0x4cf924) = 4;
        return;
    }
    n = (int32_t)M32(0x4cf920) - 1;
    M32(0x4cf920) = (uint32_t)n;
    if (n <= 0) {
        M32(0x4cf920) = reload;
        M32(0x4cf924) = next;
    }
}

/* 0x43cf80 Pk_ResultsState2(pad): back, boxes, title; timeout -> (30, state 2) */
void __cdecl re_Pk_ResultsState2(uint32_t pad)
{
    V0(0x43d0f0); V0(0x43d140); V0(0x43d240);
    pk_tail(pad, 0x1e, 2);
}

/* 0x43cfe0 Pk_ResultsState3(pad): + win counts; timeout -> (30, state 3) */
void __cdecl re_Pk_ResultsState3(uint32_t pad)
{
    V0(0x43d0f0); V0(0x43d140); V0(0x43d240); V0(0x43d280);
    pk_tail(pad, 0x1e, 3);
}

/* 0x43d040 Pk_ResultsState4(pad): + stat table; timeout -> (150, state 4) */
void __cdecl re_Pk_ResultsState4(uint32_t pad)
{
    V0(0x43d0f0); V0(0x43d140); V0(0x43d240); V0(0x43d280); V0(0x43d450);
    pk_tail(pad, 0x96, 4);
}

/* ---------------------------------------------------------------- boss 2 debris */

/* 0x43e620 Boss2_DebrisUpdate(task): data layout: +0 life (u16), +2/+4 rot (u16), +6/+8 rot step (u16), +0xc..0x14 pos, +0x18..0x20
 * velocity, +0x24 model, +0x28 matrix (0x30).  When the pause byte 0x4dcdae is 0: integrate (gravity 0x44dcbc on vy), rotate, count
 * life down (0 -> task state 2, no draw).  Then draw: push, translate(pos), multiply(matrix), RotZ(+4), RotX(+2), draw model, pop. */
void __cdecl re_Boss2_DebrisUpdate(EvNode *task)
{
    uint8_t *d = task->data;
    if (G8(0x4dcdae) == 0) {
        uint16_t life;
        PF(d, 0xc) = PF(d, 0x18) + PF(d, 0xc);
        PF(d, 0x10) = PF(d, 0x1c) + PF(d, 0x10);
        PF(d, 0x14) = PF(d, 0x20) + PF(d, 0x14);
        PF(d, 0x1c) = PF(d, 0x1c) - KF(0x44dcbc);
        P16(d, 2) = (uint16_t)(P16(d, 2) + P16(d, 6));
        P16(d, 4) = (uint16_t)(P16(d, 4) + P16(d, 8));
        life = (uint16_t)(P16(d, 0) - 1);
        P16(d, 0) = life;
        if (life == 0) {
            task->state = 2;
            return;
        }
    }
    CALL(int, __cdecl, 0x441a90, (void))();
    MAT_TRANS(P32(d, 0xc), P32(d, 0x10), P32(d, 0x14));
    CALL(void, __cdecl, 0x4418a0, (uint32_t))((uintptr_t)d + 0x28);
    CALL(void, __cdecl, 0x441d00, (uint32_t))(P16(d, 4));
    CALL(void, __cdecl, 0x441af0, (uint32_t))(P16(d, 2));
    CALL(void, __cdecl, 0x4421c0, (uint32_t))(P32(d, 0x24));
    CALL(int, __cdecl, 0x441a70, (void))();
}

#define EASE(o) CALL(long double, __cdecl, 0x43e340, (uint32_t))((uint32_t)(uintptr_t)(o))   /* Boss2_EaseRatio, result in st0 */
#define EV_ALLOC(n) CALL(EvNode *, __cdecl, 0x426770, (uint32_t))(n)
#define COPY30(src, dst) CALL(void, __cdecl, 0x40eac0, (uint32_t, uint32_t))((uint32_t)(uintptr_t)(src), (uint32_t)(uintptr_t)(dst))

/* 0x43e430 Boss2_SpawnDebris(task): obj data byte +0x5c = 0 / 1 spawns one debris per entry of a 0-terminated pointer table (0x480084 /
 * 0x48019c), entry offsets from 0x4800c4/0x48af0c resp. 0x4801cc/0x48affc; any other value spawns a single falling piece.
 * Each debris is an event (id 0xa, fn Boss2_DebrisUpdate, 0x58-byte body) whose matrix block (+0x28) is the object matrix copy. */
void __cdecl re_Boss2_SpawnDebris(EvNode *task)
{
    uint8_t *obj = task->data;
    uint8_t kind = P8(obj, 0x5c);
    uint32_t off, vel, cur;          /* offset table (edi), velocity table (ebp), 0-terminated model table cursor */

    if (kind == 0) {
        off = 0x4800c4; vel = 0x48af0c; cur = 0x480084;
    } else if (kind == 1) {
        off = 0x4801cc; vel = 0x48affc; cur = 0x48019c;
    } else {
        EvNode *ev = EV_ALLOC(0x58);
        uint8_t *e;
        if (ev == NULL) return;
        e = ev->data;
        ev->fn = (void (__cdecl *)(EvNode *))(uintptr_t)0x43e620;
        ev->id = 0xa;
        P32(e, 0xc) = P32(obj, 0xc);
        PF(e, 0x10) = (float)(EASE(task) + PF(obj, 0x10));
        P32(e, 0x14) = P32(obj, 0x14);
        PF(e, 0x18) = -(PF(obj, 0x18) * KF(0x44dcb0));
        P32(e, 0x1c) = 0;
        PF(e, 0x20) = -(PF(obj, 0x20) * KF(0x44dcb0));
        P16(e, 2) = 0;
        P16(e, 4) = 0;
        P16(e, 6) = 0x100;
        P16(e, 8) = 0x1000;
        P16(e, 0) = 0x1e;
        P32(e, 0x24) = 0x656a40;
        COPY30((uintptr_t)obj + 0x28, (uintptr_t)e + 0x28);
        return;
    }

    while (M32(cur) != 0) {
        EvNode *ev = EV_ALLOC(0x58);
        uint8_t *e;
        if (ev == NULL) return;
        e = ev->data;
        ev->fn = (void (__cdecl *)(EvNode *))(uintptr_t)0x43e620;
        ev->id = 0xa;
        CALL(void, __cdecl, 0x441ac0, (void))();                       /* Mat_PushUnit */
        {
            float y = (float)(EASE(task) + PF(obj, 0x10));
            MAT_TRANS(P32(obj, 0xc), f2u(y), P32(obj, 0x14));
        }
        CALL(void, __cdecl, 0x4418a0, (uint32_t))((uintptr_t)obj + 0x28);
        MAT_TRANS(P32(off, 0), P32(off, 4), P32(off, 8));
        CALL(void, __cdecl, 0x40e9b0, (uint32_t, uint32_t, uint32_t))((uintptr_t)e + 0xc, (uintptr_t)e + 0x10, (uintptr_t)e + 0x14);
        CALL(int, __cdecl, 0x441a70, (void))();                        /* Mat_Pop */
        P16(e, 2) = 0;
        P16(e, 4) = 0;
        P16(e, 6) = 0x38e;
        P16(e, 8) = 0;
        P32(e, 0x18) = P32(vel, 0);
        PF(e, 0x1c) = PF(vel, 4) * KF(0x44dcb8);
        P32(e, 0x20) = P32(vel, 8);
        P16(e, 0) = 0x1e;
        P32(e, 0x24) = M32(cur);
        COPY30((uintptr_t)obj + 0x28, (uintptr_t)e + 0x28);
        off += 0xc;
        vel += 0x14;
        cur += 4;
    }
}

/* ---------------------------------------------------------------- stage-object helpers (stage timer 0x4db984) */

/* 0x440450 ScriptOp_SetXZ(obj, cursor): obj +0x17c = dword at **cursor + 0xc, +0x184 = dword at **cursor + 0x14, *cursor += 0x18. */
void __cdecl re_ScriptOp_SetXZ(uint8_t *obj, uint32_t *cursor)
{
    P32(obj, 0x17c) = P32(*cursor, 0xc);
    P32(obj, 0x184) = P32(*cursor, 0x14);
    *cursor = *cursor + 0x18;
}

/* 0x440f50 Obj_CullStoreTimer(obj): word 0x4cf83a = word 0x4db8ca, then Cam_ObjCulled(obj) (its al leaks as the return value). */
uint8_t __cdecl re_Obj_CullStoreTimer(void *obj)
{
    G16(0x4cf83a) = G16(0x4db8ca);
    return CALL(uint8_t, __cdecl, 0x440a40, (void *))(obj);
}

/* 0x440fc0 Obj_AnimPickA(obj): t = timer 0x4db984.  t == 110: anim (word +0x4a) = 0x111.  41 < t <= 99: word +0x44--.
 * otherwise, if dword +0x3c == 0: anim = 0x10f. */
void __cdecl re_Obj_AnimPickA(uint8_t *obj)
{
    int32_t t = (int32_t)M32(0x4db984);
    if (t == 0x6e) { P16(obj, 0x4a) = 0x111; return; }
    if (t < 0x6e && t <= 0x63 && t > 0x41) { P16(obj, 0x44)--; return; }
    if (P32(obj, 0x3c) == 0) P16(obj, 0x4a) = 0x10f;
}

/* 0x441000 Obj_AnimPickB(obj): t == 110: float +0x508 = 0x3d4ccccd, anim 0x125; t == 60: +0x508 = 0x3e4ccccd, anim 0x126; t == 45: anim 0x10a */
void __cdecl re_Obj_AnimPickB(uint8_t *obj)
{
    if ((int32_t)M32(0x4db984) == 0x6e) {
        P32(obj, 0x508) = 0x3d4ccccd;
        P16(obj, 0x4a) = 0x125;
    }
    if ((int32_t)M32(0x4db984) == 0x3c) {
        P32(obj, 0x508) = 0x3e4ccccd;
        P16(obj, 0x4a) = 0x126;
    }
    if ((int32_t)M32(0x4db984) == 0x2d) P16(obj, 0x4a) = 0x10a;
}

/* 0x441050 Obj_AnimPickC(obj): t <= 30: nothing.  t == 59: anim 0x10f, +0x508 = 0x3e4ccccd.  t == 56: anim 0x10c, dword +0x450 =
 * table 0x4c8890[signed byte 0x536012], Obj_CopyWord4c(obj).  otherwise Obj_CopyWord4c(obj). */
void __cdecl re_Obj_AnimPickC(uint8_t *obj)
{
    int32_t t = (int32_t)M32(0x4db984);
    if (t <= 0x1e) return;
    if (t == 0x3b) {
        P16(obj, 0x4a) = 0x10f;
        P32(obj, 0x508) = 0x3e4ccccd;
        return;
    }
    if ((int32_t)M32(0x4db984) == 0x38) {
        uint32_t v = M32(0x4c8890 + (int32_t)(int8_t)G8(0x536012) * 4);
        P16(obj, 0x4a) = 0x10c;
        P32(obj, 0x450) = v;
        CALL(void, __cdecl, 0x440fa0, (void *))(obj);
        return;
    }
    CALL(void, __cdecl, 0x440fa0, (void *))(obj);
}

/* 0x4410c0 Obj_AnimPickD(obj): t == 55: anim 0x10d */
void __cdecl re_Obj_AnimPickD(uint8_t *obj)
{
    if ((int32_t)M32(0x4db984) == 0x37) P16(obj, 0x4a) = 0x10d;
}

/* 0x4410e0 Obj_AnimPickE(obj): dword +0x3c == 0 and t > 319: byte +9 = 0x49, anim = word +0x4c */
void __cdecl re_Obj_AnimPickE(uint8_t *obj)
{
    if (P32(obj, 0x3c) == 0 && (int32_t)M32(0x4db984) > 0x13f) {
        P8(obj, 9) = 0x49;
        P16(obj, 0x4a) = P16(obj, 0x4c);
    }
}

/* 0x441110 Obj_AnimPickF(obj): dword +0x45c = 0x659600; t == 319: anim 0x119 */
void __cdecl re_Obj_AnimPickF(uint8_t *obj)
{
    P32(obj, 0x45c) = 0x659600;
    if ((int32_t)M32(0x4db984) == 0x13f) P16(obj, 0x4a) = 0x119;
}

/* ---------------------------------------------------------------- ranking screen */

/* 0x446430 Rank_DrawHeader(unused): four fixed cells of layer 2 from table 0x4b6898: (12,2) idx 2, (8,7) idx 3, (18,7) idx 4, (33,7) idx 5.
 * Its one argument (the caller's stale byte) is ignored. */
void __cdecl re_Rank_DrawHeader(uint32_t unused)
{
    (void)unused;
    SET_CURSOR(0xc, 2, 2);  SHOW(0x4b6898, 2);
    SET_CURSOR(8, 7, 2);    SHOW(0x4b6898, 3);
    SET_CURSOR(0x12, 7, 2); SHOW(0x4b6898, 4);
    SET_CURSOR(0x21, 7, 2); SHOW(0x4b6898, 5);
}

/* 0x4464b0 Rank_DrawRows(first, table): five rows i = 0..4 at cursor (x,y) = byte pairs 0x4cb070[2i], [2i+1].  Row i is the 8-byte
 * record table[(first+i)*8]: dword score, 3 initials, byte icon.  Draws rank number (first+i+1) with font 0x4cb088 at (x,y),
 * icon sprite 0x4b6ab0[icon] at (x+6,y), the initials at (x+15,y) unless this row is highlighted (signed bytes 0x52b15e / 0x52b15f minus
 * first == i) and the blink phase (|t| & 7, sign restored, t = 0x4db984) is >= 4, and the score at (x+0x17,y) with font 0x4cb084. */
void __cdecl re_Rank_DrawRows(int32_t first, const uint8_t *table)
{
    const uint8_t *rec = table + first * 8 + 7;     /* edi: points at the icon byte of row i */
    const uint8_t *pos = (const uint8_t *)0x4cb070; /* esi */
    int32_t i = 0;                                  /* ebp */
    do {
        uint8_t icon = *rec;
        uint16_t y = pos[1];
        uint16_t x = pos[0];
        char name[4];
        int32_t v, s, t;

        SET_CURSOR(x, y, 2);
        NUMBER(0x4b68b0, (uint32_t)(first + i + 1), 0x4cb088);
        SET_CURSOR((uint16_t)(x + 6), y, 3);
        SHOW(0x4b6ab0, icon);
        name[0] = (char)rec[-3];
        name[1] = (char)rec[-2];
        name[2] = (char)rec[-1];
        name[3] = 0;
        SET_CURSOR((uint16_t)(x + 0xf), y, 2);
        if ((int32_t)(int8_t)G8(0x52b15e) - first == i || (int32_t)(int8_t)G8(0x52b15f) - first == i) {
            v = (int32_t)M32(0x4db984);
            s = v >> 31;
            t = ((v ^ s) - s) & 7;
            t = (t ^ s) - s;
            if (t >= 4) goto skip_name;
        }
        CALL(void, __cdecl, 0x429df0, (uint32_t, uint32_t, uint32_t))(0x4b68b0, (uint32_t)(uintptr_t)name, 2);
    skip_name:
        SET_CURSOR((uint16_t)(x + 0x17), y, 2);
        rec += 8;
        pos += 2;
        NUMBER(0x4b68b0, P32(rec, -0xf), 0x4cb084);
        i++;
    } while ((uintptr_t)pos < 0x4cb07a);
}

/* 0x4463d0 Rank_DrawScreen(page): Hud_ClearLayer(2,3), (2,2), 0x418b30, then Rank_DrawHeader and Rank_DrawRows(page, table) with the
 * table pointer *0x786a94 when byte 0x4cfa0b == 1, else *0x786a90. */
void __cdecl re_Rank_DrawScreen(int32_t page)
{
    uint32_t tbl;
    CLEAR_LAYER(2, 3);
    CLEAR_LAYER(2, 2);
    V0(0x418b30);
    if (G8(0x4cfa0b) == 1) tbl = M32(0x786a94);
    else                   tbl = M32(0x786a90);
    re_Rank_DrawHeader(G8(0x4cfa0b));
    re_Rank_DrawRows(page, (const uint8_t *)(uintptr_t)tbl);
}

/* 0x446620 Rank_ShowCaption0: cursor (2,3) layer 2, show 0x4b6898[0] */
void __cdecl re_Rank_ShowCaption0(void)
{
    SET_CURSOR(2, 3, 2);
    SHOW(0x4b6898, 0);
}

/* ---------------------------------------------------------------- MIDS */

typedef UINT (WINAPI *mm_h_t)(void *);

/* 0x447470 Midi_StreamPause(song): 6 when the magic (song[0] != 'MDSI'), 7 when no stream handle (+0x14), 0 when already paused
 * (flag 4 of +0x18); else midiStreamPause (IAT 0x80748c): nonzero -> 5, success sets flag 4 and returns 0. */
int __cdecl re_Midi_StreamPause(uint8_t *song)
{
    if (P32(song, 0) != 0x4953444d) return 6;
    if (P32(song, 0x14) == 0) return 7;
    if (P32(song, 0x18) & 4) return 0;
    if (((mm_h_t)(uintptr_t)M32(0x80748c))((void *)(uintptr_t)P32(song, 0x14))) return 5;
    P32(song, 0x18) |= 4;
    return 0;
}

/* 0x447640 Midi_ResumeCurrent: when a current song object (0x4ccd34) exists, Midi_StreamPlay(song[0], 1); on success its word +4 = 1 */
void __cdecl re_Midi_ResumeCurrent(void)
{
    uint32_t cur = M32(0x4ccd34);
    if (cur != 0) {
        if (CALL(int, __cdecl, 0x447330, (uint32_t, uint32_t))(P32(cur, 0), 1) == 0)
            P32(M32(0x4ccd34), 4) = 1;
    }
}
