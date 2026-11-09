/* Lane MISC batch misc-b26 (coverage-driven): arcade "continue?" screen and stage-intro (cutscene) camera helpers at
 * 0x423260-0x424470.
 *
 *  - 0x423260 / 0x423340: per-stage timed events of a stage object (o, flags byte p) and its 8-plane position test.
 *  - 0x4237d0: stage-object script op "play sound" (obj, script; op pointer at script+4, 0x10 bytes per op).
 *  - 0x4239e0 / 0x423a90: the continue screen: waiting state (pick a slot with the pointer) and the 0x43-tick exit state.
 *    Work block w = *(state+4): b0 selected slot (0xff none), b1 hit counter, w2 countdown, +4/+8/+c/+18 float camera motion,
 *    +0x10/+0x12 angles, +0x1c[3] per-slot scale.
 *  - 0x423b20-0x423f00: continue screen drawing (models, sprites, digits, labels) and the per-port pointer handler.
 *  - 0x424010 / 0x424040: tiny object helpers.
 *  - 0x424070-0x4243c0: intro camera: load step from table 0x47fb30 (20-byte entries), tick, relative offset (tail-jumps to the
 *    step tick), stage actor table builder, run all simple objects.
 *  - 0x424470: init of a rigid-body-style stage object.
 * The original 0x424140 tail-jumps to 0x424380, so it is a verbatim naked port. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define KF(a)      (MEM(float, a))   /* float constant in the EXE's .rdata, read as a float like the original's fld dword */

#define B26_SND(x)         CALL(void, __cdecl, 0x431ee0, (uint32_t))(x)
#define B26_PUSH()         CALL(void, __cdecl, 0x441a90, (void))()
#define B26_PUSHUNIT()     CALL(int, __cdecl, 0x441ac0, (void))()
#define B26_POP()          CALL(int, __cdecl, 0x441a70, (void))()
#define B26_TRANS(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define B26_TRANSF(x, y, z) CALL(void, __cdecl, 0x441e70, (float, uint32_t, uint32_t))(x, y, z)
#define B26_SCALE(x, y, z) CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define B26_ROTZ(a)        CALL(void, __cdecl, 0x441c00, (uint32_t))(a)
#define B26_ROTX(a)        CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define B26_XFORM(x, y, z, o) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, o)
#define B26_DRAWOBJ(m)     CALL(void, __cdecl, 0x4421c0, (void *))(m)
#define B26_SPRITE(r, s, k) CALL(void, __cdecl, 0x4459d0, (void *, void *, uint32_t))(r, s, k)
#define B26_TEXT(v, s, k)  CALL(void, __cdecl, 0x444360, (void *, void *, uint32_t))(v, s, k)
#define B26_RECT(a, b, c, d, e) CALL(void, __cdecl, 0x423e40, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(a, b, c, d, e)
#define B26_LABEL(a, b, c) CALL(void, __cdecl, 0x423df0, (uint32_t, uint32_t, uint32_t))(a, b, c)

#define STAGE_TIMER   MEM(uint16_t, 0x4db8d8)
#define STAGE_PTR     MEM(uint8_t *, 0x4cf164)
#define PORT_MASK     MEM(int8_t, 0x4dcdaf)          /* bit n set: slot n unavailable */

/* MSVC __ftol: truncate through a 64-bit fistp and keep the low dword. */
static inline int32_t b26_ftol(long double x) { return (int32_t)(int64_t)x; }

/* 0x423260 Obj_StageTimedEvent(o, p): per-type timed event of a stage object; p = flags byte of the stage record. */
void __cdecl re_Obj_StageTimedEvent(uint8_t *o, uint8_t *p)
{
    switch (S8(o, 7)) {
    case 0:
        if (STAGE_TIMER < 0xc63 || STAGE_TIMER > 0xc75) { *p &= 0xbf; return; }
        *p |= 0x40;
        return;
    case 1:
        if (STAGE_TIMER > 0x45 && STAGE_TIMER < 0x51 && (MEM(uint32_t, 0x4cf168) & 0xf) == 0)
            CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        MEM(uint8_t, 0x52b468) = 0;
        CALL(void, __cdecl, 0x423340, (void *, void *))(o, p);
        return;
    case 2:
        if (STAGE_TIMER < 0x81b) *p |= 0x40;
        if (STAGE_TIMER == 0x81b) { *p &= 0xbf; return; }
        break;
    case 3:
        if (STAGE_TIMER == 0x1298) U32(o, 0x24) = 0xc0d00000u;
        break;
    }
}

