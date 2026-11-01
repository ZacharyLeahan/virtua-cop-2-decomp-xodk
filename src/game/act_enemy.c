/* Lane ACT, batch enm-b1: the enemy pool g_actors (0x52bbe0, 10 x Enemy): spawn, per-tick dispatch, draw dispatch and
 * the gun hit test.  Struct and record layouts: enm.h; model: docs/decomp-act.md section "Enemies". */
#include "enm.h"

#define Enemy_InitTypeParts(e) CALL(uint32_t, __cdecl, 0x40bb50, (Enemy *))(e)
#define Enemy_CopyPartModels(e) CALL(void, __cdecl, 0x40bbe0, (Enemy *))(e)
#define Ftol(f) CALL(int32_t, __cdecl, 0x40e990, (float))(f)
#define Mat_GetTrans(x, y, z) CALL(void, __cdecl, 0x40e9b0, (float *, float *, float *))(x, y, z)
#define Shot_HitSphere(port, part) CALL(uint8_t, __cdecl, 0x431df0, (const uint8_t *, const void *))(port, part)
#define U32_AT(p, o) (*(uint32_t *)((p) + (o)))
#define ECALL(va, e) CALL(void, __cdecl, va, (Enemy *))(e)
#define G_PORT1 ((const uint8_t *)(uintptr_t)0x52b8f0)
#define G_PORT2 ((const uint8_t *)(uintptr_t)0x52b940)

typedef uint32_t (__cdecl *EnemyRetFn)(Enemy *);

#ifdef ACT_COVERAGE
/* coverage: one line per distinct enemy state / spawn kind */
static void enm_cov(const char *what, unsigned v)
{
    static uint8_t seen[2][256];
    int k = what[0] == 's' && what[1] == 't';
    if (!seen[k][v & 0xff]) { seen[k][v & 0xff] = 1; re_log("COV enm %s %u tick %u", what, v, (unsigned)g_reTick); }
}
#define ENM_COV(what, v) enm_cov(what, v)
static void enm_fncov(uintptr_t fn)
{
    static uintptr_t k[64]; static unsigned n[64];
    for (int i = 0; i < 64; i++) {
        if (k[i] == 0) k[i] = fn;
        if (k[i] == fn) { n[i]++; if (n[i] == 1 || n[i] == 100 || n[i] == 1000 || n[i] == 5000) re_log("COV enmfn %x n %u tick %u", (unsigned)fn, n[i], (unsigned)g_reTick); return; }
    }
}
#else
#define ENM_COV(what, v) do { } while (0)
#endif

/* 0x40a9b0: reset an Enemy slot: active, slot, position = attach offset = pos, heading rotY (also headY / attachRot);
 * root and the 16 bone matrices = identity; part models copied from the type (0x40bbe0, needs e->type). */
