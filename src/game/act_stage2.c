/* Lane ACT, batch act-b3: stage objects of table 0x461640 (stage number 2, arcade-stage3 recording): inits and the state
 * functions they install.  Callback tables and stage numbers: docs/decomp-act.md section 1. */
#include "act.h"

#define SETFN(o, va) ((o)->fn = (StageObjFn)(uintptr_t)(va))
#define CALLFN(va, o) CALL(void, __cdecl, va, (StageObj *))(o)
#define F32(o, off) (*(float *)((uint8_t *)(o) + (off)))
#define U8(o, off) (*((uint8_t *)(o) + (off)))
#define U32(o, off) (*(uint32_t *)((uint8_t *)(o) + (off)))
#define Obj_Trigger(v) CALL(void, __cdecl, 0x431ee0, (uint32_t))(v)
#define Obj_Test41b770(o) CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o)
#define Obj_41b030(o) CALL(uint32_t, __cdecl, 0x41b030, (StageObj *))(o)
#define Obj_41bc40(o, w) CALL(void, __cdecl, 0x41bc40, (StageObj *, void *))(o, w)
#define Mat_TranslateRaw(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define Mat_ScaleRaw(x, y, z) CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define Mat_RotXRaw(a) CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define Mat_RotZRaw(a) CALL(void, __cdecl, 0x441d00, (uint32_t))(a)

/* 0x411430: body with params 0x452670 -> state 0x411340 */
void __cdecl re_Obj_Init411430(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, &o->u, (const uint32_t *)0x452670);
    SETFN(o, 0x411340);
}

/* 0x411340: body object that shakes: once the asset is ready it sets the top flag bit, picks an impulse from the first
 * and third floats of the body (+0xe4, +0xec), pushes the body at one of 8 attachment points (+0x84), trigger 0xa01900ff.
 * Afterwards b09 counts frames: after 0x3c the draw bit blinks, after 0x5a the object is deactivated. */
void __cdecl re_Obj_State411340(StageObj *o)
{
    float v[3];
    void *w = &o->u;
    ACT_COV();
    if (Obj_Test41b770(o)) {
        o->flags |= 0x80000000u;
        v[0] = F32(w, 0xe4) * 2.0f - 1.0f;
        v[1] = 0.0f;
        v[2] = F32(w, 0xec) * 2.0f - 1.0f;
        {
            int32_t i = (int32_t)(int64_t)(MEM(float, 0x4ea200) * 65536.0f) & 7;
            Body_AddForce(w, v, (const float *)((uint8_t *)w + 0x84 + i * 12));
        }
        Obj_Trigger(0xa01900ff);
    }
    if (o->flags & 0x80000000u) {
        uint8_t b = o->b09;
        if (b > 0x3c)
            o->mode = b & 1;
        o->b09 = b + 1;
        if (b > 0x5a)
            o->flags &= ~0x80u;
    }
    Body_Update((uint8_t *)o, w);
    Obj_41b030(o);
    Obj_41bc40(o, w);
}

/* 0x411f00: spinner: work float 0, rot[2] = 0x1555 -> state 0x411e60, run once now */
void __cdecl re_Obj_Init411f00(StageObj *o)
{
    ACT_COV();
    U32(o, 0x730) = 0;
    SETFN(o, 0x411e60);
    o->rot[2] = 0x1555;
    CALLFN(0x411e60, o);
}

/* 0x411e60: spin angle (work float) wraps at 0.5 and grows by 0.0184 per tick; draws the model translated by pos, rotated
 * by rot[2], then translated by (angle, 0, 0) */