/* 0x423340 Obj_PlaneHit(o, p): when p&0x30, find the first of 8 planes (0x46badc, 3 floats each) whose transformed y is <= o.y;
 * on a hit, back the position off by the offset and switch to state 0x422bc0 with plane bits in the flags. */
void __cdecl re_Obj_PlaneHit(uint8_t *o, uint8_t *p)
{
    float v[3];
    uint8_t i;
    uint32_t *pl = (uint32_t *)0x46badc;
    if ((*p & 0x30) == 0) return;
    B26_PUSH();
    CALL(void, __cdecl, 0x441840, (void *))((void *)0x4db940);
    CALL(void, __cdecl, 0x4418a0, (void *))(o + 0x370);
    for (i = 0; i < 8; i++, pl += 3) {
        B26_XFORM(pl[0], pl[1], pl[2], v);
        if (F32(o, 0x24) >= v[1]) {        /* fcomp: unordered counts as "below" */
            F32(o, 0x8c) = F32(o, 0x8c) - F32(o, 0x17c);
            F32(o, 0x90) = F32(o, 0x90) - F32(o, 0x180);
            F32(o, 0x94) = F32(o, 0x94) - F32(o, 0x184);
            U32(o, 0x38) = 0x422bc0;
            U32(o, 0) |= ((uint32_t)*p & 0xffffffe0u) << 26;
            break;
        }
    }
    B26_POP();
}

/* 0x4237d0 Scr_PlaySound(o, s): script op: sound id at op+8. */
void __cdecl re_Scr_PlaySound(void *o, uint8_t *s)
{
    B26_SND(U32(U32(s, 4), 8));
    U32(s, 4) = U32(s, 4) + 0x10;
}

/* 0x4239e0 Continue_Wait(st): continue screen, waiting for a slot pick (st+4 = work block). */
void __cdecl re_Continue_Wait(uint8_t *st)
{
    uint8_t *w = (uint8_t *)U32(st, 4);
    int16_t t;
    CALL(void, __cdecl, 0x423b20, (void *))(w);
    CALL(void, __cdecl, 0x424bc0, (void))();
    CALL(void, __cdecl, 0x40f6c0, (uint32_t))(1);
    if (MEM(uint8_t, 0x4cf1c1) == 2) CALL(void, __cdecl, 0x423f00, (void *, void *))(w, (void *)0x52b8f0);
    if (MEM(uint8_t, 0x4cf205) == 2) CALL(void, __cdecl, 0x423f00, (void *, void *))(w, (void *)0x52b940);
    t = S16(w, 2);
    S16(w, 2) = (int16_t)(t - 1);
    if (t <= 0) {
        if (*w == 0xff) {
            uint8_t c = 0;
            do {
                if (((int32_t)PORT_MASK & (1 << (c & 0x1f))) == 0) { *w = c; break; }
                c++;
            } while ((int8_t)c < 3);
        }
        S16(STAGE_PTR, 0x18) = (int16_t)(int8_t)*w;
        U32(st, 8) = 0x423a90;
        U16(w, 2) = 0x43;
    }
}

/* 0x423a90 Continue_Leave(st): after the pick: slide the camera for 0x43 ticks, then back to mode state 2 (continue chosen). */
void __cdecl re_Continue_Leave(uint8_t *st)
{
    uint8_t *w = (uint8_t *)U32(st, 4);
    int16_t t;
    CALL(void, __cdecl, 0x423b20, (void *))(w);
    F32(w, 8) = F32(w, 8) - F32(w, 0x18);
    F32(w, 4) = F32(w, 4) + KF(0x44d710);
    F32(w, 0xc) = F32(w, 0xc) + KF(0x44d714);
    F32(w, 0x18) = F32(w, 0x18) + KF(0x44d718);
    S16(w, 0x10) = (int16_t)(S16(w, 0x10) - 0x444);
    S16(w, 0x12) = (int16_t)(S16(w, 0x12) + 0x444);
    CALL(void, __cdecl, 0x424010, (void *, void *))(w, (void *)0x4cf1c0);
    CALL(void, __cdecl, 0x424010, (void *, void *))(w, (void *)0x4cf204);
    t = S16(w, 2);
    S16(w, 2) = (int16_t)(t - 1);
    if (t <= 0) {
        MEM(uint16_t, 0x4cf120) = 3;
        *st = 2;
    }
}