void __cdecl re_Enemy_Init(Enemy *e, uint8_t slot, uint32_t x, uint32_t y, uint32_t z, int16_t rotY)
{
    uint8_t *p = (uint8_t *)e;
    ACT_COV();
    p[1] = slot;
    p[0] = 1;
    p[8] = 0;
    p[9] = 0;
    p[0xa] = 0;
    U32_AT(p, 0xc) = 0;
    U32_AT(p, 0x18) = x;
    U32_AT(p, 0x1c) = y;
    U32_AT(p, 0x20) = z;
    for (int o = 0x24; o <= 0x34; o += 4)
        U32_AT(p, o) = 0;
    *(int16_t *)(p + 0x10) = 0;
    U32_AT(p, 0x38) = 0;
    *(int16_t *)(p + 0x12) = rotY;
    U32_AT(p, 0x3c) = 0;
    *(int16_t *)(p + 0x14) = 0;
    U32_AT(p, 0x40) = 0;
    p[0xb] = 1;
    *(int16_t *)(p + 0x48) = 1;
    *(int16_t *)(p + 0x44) = 0;
    U32_AT(p, 0x58) = 0;
    *(int16_t *)(p + 0x46) = 0;
    U32_AT(p, 0x5c) = 0;
    *(int16_t *)(p + 0x4a) = 0;
    U32_AT(p, 0x60) = 0;
    *(int16_t *)(p + 0x4c) = 0;
    U32_AT(p, 0x64) = 0;
    *(int16_t *)(p + 0x4e) = 0;
    for (int o = 0x68; o <= 0x84; o += 4)
        U32_AT(p, o) = 0;
    Mat_SetUnit(e->rootMtx);
    p[0xd4] = 0;
    p[0xd6] = 0;
    p[0xd7] = 0;
    p[0xd5] = 1;
    for (int i = 0; i < 0x18; i++)
        U32_AT(p, 0xdc + 4 * i) = 0;
    for (int i = 0; i < 16; i++)
        Mat_SetUnit(e->bone[i]);
    Enemy_CopyPartModels(e);
    U32_AT(p, 0x4bc) = 0;
    U32_AT(p, 0x4c0) = 0;
    *(int16_t *)(p + 0x4d4) = 0;
    U32_AT(p, 0x4c4) = 0;
    U32_AT(p, 0x4c8) = 0;
    p[0x4cc] = 0;
    p[0x4cd] = 0;
    p[0x4d6] = 0;
    *(int16_t *)(p + 0x4da) = 0;
    p[0x4d7] = 0;
    p[0x4d8] = 0;
    p[0x4d9] = 0;
    *(int16_t *)(p + 0x4e8) = 0;
    U32_AT(p, 0x4dc) = 0;
    *(int16_t *)(p + 0x4ea) = rotY;
    U32_AT(p, 0x4e0) = 0;
    *(int16_t *)(p + 0x4ec) = 0;
    p[0x4e4] = 0;
    *(int16_t *)(p + 0x4ee) = 0;
    p[0x4e5] = 0;
    *(int16_t *)(p + 0x502) = rotY;
    p[0x4e6] = 0;
    p[0x4f0] = 0;
    *(int16_t *)(p + 0x510) = 0;
    U32_AT(p, 0x4f4) = 0;
    U32_AT(p, 0x504) = x;
    U32_AT(p, 0x508) = y;
    U32_AT(p, 0x50c) = z;
    U32_AT(p, 0x514) = 0;
    for (int o = 0x518; o <= 0x51d; o++)
        p[o] = 0;
    for (int i = 0; i < 0x15; i++) {
        p[0x51e + i] = 0;
        p[0x533 + i] = 0;
    }
    *(int16_t *)(p + 0x54c) = 0;
    U32_AT(p, 0x548) = 0;
    *(int16_t *)(p + 0x54e) = 0;
    p[0x550] = 0;
    *(int16_t *)(p + 0x4fe) = 0;
    p[0x551] = 0;
    p[0x552] = 0;
    p[0x553] = 0;
    p[0x554] = 0;
    p[0x555] = 0;
    U32_AT(p, 0x588) = 0;
    p[0x590] = 0;
    p[0x591] = 0;
    p[0x592] = 0;
}

/* 0x40b350: draw dispatch: pair (0x459478)[drawKind & 0xf, or 2 if & 0x10] = {build bones (0x40acc0), draw parts
 * (0x40b3a0 / 0x40b410 / 0x40b470)}.  Skipped (returns 0) while noDraw. */
uint32_t __cdecl re_Enemy_Draw(Enemy *e)
{
    uint32_t k;
    EnemyRetFn second;
    ACT_COV();
    if (e->noDraw)
        return 0;
    k = (e->drawKind & 0x10) ? 2 : (e->drawKind & 0xf);
    second = MEM(EnemyRetFn, 0x45947c + k * 8);
    MEM(EnemyRetFn, 0x459478 + k * 8)(e);
    return second(e);
}

/* 0x40b570: per-enemy body step: motion (0x40ac10), root matrix (0x426e50), projection / onScreen (0x426f40), clear
 * this tick's hit result; when on screen: head tracking (0x427040), draw, hit sparks, muzzle flash, gun hit test. Then
 * the muzzle timer and the motion events (0x40b970). */