void __cdecl re_Obj_State411e60(StageObj *o)
{
    ACT_COV();
    if ((int32_t)U32(o, 0x730) >= 0x3f000000)
        U32(o, 0x730) = 0;
    F32(o, 0x730) = F32(o, 0x730) + MEM(float, 0x44d328);
    Obj_41b030(o);
    Mat_Push();
    Mat_TranslateRaw(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    Mat_RotZRaw((uint32_t)(int32_t)o->rot[2]);
    Mat_TranslateRaw(U32(o, 0x730), 0, 0);
    Mat_GetCurrent(o->mtx);
    if (!(o->flags & 0x40))
        R3d_DrawObject(o->model);
    Mat_Pop();
}

/* 0x43f0d0: work: byte +0x4f = 0, vtable-ish ptr 0x46f108, dword +0x48 = 0x471ed8[variant]; b0b = 0x46f740[variant];
 * then 0x43f1a0(o, work) */
void __cdecl re_Obj_Init43f0d0(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    ACT_COV();
    w[0x4f] = 0;
    *(uint32_t *)w = 0x46f108;
    *(uint32_t *)(w + 0x48) = MEM(uint32_t, 0x471ed8 + (int32_t)o->variant * 4);
    o->pad0b[0] = MEM(uint8_t, 0x46f740 + (int32_t)o->variant);
    CALL(void, __cdecl, 0x43f1a0, (StageObj *, void *))(o, w);
}

/* 0x440750: link = the stage object of the player (variant 0: 0x4dea68, 1: 0x4de210); sets up the matrix (RotX -0x4000,
 * Scale), saves it in +0x3a0 -> state 0x440480, run once now */
void __cdecl re_Obj_Init440750(StageObj *o)
{
    ACT_COV();
    if (o->variant == 0)
        o->link = (StageObj *)0x4dea68;
    else if (o->variant == 1)
        o->link = (StageObj *)0x4de210;
    Mat_PushUnit();
    Mat_RotXRaw(0xffffc000u);
    Mat_ScaleRaw(0x430e38e3u, 0x3f800000u, 0x41de9bd4u);
    Mat_GetCurrent((float *)((uint8_t *)o + 0x3a0));
    Mat_Pop();
    SETFN(o, 0x440480);
    CALLFN(0x440480, o);
}

/* 0x440970: pos2 offsets +0xa0 = 0.7, +0xac = -0.7; link = g_stageObjs[variant] -> state 0x4408d0, run once now */
void __cdecl re_Obj_Init440970(StageObj *o)
{
    int32_t v = (int32_t)o->variant;
    ACT_COV();
    U32(o, 0xa0) = 0x3f333333;
    SETFN(o, 0x4408d0);
    U32(o, 0xac) = 0xbf333333;
    o->link = (StageObj *)(uintptr_t)(VA_g_stageObjs + v * 0x858);
    CALLFN(0x4408d0, o);
}

/* 0x4408d0: follower, phase b08: 0 wait for the int16 at 0x4db8d8 >= 0xe6, trigger 0xa01901ff; 1 for 16 ticks the two
 * offsets drift apart by 0.74 per tick (+0xa0 down, +0xac up); 2 deactivate.  Then 0x4407d0(link, o, -1.8, 0.95, 5.5). */
void __cdecl re_Obj_State4408d0(StageObj *o)
{
    StageObj *link = o->link;
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (MEM(uint16_t, 0x4db8d8) >= 0xe6) {
            Obj_Trigger(0xa01901ff);
            o->b08++;
        }
        break;
    case 1: {
        uint8_t c = o->b09;
        o->b09 = c + 1;
        if (c >= 0xf)
            o->b08++;
        float a = F32(o, 0xa0) - MEM(float, 0x44dd64);
        float b = F32(o, 0xac) + MEM(float, 0x44dd64);
        F32(o, 0xa0) = a;
        F32(o, 0xac) = b;
        break;
    }
    case 2:
        o->flags &= ~0x80u;
        break;
    }
    CALL(void, __cdecl, 0x4407d0, (StageObj *, StageObj *, uint32_t, uint32_t, uint32_t))(link, o, 0xbfe66666u, 0x3f733333u, 0x40b00000u);
}
