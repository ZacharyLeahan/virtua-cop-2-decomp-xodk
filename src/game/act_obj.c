/* Lane ACT: stage-object init callbacks of tbl_ActorCallbacks_46d858 (stage 7; most are shared with 0x475d70 = stage 1).
 * Each one sets up the object's work area (+0x730: RigidBody via Body_Init, or a Spring) and stores the per-tick state
 * function in obj->fn; some call it once right away.  See docs/decomp-act.md. */
#include "act.h"

#define BODY(o) ((void *)&(o)->u)
#define SPRING(o) ((float *)&(o)->u)
#define SETFN(o, va) ((o)->fn = (StageObjFn)(uintptr_t)(va))
#define CALLFN(va, o) CALL(void, __cdecl, va, (StageObj *))(o)
#define PARAMS(va) ((const uint32_t *)(uintptr_t)(va))
#define G_SPRING_A(i) ((float *)(uintptr_t)(0x4dcde0 + (i) * 0x48))   /* per-variant springs */
#define G_SPRING_B(i) ((float *)(uintptr_t)(0x4dd070 + (i) * 0x48))

/* stage 7: copy x / z of the position into pos2 (dword moves, not float loads) */
static inline void stage7_copy_pos(StageObj *o)
{
    if (STAGE_NUM == 7) {
        uint32_t *p = (uint32_t *)o->pos, *q = (uint32_t *)o->pos2;
        uint32_t x = p[0], z = p[2];
        q[0] = x;
        q[2] = z;
    }
}

/* 0x41b450: index 0 of every table; a "static" object whose per-tick function only draws it */
void __cdecl re_Obj_DrawOnly(StageObj *o)
{
    ACT_COV();
    StageObj_Draw((uint8_t *)o);
}

/* 0x4310e0: RigidBody with the params of {params, ?}[variant] at 0x48ae18 -> state 0x431110 */
void __cdecl re_Obj_InitBodyByVariant(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), *(const uint32_t **)(uintptr_t)(0x48ae18 + o->variant * 8));
    SETFN(o, 0x431110);
}

/* 0x42fa30 */
void __cdecl re_Obj_Init42fa30(StageObj *o)
{
    ACT_COV();
    SETFN(o, 0x42fa40);
}

/* 0x41f760: body 0x469c90, per-variant spring B with k = (6, 8, 10), damping 0.8 -> state 0x41f7d0 */
void __cdecl re_Obj_Init41f760(StageObj *o)
{
    uint32_t k[3];
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x469c90));
    k[0] = 0x40c00000; k[1] = 0x41000000; k[2] = 0x41200000;
    Spring_Init(G_SPRING_B(o->variant), k, 0x3f4ccccd);
    SETFN(o, 0x41f7d0);
}

/* 0x41f1e0: body 0x46a2e8 -> state 0x41f210 */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Obj_Init41f1e0(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46a2e8));
    SETFN(o, 0x41f210);
}
#endif

/* 0x41f090: body 0x46a128 -> state 0x41ef80, run once now */
#if 0 /* superseded by the verbatim naked port in misc_fix3.c */
void __cdecl re_Obj_Init41f090(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46a128));
    SETFN(o, 0x41ef80);
    CALLFN(0x41ef80, o);
}
#endif

/* 0x41e950: own spring k = (6, 8, 10); damping 0.9922 for variant 0 (which also links to slot 0), 0.9 for variant 1.
 * Any other variant passes an uninitialised local (the original's [esp] slot), handed in by the naked entry below. */
