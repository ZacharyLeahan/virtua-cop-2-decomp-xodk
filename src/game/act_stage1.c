/* Lane ACT, batch act-b3: per-tick state functions of the stage objects of table 0x475d70 (stage number 1, arcade-stage2
 * recording).  Callback tables and stage numbers: docs/decomp-act.md section 1. */
#include "act.h"

#define F32(o, off) (*(float *)((uint8_t *)(o) + (off)))
/* 0x41b0e0 (o, tbl, first, last) / 0x41b160 (o, f, first, last): per-part set-up helpers; 0x431ee0: event / sound trigger */
#define Obj_41b0e0(o, tbl, a, b) CALL(void, __cdecl, 0x41b0e0, (StageObj *, uint32_t, uint32_t, uint32_t))(o, tbl, a, b)
#define Obj_41b160(o, f, a, b) CALL(void, __cdecl, 0x41b160, (StageObj *, float, uint32_t, uint32_t))(o, f, a, b)
#define Obj_Trigger(v) CALL(void, __cdecl, 0x431ee0, (uint32_t))(v)
#define Obj_Test41b770(o) CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o)

/* 0x41e870: state of 0x41e840 (phase b08): 0 wait for the asset; 1 mode 0xffffe, parts 1..n-1 from 0x48b18c, trigger
 * 0xa0160aff; 2 parts 1..n-1 move by recArg - pos.y until mode == 0; 3 deactivate.  Always draws. */
void __cdecl re_Obj_State41e870(StageObj *o)
{
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (Obj_Test41b770(o)) {
            o->b08++;
            StageObj_Draw((uint8_t *)o);
            return;
        }
        break;
    case 1:
        o->mode = 0xffffe;
        Obj_41b0e0(o, 0x48b18c, 1, (uint8_t)(o->nParts - 1));
        Obj_Trigger(0xa0160aff);
        o->b08++;
        StageObj_Draw((uint8_t *)o);
        return;
    case 2: {
        float f = *(float *)&o->recArg - o->pos[1];
        Obj_41b160(o, f, 1, (uint8_t)(o->nParts - 1));
        if (o->mode == 0) {
            o->b08++;
            StageObj_Draw((uint8_t *)o);
            return;
        }
        break;
    }
    case 3:
        o->flags &= ~0x80u;
        break;
    default:
        break;
    }
    StageObj_Draw((uint8_t *)o);
}

/* 0x41f0f0: state of the body object 0x41f0c0 (phase b08): 0 wait for the asset (0x41b7a0); 1 model 0x676a40, random impulse
 * on one of the 8 attachment points, trigger 0xa0160cff, b09 = 0; 2 count b09: after 0x3c the draw bit blinks with the tick
 * counter, after 0x5a go to phase 3; 3 deactivate.  Then body update / 0x41b030 / 0x41bc40. */
void __cdecl re_Obj_State41f0f0(StageObj *o)
{
    void *w = &o->u;
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (CALL(uint8_t, __cdecl, 0x41b7a0, (StageObj *))(o))
            o->b08++;
        break;
    case 1: {
        int32_t i;
        o->model = (void *)0x676a40;
        i = (int32_t)(int64_t)(MEM(float, 0x4ea200) * MEM(float, 0x44d5f8)) & 7;
        Body_AddForce(w, (const float *)((uint8_t *)w + 0xe4), (const float *)((uint8_t *)w + 0x84 + i * 12));
        Obj_Trigger(0xa0160cff);
        o->b09 = 0;
        o->b08++;
        break;
    }
    case 2: {
        uint8_t b = o->b09;
        if (b >= 0x3c)
            o->mode = MEM(uint32_t, 0x4cf168) & 1;
        o->b09 = b + 1;
        if (b >= 0x5a)
            o->b08++;
        break;
    }
    case 3:
        o->flags &= ~0x80u;
        break;
    }
    Body_Update((uint8_t *)o, w);
    CALL(uint32_t, __cdecl, 0x41b030, (StageObj *))(o);
    CALL(void, __cdecl, 0x41bc40, (StageObj *, void *))(o, w);
}

/* 0x4215d0: state of the stage-1 behaviour 10 (phase b08, 7 states): 0 wait for the int16 at 0x4db8d8 == 0xd9; 1 wait until
 * actor g_actors[(int8)0x52b359] has state byte 9; 2 (31 ticks) pos.x += 0.1, pos2.x -= 0.2; 3 wait 61 ticks; 4 (31 ticks)
 * the reverse move, then state 6; 5 idle; 6 reset to 0 and install state 0x421710.  Then 0x41b770 -> 0x41bfa0, and draw. */
