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

/* ---- act-b4 ---- */
#ifndef VF
#define VF(x) (*(volatile float *)&(x))
#endif
#define FO(o, off) (*(float *)((uint8_t *)(o) + (off)))
#define Trig(v) CALL(void, __cdecl, 0x431ee0, (uint32_t))(v)
#define Spring_Set410870(w, p, v) CALL(void, __cdecl, 0x410870, (void *, void *, float *))(w, p, v)
#define Spring_Step4108b0(w) CALL(void, __cdecl, 0x4108b0, (void *))(w)
#define Angle40e9a0(x, c) ((int16_t)CALL(int32_t, __cdecl, 0x40e9a0, (uint32_t, uint32_t))(x, c))
#define Parts41b0e0(o, tbl, a, b) CALL(void, __cdecl, 0x41b0e0, (StageObj *, uint32_t, uint32_t, uint32_t))(o, tbl, a, b)
#define Fall41b160(o, f, a, b) CALL(void, __cdecl, 0x41b160, (StageObj *, uint32_t, uint32_t, uint32_t))(o, f, a, b)

/* 0x42edf0: state of the spring object 0x42f0e0 (work area w = +0x730).  Asset ready (0x41b770): kick the spring with a
 * vector from the three tick floats at 0x4ea200.. (y and z negated when bit 0 of 0x4cf168 is set), trigger 0x41bfa0.  Then
 * step the spring, angles into rot[2], rot[0], rot[1]; the object is visible (and b0c = 1) while 0x4db8d8 is in (0x21c, 0x2a8).
 * Parts 2..5 each have a phase byte w[0x48+i]: 0 count down w[0x4e+i] (only on a tick that kicked), 1 detach the part
 * (0x41aba0, 0x41b0e0 from 0x48afe8 + 20*i, clear its bit in savedMode, trigger 0xa01304ff), 2 fall to recArg until its mode
 * bit clears.  Draw: translate, rotate, save the matrix, model, parts with a bit in savedMode, pop, then the other parts
 * with the saved matrix gone.  Variant 0 ends with 0x42ed60(o, -rot[2], 0xc00). */
void __cdecl re_Obj_State42edf0(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    uint8_t ran, i, b;
    float v[3];
    ACT_COV();
    ran = CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o);
    if (ran) {
        v[0] = MEM(float, 0x4ea208) * MEM(float, 0x44d974) - MEM(float, 0x44d978);
        v[1] = MEM(float, 0x4ea204) * MEM(float, 0x44d97c) + MEM(float, 0x44d980);
        v[2] = MEM(float, 0x4ea200) * MEM(float, 0x44d984) + MEM(float, 0x44d988);
        if (MEM(uint32_t, 0x4cf168) & 1) {
            v[2] = -VF(v[2]);
            v[1] = -VF(v[1]);
        }
        Spring_Set410870(w, w + 0x18, v);
        CALL(void, __cdecl, 0x41bfa0, (void))();
    }
    Spring_Step4108b0(w);
    o->rot[2] = Angle40e9a0(*(uint32_t *)(w + 0x20), 0x4622f983);
    o->rot[0] = Angle40e9a0(*(uint32_t *)(w + 0x18), 0x4622f983);
    o->rot[1] = Angle40e9a0(*(uint32_t *)(w + 0x1c), 0x4622f983);
    if (MEM(uint16_t, 0x4db8d8) > 0x21c && MEM(uint16_t, 0x4db8d8) < 0x2a8) {
        o->pad0b[1] = 1;
        o->flags &= ~0x40u;
    } else {
        o->pad0b[1] = 0;
        o->flags |= 0x40;
    }
    for (i = 2; i <= 5; i++) {
        switch (w[0x48 + i]) {
        case 0:
            if (ran && --w[0x4e + i] == 0)
                w[0x48 + i]++;
            break;
        case 1:
            CALL(void, __cdecl, 0x41aba0, (StageObj *, uint32_t, uint32_t))(o, i, i);
            Parts41b0e0(o, 0x48afe8 + i * 20, i, i);
            o->savedMode &= ~(1u << i);
            Trig(0xa01304ff);
            w[0x48 + i]++;
            break;
        case 2:
            Fall41b160(o, o->recArg, i, i);
            if (!(o->mode & (1u << i)))
                w[0x48 + i]++;
            break;
        }
    }
    Mat_Push();
    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(*(uint32_t *)&o->pos[0], *(uint32_t *)&o->pos[1], *(uint32_t *)&o->pos[2]);
    CALL(void, __cdecl, 0x441d00, (uint32_t))((uint32_t)(int32_t)o->rot[2]);
    CALL(void, __cdecl, 0x441af0, (uint32_t))((uint32_t)(int32_t)o->rot[0]);
    CALL(void, __cdecl, 0x441c00, (uint32_t))((uint32_t)(int32_t)o->rot[1]);
    Mat_GetCurrent(o->mtx);
    if (!(o->flags & 0x40)) {
        if (o->mode & 1)
            R3d_DrawObject(o->model);
        for (b = 1; b <= 5; b++)
            if (o->savedMode & (1u << b))
                CALL(void, __cdecl, 0x41bb90, (StageObj *, uint32_t))(o, b);
    }
    Mat_Pop();
    if (!(o->flags & 0x40)) {
        for (b = 1; b <= 5; b++)
            if (!(o->savedMode & (1u << b)))
                CALL(void, __cdecl, 0x41bb90, (StageObj *, uint32_t))(o, b);
    }
    if (o->variant == 0)
        CALL(void, __cdecl, 0x42ed60, (StageObj *, uint32_t, uint32_t))(o, (uint32_t)(uint16_t)-o->rot[2], 0xc00);
}