__attribute__((used)) void __cdecl act_Init41e950(StageObj *o, uint32_t staleDamp)
{
    uint32_t k[3], damp = staleDamp;
    ACT_COV();
    k[0] = 0x40c00000; k[1] = 0x41000000; k[2] = 0x41200000;
    switch (o->variant) {
    case 0: o->link = STAGE_OBJS; damp = 0x3f7e01ff; break;
    case 1: damp = 0x3f666666; break;
    }
    Spring_Init(SPRING(o), k, damp);
    SETFN(o, 0x41e9c0);
}
/* entry esp - 0x10 is the original's local that is only written for variants 0 / 1 */
#ifdef VC2_WASM
void __cdecl re_Obj_Init41e950(StageObj *o)
{
    act_Init41e950(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_Init41e950(StageObj *o)
{
    __asm__ volatile("movl -0x10(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _act_Init41e950\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* 0x422980: mode = byte at 0x475d30 + variant * 12 (12-byte per-variant records) -> state 0x4229b0 */
void __cdecl re_Obj_InitDrawFlagsByVariant(StageObj *o)
{
    ACT_COV();
    uint32_t m = *(const uint8_t *)(uintptr_t)(0x475d30 + o->variant * 12);
    SETFN(o, 0x4229b0);
    o->mode = m;
}

/* 0x421f70 / 0x422030 / 0x4220d0: the three variants of one object (angles from small tables, body, mode 3, the variant
 * byte rewritten to 0 / 1 / 2) -> common state 0x421c70.  The angles are stored before Body_Init, which reads them. */
void __cdecl re_Obj_Init421f70(StageObj *o)
{
    static const int16_t rx[4] = { (int16_t)0xcfa4, 0x1000, 0x2b4e, 0 };
    static const int16_t rz[4] = { 0x20b6, 0x1000, 0x20b6, 0 };
    ACT_COV();
    int v = o->variant;
    o->rot[0] = rx[v];
    o->rot[2] = rz[v];
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46b2e8));
    o->mode = 3;
    o->variant = 0;
    SETFN(o, 0x421c70);
    stage7_copy_pos(o);
}

void __cdecl re_Obj_Init422030(StageObj *o)
{
    static const int16_t w[4] = { 0x3fa4, 0x2b4e, (int16_t)0xa93e, 0x5000 };   /* rx = w[v], rz = w[v + 2] */
    ACT_COV();
    int v = o->variant;
    o->rot[0] = w[v];
    o->rot[2] = w[v + 2];
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46c028));
    o->mode = 3;
    o->variant = 1;
    SETFN(o, 0x421c70);
    stage7_copy_pos(o);
}

void __cdecl re_Obj_Init4220d0(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46c278));
    o->mode = 3;
    o->variant = 2;
    SETFN(o, 0x421c70);
    stage7_copy_pos(o);
}

/* 0x41f9c0: per-variant spring A with k = (20, 20, 20), damping 0.95; body 0x46b5e8 -> state 0x41fa20 */
void __cdecl re_Obj_Init41f9c0(StageObj *o)
{
    uint32_t k[3];
    ACT_COV();
    k[0] = k[1] = k[2] = 0x41a00000;
    Spring_Init(G_SPRING_A(o->variant), k, 0x3f733333);
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46b5e8));
    SETFN(o, 0x41fa20);
}

/* 0x411520: a 16-byte descriptor in the work area {1, 1, 1, ?, 0xfffff, 0x48b18c, 0xa01a00ff}; mode = its first byte;
 * state 0x411460, run once now */
void __cdecl re_Obj_Init411520(StageObj *o)
{
    uint8_t *d = o->u.raw;
    ACT_COV();
    d[0] = 1;
    *(uint32_t *)(d + 4) = 0xfffff;
    d[2] = 1;
    d[1] = 1;
    *(uint32_t *)(d + 8) = 0x48b18c;
    *(uint32_t *)(d + 0xc) = 0xa01a00ff;
    StageObj_SetDrawFlags((uint8_t *)o, d);
    SETFN(o, 0x411460);
    CALLFN(0x411460, o);
}

/* 0x430770: own spring k = (0.4, 0.8, 0.6), damping 0.985; work-area bytes +0x4c..0x56 cleared and +0x57..0x61 set from
 * the float table 0x475c40 (11 entries, __ftol); savedMode = mode; mode &= ~4 (and ~0x780 for variant 0)
 * -> state 0x430340, run once now */
void __cdecl re_Obj_Init430770(StageObj *o)
{
    uint32_t k[3];
    uint8_t *s = o->u.raw;
    ACT_COV();
    k[0] = 0x3ecccccd; k[1] = 0x3f4ccccd; k[2] = 0x3f19999a;
    Spring_Init(SPRING(o), k, 0x3f7c07f5);
    *(uint32_t *)(s + 0x48) = 0;
    o->savedMode = o->mode;
    for (uint8_t i = 0; i <= 10; i++) {
        s[0x4c + i] = 0;
        s[0x57 + i] = (uint8_t)(int64_t)((const float *)(uintptr_t)0x475c40)[i];   /* __ftol: fistp qword, low byte */
    }
    uint32_t m = o->mode & ~4u;
    o->mode = m;
    if (o->variant == 0)
        o->mode = m & 0xfffff87f;
    SETFN(o, 0x430340);
    CALLFN(0x430340, o);
}