void __cdecl re_Obj_State4215d0(StageObj *o)
{
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) == 0xd9)
            o->b08++;
        break;
    case 1: {
        int32_t idx = MEM(int8_t, 0x52b359);
        if (MEM(uint8_t, 0x52bbe8 + idx * 0x5d0) == 9) {
            o->b09 = 0;
            o->b08++;
        }
        break;
    }
    case 2: {
        uint8_t c = o->b09;
        o->b09 = c + 1;
        if (c > 0x1e) {
            o->b09 = 0;
            o->b08++;
        }
        F32(o, 0x8c) = F32(o, 0x8c) + MEM(float, 0x44d5fc);
        F32(o, 0x98) = F32(o, 0x98) - MEM(float, 0x44d600);
        break;
    }
    case 3: {
        uint8_t c = o->b09;
        o->b09 = c + 1;
        if (c > 0x3c) {
            o->b09 = 0;
            o->b08++;
        }
        break;
    }
    case 4: {
        uint8_t c = o->b09;
        o->b09 = c + 1;
        if (c > 0x1e)
            o->b08 = 6;
        F32(o, 0x8c) = F32(o, 0x8c) - MEM(float, 0x44d5fc);
        F32(o, 0x98) = F32(o, 0x98) + MEM(float, 0x44d600);
        break;
    }
    case 6:
        o->b08 = 0;
        o->fn = (StageObjFn)(uintptr_t)0x421710;
        break;
    default:
        break;
    }
    if (Obj_Test41b770(o))
        CALL(void, __cdecl, 0x41bfa0, (void))();
    StageObj_Draw((uint8_t *)o);
}

/* 0x41bfa0: trigger event ((int)(0x4ea200[tick & 1] * 0x44d574) << 8) - 0x5feed201 */
void __cdecl re_Obj_Trigger41bfa0(void)
{
    uint32_t i = MEM(uint32_t, 0x4cf168) & 1;
    int32_t r;
    ACT_COV();
    r = (int32_t)(int64_t)(MEM(float, 0x4ea200 + i * 4) * MEM(float, 0x44d574));
    Obj_Trigger((uint32_t)(r << 8) - 0x5feed201u);
}

/* ---- act-b4 ---- */
#ifndef VF
#define VF(x) (*(volatile float *)&(x))
#endif
#define U32(o, off) (*(uint32_t *)((uint8_t *)(o) + (off)))
#define Obj_Test41b7a0(o) CALL(uint8_t, __cdecl, 0x41b7a0, (StageObj *))(o)
#define SETFN_(o, va) ((o)->fn = (StageObjFn)(uintptr_t)(va))
#define CALLFN(va, o) CALL(void, __cdecl, va, (StageObj *))(o)
#define Mat_TranslateRaw(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define Obj_41b030(o) CALL(uint32_t, __cdecl, 0x41b030, (StageObj *))(o)
#define Spring_Set410870(w, p, v) CALL(void, __cdecl, 0x410870, (void *, void *, float *))(w, p, v)
#define Spring_Step4108b0(w) CALL(void, __cdecl, 0x4108b0, (void *))(w)
#define Angle40e9a0(x, c) ((int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(x, c))
#define Rand_Tick() ((int32_t)(int64_t)(MEM(float, 0x4ea200) * MEM(float, 0x44d5f8)))

/* 0x41e9c0: state of the spring object 0x41e950 (phase = variant): 0 once the asset is ready (0x41b7a0) kick the spring
 * from the three floats at 0x4ea200; every 8th random tick a smaller kick; when the linked object (slot 0) is no longer
 * active turn into variant 1 and re-run 0x41e950.  1 on asset ready (0x41b770) another kick.  Then step the spring and
 * draw: translate pos, RotY rot[1], Z/X angles from the spring state (0x40e9a0) stored in rot[2]/rot[0], RotY from +0x1c. */