void __cdecl re_Enemy_TickBody(Enemy *e)
{
    ACT_COV();
    ECALL(0x40ac10, e);
    ECALL(0x426e50, e);
    ECALL(0x426f40, e);
    e->hitBone = 0;
    e->hitPart = 0;
    e->hitBits = 0;
    if (e->onScreen) {
        ECALL(0x427040, e);
        CALL(uint32_t, __cdecl, 0x40b350, (Enemy *))(e);
        if (e->noDraw == 0)
            ECALL(0x40b830, e);
        if (e->muzzle > 0)
            ECALL(0x40bb00, e);
        ECALL(0x40b610, e);
    }
    if (e->muzzle > 0)
        e->muzzle--;
    ECALL(0x40b970, e);
}

/* 0x40b610: gun hit test of one enemy (shootable only): for each player whose port fired this tick (port+2), a coarse
 * test against two spheres (0x40b6a0) and, if that hit, the nearest of the 21 part spheres (0x40b710).  Port1 bit
 * 0x10 at +0xe (debug) forces a hit. */
void __cdecl re_Enemy_HitTest(Enemy *e)
{
    ACT_COV();
    if (e->shootable != 1)
        return;
    if (G_PORT1[2]) {
        CALL(void, __cdecl, 0x40b6a0, (const uint8_t *, Enemy *))(G_PORT1, e);
        if (e->hitBits & 1)
            CALL(void, __cdecl, 0x40b710, (const uint8_t *, Enemy *))(G_PORT1, e);
    }
    if (G_PORT2[2]) {
        CALL(void, __cdecl, 0x40b6a0, (const uint8_t *, Enemy *))(G_PORT2, e);
        if (e->hitBits & 2)
            CALL(void, __cdecl, 0x40b710, (const uint8_t *, Enemy *))(G_PORT2, e);
    }
    if (G_PORT1[0xe] & 0x10) {
        e->hitBone = 1;
        e->hitBits |= 0x11;
    }
}

/* 0x40b6a0: coarse test: the two spheres at 0x459428 (bone-relative), in view space; hitBits |= port player bit. */
void __cdecl re_Enemy_HitTestCoarse(const uint8_t *port, Enemy *e)
{
    const EnemyHitPart *s = (const EnemyHitPart *)(uintptr_t)0x459428;
    ACT_COV();
    for (int16_t n = 2; n != 0; n--) {
        Mat_Push();
        Mat_Multiply(e->bone[s->bone]);
        if (Shot_HitSphere(port, s))
            e->hitBits |= port[0];
        s++;
        Mat_Pop();
    }
}

/* 0x40b710: fine test: of the 21 type hit spheres the shot hits, keep the one nearest the eye (|x|+|y|+|z| in view
 * space): hitBone, hitPart, hitBits |= player bit << 4.  The sum is compared in x87 precision, then stored as float. */
void __cdecl re_Enemy_HitTestParts(const uint8_t *port, Enemy *e)
{
    union { float f; uint32_t u; } best, v[3], a[3];
    const EnemyHitPart *s = e->type->hitParts;
    ACT_COV();
    best.u = 0x4f000000u;
    for (int16_t i = 0; i < 0x15; i++) {
        Mat_Push();
        Mat_Multiply(e->bone[s->bone]);
        if (Shot_HitSphere(port, s)) {
            Mat_GetTrans(&v[0].f, &v[1].f, &v[2].f);
            for (int k = 0; k < 3; k++) {
                if ((int32_t)v[k].u > 0)
                    a[k].u = v[k].u;
                else
                    a[k].f = -v[k].f;
            }
            {
                long double sum = (long double)a[0].f + a[1].f + a[2].f;
                if (!(sum >= (long double)best.f)) {
                    best.f = (float)sum;
                    e->hitBone = (uint8_t)s->bone;
                    e->hitPart = i;
                    e->hitBits |= (uint8_t)(port[0] << 4);
                }
            }
        }
        Mat_Pop();
        s++;
    }
}