/* 0x430c30: model by stage and type (stage 0: types 0x23-0x26, stage 2: 0x24-0x26, stage 7: one model), mode 1, b0f = 3,
 * link = g_stageObjs[slot + variant] -> state 0x430820 */
void __cdecl re_Obj_Init430c30(StageObj *o)
{
    ACT_COV();
    switch (STAGE_NUM) {
    case 0:
        switch (o->type) {
        case 0x23: o->model = (void *)0x656d00; break;
        case 0x24: o->model = (void *)0x656cc0; break;
        case 0x25: o->model = (void *)0x656b00; break;
        case 0x26: o->model = (void *)0x656a10; break;
        }
        break;
    case 2:
        switch (o->type) {
        case 0x24: o->model = (void *)0x676b90; break;
        case 0x25: o->model = (void *)0x676b50; break;
        case 0x26: o->model = (void *)0x676ab0; break;
        }
        break;
    case 7:
        o->model = (void *)0x656e40;
        break;
    }
    o->mode = 1;
    o->b0f = 3;
    int n = o->slot + o->variant;
    SETFN(o, 0x430820);
    o->link = &STAGE_OBJS[n];
}

/* 0x41ed70: mode 1; own spring k = (24, ?, 40), damping 0.985, b09 = 0 -> state 0x41edc0.  k.y is never written by the
 * original (an uninitialised local at entry esp - 8), handed in by the naked entry below. */
__attribute__((used)) void __cdecl act_Init41ed70(StageObj *o, uint32_t staleKy)
{
    uint32_t k[3];
    ACT_COV();
    k[0] = 0x41c00000; k[1] = staleKy; k[2] = 0x42200000;
    o->mode = 1;
    Spring_Init(SPRING(o), k, 0x3f7c07f5);
    SETFN(o, 0x41edc0);
    o->b09 = 0;
}
#ifdef VC2_WASM
void __cdecl re_Obj_Init41ed70(StageObj *o)
{
    act_Init41ed70(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_Init41ed70(StageObj *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _act_Init41ed70\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* 0x41a9d0: copy a spawn record into a slot; fn = tbl_StageObjInit[stage][rec->behaviour].  Leaf: no stale locals.
 * Under ACT_COVERAGE it logs each (stage, behaviour) pair once ("COV spawn s<stage> b<behaviour> fn <addr>"). */
void __cdecl re_StageObj_Spawn(StageObj *o, const StageObjRec *rec)
{
    int stage = STAGE_NUM;
    o->flags = 0x80;
    o->type = rec->type;
    o->b08 = 0;
    o->b09 = 0;
    o->b0a = rec->group;
    o->b0f = 0;
    o->b13 = 0xff; o->b12 = 0xff; o->b11 = 0xff;
    o->typeInfo = ((void **)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x473f68 + stage * 4)))[rec->type];
    o->recArg = rec->arg;
    o->variant = rec->variant;
    stage = STAGE_NUM;
    o->fn = (StageObjFn)(uintptr_t)((uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x473fc8 + stage * 4)))[rec->behaviour];
    o->recArg2 = rec->arg2;
    {
        const uint32_t *p = (const uint32_t *)rec; uint32_t *d = (uint32_t *)o->pos;
        d[0] = p[1]; d[1] = p[2]; d[2] = p[3];
    }
    *(uint32_t *)((uint8_t *)o + 0x274) = 0;
    *(uint32_t *)((uint8_t *)o + 0x270) = 0;
    *(uint32_t *)((uint8_t *)o + 0x26c) = 0;
    *(uint16_t *)((uint8_t *)o + 0x27c) = 0;
    *(uint32_t *)((uint8_t *)o + 0x184) = 0;
    o->rot[0] = 0;
    *(uint32_t *)((uint8_t *)o + 0x180) = 0;
    *(uint32_t *)((uint8_t *)o + 0x17c) = 0;
    o->rot[1] = rec->rotY;
    *(uint16_t *)((uint8_t *)o + 0x36c) = 0;
    *(uint16_t *)((uint8_t *)o + 0x36a) = 0;
    *(uint16_t *)((uint8_t *)o + 0x368) = 0;
    *(uint16_t *)((uint8_t *)o + 0x2f4) = 0;
    *(uint16_t *)((uint8_t *)o + 0x2f2) = 0;
    *(uint16_t *)((uint8_t *)o + 0x2f0) = 0;
#ifdef ACT_COVERAGE
    {
        static uint32_t seen[8][8];
        if (!(seen[stage & 7][(rec->behaviour >> 5) & 7] & (1u << (rec->behaviour & 31)))) {
            seen[stage & 7][(rec->behaviour >> 5) & 7] |= 1u << (rec->behaviour & 31);
            re_log("COV spawn s%d b%d fn %p type %d", stage, rec->behaviour, (void *)o->fn, rec->type);
        }
    }
#endif
}

