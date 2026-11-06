/* Lane MISC batch misc-b33 (coverage-driven): the enemy "scene" spawn-list stepper at 0x417380-0x4178c0, the stage-object
 * spawn/draw/run helpers at 0x41a8d0-0x41aec0 and two part-object inits at 0x41f550 / 0x41f5a0.
 *
 *  - Scene list: g_stageCtx (0x4cf164) +0x20 = table of lists for the stage (0x4c8870[stage][+0xb]), +0x1a picks a list, +0x1c an
 *    entry (8 bytes: {spawn-record array, +6 count, +7 flag}).  Enemy_LoadScene (0x4175f0) copies the entry's 0x24-byte spawn
 *    records into a GlobalAlloc block (0x470c1c), fills the spawn list at 0x52b330 (8-byte slots {live, 0xff, 0, rec*}) and
 *    shuffles a random order into 0x52b420.  Enemy_SceneTick (0x4178c0) advances to the next entry when the list has emptied.
 *  - Intro track script (0x417420 / 0x417440 / 0x417570): u16 stream at 0x4cebd0, ops run when their stamp equals the stage timer.
 *  - Stage objects: 25 x 0x858-byte records at 0x4dd160.  StageObj_SpawnBatch spawns the records of the current script entry,
 *    StageObj_RunAll is the per-tick driver, StageObj_DrawPartsAll / StageObj_Draw draw a body (matrix push, translate, rotate,
 *    parts 0x41bab0).
 *  Functions that call x87-heavy or stack-sensitive callees (0x4172b0, 0x41a910, 0x41aba0, 0x41ad60, 0x41ae40, 0x41aec0,
 *    0x41f550, 0x41f5a0) are verbatim naked ports (generated from the disassembly: the original frame depth is kept, so any
 *    stale stack the callees read is the same).  0x41aec0 leaves residue the draw callees read.
 * Float code keeps the original x87 order. */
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
#define PTR(p, o)  (*(void **)((uint8_t *)(p) + (o)))

#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_GlobalHandle  IAT(HGLOBAL, (LPCVOID), 0x807340)
#define X_GlobalUnlock  IAT(BOOL, (HGLOBAL), 0x807348)
#define X_GlobalFree    IAT(HGLOBAL, (HGLOBAL), 0x8072f4)
#define X_GlobalAlloc   IAT(HGLOBAL, (UINT, SIZE_T), 0x8072e0)
#define X_GlobalLock    IAT(LPVOID, (HGLOBAL), 0x807314)

#define STAGE_CUR      MEM(uint8_t *, 0x4cf164)      /* g_stageCtx */
#define STAGE_TIMER    MEM(uint16_t, 0x4db8d8)
#define INTRO_PC       MEM(uint16_t *, 0x4cebd0)     /* read cursor of the intro track script */
#define SCENE_SLOTS    ((uint8_t *)0x52b330)         /* spawn list: 8-byte slots {live, 0xff, 0, pad, rec*} */
#define SCENE_COUNT    MEM(int16_t, 0x52b43e)
#define SCENE_ORDER    ((uint8_t *)0x52b420)         /* shuffled slot order */
#define SCENE_BUF      MEM(uint8_t *, 0x470c1c)      /* GlobalAlloc'd copy of the entry's spawn records */
#define SCENE_PHASE    MEM(uint8_t, 0x52b199)        /* b19a/b199: scene-advance flags, see Enemy_SceneTick */
#define SCENE_FLAGS    MEM(uint8_t, 0x52b19a)

#define Event_Post(code)      CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)
#define Music_Req(a, b)       CALL(int, __cdecl, 0x412690, (int16_t, int16_t))(a, b)
#define Music_Stop()          CALL(void, __cdecl, 0x412710, (void))()
#define Snd_FreeWvp(b)        CALL(void, __cdecl, 0x4383c0, (int32_t))(b)
#define Rng_Next16()          CALL(uint32_t, __cdecl, 0x4050b0, (void))()
#define Obj_Draw(o)           CALL(void, __cdecl, 0x41aec0, (void *))(o)
#define Enemy_LoadScene_()    CALL(void, __cdecl, 0x4175f0, (void))()
#define Enemy_NextEntry(c)    CALL(void, __cdecl, 0x417820, (void *))(c)
#define Enemy_SelectList_()   CALL(void, __cdecl, 0x417590, (void))()
#define Intro_Select_()       CALL(void, __cdecl, 0x417570, (void))()

/* 0x417380 init: clear +0x18, speed +0x17c = 0.7f, state = Obj_StateScaledDrift. */
void __cdecl re_Obj_InitScaledDrift(void *o)
{
    U32(o, 0x18) = 0;
    U32(o, 0x17c) = 0x3f333333;
    U32(o, 0x38) = 0x4173a0;
}