/* 0x42f160: state (phase b08): 0 asset ready (0x41b770): b0f counts down; while non-zero kick the spring with the tick
 * floats * 0x44d99c, rot[2] = 0xfd00 - angle(0x4ea20c), rot[0] -= rot[2]; at zero go to phase 1; trigger 0x41bfa0.  Always
 * step the spring, rot[2] += , rot[0] += , rot[1] = from it.  1 parts 0..0 from 0x48ada0; 2 parts fall to recArg until mode == 0
 * then mode 1; 3 blink (b09 > 0x3c) and deactivate (b09 > 0x5a).  Always StageObj_Draw. */
void __cdecl re_Obj_State42f160(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    float v[3];
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o)) {
            if (--o->b0f != 0) {
                uint16_t bx;
                v[0] = MEM(float, 0x4ea200) * MEM(float, 0x44d99c);
                v[1] = MEM(float, 0x4ea204) * MEM(float, 0x44d99c);
                v[2] = MEM(float, 0x4ea208) * MEM(float, 0x44d99c);
                Spring_Set410870(w, w + 0x18, v);
                bx = 0xfd00;
                bx = (uint16_t)(bx - (uint16_t)Angle40e9a0(MEM(uint32_t, 0x4ea20c), 0x44a00000));
                o->rot[2] = (int16_t)bx;
                o->rot[0] = (int16_t)(o->rot[0] - bx);
            } else {
                o->b08++;
            }
            CALL(void, __cdecl, 0x41bfa0, (void))();
        }
        Spring_Step4108b0(w);
        o->rot[2] = (int16_t)(o->rot[2] + Angle40e9a0(*(uint32_t *)(w + 0x20), 0x4622f983));
        o->rot[0] = (int16_t)(o->rot[0] + Angle40e9a0(*(uint32_t *)(w + 0x18), 0x4622f983));
        o->rot[1] = Angle40e9a0(*(uint32_t *)(w + 0x1c), 0x4622f983);
        break;
    case 1:
        Parts41b0e0(o, 0x48ada0, 0, 0);
        o->b08++;
        break;
    case 2:
        Fall41b160(o, o->recArg, 0, 0);
        if (o->mode == 0) {
            o->mode = 1;
            o->b08++;
        }
        break;
    case 3: {
        uint8_t c = o->b09;
        if (c > 0x3c)
            o->mode = c & 1;
        o->b09 = c + 1;
        if (c > 0x5a)
            o->flags &= ~0x80u;
        break;
    }
    }
    StageObj_Draw((uint8_t *)o);
}

/* 0x42f580: state (phase b08): 0 asset ready -> phase 1; 1 b0f counts down: while non-zero spin all three angles by -0x100,
 * trigger 0xa01304ff and stay in phase 0 (b08--); at zero set vel.y (+0x180) = 0x3da740da, phase 2 and spawn effect b0a at
 * pos + (0x44d9b8, 0, 0) (0x412060), b0a = 0; 2 vel.y -= 0x44d9bc, rot[2] += 0x80, pos.y += vel.y, until recArg < pos.y
 * no longer holds (phase 3); 3 trigger 0xa0130aff and deactivate.  Always StageObj_Draw. */