/* 0x41b770 / 0x41b7a0: "asset ready" tests used by the state functions (return al).  Flag 0x20 (set by the loader) is
 * consumed: cleared and replaced by 0x8, and the test returns 1.  Otherwise 0x41b6c0 polls; 0x41b7a0 also marks 0x14 when
 * the poll returned anything but 0xff. */
uint8_t __cdecl re_Obj_Test41b770(StageObj *o)
{
    ACT_COV();
    if (o->flags & 0x20) {
        o->flags &= ~0x20u;
        o->flags |= 0x8;
        return 1;
    }
    CALL(void, __cdecl, 0x41b6c0, (StageObj *))(o);
    return 0;
}

uint8_t __cdecl re_Obj_Test41b7a0(StageObj *o)
{
    ACT_COV();
    if (o->flags & 0x20) {
        o->flags &= ~0x20u;
        o->flags |= 0x8;
        return 1;
    }
    if (CALL(uint8_t, __cdecl, 0x41b6c0, (StageObj *))(o) != 0xff)
        o->flags |= 0x14;
    return 0;
}

/* ---- act-b4: helpers ---- */
#ifndef VF
#define VF(x) (*(volatile float *)&(x))   /* the original stores a float and reloads it: re-read the rounded value */
#endif
#ifndef U32
#define U32(o, off) (*(uint32_t *)((uint8_t *)(o) + (off)))
#endif

/* 0x41b0e0 (o, src, lo, hi): copy 20-byte records src[0..hi-lo] into the per-part arrays: 3 dwords -> o+0x17c+12*i
 * (velocity), 3 words -> o+0x2f0+6*i (angular velocity), for part i = lo..hi (do-while on an 8-bit count). */
void __cdecl re_Obj_SetPartVel41b0e0(StageObj *o, const uint8_t *src, uint8_t lo, uint8_t hi)
{
    ACT_COV();
    if (hi >= lo) {
        uint8_t cnt = (uint8_t)(hi - lo + 1);
        uint32_t *v = (uint32_t *)((uint8_t *)o + 0x17c + lo * 12);
        uint16_t *a = (uint16_t *)((uint8_t *)o + 0x2f0 + lo * 6);
        do {
            v[0] = *(const uint32_t *)(src + 0);
            v[1] = *(const uint32_t *)(src + 4);
            v[2] = *(const uint32_t *)(src + 8);
            a[0] = *(const uint16_t *)(src + 0xc);
            a[1] = *(const uint16_t *)(src + 0xe);
            a[2] = *(const uint16_t *)(src + 0x10);
            v += 3; a += 3; src += 0x14;
        } while (--cnt);
    }
}

/* 0x41b160 (o, floorY, lo, hi): debris physics for parts lo..hi whose bit is set in o->mode: spin (rot += angular vel),
 * gravity on vel.y (0x44d558), pos += vel; when pos.y < floorY the part is placed on the floor, bounces (vel x/z *=
 * 0x44d554, vel.y *= 0x44d55c), angular velocity halves and reverses, and once vel.y < 0.05 (0x3d4ccccd) the part's bit
 * is cleared.  Returns the new mode. */