/* 0x423b20 Continue_Draw(w). */
void __cdecl re_Continue_Draw(void *w)
{
    B26_PUSHUNIT();
    B26_SCALE(0xbf800000u, 0xbf800000u, 0x3f800000u);
    CALL(void, __cdecl, 0x423b60, (void *))(w);
    CALL(void, __cdecl, 0x423c10, (void *))(w);
    B26_POP();
}

/* 0x423b60 Continue_DrawModels(w): the three slot models (tables 0x4767f0 position x, 0x476800 model). */
void __cdecl re_Continue_DrawModels(uint8_t *w)
{
    uint8_t c = 0;
    do {
        if (((1 << (c & 0x1f)) & (int32_t)PORT_MASK) == 0) {
            int32_t i = (int8_t)c;
            B26_PUSH();
            B26_TRANS(MEM(uint32_t, 0x4767f0 + i * 4), 0x403e161eu, 0x42b40000u);
            if (*w != c) {
                B26_TRANSF(F32(w, i * 4 + 0x1c) * F32(w, 4), U32(w, 8), U32(w, 0xc));
                B26_ROTZ(U16(w, 0x12));
                B26_ROTX(U16(w, 0x10));
            }
            B26_DRAWOBJ((void *)MEM(uint32_t, 0x476800 + i * 4));
            B26_POP();
        }
        c++;
    } while ((int8_t)c < 3);
}

/* 0x423c10 Continue_DrawHud(w): slot sprites, blinking prompt, countdown digits, background. */
void __cdecl re_Continue_DrawHud(uint8_t *w)
{
    int8_t sel = (int8_t)*w;
    if (sel == -1) {
        uint8_t c = 0;
        int32_t t, s, v;
        int16_t n;
        do {
            if (((1 << (c & 0x1f)) & (int32_t)PORT_MASK) == 0) {
                int32_t i = (int8_t)c;
                B26_RECT(MEM(uint16_t, 0x4767d8 + i * 8), MEM(uint16_t, 0x4767da + i * 8), MEM(uint32_t, 0x4767dc + i * 8), 0x48, 0xe);
                B26_RECT(MEM(uint16_t, 0x4767b0 + i * 8), MEM(uint16_t, 0x4767b2 + i * 8), MEM(uint32_t, 0x4767b4 + i * 8),
                         MEM(uint16_t, 0x4767c8 + i * 4), MEM(uint16_t, 0x4767ca + i * 4));
            }
            c++;
        } while ((int8_t)c < 3);
        t = MEM(int32_t, 0x4cf168);
        s = t >> 31;
        v = ((((t ^ s) - s) & 0xf) ^ s) - s;
        if (v < 10) B26_RECT(0xffffffd6u, 0x46, 0x46df80, 0x100, 0x18);
        n = S16(w, 2);
        B26_RECT(0x6c, 0xffffffa0u, MEM(uint32_t, 0x476778 + (((n / 30) / 10) % 10) * 4), 0x1d, 0x1d);
        B26_RECT(0x78, 0xffffffa0u, MEM(uint32_t, 0x476778 + ((n / 30) % 10) * 4), 0x1d, 0x1d);
    } else {
        int16_t n = S16(w, 2);
        int32_t a = n < 0 ? -(int32_t)n : n;
        if ((a & 1) != 0 && sel != 3) {
            int32_t i = sel;
            B26_RECT(MEM(uint16_t, 0x4767d8 + i * 8), MEM(uint16_t, 0x4767da + i * 8), MEM(uint32_t, 0x4767dc + i * 8), 0x48, 0x10);
            i = (int8_t)*w;
            B26_RECT(MEM(uint16_t, 0x4767b0 + i * 8), MEM(uint16_t, 0x4767b2 + i * 8), MEM(uint32_t, 0x4767b4 + i * 8),
                     MEM(uint16_t, 0x4767c8 + i * 4), MEM(uint16_t, 0x4767ca + i * 4));
        }
    }
    B26_RECT(0, 0xffffffa0u, 0x46df70, 0x12f, 0x2b);
    B26_LABEL(0xffffffb8u, 0x3f, 0x46de40);
    B26_LABEL(0x64, 0x3f, 0x46de50);
}

/* 0x423df0 Hud_DrawLabel(x, y, text): text at (x, y, 90.0, 1.0). */
void __cdecl re_Hud_DrawLabel(int16_t x, int16_t y, void *text)
{
    float v[4];
    v[0] = (float)(int32_t)x;
    v[1] = (float)(int32_t)y;
    ((uint32_t *)v)[2] = 0x42b40000u;
    ((uint32_t *)v)[3] = 0x3f800000u;
    B26_TEXT(v, text, 0);
}