void __cdecl re_Obj_State42f580(StageObj *o)
{
    ACT_COV();
    switch (o->b08) {
    case 0:
        if (CALL(uint8_t, __cdecl, 0x41b770, (StageObj *))(o))
            o->b08++;
        break;
    case 1:
        if (--o->b0f != 0) {
            o->rot[0] = (int16_t)(o->rot[0] - 0x100);
            o->rot[1] = (int16_t)(o->rot[1] - 0x100);
            o->rot[2] = (int16_t)(o->rot[2] - 0x100);
            Trig(0xa01304ff);
            o->b08--;
        } else {
            uint8_t c;
            *(uint32_t *)((uint8_t *)o + 0x180) = 0x3da740da;
            o->b08++;
            c = o->b0a;
            if (c) {
                float x = FO(o, 0x8c) + MEM(float, 0x44d9b8);
                CALL(void, __cdecl, 0x412060, (uint32_t, float, uint32_t, uint32_t))(c, x, *(uint32_t *)&o->pos[1], *(uint32_t *)&o->pos[2]);
                o->b0a = 0;
            }
        }
        break;
    case 2: {
        float t = FO(o, 0x180) - MEM(float, 0x44d9bc);
        o->rot[2] = (int16_t)(o->rot[2] + 0x80);
        FO(o, 0x180) = t;
        o->pos[1] = VF(FO(o, 0x180)) + o->pos[1];
        if (*(float *)&o->recArg >= VF(o->pos[1]))
            o->b08++;
        break;
    }
    case 3:
        Trig(0xa0130aff);
        o->flags &= ~0x80u;
        break;
    }
    StageObj_Draw((uint8_t *)o);
}

#define WK(o) ((uint8_t *)(o) + 0x730)
#define Obj_41b030(o) CALL(uint32_t, __cdecl, 0x41b030, (StageObj *))(o)

/* 0x41c070: init (stage 0 entry 4): w +8 = 0, +4 = 0x40, savedMode = mode, hidden, fn = 0x41c2a0.  Stage 0: the 8-byte
 * record 0x4887d0 + 8 * variant; for types 8 / 0xd / 9 a spring at w+0x44 (k = (0.4, ?, 0.6) or (0.6, ?, 0.8)) and 0x41c750(o, w, 0);
 * variants 7 / 9 / 10 link to the fixed objects 0x4dea68 / 0x4e2d28 / 0x4e4630, variant 25 clears mode bit 2.  Stage 2: record
 * 0x458d18 + 8 * variant; types 0x19, 0x20, 0x21, 0x22 build the same spring (k = (0.4, ?, 0.6), damping 0.985) and call 0x41c750
 * with 0 (0x19, 0x1f.. first/third) or 1; variant 9 clears mode bit 2, 11..13 clear 0x780 and bit 2.  Finally w+0xc = record[0],
 * b0b = record[4], and a record[5] of 2 flips the sign of pos2.y.  The spring's k.y is never written (stale stack slot at entry esp - 8)
 * and the other stages read the record pointer from the stale slot at entry esp - 0xc; both are handed in by the naked entry. */
