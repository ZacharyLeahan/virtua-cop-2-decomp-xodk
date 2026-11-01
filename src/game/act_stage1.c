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