uint32_t __cdecl re_Obj_PartsFall41b160(StageObj *o, float floorY, uint8_t lo, uint8_t hi)
{
    uint32_t mode = o->mode;
    uint8_t i;
    ACT_COV();
    for (i = lo; hi >= i; i++) {
        uint32_t bit = 1u << (i & 31);
        if (mode & bit) {
            int16_t *rot = (int16_t *)((uint8_t *)o + 0x278 + i * 6);
            int16_t *av = (int16_t *)((uint8_t *)o + 0x2f0 + i * 6);
            float *pos = (float *)((uint8_t *)o + 0x8c + i * 12);
            float *vel = (float *)((uint8_t *)o + 0x17c + i * 12);
            rot[0] += av[0];
            rot[1] += av[1];
            rot[2] += av[2];
            vel[1] = vel[1] - MEM(float, 0x44d558);
            pos[0] = vel[0] + pos[0];
            pos[1] = VF(vel[1]) + pos[1];
            pos[2] = vel[2] + pos[2];
            if (!(VF(pos[1]) >= floorY)) {
                pos[1] = floorY;
                vel[0] = vel[0] * MEM(float, 0x44d554);
                vel[1] = vel[1] * MEM(float, 0x44d55c);
                vel[2] = vel[2] * MEM(float, 0x44d554);
                av[0] = (int16_t)-(av[0] >> 1);
                av[1] = (int16_t)-(av[1] >> 1);
                av[2] = (int16_t)-(av[2] >> 1);
                if (*(int32_t *)&vel[1] < 0x3d4ccccd)
                    mode &= ~bit;
            }
        }
        if (i == 0xff) break;
    }
    o->mode = mode;
    return mode;
}

/* 0x41b2a0 (o, p): mode = *(uint8_t *)p */
void __cdecl re_Obj_SetModeByte41b2a0(StageObj *o, const uint8_t *p)
{
    ACT_COV();
    o->mode = *p;
}

/* 0x41bc40 (o, m): push, translate to pos, multiply by matrix m, save the matrix at +0x370, draw the model unless hidden
 * (0x40) or draw bit clear, pop. */
void __cdecl re_Obj_Draw41bc40(StageObj *o, const float *m)
{
    ACT_COV();
    Mat_Push();
    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    Mat_Multiply(m);
    Mat_GetCurrent(o->mtx);
    if (!(o->flags & 0x40) && (o->mode & 1))
        R3d_DrawObject(o->model);
    Mat_Pop();
}

/* 0x4407d0 (link, o, x, y, z): o->pos = link rotation (RotY rot[1], RotX rot[0], RotZ rot[2]) applied to (x,y,z), plus
 * link->pos; then draws o (0x41b030, camera from link's matrix, translate (x,y,z), save matrix, parts 0x41bab0). */
void __cdecl re_Obj_Follow4407d0(StageObj *link, StageObj *o, uint32_t x, uint32_t y, uint32_t z)
{
    ACT_COV();
    Mat_PushUnit();
    Mat_RotY(link->rot[1]);
    Mat_RotX(link->rot[0]);
    Mat_RotZ(link->rot[2]);
    CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, float *))(x, y, z, o->pos);
    Mat_Pop();
    o->pos[0] = link->pos[0] + o->pos[0];
    o->pos[1] = link->pos[1] + o->pos[1];
    o->pos[2] = link->pos[2] + o->pos[2];
    CALL(uint32_t, __cdecl, 0x41b030, (StageObj *))(o);
    Mat_Push();
    Camera_CopyToRender((const uint32_t *)link->mtx);
    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z);
    Mat_GetCurrent(o->mtx);
    if (!(o->flags & 0x40))
        CALL(void, __cdecl, 0x41bab0, (StageObj *, uint32_t, uint32_t))(o, 1, (uint8_t)(o->nParts - 1));
    Mat_Pop();
}

/* 0x41b2b0 (o, t): two-phase "break apart" step driven by a 16-byte table t (b08 = 1: mode = t[4], parts t[1]..n-1 from the
 * table at t[8], trigger t[0xc]; b08 = 2: parts t[1]..n-1 fall to recArg - pos.y until mode == t[2], then b08++). */
void __cdecl re_Obj_Run41b2b0(StageObj *o, const uint8_t *t)
{
    ACT_COV();
    if (o->b08 == 1) {
        o->mode = *(const uint32_t *)(t + 4);
        CALL(void, __cdecl, 0x41b0e0, (StageObj *, uint32_t, uint32_t, uint32_t))(o, *(const uint32_t *)(t + 8), t[1], (uint8_t)(o->nParts - 1));
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(*(const uint32_t *)(t + 0xc));
        o->b08++;
    } else if (o->b08 == 2) {
        float f = *(float *)&o->recArg - o->pos[1];
        CALL(void, __cdecl, 0x41b160, (StageObj *, float, uint32_t, uint32_t))(o, f, t[1], (uint8_t)(o->nParts - 1));
        if ((uint32_t)t[2] == o->mode)
            o->b08++;
    }
}