/* 0x4146b0: wave spawner, once per tick.  If no entry of the current wave (g_stageCtx[0]) is pending or alive (alive:
 * slot's flags & 0xe clear and hasHp, or typeFlags & 4), the wave advances and the wave delay (+0x14) reloads from
 * +0x12.  Then, while both delays (+0x14, +0x10) are 0, pending entries of the wave spawn (one per delay, since
 * Enemy_Spawn reloads +0x10); entries whose group is above g_stageCtx[4] are dropped. */
void __cdecl re_Enemy_SpawnWave(void)
{
    EnemySpawnEntry *en = ENEMY_SPAWN_LIST;
    int16_t alive = 0;
    ACT_COV();
    if (ENEMY_SPAWN_COUNT > 0) {
        int16_t n = ENEMY_SPAWN_COUNT;
        do {
            if (en->rec->wave == g_stageCtx[0] && en->live == 1) {
                if (en->slot == -1) {
                    alive = 1;
                } else {
                    Enemy *e = &ENEMIES[en->slot];
                    if ((e->flags & 0xe) == 0) {
                        if (e->hasHp != 0 || (e->typeFlags & 4))
                            alive = 1;
                    } else if (e->typeFlags & 4) {
                        alive = 1;
                    }
                }
            }
            en++;
        } while (--n != 0);
    }
    if (alive == 0) {
        g_stageCtx[0]++;
        *(int16_t *)(g_stageCtx + 0x14) = *(int16_t *)(g_stageCtx + 0x12);
    }
    en = ENEMY_SPAWN_LIST;
    for (int16_t i = 0; i < ENEMY_SPAWN_COUNT; i++, en++) {
        if (*(int16_t *)(g_stageCtx + 0x14) != 0 || *(int16_t *)(g_stageCtx + 0x10) != 0)
            break;
        if (en->live == 1 && (uint8_t)en->slot == 0xff && en->rec->wave == g_stageCtx[0]) {
            if ((int8_t)g_stageCtx[4] < en->rec->group) {
                en->live = 0;
            } else {
                int32_t s = CALL(int32_t, __cdecl, 0x414830, (const EnemySpawnRec *))(en->rec);
                en->slot = (int8_t)s;
                if ((int16_t)s != -1) {
                    Enemy *e = &ENEMIES[(int16_t)s];
                    e->prio = (uint8_t)i;
                    e->entry = en;
                }
            }
        }
    }
    if (*(int16_t *)(g_stageCtx + 0x10) != 0)
        (*(int16_t *)(g_stageCtx + 0x10))--;
    if (*(int16_t *)(g_stageCtx + 0x14) != 0)
        (*(int16_t *)(g_stageCtx + 0x14))--;
}

/* 0x414830: spawn one enemy from a record into the first free slot (-1 if all 10 are used); returns the slot. */
int32_t __cdecl re_Enemy_Spawn(const EnemySpawnRec *r)
{
    Enemy *e = ENEMIES;
    int32_t slot = 0;
    ACT_COV();
    ENM_COV("kind", r->kind);
    while (e->active != 0) {
        e++;
        slot++;
        if ((uintptr_t)e >= 0x52f600u)
            return -1;
    }
    e->type = MEM(const EnemyType *, 0x4927f0 + r->type * 4);
    CALL(void, __cdecl, 0x40a9b0, (Enemy *, uint8_t, uint32_t, uint32_t, uint32_t, int16_t))
        (e, (uint8_t)slot, r->pos[0], r->pos[1], r->pos[2], r->rotY);
    e->rec = r;
    e->kind = r->kind;
    if (r->kind == 5)
        e->shootable = 0;
    e->script = r->script;
    e->weapon = *e->script;
    e->script += 2;
    e->typeFlags = e->type->flags;
    if (r->hp != 0) {
        e->hasHp = 1;
        e->hp = r->hp;
        if (MEM(uint8_t, 0x52b32c) != 0) {
            float f = (float)((long double)(uint32_t)r->hp * MEM(float, 0x46d898 + (int8_t)g_stageCtx[0xc] * 4));
            e->hp = (uint8_t)Ftol(f);
        }
    }
    e->b4cf = r->b8;
    e->aim = (uint8_t)(r->aim * 4 | r->aim);
    e->h4d0 = r->h1a;
    e->b4d2 = r->b7;
    e->w4dc = r->w20;
    e->group = (uint8_t)r->group;
    e->b4f3 = r->b5;
    e->attachObj = r->attach;
    if (e->attachObj != 0xff) {
        uint8_t id = e->attachObj;
        for (int16_t i = 0; i < (int8_t)MEM(int8_t, 0x4ea1fc); i++) {
            if (*((uint8_t *)&STAGE_OBJS[i] + 0xb) == id) {
                e->attachObj = (uint8_t)i;
                break;
            }
        }
    }
    if (e->attachObj != 0xff)
        e->attachRot = (int16_t)(0x8000 - (uint16_t)e->attachRot);
    e->alwaysOn = r->draw & 0x80;
    e->drawKind = r->draw & 0x7f;
    e->b554 = r->draw & 0xf;
    if (STAGE_NUM == 7)
        e->targetable = 1;
    e->state = 0;
    CALL(void, __cdecl, 0x415e30, (Enemy *))(e);
    Enemy_InitTypeParts(e);
    *(uint16_t *)(g_stageCtx + 0x10) = r->delay;
    *(uint16_t *)(g_stageCtx + 0x12) = r->delay;
    switch ((int8_t)e->kind) {
    case 8: ECALL(0x43d5e0, e); break;
    case 0x10: ECALL(0x43e6d0, e); break;
    case 0x18: ECALL(0x4260c0, e); break;
    case 0x20: ECALL(0x436f10, e); break;
    }
    return slot;
}