/* 0x4173a0 state: the stage timer (0x4db984) picks a speed (+0x17c) at four thresholds, then +0x8c += +0x17c and draw. */
void __cdecl re_Obj_StateScaledDrift(void *o)
{
    if (MEM(int32_t, 0x4db984) == 0x2fe) U32(o, 0x18) = 0x1fff;
    if (MEM(int32_t, 0x4db984) == 0x2de) U32(o, 0x17c) = 0x3f19999a;
    if (MEM(int32_t, 0x4db984) == 0x2be) U32(o, 0x17c) = 0x3f266666;
    if (MEM(int32_t, 0x4db984) == 0x29e) U32(o, 0x17c) = 0x3f000000;
    F32(o, 0x8c) = (float)((long double)F32(o, 0x17c) + (long double)F32(o, 0x8c));
    Obj_Draw(o);
}

/* 0x417420: start intro track number MEM16(0x4cf148): point the cursor at its script and free sound bank 0x30. */
void __cdecl re_Intro_BeginTrack(void)
{
    INTRO_PC = (uint16_t *)MEM(uint32_t, 0x475c00 + (int32_t)MEM(int16_t, 0x4cf148) * 4);
    Snd_FreeWvp(0x30);
}

/* 0x417440: run every op whose stamp equals the stage timer.  Stream: [stamp, op, args...]; op 0 music (id, arg), 1 music
 * stop, 2 event 0xa00000ff | arg << 8, 3 re-select track, 4 event (hi << 16 | lo), 5 skip one word. */
void __cdecl re_Intro_RunOps(void)
{
    uint16_t t = STAGE_TIMER;
    if (*INTRO_PC != t) return;
    do {
        INTRO_PC += 1;
        uint16_t op = *INTRO_PC;
        if (op == 2) {
            INTRO_PC += 1;
            Event_Post(((uint32_t)*INTRO_PC << 8) | 0xa00000ffu);
            INTRO_PC += 1;
        } else if (op == 0) {
            INTRO_PC += 1;
            Music_Req((int16_t)INTRO_PC[0], (int16_t)INTRO_PC[1]);
            INTRO_PC += 1;
            INTRO_PC += 1;
        } else if (op == 1) {
            Music_Stop();
            INTRO_PC += 1;
        } else if (op == 3) {
            Intro_Select_();
        } else if (op == 4) {
            INTRO_PC += 1;
            uint32_t hi = *INTRO_PC;
            INTRO_PC += 1;
            Event_Post((hi << 16) | *INTRO_PC);
            INTRO_PC += 1;
        } else if (op == 5) {
            INTRO_PC += 1;
            INTRO_PC += 1;
        }
    } while (*INTRO_PC == t);
}

/* 0x417570: cursor = track table 0x475c30[MEM16(0x4cf148)][(s8)MEM8(0x4cf13b)]. */
void __cdecl re_Intro_SelectTrack(void)
{
    uint32_t *tbl = (uint32_t *)MEM(uint32_t, 0x475c30 + (int32_t)MEM(int16_t, 0x4cf148) * 4);
    INTRO_PC = (uint16_t *)tbl[(int32_t)MEM(int8_t, 0x4cf13b)];
}

/* 0x417590: ctx+0x20 = list table for the stage ([0x4c8870+stage*4][(s8)ctx+0xb]), ctx+0x24 = its entry (s16 ctx+0x1a). */
void __cdecl re_Enemy_SelectSceneList(void)
{
    uint8_t *c = STAGE_CUR;
    uint32_t *stageTbl = (uint32_t *)MEM(uint32_t, 0x4c8870 + (int32_t)S16(c, 0x18) * 4);
    uint32_t *list = (uint32_t *)stageTbl[(int32_t)S8(c, 0xb)];
    uint32_t entry = list[(int32_t)S16(c, 0x1a)];
    U32(c, 0x20) = (uint32_t)list;
    U32(STAGE_CUR, 0x24) = entry;
}

/* 0x4175c0: begin a scene: select the list, clear the spawn-list flag, load, reset step counters. */
void __cdecl re_Enemy_BeginScene(void)
{
    Enemy_SelectList_();
    MEM(uint8_t, 0x52b32c) = 0;
    Enemy_LoadScene_();
    U16(STAGE_CUR, 0x1e) = 0;
    U16(STAGE_CUR, 0x10) = 0x1e;
    SCENE_PHASE = 0;
}