void __cdecl re_Obj_State41e9c0(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    float v[3];
    int vr = o->variant;
    ACT_COV();
    if (vr == 0) {
        if (Obj_Test41b7a0(o)) {
            v[0] = MEM(float, 0x4ea200) - MEM(float, 0x44d5f0);
            v[1] = MEM(float, 0x4ea204) * MEM(float, 0x44d5f4) - MEM(float, 0x44d5dc);
            v[2] = MEM(float, 0x4ea208) - MEM(float, 0x44d5f0);
            Spring_Set410870(w, w + 0x18, v);
        }
        if (!(Rand_Tick() & 7)) {
            v[0] = MEM(float, 0x4ea204) * MEM(float, 0x44d5fc) - MEM(float, 0x44d600);
            v[2] = MEM(float, 0x4ea208) * MEM(float, 0x44d5fc) - MEM(float, 0x44d600);
            v[1] = 0.0f;
            Spring_Set410870(w, w + 0x18, v);
        }
        if (!(o->link->flags & 0x80)) {
            o->variant = 1;
            CALLFN(0x41e950, o);
        }
    } else if (vr == 1) {
        if (Obj_Test41b770(o)) {
            v[0] = MEM(float, 0x4ea204) * MEM(float, 0x44d608) - MEM(float, 0x44d60c);
            v[1] = MEM(float, 0x4ea204) - MEM(float, 0x44d5f0);
            v[2] = MEM(float, 0x4ea208) * MEM(float, 0x44d608) - MEM(float, 0x44d60c);
            Spring_Set410870(w, w + 0x18, v);
        }
    }
    Spring_Step4108b0(w);
    Obj_41b030(o);
    Mat_Push();
    Mat_TranslateRaw(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    Mat_RotY(o->rot[1]);
    o->rot[2] = Angle40e9a0(U32(w, 0x20), 0x4622f983);
    Mat_RotZ(o->rot[2]);
    o->rot[0] = Angle40e9a0(U32(w, 0x18), 0x4622f983);
    Mat_RotX(o->rot[0]);
    Mat_RotY(Angle40e9a0(U32(w, 0x1c), 0x4622f983));
    Mat_GetCurrent(o->mtx);
    if (!(o->flags & 0x40) && (o->mode & 1))
        R3d_DrawObject(o->model);
    Mat_Pop();
}

/* 0x41edc0: state of the debris object 0x41ed70 (phase b08): 1 mode 0xfffff, parts 1..n-1 from 0x469f64, trigger
 * 0xa01603ff; 2 parts fall to recArg - pos.y until mode == 1; 3 (0x41ab40), phase 0, mode 1, trigger 0xa01604ff.  When the
 * asset is ready (0x41b770) and b13 == 0, phase 1 and b09 = 1; kick the spring (k.y is a stale stack slot, handed in by the
 * naked entry) and trigger 0x41bfa0.  While b09 is set the model is picked by the tick counter and stage 7; spring step,
 * angles into rot[2] / rot[0], StageObj_Draw. */
__attribute__((used)) void __cdecl act_State41edc0(StageObj *o, uint32_t stale)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    uint32_t vv[3];
    ACT_COV();
    switch (o->b08) {
    case 1:
        o->mode = 0xfffff;
        CALL(void, __cdecl, 0x41b0e0, (StageObj *, uint32_t, uint32_t, uint32_t))(o, 0x469f64, 1, (uint8_t)(o->nParts - 1));
        Obj_Trigger(0xa01603ff);
        o->b08++;
        break;
    case 2: {
        float f = *(float *)&o->recArg - o->pos[1];
        CALL(void, __cdecl, 0x41b160, (StageObj *, float, uint32_t, uint32_t))(o, f, 1, (uint8_t)(o->nParts - 1));
        if (o->mode == 1)
            o->b08++;
        break;
    }
    case 3:
        CALL(void, __cdecl, 0x41ab40, (StageObj *))(o);
        o->b08 = 0;
        o->mode = 1;
        Obj_Trigger(0xa01604ff);
        break;
    default:
        break;
    }
    if (Obj_Test41b770(o)) {
        if (o->b13 == 0) {
            if (o->b08 == 0)
                o->b08++;
            o->b09 = 1;
        }
        {
            float x = MEM(float, 0x4ea200) * MEM(float, 0x44d600) - MEM(float, 0x44d630);
            float y = MEM(float, 0x4ea204) * MEM(float, 0x44d600) - MEM(float, 0x44d630);
            vv[0] = *(uint32_t *)&x;
            vv[1] = stale;
            vv[2] = *(uint32_t *)&y;
        }
        Spring_Set410870(w, w + 0x18, (float *)vv);
        CALL(void, __cdecl, 0x41bfa0, (void))();
    }
    if (o->b09) {
        int32_t r = Rand_Tick() & 3;
        int s7 = STAGE_NUM == 7;
        if (r == 0)
            o->model = (void *)(uintptr_t)(s7 ? 0x656e60 : 0x6570a0);
        else
            o->model = (void *)(uintptr_t)(s7 ? 0x656e70 : 0x6570b0);
    }
    Spring_Step4108b0(w);
    o->rot[2] = Angle40e9a0(U32(w, 0x20), 0x4622f983);
    o->rot[0] = Angle40e9a0(U32(w, 0x18), 0x4622f983);
    StageObj_Draw((uint8_t *)o);
}
#ifdef VC2_WASM
void __cdecl re_Obj_State41edc0(StageObj *o)
{
    act_State41edc0(o, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_State41edc0(StageObj *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "pushl %eax\n\t"
                     "pushl 8(%esp)\n\t"
                     "call _act_State41edc0\n\t"
                     "addl $8, %esp\n\t"
                     "ret");
}
#endif

/* 0x422d90: init (stage 1 entry 3): work +2 = 0 (word), +0x2c = 0, +4 = pointer by variant (0x468fa8 / 0x4519e8 / 0x4b4cb0 /
 * 0x4b5288), +0 = 0x40; savedMode = mode, hidden, fn = 0x422e90, b0b = 0x1b + variant; 0x4231c0(o, w); then mode bit 1 is cleared
 * (variant 1 also sets b09 = 10).
 * Naked asm, a verbatim port of the original: it has a 0x20-byte local table + 3 saved regs, so 0x4231c0 runs 0x20 bytes lower
 * on the stack and reads stale slots there (freeplay-beginner t11076, g_stageObjs+0x2ea0). A C version has a smaller frame. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_Obj_Init422d90(StageObj *o)
{
    static const uint32_t ptrs[4] = { 0x468fa8, 0x4519e8, 0x4b4cb0, 0x4b5288 };
    uint8_t *p = (uint8_t *)o;
    uint8_t *w = p + 0x730;
    int32_t v = (int8_t)p[7];
    *(uint16_t *)(w + 2) = 0;
    *(uint32_t *)(w + 0x2c) = 0;
    *(uint32_t *)(w + 4) = ptrs[v & 3];
    w[0] = 0x40;
    *(uint32_t *)(p + 0x1c) = *(uint32_t *)(p + 0x18);
    *(uint32_t *)p |= 0x40;
    *(uint32_t *)(p + 0x38) = 0x422e90;
    p[0xb] = (uint8_t)(0x1b + (v & 3));
    CALL(void, __cdecl, 0x4231c0, (void *, void *))(o, w);
    if (v >= 0 && v <= 2) {   /* wasm-stale: the asm tests variants 0, 1, 2 only (variant 3 keeps mode bit 1; was <= 3: rec7-b t1841 obj 5) */
        if (v == 1) p[9] = 10;
        *(uint32_t *)(p + 0x18) &= 0xfffffffdu;
    }
}
#else
__attribute__((naked)) void __cdecl re_Obj_Init422d90(StageObj *o)
{
    __asm__ volatile(
                     "sub $0x20,%esp\n\t"
                     "lea 0x5(%esp),%eax\n\t"
                     "push %ebx\n\t"
                     "push %esi\n\t"
                     "xor %ebx,%ebx\n\t"
                     "movl $0x468fa8,0x8(%esp)\n\t"
                     "movb $0x1b,0xc(%esp)\n\t"
                     "mov %bx,(%eax)\n\t"
                     "push %ebp\n\t"
                     "mov %bl,0x2(%eax)\n\t"
                     "lea 0x19(%esp),%eax\n\t"
                     "movl $0x4519e8,0x14(%esp)\n\t"
                     "movb $0x1c,0x18(%esp)\n\t"
                     "mov %bx,(%eax)\n\t"
                     "mov %bl,0x2(%eax)\n\t"
                     "lea 0x21(%esp),%eax\n\t"
                     "movl $0x4b4cb0,0x1c(%esp)\n\t"
                     "movb $0x1d,0x20(%esp)\n\t"
                     "mov %bx,(%eax)\n\t"
                     "mov 0x30(%esp),%esi\n\t"
                     "mov %bl,0x2(%eax)\n\t"
                     "lea 0x29(%esp),%eax\n\t"
                     "movl $0x4b5288,0x24(%esp)\n\t"
                     "movb $0x1e,0x28(%esp)\n\t"
                     "mov %bx,(%eax)\n\t"
                     "lea 0x730(%esi),%ecx\n\t"
                     "mov %bl,0x2(%eax)\n\t"
                     "mov %bx,0x2(%ecx)\n\t"
                     "mov %ebx,0x2c(%ecx)\n\t"
                     "movsbl 0x7(%esi),%eax\n\t"
                     "mov 0xc(%esp,%eax,8),%edx\n\t"
                     "mov %edx,0x4(%ecx)\n\t"
                     "movb $0x40,(%ecx)\n\t"
                     "mov (%esi),%ebp\n\t"
                     "mov 0x18(%esi),%eax\n\t"
                     "or $0x40,%ebp\n\t"
                     "mov %eax,0x1c(%esi)\n\t"
                     "push %ecx\n\t"
                     "mov %ebp,(%esi)\n\t"
                     "movl $0x422e90,0x38(%esi)\n\t"
                     "movsbl 0x7(%esi),%edx\n\t"
                     "push %esi\n\t"
                     "mov 0x18(%esp,%edx,8),%al\n\t"
                     "mov %al,0xb(%esi)\n\t"
                     "movl $0x4231c0, %edx\n\t"
                     "call *%edx\n\t"
                     "movsbl 0x7(%esi),%eax\n\t"
                     "add $0x8,%esp\n\t"
                     "test %eax,%eax\n\t"
                     "je 1f\n\t"
                     "cmp $0x1,%eax\n\t"
                     "je 2f\n\t"
                     "cmp $0x2,%eax\n\t"
                     "je 3f\n\t"
                     "pop %ebp\n\t"
                     "pop %esi\n\t"
                     "pop %ebx\n\t"
                     "add $0x20,%esp\n\t"
                     "ret\n\t"
                     "1:\n\t"
                     "mov 0x18(%esi),%eax\n\t"
                     "pop %ebp\n\t"
                     "and $0xfffffffd,%eax\n\t"
                     "mov %eax,0x18(%esi)\n\t"
                     "pop %esi\n\t"
                     "pop %ebx\n\t"
                     "add $0x20,%esp\n\t"
                     "ret\n\t"
                     "2:\n\t"
                     "mov 0x18(%esi),%eax\n\t"
                     "pop %ebp\n\t"
                     "movb $0xa,0x9(%esi)\n\t"
                     "and $0xfffffffd,%eax\n\t"
                     "mov %eax,0x18(%esi)\n\t"
                     "pop %esi\n\t"
                     "pop %ebx\n\t"
                     "add $0x20,%esp\n\t"
                     "ret\n\t"
                     "3:\n\t"
                     "mov 0x18(%esi),%eax\n\t"
                     "pop %ebp\n\t"
                     "and $0xfffffffd,%eax\n\t"
                     "mov %eax,0x18(%esi)\n\t"
                     "pop %esi\n\t"
                     "pop %ebx\n\t"
                     "add $0x20,%esp\n\t"
                     "ret");
}
#endif