/* 0x414b10: per tick, every active slot: state fn + AI (0x415d70), attach matrix (0x415f50), body / draw / hit test
 * (0x40b570), prev-pos (0x414b90), nearest shot enemy (0x4165b0, into 0x52b460 / 0x52b464), push-out by effect tasks
 * (0x416210), stage-object riding rules (0x4163f0). */
void __cdecl re_Enemy_UpdateAll(void)
{
    ACT_COV();
    MEM(uint32_t, 0x52b464) = 0x4f000000u;
    MEM(uint32_t, 0x52b460) = 0;
    for (int16_t i = 0; i < 10; i++) {
        Enemy *e = &ENEMIES[i];
        if (e->active != 0) {
            ECALL(0x415d70, e);
            ECALL(0x415f50, e);
            ECALL(0x40b570, e);
            ECALL(0x414b90, e);
            ECALL(0x4165b0, e);
            ECALL(0x416210, e);
            ECALL(0x4163f0, e);
        }
    }
}

/* 0x415d70: run the state function, then the AI class (0x43dee0). aim keeps only bits 2..3. */
void __cdecl re_Enemy_RunState(Enemy *e)
{
    ACT_COV();
    if (e->aim != 0)
        e->aim &= 0xc;
    if (e->fn != 0) {
#ifdef ACT_COVERAGE
        enm_fncov((uintptr_t)e->fn);
#endif
        e->fn(e);
    }
    ECALL(0x43dee0, e);
}

/* 0x415e30: fn = tbl_EnemyState (0x46d8a8)[state] */
void __cdecl re_Enemy_SetStateFn(Enemy *e)
{
    ENM_COV("state", (uint8_t)e->state);
    e->fn = MEM(EnemyFn, 0x46d8a8 + e->state * 4);
}

/* 0x43dee0: AI class step by kind (8: 0x43d630, 0x10: 0x43e7e0, 0x18: 0x426100, 0x20: 0x436fa0), then 0x414600
 * (a tail jump in the original; 0x414600 has no locals) for every kind with & 0x38. */
void __cdecl re_Enemy_RunAi(Enemy *e)
{
    ACT_COV();
    if ((e->kind & 0x38) == 0)
        return;
    switch ((int8_t)e->kind) {
    case 8: ECALL(0x43d630, e); break;
    case 0x10: ECALL(0x43e7e0, e); break;
    case 0x18: ECALL(0x426100, e); break;
    case 0x20: ECALL(0x436fa0, e); break;
    }
    CALL(void, __cdecl, 0x414600, (void))();
}