/* 0x423e40 Hud_DrawSpriteRect(cx, cy, sprite, w, h): sprite centred horizontally on x = cx*k1 - w/2 + k2 (truncated), y = cy*2 + 240 - h/2. */
void __cdecl re_Hud_DrawSpriteRect(int16_t cx, int16_t cy, void *spr, int16_t w, int16_t h)
{
    float r[4];
    int16_t x0, y0;
    long double v = (long double)(int32_t)cx * KF(0x44d724);
    v = v - (long double)(int32_t)(int16_t)(w / 2);
    v = v + KF(0x44d728);
    x0 = (int16_t)b26_ftol(v);
    y0 = (int16_t)((int16_t)(cy * 2 + 0xf0) - (int16_t)(h / 2));
    r[0] = (float)(int32_t)x0;
    r[1] = (float)(int32_t)y0;
    r[2] = (float)((int32_t)w + (int32_t)x0);
    r[3] = (float)((int32_t)h + (int32_t)y0);
    B26_SPRITE(r, spr, 2);
}

/* 0x423f00 Continue_PortInput(w, port): sound on button, hit-test the pointer against the slots / the "ok" box. */
void __cdecl re_Continue_PortInput(uint8_t *w, uint8_t *port)
{
    int16_t slotX[3] = { -0xa0, -0x30, 0x40 };
    if (U8(port, 0x2c) != 0) { B26_SND(0xa01103ffu); return; }
    if (U8(port, 2) == 0) return;
    B26_SND(0xa01102ffu);
    if (S16(w, 2) < 0x1e) {
        if (S16(port, 0x14) > -0xa1 && S16(port, 0x14) < -0x3f && S16(port, 0x16) > 0x2f && S16(port, 0x16) < 0x51)
            w[1]++;
        if ((int8_t)w[1] > 3 && S16(w, 2) != 0 && *(int8_t *)MEM(uint32_t, 0x786aa0) == 2) {
            MEM(uint8_t, 0x4dcdaf) = 7;
            w[0] = 3;
            U16(w, 2) = 0;
            return;
        }
    }
    if (S16(port, 0x16) > -0x46 && S16(port, 0x16) < 0x24) {
        int32_t i;
        for (i = 0; i <= 2; i++) {
            if (((int32_t)PORT_MASK & (1 << (i & 0x1f))) == 0 &&
                slotX[i] <= S16(port, 0x14) && (int32_t)S16(port, 0x14) <= slotX[i] + 0x60) {
                U16(w, 2) = 0;
                w[0] = (uint8_t)i;
                return;
            }
        }
    }
}

/* 0x424010 Continue_CheckCancel(w, port): an active port whose pad has bit 3 of +0xf or state 1 cancels the countdown. */
void __cdecl re_Continue_CheckCancel(uint8_t *w, uint8_t *port)
{
    if (U8(port, 1) == 2) {
        uint8_t *pad = (uint8_t *)U32(port, 0xc);
        if ((U8(pad, 0xf) & 8) != 0 || U8(pad, 2) == 1) U16(w, 2) = 0;
    }
}

/* 0x424040 Obj_RunStateFn(o): clear o+0x3a, run the state function (o+4), then latch o+2 from (o+0x34 & o+0xe). */
void __cdecl re_Obj_RunStateFn(uint8_t *o)
{
    typedef void (__cdecl *ObjFn)(void *);
    U8(o, 0x3a) = 0;
    if (U32(o, 4) != 0) ((ObjFn)(uintptr_t)U32(o, 4))(o);
    U8(o, 2) = 0;
    if ((U16(o, 0x34) & U16(o, 0xe)) != 0) U8(o, 2) = 1;
}

/* 0x424070 Cutscene_LoadStep(): load camera step (stage+0x1c, +12 for course 4) from the 20-byte table at 0x47fb30. */
void __cdecl re_Cutscene_LoadStep(void)
{
    uint8_t *st = STAGE_PTR;
    int16_t idx = (int16_t)(S16(st, 0x1c) + (int16_t)(S16(st, 0x18) == 4 ? 0xc : 0));
    uint8_t *e = (uint8_t *)0x47fb30 + (int32_t)idx * 0x14;
    MEM(uint32_t, 0x4db8b8) = U32(e, 0);
    MEM(uint32_t, 0x4db8c0) = U32(e, 8);
    MEM(uint16_t, 0x4db8b2) = U16(e, 0xe);
    MEM(uint16_t, 0x4db8c4) = U16(e, 0x10);
    MEM(uint32_t, 0x4db8bc) = U32(e, 4);
    MEM(uint16_t, 0x4db8b4) = U16(e, 0xc);
    MEM(int32_t, 0x4db984) = S16(e, 0x12);
    CALL(void, __cdecl, 0x424100, (void))();
}