__attribute__((used)) void __cdecl act_Init41c070(StageObj *o, uint32_t staleK1, uint32_t staleEnt)
{
    uint8_t *w = WK(o);
    const uint8_t *ent = (const uint8_t *)(uintptr_t)staleEnt;
    uint32_t k[3];
    int stage;
    ACT_COV();
    *(uint16_t *)(w + 8) = 0;   /* the original stores a word and a byte here, not dwords */
    w[4] = 0x40;
    o->savedMode = o->mode;
    SETFN(o, 0x41c2a0);
    o->flags |= 0x40;
    stage = (int16_t)STAGE_NUM;
    if (stage == 0) {
        ent = (const uint8_t *)(uintptr_t)(0x4887d0 + (int)o->variant * 8);
        {
            uint32_t damp = 0;
            int ok = 1;
            switch (o->type) {
            case 8: case 0xd:
                k[0] = 0x3ecccccd; k[2] = 0x3f19999a; damp = 0x3f7c07f5; break;
            case 9:
                k[0] = 0x3f19999a; k[2] = 0x3f4ccccd; damp = 0x3f75c28f; break;
            default:
                ok = 0;
            }
            if (ok) {
                k[1] = staleK1;
                Spring_Init((float *)(w + 0x44), k, damp);
                CALL(void, __cdecl, 0x41c750, (StageObj *, void *, uint32_t))(o, w, 0);
            }
        }
        {
            int v = (int)o->variant - 7;
            if ((unsigned)v <= 0x12) {
                static const uint8_t sel[19] = { 0, 4, 1, 2, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 3 };
                switch (sel[v]) {
                case 0: o->link = (StageObj *)0x4dea68; break;
                case 1: o->link = (StageObj *)0x4e2d28; break;
                case 2: o->link = (StageObj *)0x4e4630; break;
                case 3: o->mode &= ~4u; break;
                }
            }
        }
    } else if (stage == 2) {
        unsigned t = (unsigned)o->type - 0x19;
        static const uint8_t sel[10] = { 0, 4, 4, 4, 4, 4, 4, 1, 2, 3 };
        int variant;
        ent = (const uint8_t *)(uintptr_t)(0x458d18 + (int)o->variant * 8);
        if (t <= 9) {
            int a = -1;
            switch (sel[t]) {
            case 0: case 2: a = 0; break;
            case 1: case 3: a = 1; break;
            }
            if (a >= 0) {
                k[0] = 0x3ecccccd; k[1] = staleK1; k[2] = 0x3f19999a;
                Spring_Init((float *)(w + 0x44), k, 0x3f7c07f5);
                CALL(void, __cdecl, 0x41c750, (StageObj *, void *, uint32_t))(o, w, a);
            }
        }
        variant = o->variant;
        if (variant == 9)
            o->mode &= ~4u;
        else if (variant >= 0xb && variant <= 0xd)
            o->mode &= 0xfffff87fu;
    }
    *(uint32_t *)(w + 0xc) = *(const uint32_t *)ent;
    o->pad0b[0] = ent[4];
    if (ent[5] == 2)
        FO(o, 0xa4) = -FO(o, 0xa4);
}
#ifdef VC2_WASM
void __cdecl re_Obj_Init41c070(StageObj *o)
{
    act_Init41c070(o, 0, 0);
}
#else
__attribute__((naked)) void __cdecl re_Obj_Init41c070(StageObj *o)
{
    __asm__ volatile("movl -8(%esp), %eax\n\t"
                     "movl -0xc(%esp), %ecx\n\t"
                     "pushl %ecx\n\t"
                     "pushl %eax\n\t"
                     "pushl 12(%esp)\n\t"
                     "call _act_Init41c070\n\t"
                     "addl $12, %esp\n\t"
                     "ret");
}
#endif

/* 0x41c2a0: state of 0x41c070 objects: 0x41c2f0 and 0x41c410 on (o, w), 0x41b030, hidden bit from w+4, draw 0x41d780.
 * Naked asm with the original's frame (push esi/edi, pushed args): the callees read stale stack slots, so the frame layout
 * must match the original's, not just its depth (freeplay-beginner t5741). */
#ifdef VC2_WASM
void __cdecl re_Obj_State41c2a0(StageObj *o)
{
    uint8_t *w = (uint8_t *)o + 0x730;
    CALL(void, __cdecl, 0x41c2f0, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x41c410, (void *, void *))(o, w);
    CALL(void, __cdecl, 0x41b030, (void *))(o);
    *(uint32_t *)o |= (uint32_t)(w[4] & 0x40);
    CALL(void, __cdecl, 0x41d780, (void *))(o);
}
#else
__attribute__((naked)) void __cdecl re_Obj_State41c2a0(StageObj *o)
{
    __asm__ volatile("pushl %esi\n\t" "pushl %edi\n\t"
                     "movl 12(%esp), %edi\n\t" "leal 0x730(%edi), %esi\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x41c2f0, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "pushl %esi\n\t" "pushl %edi\n\t" "movl $0x41c410, %eax\n\t" "call *%eax\n\t" "addl $8, %esp\n\t"
                     "pushl %edi\n\t" "movl $0x41b030, %eax\n\t" "call *%eax\n\t" "addl $4, %esp\n\t"
                     "movb 4(%esi), %al\n\t" "andl $0x40, %eax\n\t" "movl (%edi), %ecx\n\t" "orl %eax, %ecx\n\t"
                     "pushl %edi\n\t" "movl %ecx, (%edi)\n\t" "movl $0x41d780, %eax\n\t" "call *%eax\n\t" "addl $4, %esp\n\t"
                     "popl %edi\n\t" "popl %esi\n\t" "ret");
}
#endif