/* 0x4175f0: build the spawn list for the current scene entry (see the header). */
void __cdecl re_Enemy_LoadScene(void)
{
    int16_t n = 0;
    uint8_t *c = STAGE_CUR;
    uint8_t **lists = (uint8_t **)U32(c, 0x20);
    uint8_t *list = lists[(int32_t)S16(c, 0x1a)];
    int32_t ei = (int32_t)S16(c, 0x1c);
    uint8_t *rec = *(uint8_t **)(list + ei * 8);
    uint8_t cnt = list[ei * 8 + 6];
    MEM(uint8_t, 0x52b32c) = list[ei * 8 + 7];

    uint8_t *slot = SCENE_SLOTS;
    uint8_t *r = rec;
    if (*r != 0xff) {
        do {
            slot[0] = 1;
            if (*r != 0xc0 && (MEM(uint16_t, 0x52b8fc) & 0x20)) slot[0] = 0;
            n++;
            slot[1] = 0xff;
            slot[2] = 0;
            *(uint8_t **)(slot + 4) = r;
            slot += 8;
            uint8_t next = r[0x24];
            r += 0x24;
            if (next == 0xff) break;
        } while (1);
    }
    SCENE_COUNT = n;
    int32_t nn = n;

    if (MEM(uint8_t, 0x52b483) != 0 && cnt != 0) {
        /* shuffled order of the n slots */
        for (int16_t i = 0; i < n; i++) SCENE_ORDER[i] = (uint8_t)(i + 1);
        if (n > 0) {
            int16_t i = 0;
            do {
                int32_t a = i;
                i++;
                int32_t v = (int32_t)Rng_Next16() * (int32_t)SCENE_COUNT;
                v = (v + ((v >> 31) & 0xffff)) >> 16;
                int32_t b = (int8_t)v;
                uint8_t t = SCENE_ORDER[a];
                SCENE_ORDER[a] = SCENE_ORDER[b];
                SCENE_ORDER[b] = t;
            } while (i < SCENE_COUNT);
        }
        if (SCENE_BUF) {
            HGLOBAL h = X_GlobalHandle(SCENE_BUF);
            X_GlobalUnlock(h);
            h = X_GlobalHandle(SCENE_BUF);
            X_GlobalFree(h);
        }
        uint32_t size = ((uint32_t)nn * 4 + 4) * 9;
        SCENE_BUF = (uint8_t *)X_GlobalLock(X_GlobalAlloc(2, size));
        /* copy the entry's records (n + terminator, 0x24 bytes each) */
        {
            uint8_t *src = *(uint8_t **)(list + (int32_t)S16(STAGE_CUR, 0x1c) * 8);
            uint8_t *dst = SCENE_BUF;
            for (uint32_t k = 0; k < size; k++) dst[k] = src[k];
        }
        uint8_t *p = SCENE_BUF;
        slot = SCENE_SLOTS;
        if (*p != 0xff) {
            do {
                *(uint8_t **)(slot + 4) = p;
                slot += 8;
                uint8_t next = p[0x24];
                p += 0x24;
                if (next == 0xff) break;
            } while (1);
        }
        {
            uint8_t *b = SCENE_BUF;
            int16_t i = 0;
            if (SCENE_COUNT > 0) {
                do {
                    int32_t k = i;
                    uint8_t ord = SCENE_ORDER[k];
                    i++;
                    uint8_t *q = b + k * 0x24;
                    q[1] = ord;
                    q[2] = (uint8_t)((Rng_Next16() & 7) + 3);
                } while (i < SCENE_COUNT);
            }
        }
    }

    c = STAGE_CUR;
    c[0] = 0;
    U16(STAGE_CUR, 0x12) = 0;
    U16(STAGE_CUR, 0x14) = 0;
    U16(STAGE_CUR, 0x10) = 0;
    {
        uint8_t *a = (uint8_t *)0x52bbe0;   /* clear the first byte of the 10 actors */
        for (int16_t k = 10; k != 0; k--) { a[0] = 0; a += 0x5d0; }
    }
    Enemy_NextEntry(STAGE_CUR);
}

/* 0x417820: step the scene to the next entry: ctx+0x24 = Enemy_FindNextEntry(list, entry+8), +0x16 = its timer word (or -1). */
void __cdecl re_Enemy_NextSceneEntry(void *ctx)
{
    SCENE_FLAGS = 0;
    uint32_t *lists = (uint32_t *)U32(ctx, 0x20);
    int32_t li = (int32_t)S16(ctx, 0x1a);
    uint8_t *list = (uint8_t *)lists[li];
    uint32_t *e = (uint32_t *)CALL(void *, __cdecl, 0x417870, (void *, void *))(&lists[li],
                                                    list + (int32_t)S16(ctx, 0x1c) * 8 + 8);
    U32(ctx, 0x24) = (uint32_t)e;
    if (e) U16(ctx, 0x16) = ((uint16_t *)e)[2];
    else   U16(ctx, 0x16) = 0xffff;
}

/* 0x417870: return b if *b is not the -1 list terminator; otherwise flag 2, then recurse into the next list (a+1) or flag 4 and 0. */
void *__cdecl re_Enemy_FindNextEntry(int32_t *a, int32_t *b)
{
    if (*b != -1) return b;
    SCENE_FLAGS |= 2;
    int32_t *nx = (int32_t *)a[1];
    if ((int32_t)nx != -1)
        return CALL(void *, __cdecl, 0x417870, (void *, void *))(a + 1, nx);
    SCENE_FLAGS |= 4;
    return 0;
}