/* 0x424100 Cutscene_Tick(): camera update with the current step values, advance the stage timer. */
void __cdecl re_Cutscene_Tick(void)
{
    CALL(void, __cdecl, 0x403730, (void))();
    CALL(void, __cdecl, 0x442060, (uint32_t))(MEM(uint16_t, 0x4db8c4));
    CALL(void, __cdecl, 0x4084b0, (void *))((void *)0x4db8b0);
    CALL(void, __cdecl, 0x408520, (void *))((void *)0x4db8b0);
    STAGE_TIMER++;
}

/* 0x424140 Cutscene_Offset(dx, dy, dz, dax, day): add to the camera step values, then tail-jump to Cutscene_StepTick (0x424380). */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Cutscene_Offset(float dx, float dy, float dz, int16_t dax, int16_t day)
{
    MEM(float, 0x4db8b8) = MEM(float, 0x4db8b8) + dx;
    MEM(float, 0x4db8bc) = MEM(float, 0x4db8bc) + dy;
    MEM(float, 0x4db8c0) = MEM(float, 0x4db8c0) + dz;
    MEM(uint16_t, 0x4db8b2) = (uint16_t)(MEM(uint16_t, 0x4db8b2) + (uint16_t)dax);
    MEM(uint16_t, 0x4db8b4) = (uint16_t)(MEM(uint16_t, 0x4db8b4) + (uint16_t)day);
    CALL(void, __cdecl, 0x424380, (void))();
}
#else
__attribute__((naked)) void __cdecl re_Cutscene_Offset(float dx, float dy, float dz, int16_t dax, int16_t day)
{
    __asm__ volatile("flds 4(%esp)\n\t"
                     "fadds 0x4db8b8\n\t"
                     "flds 8(%esp)\n\t"
                     "fadds 0x4db8bc\n\t"
                     "flds 0xc(%esp)\n\t"
                     "fadds 0x4db8c0\n\t"
                     "fxch %st(2)\n\t"
                     "fstps 0x4db8b8\n\t"
                     "fstps 0x4db8bc\n\t"
                     "fstps 0x4db8c0\n\t"
                     "movw 0x10(%esp), %ax\n\t"
                     "movw 0x14(%esp), %cx\n\t"
                     "addw %ax, 0x4db8b2\n\t"
                     "addw %cx, 0x4db8b4\n\t"
                     "movl $0x424380, %edx\n\t"
                     "jmp *%edx");
}
#endif

/* 0x424190 Stage_BuildActorTable(): build the 8-byte-per-entry table at 0x52b330 from the stage's actor list, register each
 * actor in the actor array (0x52bbe0, 0x5d0 each), and apply per-course tweaks (stage 6). */
