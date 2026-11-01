/* Lane ACT, batch act-b2: stage objects of the table 0x48ae80 (stage number 0; arcade-stage1 recording) and two
 * of 0x475d70 (stage 1).  Callback tables and stage numbers: docs/decomp-act.md section 1. */
#include "act.h"

#define SETFN(o, va) ((o)->fn = (StageObjFn)(uintptr_t)(va))
#define CALLFN(va, o) CALL(void, __cdecl, va, (StageObj *))(o)
#define U8(o, off) (*((uint8_t *)(o) + 0x730 + (off)))
#define U32(o, off) (*(uint32_t *)((uint8_t *)(o) + 0x730 + (off)))
#define BODY(o) ((void *)&(o)->u)
#define SPRING(o) ((float *)&(o)->u)
#define PARAMS(va) ((const uint32_t *)(uintptr_t)(va))
/* 0x41b770 / 0x41b7a0: asset-ready tests (return al); 0x41b2b0: per-tick update of the work area; 0x41b2a0: set draw flags */
#define Obj_Test41b770(o) CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o)
#define Obj_Test41b7a0(o) CALL(uint8_t, __cdecl, 0x41b7a0, (StageObj *))(o)
#define Obj_Run41b2b0(o, w) CALL(void, __cdecl, 0x41b2b0, (StageObj *, void *))(o, w)
#define Obj_SetDraw41b2a0(o, w) CALL(void, __cdecl, 0x41b2a0, (StageObj *, void *))(o, w)

/* 0x41e840 (table 475d70): variants != 0 get another model and type info; mode 1 -> state 0x41e870 */
void __cdecl re_Obj_Init41e840(StageObj *o)
{
    ACT_COV();
    if (o->variant != 0) {
        o->model = (void *)0x657040;
        o->typeInfo = (void *)0x469b88;
    }
    o->mode = 1;
    SETFN(o, 0x41e870);
}

/* 0x41f0c0 (table 475d70): body 0x46a220 -> state 0x41f0f0 */
void __cdecl re_Obj_Init41f0c0(StageObj *o)
{
    ACT_COV();
    Body_Init((uint8_t *)o, BODY(o), PARAMS(0x46a220));
    SETFN(o, 0x41f0f0);
}

/* 0x42f0e0: spring k = (0.0743, 0.02, 0.1), damping 0.99902; variants != 0 hide the model; work-area bytes 0x50..0x53 =
 * 3..6 -> state 0x42edf0, run once now */
void __cdecl re_Obj_Init42f0e0(StageObj *o)
{
    uint32_t k[3];
    ACT_COV();
    k[0] = 0x3d971d5d; k[1] = 0x3ca3d70a; k[2] = 0x3dcccccd;
    Spring_Init(SPRING(o), k, 0x3f7fe02d);
    if (o->variant != 0)
        o->mode &= ~1u;
    SETFN(o, 0x42edf0);
    o->savedMode = o->mode;
    U32(o, 0x4a) = 0;
    U8(o, 0x50) = 3; U8(o, 0x51) = 4; U8(o, 0x52) = 5; U8(o, 0x53) = 6;
    CALLFN(0x42edf0, o);
}

/* 0x42f2f0: spring k = (60, 70, 80), damping 0.8; b0f = 3 -> state 0x42f160, run once now */
void __cdecl re_Obj_Init42f2f0(StageObj *o)
{
    uint32_t k[3];
    ACT_COV();
    k[0] = 0x42700000; k[1] = 0x428c0000; k[2] = 0x42a00000;
    Spring_Init(SPRING(o), k, 0x3f4ccccd);
    o->b0f = 3;
    SETFN(o, 0x42f160);
    CALLFN(0x42f160, o);
}

/* 0x42f350 / 0x42f3e0 / 0x42f4e0: draw-flag objects that switch to a model once an asset test passes (phase b08 0 -> 1) */
void __cdecl re_Obj_State42f350(StageObj *o)
{
    ACT_COV();
    if (o->b08 == 0 && Obj_Test41b770(o)) {
        o->model = (void *)0x676d40;
        o->b08++;
    }
    Obj_Run41b2b0(o, &o->u);
    StageObj_Draw((uint8_t *)o);
}