/* 0x4178c0: scene tick: when no live slot is left (and the stage is not held) advance entry / list; handles the scene flags. */
void __cdecl re_Enemy_SceneTick(void)
{
    int32_t live = 0;
    if (SCENE_COUNT > 0) {
        uint8_t *s = SCENE_SLOTS;
        for (int32_t k = (int32_t)SCENE_COUNT; k != 0; k--) { if (s[0] == 1) live++; s += 8; }
    }
    if (live == 0 && MEM(uint8_t, 0x4db8b0) == 0) {
        if (SCENE_PHASE == 0) {
            MEM(uint8_t, 0x4db8b1) = 1;
            uint8_t f = SCENE_FLAGS | 1;
            SCENE_PHASE = f;
            if (f & 4) MEM(uint8_t, 0x4db8b1) = 0;
            else if (SCENE_PHASE & 2) MEM(uint16_t, 0x4dcdb2) = 0x96;
        } else {
            if ((int32_t)S16(STAGE_CUR, 0x16) > (int32_t)STAGE_TIMER) MEM(uint8_t, 0x4db8b1) = 1;
        }
    }
    if (SCENE_PHASE == 0) {
        if (MEM(uint8_t, 0x4db8b1) != 0 && (int32_t)S16(STAGE_CUR, 0x16) == (int32_t)STAGE_TIMER) {
            uint8_t two = SCENE_FLAGS & 2;
            uint8_t *c = STAGE_CUR;
            if (two) { U16(c, 0x1a)++; U16(STAGE_CUR, 0x1c) = 0; }
            else U16(c, 0x1c)++;
            Enemy_NextEntry(STAGE_CUR);
        }
        if (SCENE_PHASE == 0) return;
    }
    if (SCENE_PHASE & 4) {
        MEM(uint16_t, 0x4cf120) = 0xa;
        MEM(uint8_t, 0x4dcdaf) |= (uint8_t)(1u << (U8(STAGE_CUR, 0x18) & 31));
    }
    if ((SCENE_PHASE & 1) && (int32_t)S16(STAGE_CUR, 0x16) == (int32_t)STAGE_TIMER) {
        uint8_t two = SCENE_PHASE & 2;
        uint8_t *c = STAGE_CUR;
        if (two) { U16(c, 0x1a)++; U16(STAGE_CUR, 0x1c) = 0; }
        else U16(c, 0x1c)++;
        Enemy_LoadScene_();
        SCENE_PHASE = 0;
    }
}

/* 0x41a8d0: script entry for the current stage = 0x473f88[stage]. */
void __cdecl re_StageObj_SelectScript(void)
{
    MEM(uint32_t, 0x4ea1f8) = MEM(uint32_t, 0x473f88 + (int32_t)S16(STAGE_CUR, 0x18) * 4);
}

/* absolute call targets in the EXE (indirect calls keep every register untouched) */
__asm__(".data\n\t"
    ".align 4\n\tvc_404ea0: .long 0x404ea0\n\t"
    ".align 4\n\tvc_4050b0: .long 0x4050b0\n\t"
    ".align 4\n\tvc_40e9a0: .long 0x40e9a0\n\t"
    ".align 4\n\tvc_410820: .long 0x410820\n\t"
    ".align 4\n\tvc_410870: .long 0x410870\n\t"
    ".align 4\n\tvc_4108b0: .long 0x4108b0\n\t"
    ".align 4\n\tvc_41a910: .long 0x41a910\n\t"
    ".align 4\n\tvc_41a9d0: .long 0x41a9d0\n\t"
    ".align 4\n\tvc_41aae0: .long 0x41aae0\n\t"
    ".align 4\n\tvc_41ab40: .long 0x41ab40\n\t"
    ".align 4\n\tvc_41ac60: .long 0x41ac60\n\t"
    ".align 4\n\tvc_41ace0: .long 0x41ace0\n\t"
    ".align 4\n\tvc_41aec0: .long 0x41aec0\n\t"
    ".align 4\n\tvc_41b030: .long 0x41b030\n\t"
    ".align 4\n\tvc_41b770: .long 0x41b770\n\t"
    ".align 4\n\tvc_41bab0: .long 0x41bab0\n\t"
    ".align 4\n\tvc_41bfa0: .long 0x41bfa0\n\t"
    ".align 4\n\tvc_41f490: .long 0x41f490\n\t"
    ".align 4\n\tvc_4248b0: .long 0x4248b0\n\t"
    ".align 4\n\tvc_4417c0: .long 0x4417c0\n\t"
    ".align 4\n\tvc_441840: .long 0x441840\n\t"
    ".align 4\n\tvc_4418a0: .long 0x4418a0\n\t"
    ".align 4\n\tvc_441a70: .long 0x441a70\n\t"
    ".align 4\n\tvc_441a90: .long 0x441a90\n\t"
    ".align 4\n\tvc_441ac0: .long 0x441ac0\n\t"
    ".align 4\n\tvc_441af0: .long 0x441af0\n\t"
    ".align 4\n\tvc_441c00: .long 0x441c00\n\t"
    ".align 4\n\tvc_441d00: .long 0x441d00\n\t"
    ".align 4\n\tvc_441e70: .long 0x441e70\n\t"
    ".align 4\n\tvc_4421c0: .long 0x4421c0\n\t"
    ".align 4\n\tvc_4459d0: .long 0x4459d0\n\t"
    ".text\n\t");