/* 0x422e90: state of 0x422d90 objects: 0x422ef0 twice, 0x423200, 0x41b030, 0x423260, hidden bit from w+0, draw 0x41d780.
 * Naked asm with the original's frame (see 0x41c2a0): the callees read stale stack slots. */
#ifdef VC2_WASM
void __cdecl re_Obj_State422e90(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    CALL(void, __cdecl, 0x422ef0, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x422ef0, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x423200, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x41b030, (void *))(o);
    CALL(void, __cdecl, 0x423260, (void *, void *))(o, w);
    *(uint32_t *)o |= (uint32_t)(w[0] & 0x40);
    CALL(void, __cdecl, 0x41d780, (void *))(o);
}
#else
__attribute__((naked)) void __cdecl re_Obj_State422e90(StageObj *o)
{
    __asm__ volatile("pushl %esi\n\t" "pushl %edi\n\t"
                     "movl 12(%esp), %edi\n\t" "leal 0x730(%edi), %esi\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x422ef0, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x422ef0, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x423200, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "pushl %edi\n\t" "movl $0x41b030, %eax\n\t" "call *%eax\n\t" "addl $4, %esp\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x423260, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "movb (%esi), %al\n\t" "andl $0x40, %eax\n\t" "movl (%edi), %ecx\n\t" "orl %eax, %ecx\n\t"
                     "pushl %edi\n\t" "movl %ecx, (%edi)\n\t" "movl $0x41d780, %eax\n\t" "call *%eax\n\t" "addl $4, %esp\n\t"
                     "popl %edi\n\t" "popl %esi\n\t" "ret");
}
#endif