void __cdecl re_Stage_BuildActorTable(void)
{
    uint8_t *cur = STAGE_PTR;
    uint8_t *list = (uint8_t *)U32(U32(U32(MEM(uint32_t, 0x4c8870 + (int32_t)S16(cur, 0x18) * 4), 0), 0), (int32_t)S16(STAGE_PTR, 0x1c) * 8);
    uint16_t n = 0;
    uint8_t *tab = (uint8_t *)0x52b330;
    int32_t i;
    while (list[0] != 0xff) {
        int32_t k = (int16_t)n;
        uint8_t *ent = list + k * 0x24;
        tab[k * 8] = (ent[6] == 0xff) ? 1 : 0;
        tab[k * 8 + 1] = 0xff;
        n++;
        tab[k * 8 + 2] = 0;
        U32(tab, k * 8 + 4) = (uint32_t)ent;
        if (list[(int32_t)(int16_t)n * 0x24] == 0xff) break;
    }
    MEM(uint16_t, 0x52b43e) = n;
    *STAGE_PTR = 0;
    S16(STAGE_PTR, 0x12) = 0;
    S16(STAGE_PTR, 0x14) = 0;
    CALL(void, __cdecl, 0x40a990, (void))();
    i = 0;
    if ((int16_t)MEM(uint16_t, 0x52b43e) > 0) {
        uint8_t *e = tab;
        do {
            int16_t a = CALL(int16_t, __cdecl, 0x414830, (uint32_t))(U32(e, 4));
            int32_t off = (int32_t)a * 0x5d0;
            e[1] = (uint8_t)a;
            MEM(uint8_t, 0x52bbea + off) = (uint8_t)i;
            i++;
            MEM(uint32_t, 0x52c1a8 + off) = (uint32_t)e;
            e += 8;
        } while ((int16_t)MEM(uint16_t, 0x52b43e) > i);
    }
    if (S16(STAGE_PTR, 0x18) == 6) {
        switch (S16(STAGE_PTR, 0x1c)) {
        case 2:
            MEM(uint32_t, 0x52c03c) = 0x658e00;
            return;
        case 4:
            MEM(uint8_t, 0x52c0d2) = 2;
            MEM(uint32_t, 0x52c030) = 0x607960;
            return;
        case 6: case 7: case 10:
            MEM(uint16_t, 0x52bc2a) = 0x10f;
            /* fall through */
        case 11: {
            int32_t b = MEM(int8_t, 0x536012);
            MEM(uint32_t, 0x52bcb8) = MEM(uint32_t, 0x4927f0 + (uint32_t)MEM(uint8_t, 0x47ff08 + b) * 4);
            MEM(uint32_t, 0x52c288) = MEM(uint32_t, 0x4927f0 + (uint32_t)MEM(uint8_t, 0x47ff0b + b) * 4);
            CALL(void, __cdecl, 0x40bbe0, (void *))((void *)0x52bbe0);
            CALL(void, __cdecl, 0x40bbe0, (void *))((void *)0x52c1b0);
            CALL(void, __cdecl, 0x40bb50, (void *))((void *)0x52c1b0);
            return;
        }
        case 8:
            MEM(uint32_t, 0x52cbdc) = 0x658e10;
            /* fall through */
        case 9:
            MEM(uint32_t, 0x52c03c) = 0x658e10;
            return;
        }
    }
}

/* 0x424380 Cutscene_StepTick(): tick; when the step's countdown (0x4db984) runs out, advance to the next step; returns 1 then. */
int32_t __cdecl re_Cutscene_StepTick(void)
{
    int32_t n;
    CALL(void, __cdecl, 0x424100, (void))();
    n = MEM(int32_t, 0x4db984) - 1;
    MEM(int32_t, 0x4db984) = n;
    if (n < 1) {
        CALL(void, __cdecl, 0x4265f0, (void))();
        MEM(uint8_t, 0x4dcddc)++;
        S16(STAGE_PTR, 0x1c)++;
        return 1;
    }
    return 0;
}

/* 0x4243c0 StageObj_RunAllSimple(): set up the camera matrix, roll the tick random (0x4ea200 = rand/65536), run the 25 live slots. */
void __cdecl re_StageObj_RunAllSimple(void)
{
    uint8_t *p = (uint8_t *)0x4dd160;
    int32_t n = 0x19;
    int32_t r;
    B26_PUSHUNIT();
    B26_ROTZ(MEM(uint16_t, 0x4db8b4));
    B26_ROTX(MEM(uint16_t, 0x4db8b2));
    B26_XFORM(0, 0, 0x3f800000u, (void *)0x4db8f0);
    B26_POP();
    r = CALL(int32_t, __cdecl, 0x4050b0, (void))();
    MEM(float, 0x4ea200) = (float)((long double)r * KF(0x44d734));
    do {
        if ((U32(p, 0) & 0x80) != 0) ((void (__cdecl *)(void *))(uintptr_t)U32(p, 0x38))(p);
        p += 0x858;
        n--;
    } while (n != 0);
}

/* 0x424470 Obj_InitRigid424470(o): arm the body block at o+0x730, pick the model from table 0x47fee0 by type (o+7), run state 0x4244c0. */
void __cdecl re_Obj_InitRigid424470(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    U16(w, 8) = 0;
    U8(w, 4) = 0x40;
    U8(o, 0xf) = 2;
    U32(o, 0) |= 0x40;
    U32(w, 0xc) = MEM(uint32_t, 0x47fee0 + (int32_t)S8(o, 7) * 4);
    U8(o, 0xb) = 0x10;
    U32(o, 0x38) = 0x4244c0;
    CALL(void, __cdecl, 0x4244c0, (void *))(o);
}