/* verbatim port of the original at 0x004172b0 */
__attribute__((naked)) void re_Hud_DrawStageSprites(void)
{
    __asm__ volatile(
        "sub    $0x10,%esp\n\t"
        "mov    0x52b452,%al\n\t"
        "cmp    $0x4,%al\n\t"
        "jb .L41736e\n\t"
        "lea    0x0(%esp),%eax\n\t"
        "push   $0x9e\n\t"
        "movl   $0x421c0000,0x4(%esp)\n\t"
        "movl   $0xc1400000,0x8(%esp)\n\t"
        "movl   $0x3f800000,0x10(%esp)\n\t"
        "push   $0x168\n\t"
        "push   $0x4c8ed8\n\t"
        "push   %eax\n\t"
        "call *vc_4248b0\n\t"
        "movl $0x4172f1,-4(%esp)\n\t"
        "movl   $0x43800000,0x10(%esp)\n\t"
        "movl   $0x431e0000,0x14(%esp)\n\t"
        "movl   $0x43fc0000,0x18(%esp)\n\t"
        "movl   $0x438e0000,0x1c(%esp)\n\t"
        "lea    0x10(%esp),%eax\n\t"
        "add    $0x10,%esp\n\t"
        "push   $0x0\n\t"
        "push   $0x4c92c8\n\t"
        "push   %eax\n\t"
        "call *vc_4459d0\n\t"
        "movl $0x417325,-4(%esp)\n\t"
        "mov    0x52b450,%ax\n\t"
        "add    $0xc,%esp\n\t"
        "cmp    $0x50,%ax\n\t"
        "jae .L41736e\n\t"
        "cmp    $0x46,%ax\n\t"
        "jbe .L41736e\n\t"
        "movl   $0x439f0000,0x0(%esp)\n\t"
        "lea    0x0(%esp),%eax\n\t"
        "push   $0x0\n\t"
        "movl   $0x43250000,0x8(%esp)\n\t"
        "movl   $0x43b90000,0xc(%esp)\n\t"
        "movl   $0x43590000,0x10(%esp)\n\t"
        "push   $0x4c92d8\n\t"
        "push   %eax\n\t"
        "call *vc_4459d0\n\t"
        "movl $0x41736b,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        ".L41736e:\n\tadd    $0x10,%esp\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041a910 */
__attribute__((naked)) void re_StageObj_SpawnBatch(void)
{
    __asm__ volatile(
        "push   %ebx\n\t"
        "mov    0x4ea1f8,%eax\n\t"
        "push   %esi\n\t"
        "xor    %bl,%bl\n\t"
        "push   %edi\n\t"
        "mov    $0x4dd160,%esi\n\t"
        "mov    0x4(%eax),%edi\n\t"
        "cmpb   $0xff,(%edi)\n\t"
        "je .L41a97f\n\t"
        ".L41a927:\n\tmovsbl (%edi),%eax\n\t"
        "cmp    $0xfffffffd,%eax\n\t"
        "je .L41a967\n\t"
        "cmp    $0xfffffffe,%eax\n\t"
        "je .L41a96d\n\t"
        "push   %edi\n\t"
        "mov    %bl,0x4(%esi)\n\t"
        "push   %esi\n\t"
        "call *vc_41a9d0\n\t"
        "movl $0x41a93e,-4(%esp)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %esi\n\t"
        "call *vc_41aae0\n\t"
        "movl $0x41a947,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   %esi\n\t"
        "call *vc_41ab40\n\t"
        "movl $0x41a950,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   %esi\n\t"
        "call *vc_41ac60\n\t"
        "movl $0x41a959,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   %esi\n\t"
        "call *vc_41ace0\n\t"
        "movl $0x41a962,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "jmp .L41a96d\n\t"
        ".L41a967:\n\tandl   $0xffffff7f,(%esi)\n\t"
        ".L41a96d:\n\tmov    0x18(%edi),%al\n\t"
        "add    $0x18,%edi\n\t"
        "add    $0x858,%esi\n\t"
        "inc    %bl\n\t"
        "cmp    $0xff,%al\n\t"
        "jne .L41a927\n\t"
        ".L41a97f:\n\txor    %ecx,%ecx\n\t"
        "mov    %bl,0x4ea1fc\n\t"
        "mov    %bl,%cl\n\t"
        "cmp    $0x19,%bl\n\t"
        "mov    %ecx,%eax\n\t"
        "lea    (%ecx,%ecx,4),%edx\n\t"
        "lea    (%eax,%edx,2),%ecx\n\t"
        "lea    (%eax,%ecx,8),%eax\n\t"
        "lea    (%eax,%eax,2),%edx\n\t"
        "lea    0x4dd160(,%edx,8),%eax\n\t"
        "jae .L41a9be\n\t"
        "mov    $0x19,%cl\n\t"
        "sub    %bl,%cl\n\t"
        ".L41a9a7:\n\tmov    (%eax),%edx\n\t"
        "add    $0x858,%eax\n\t"
        "and    $0xffffff7f,%edx\n\t"
        "dec    %cl\n\t"
        "mov    %edx,-0x858(%eax)\n\t"
        "jne .L41a9a7\n\t"
        ".L41a9be:\n\tpop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041aba0 */
__attribute__((naked)) void re_StageObj_ApplyPartOffsets(void)
{
    __asm__ volatile(
        "sub    $0x8,%esp\n\t"
        "xor    %ecx,%ecx\n\t"
        "mov    0x10(%esp),%cl\n\t"
        "push   %ebx\n\t"
        "mov    0x10(%esp),%ebx\n\t"
        "push   %esi\n\t"
        "push   %edi\n\t"
        "lea    (%ecx,%ecx,2),%eax\n\t"
        "mov    0x27c(%ebx),%cx\n\t"
        "push   %ebp\n\t"
        "mov    0x278(%ebx),%bp\n\t"
        "lea    0x8c(%ebx,%eax,4),%esi\n\t"
        "mov    %cx,0x14(%esp)\n\t"
        "lea    0x278(%ebx,%eax,2),%edi\n\t"
        "mov    0x27a(%ebx),%ax\n\t"
        "add    $0x370,%ebx\n\t"
        "mov    %ax,0x12(%esp)\n\t"
        "call *vc_441a90\n\t"
        "movl $0x41abec,-4(%esp)\n\t"
        "push   $0x4db940\n\t"
        "call *vc_441840\n\t"
        "movl $0x41abf6,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   %ebx\n\t"
        "call *vc_4418a0\n\t"
        "movl $0x41abff,-4(%esp)\n\t"
        "mov    0x28(%esp),%bl\n\t"
        "mov    0x24(%esp),%al\n\t"
        "add    $0x4,%esp\n\t"
        "cmp    %al,%bl\n\t"
        "jb .L41ac46\n\t"
        "sub    %al,%bl\n\t"
        "inc    %bl\n\t"
        ".L41ac12:\n\tpush   %esi\n\t"
        "mov    0x8(%esi),%eax\n\t"
        "mov    0x4(%esi),%ecx\n\t"
        "mov    (%esi),%edx\n\t"
        "push   %eax\n\t"
        "add    $0xc,%esi\n\t"
        "push   %ecx\n\t"
        "add    $0x6,%edi\n\t"
        "push   %edx\n\t"
        "call *vc_404ea0\n\t"
        "movl $0x41ac29,-4(%esp)\n\t"
        "mov    0x22(%esp),%cx\n\t"
        "add    $0x10,%esp\n\t"
        "mov    0x14(%esp),%dx\n\t"
        "add    %bp,-0x6(%edi)\n\t"
        "add    %cx,-0x4(%edi)\n\t"
        "add    %dx,-0x2(%edi)\n\t"
        "dec    %bl\n\t"
        "jne .L41ac12\n\t"
        ".L41ac46:\n\tcall *vc_441a70\n\t"
        "movl $0x41ac4b,-4(%esp)\n\t"
        "pop    %ebp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "add    $0x8,%esp\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041ad60 */
__attribute__((naked)) void re_StageObj_RunAll(void)
{
    __asm__ volatile(
        "sub    $0x4,%esp\n\t"
        "movl   $0x0,0x4ea218\n\t"
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "call *vc_441ac0\n\t"
        "movl $0x41ad74,-4(%esp)\n\t"
        "mov    0x4db8b6,%ax\n\t"
        "push   %eax\n\t"
        "call *vc_441d00\n\t"
        "movl $0x41ad80,-4(%esp)\n\t"
        "mov    0x4db8b4,%ax\n\t"
        "add    $0x4,%esp\n\t"
        "push   %eax\n\t"
        "call *vc_441c00\n\t"
        "movl $0x41ad8f,-4(%esp)\n\t"
        "mov    0x4db8b2,%ax\n\t"
        "add    $0x4,%esp\n\t"
        "push   %eax\n\t"
        "call *vc_441af0\n\t"
        "movl $0x41ad9e,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "push   $0x4db8f0\n\t"
        "push   $0x3f800000\n\t"
        "push   $0x0\n\t"
        "mov    $0x4ea200,%esi\n\t"
        "push   $0x0\n\t"
        "mov    $0x6,%bl\n\t"
        "call *vc_404ea0\n\t"
        "movl $0x41adbb,-4(%esp)\n\t"
        "add    $0x10,%esp\n\t"
        "call *vc_441a70\n\t"
        "movl $0x41adc3,-4(%esp)\n\t"
        "jmp .L41adc8\n\t"
        ".L41adc5:\n\tfstps  -0x4(%esi)\n\t"
        ".L41adc8:\n\tadd    $0x4,%esi\n\t"
        "call *vc_4050b0\n\t"
        "movl $0x41add0,-4(%esp)\n\t"
        "dec    %bl\n\t"
        "mov    %eax,0x8(%esp)\n\t"
        "fildl  0x8(%esp)\n\t"
        "fmuls  0x44d54c\n\t"
        "jne .L41adc5\n\t"
        "fstps  -0x4(%esi)\n\t"
        "mov    0x4db8d8,%cx\n\t"
        "mov    0x4ea1f8,%eax\n\t"
        "cmp    %cx,(%eax)\n\t"
        "jne .L41ae02\n\t"
        "call *vc_41a910\n\t"
        "movl $0x41adfb,-4(%esp)\n\t"
        "addl   $0x8,0x4ea1f8\n\t"
        ".L41ae02:\n\txor    %bl,%bl\n\t"
        "mov    $0x4dd160,%esi\n\t"
        "cmp    %bl,0x4ea1fc\n\t"
        "je .L41ae2e\n\t"
        ".L41ae11:\n\tmov    (%esi),%eax\n\t"
        "test   $0x80,%al\n\t"
        "je .L41ae1e\n\t"
        "push   %esi\n\t"
        "call   *0x38(%esi)\n\t"
        "movl $0x41ae1b,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L41ae1e:\n\tinc    %bl\n\t"
        "add    $0x858,%esi\n\t"
        "cmp    %bl,0x4ea1fc\n\t"
        "ja .L41ae11\n\t"
        ".L41ae2e:\n\tpop    %esi\n\t"
        "pop    %ebx\n\t"
        "add    $0x4,%esp\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041ae40 */
__attribute__((naked)) void re_StageObj_DrawPartsAll(void)
{
    __asm__ volatile(
        "mov    0x4(%esp),%ecx\n\t"
        "sub    $0x4,%esp\n\t"
        "push   %ebx\n\t"
        "push   %esi\n\t"
        "push   %edi\n\t"
        "xor    %bl,%bl\n\t"
        "push   %ebp\n\t"
        "lea    0x370(%ecx),%esi\n\t"
        "lea    0x3c(%ecx),%edi\n\t"
        "mov    0x6(%ecx),%al\n\t"
        "mov    0x18(%ecx),%ebp\n\t"
        "mov    (%ecx),%edx\n\t"
        "test   $0x40,%dl\n\t"
        "mov    %al,0x13(%esp)\n\t"
        "jne .L41aeab\n\t"
        "test   %al,%al\n\t"
        "je .L41aeab\n\t"
        ".L41ae6b:\n\tmov    $0x1,%eax\n\t"
        "mov    %bl,%cl\n\t"
        "shl    %cl,%eax\n\t"
        "test   %eax,%ebp\n\t"
        "je .L41ae9b\n\t"
        "call *vc_441a90\n\t"
        "movl $0x41ae7d,-4(%esp)\n\t"
        "push   %esi\n\t"
        "call *vc_441840\n\t"
        "movl $0x41ae83,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    (%edi),%eax\n\t"
        "cmp    $0x1,%eax\n\t"
        "je .L41ae96\n\t"
        "push   %eax\n\t"
        "call *vc_4421c0\n\t"
        "movl $0x41ae93,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L41ae96:\n\tcall *vc_441a70\n\t"
        "movl $0x41ae9b,-4(%esp)\n\t"
        ".L41ae9b:\n\tadd    $0x30,%esi\n\t"
        "add    $0x4,%edi\n\t"
        "inc    %bl\n\t"
        "mov    0x13(%esp),%al\n\t"
        "cmp    %bl,%al\n\t"
        "ja .L41ae6b\n\t"
        ".L41aeab:\n\tpop    %ebp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "pop    %ebx\n\t"
        "add    $0x4,%esp\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041aec0 */
__attribute__((naked)) void re_StageObj_Draw(void)
{
    __asm__ volatile(
        "push   %esi\n\t"
        "mov    0x8(%esp),%esi\n\t"
        "push   %esi\n\t"
        "call *vc_41b030\n\t"
        "movl $0x41aecb,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "call *vc_441a90\n\t"
        "movl $0x41aed3,-4(%esp)\n\t"
        "mov    0x94(%esi),%eax\n\t"
        "mov    0x90(%esi),%ecx\n\t"
        "push   %eax\n\t"
        "mov    0x8c(%esi),%edx\n\t"
        "push   %ecx\n\t"
        "push   %edx\n\t"
        "call *vc_441e70\n\t"
        "movl $0x41aeed,-4(%esp)\n\t"
        "mov    0x27c(%esi),%cx\n\t"
        "add    $0xc,%esp\n\t"
        "push   %ecx\n\t"
        "call *vc_441d00\n\t"
        "movl $0x41aefd,-4(%esp)\n\t"
        "mov    0x27a(%esi),%cx\n\t"
        "add    $0x4,%esp\n\t"
        "push   %ecx\n\t"
        "call *vc_441c00\n\t"
        "movl $0x41af0d,-4(%esp)\n\t"
        "mov    0x278(%esi),%cx\n\t"
        "add    $0x4,%esp\n\t"
        "push   %ecx\n\t"
        "call *vc_441af0\n\t"
        "movl $0x41af1d,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "lea    0x370(%esi),%ecx\n\t"
        "push   %ecx\n\t"
        "call *vc_4417c0\n\t"
        "movl $0x41af2c,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    (%esi),%ecx\n\t"
        "test   $0x40,%cl\n\t"
        "jne .L41af5a\n\t"
        "mov    0x18(%esi),%eax\n\t"
        "test   $0x1,%al\n\t"
        "je .L41af49\n\t"
        "mov    0x3c(%esi),%eax\n\t"
        "push   %eax\n\t"
        "call *vc_4421c0\n\t"
        "movl $0x41af46,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        ".L41af49:\n\tmov    0x6(%esi),%al\n\t"
        "dec    %al\n\t"
        "push   %eax\n\t"
        "push   $0x1\n\t"
        "push   %esi\n\t"
        "call *vc_41bab0\n\t"
        "movl $0x41af57,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        ".L41af5a:\n\tcall *vc_441a70\n\t"
        "movl $0x41af5f,-4(%esp)\n\t"
        "pop    %esi\n\t"
        "ret\n\t"
        "int3\n\t"
    );
}

/* verbatim port of the original at 0x0041f550 */
__attribute__((naked)) void re_Obj_Init41f550(void)
{
    __asm__ volatile(
        "sub    $0xc,%esp\n\t"
        "lea    0x0(%esp),%eax\n\t"
        "push   %esi\n\t"
        "mov    0x14(%esp),%esi\n\t"
        "push   $0x3f7c07f5\n\t"
        "movl   $0x42700000,0x8(%esp)\n\t"
        "push   %eax\n\t"
        "lea    0x730(%esi),%ecx\n\t"
        "movl   $0x42a00000,0x14(%esp)\n\t"
        "push   %ecx\n\t"
        "call *vc_410820\n\t"
        "movl $0x41f57e,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "movl   $0x41f490,0x38(%esi)\n\t"
        "push   %esi\n\t"
        "call *vc_41f490\n\t"
        "movl $0x41f58e,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "pop    %esi\n\t"
        "add    $0xc,%esp\n\t"
        "ret\n\t"
    );
}

/* verbatim port of the original at 0x0041f5a0 */
__attribute__((naked)) void re_Obj_State41f5a0(void)
{
    __asm__ volatile(
        "sub    $0xc,%esp\n\t"
        "push   %esi\n\t"
        "push   %edi\n\t"
        "mov    0x18(%esp),%esi\n\t"
        "push   %esi\n\t"
        "call *vc_41b770\n\t"
        "movl $0x41f5af,-4(%esp)\n\t"
        "lea    0x730(%esi),%edi\n\t"
        "add    $0x4,%esp\n\t"
        "test   %al,%al\n\t"
        "je .L41f5f5\n\t"
        "flds   0x4ea200\n\t"
        "fsubs  0x44d5f0\n\t"
        "flds   0x4ea204\n\t"
        "fsubs  0x44d5f0\n\t"
        "fxch   %st(1)\n\t"
        "fstps  0x8(%esp)\n\t"
        "fstps  0x10(%esp)\n\t"
        "lea    0x8(%esp),%eax\n\t"
        "lea    0x18(%edi),%ecx\n\t"
        "push   %eax\n\t"
        "push   %ecx\n\t"
        "push   %edi\n\t"
        "call *vc_410870\n\t"
        "movl $0x41f5ed,-4(%esp)\n\t"
        "add    $0xc,%esp\n\t"
        "call *vc_41bfa0\n\t"
        "movl $0x41f5f5,-4(%esp)\n\t"
        ".L41f5f5:\n\tpush   %edi\n\t"
        "call *vc_4108b0\n\t"
        "movl $0x41f5fb,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "mov    0x20(%edi),%eax\n\t"
        "push   $0x4622f983\n\t"
        "push   %eax\n\t"
        "call *vc_40e9a0\n\t"
        "movl $0x41f60c,-4(%esp)\n\t"
        "mov    %ax,0x27c(%esi)\n\t"
        "add    $0x8,%esp\n\t"
        "mov    0x18(%edi),%eax\n\t"
        "nop\n\t"
        "push   $0x4622f983\n\t"
        "push   %eax\n\t"
        "call *vc_40e9a0\n\t"
        "movl $0x41f625,-4(%esp)\n\t"
        "mov    %ax,0x278(%esi)\n\t"
        "add    $0x8,%esp\n\t"
        "push   %esi\n\t"
        "call *vc_41aec0\n\t"
        "movl $0x41f635,-4(%esp)\n\t"
        "add    $0x4,%esp\n\t"
        "pop    %edi\n\t"
        "pop    %esi\n\t"
        "add    $0xc,%esp\n\t"
        "ret\n\t"
    );
}