void __cdecl re_Obj_State42f3e0(StageObj *o)
{
    ACT_COV();
    if (o->b08 == 0 && Obj_Test41b7a0(o)) {
        o->model = (void *)0x676a90;
        o->b08++;
    }
    Obj_Run41b2b0(o, &o->u);
    StageObj_Draw((uint8_t *)o);
}

void __cdecl re_Obj_State42f4e0(StageObj *o)
{
    ACT_COV();
    if (o->b08 == 0 && Obj_Test41b7a0(o)) {
        o->model = (void *)0x676bc0;
        o->b08++;
    }
    Obj_Run41b2b0(o, &o->u);
    StageObj_Draw((uint8_t *)o);
}

/* 0x42f480: the model appears when the int16 at 0x4db8d8 reaches 0xc3 */
void __cdecl re_Obj_State42f480(StageObj *o)
{
    ACT_COV();
    if (o->b08 == 0 && *(int16_t *)(uintptr_t)0x4db8d8 == 0xc3) {
        o->model = (void *)0x676a90;
        o->b08++;
    }
    Obj_Run41b2b0(o, &o->u);
    StageObj_Draw((uint8_t *)o);
}

/* 0x42f390: work area flags byte 1, 0xfffff, descriptor 0x4810f4 / 0xa01502ff -> state 0x42f350 */
void __cdecl re_Obj_Init42f390(StageObj *o)
{
    ACT_COV();
    U8(o, 0) = 1;
    U32(o, 4) = 0xfffff;
    U8(o, 2) = 1;
    U8(o, 1) = 1;
    U32(o, 8) = 0x4810f4;
    U32(o, 0xc) = 0xa01502ff;
    Obj_SetDraw41b2a0(o, &o->u);
    SETFN(o, 0x42f350);
}

/* 0x42f420: shared by 0x42f460 / 0x42f4c0 (same shape as 0x42f520 with mask 0x3ffff and no state function) */
void __cdecl re_Obj_Setup42f420(StageObj *o)
{
    ACT_COV();
    U8(o, 0) = 1;
    U32(o, 4) = 0x3ffff;
    U8(o, 2) = 1;
    U8(o, 1) = 1;
    U32(o, 8) = 0x48b18c;
    U32(o, 0xc) = 0xa01503ff;
    Obj_SetDraw41b2a0(o, &o->u);
}

/* 0x42f460 -> state 0x42f3e0, run once now */
void __cdecl re_Obj_Init42f460(StageObj *o)
{
    ACT_COV();
    CALL(void, __cdecl, 0x42f420, (StageObj *))(o);
    SETFN(o, 0x42f3e0);
    CALLFN(0x42f3e0, o);
}

/* 0x42f4c0 -> state 0x42f480, run once now */
void __cdecl re_Obj_Init42f4c0(StageObj *o)
{
    ACT_COV();
    CALL(void, __cdecl, 0x42f420, (StageObj *))(o);
    SETFN(o, 0x42f480);
    CALLFN(0x42f480, o);
}

/* 0x42f520: like 0x42f420 with mask 0x1ffff -> state 0x42f4e0, run once now */
void __cdecl re_Obj_Init42f520(StageObj *o)
{
    ACT_COV();
    U8(o, 0) = 1;
    U32(o, 4) = 0x1ffff;
    U8(o, 2) = 1;
    U8(o, 1) = 1;
    U32(o, 8) = 0x48b18c;
    U32(o, 0xc) = 0xa01503ff;
    Obj_SetDraw41b2a0(o, &o->u);
    SETFN(o, 0x42f4e0);
    CALLFN(0x42f4e0, o);
}

/* 0x42f570: b0f = 5 -> state 0x42f580 */
void __cdecl re_Obj_Init42f570(StageObj *o)
{
    ACT_COV();
    SETFN(o, 0x42f580);
    o->b0f = 5;
}
