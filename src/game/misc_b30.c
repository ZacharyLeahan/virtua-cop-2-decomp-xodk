/* Lane MISC batch misc-b30 (coverage-driven): the scene-event list + "decal" list, 0x42a160-0x42a940, and a few Net / counter leaves,
 * 0x42c4a0-0x42d340.
 *
 *  - Scene events: a table of 0x1c-byte records (selected per stage/sub-stage via the tables 0x47fb10 / 0x47fb20 into 0x4d5098) that are
 *    hit-tested against the players' gun cursors each tick. Type 0 records use a sphere test (0x431e90), other types an oriented box
 *    test (0x429f40). The nearest hit (by L1 distance to the camera) is remembered in 0x4d509c / 0x4d48c8.
 *  - Decals: a 32-slot pool of 0x3c-byte nodes (+0 type, +2 expiry stage-timer or -1 = free, +4 next, +8 prev, +0xc 3x4 matrix) kept as
 *    a doubly linked list (head 0x4d5094, tail 0x4d5090, count 0x4d4904); Decal_Spawn places one where a scene event was shot.
 *  - Net_*: DirectPlay glue (DPCTRL.DLL loader / unload / per-tick input exchange). Never connects in a test run; the timeGetTime and other
 *    API calls go through the EXE's own IAT slots (the harness virtualises the clock through the EXE's IAT only).
 * Float code keeps the original x87 order: float stores are casts, intermediate sums stay long double. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(float *)((uint8_t *)(p) + (o)))

#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_LoadLibraryA   IAT(HMODULE, (LPCSTR), 0x8072c4)
#define X_GetProcAddress IAT(FARPROC, (HMODULE, LPCSTR), 0x8072c0)
#define X_GetLastError   IAT(DWORD, (void), 0x807318)
#define X_FreeLibrary    IAT(BOOL, (HMODULE), 0x8072d0)
#define X_SetFocus       IAT(HWND, (HWND), 0x807444)
#define X_timeGetTime    IAT(DWORD, (void), 0x8074ac)

#define PUSH()            CALL(int, __cdecl, 0x441a90, (void))()
#define POP()             CALL(int, __cdecl, 0x441a70, (void))()
#define PUSHUNIT()        CALL(int, __cdecl, 0x441ac0, (void))()
#define SCALE(x, y, z)    CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define TRANS(x, y, z)    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define ROTX(a)           CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define ROTY(a)           CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define GETMAT(m)         CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define MULMAT(m)         CALL(void, __cdecl, 0x4418a0, (void *))(m)
#define LOADCAM(m)        CALL(void, __cdecl, 0x441840, (void *))(m)
#define DRAWOBJ(o)        CALL(void, __cdecl, 0x4421c0, (const void *))(o)

/* calls into this file's own functions / other hooked originals (they run our replacement when hooked) */
#define SceneEvent_SelectList() CALL(void, __cdecl, 0x42a180, (void))()
#define SceneEvent_HitBox(e)    CALL(uint8_t, __cdecl, 0x42a1d0, (void *))(e)
#define SceneEvent_HitSphere(e) CALL(uint8_t, __cdecl, 0x42a230, (void *))(e)
#define Mat2x3_Solve(m, a, b)   CALL(void, __cdecl, 0x42a560, (float *, float *, float *))(m, a, b)
#define Decal_Alloc()           CALL(uint8_t *, __cdecl, 0x42a640, (void))()
#define Decal_Reset()           CALL(void, __cdecl, 0x42a6f0, (void))()
#define Decal_Spawn(e, x, y)    CALL(void, __cdecl, 0x42a720, (void *, int16_t, int16_t))(e, x, y)
#define Decal_Free(n)           CALL(void, __cdecl, 0x42a8a0, (void *))(n)
#define Decal_Expire(n)         CALL(void, __cdecl, 0x42a900, (void *))(n)
#define Shot_HitSphereWide(a, b) CALL(uint8_t, __cdecl, 0x431e90, (void *, void *))(a, b)

#define EV_CUR    MEM(uint32_t *, 0x4d5098)   /* current scene-event table entry {list ptr, stage timer} */
#define EV_BEST   MEM(uint8_t *, 0x4d509c)    /* nearest shot event record */
#define EV_BESTD  MEM(float, 0x4d48c8)        /* its distance */
#define EV_PLAYER MEM(uint8_t *, 0x4d4900)    /* player slot that hit it */
#define EV_MAT    ((void *)0x4d48d0)          /* matrix saved for the nearest box-hit record */
#define CAM_X     MEM(float, 0x4db8b8)
#define CAM_Y     MEM(float, 0x4db8bc)
#define CAM_Z     MEM(float, 0x4db8c0)
#define G_STAGE_TIMER MEM(uint16_t, 0x4db8d8)
#define PLAYER(i) ((uint8_t *)0x4cf1c0 + (i) * 0x44)

#define DEC_COUNT MEM(uint16_t, 0x4d4904)
#define DEC_HEAD  MEM(uint8_t *, 0x4d5094)    /* oldest */
#define DEC_TAIL  MEM(uint8_t *, 0x4d5090)    /* newest */
#define DEC_POOL  ((uint8_t *)0x4d4910)       /* 32 nodes of 0x3c bytes, ends at 0x4d5090 */

/* 0x42a160 SceneEvent_Reset: forget the nearest hit, reselect the event list and clear the decals. */
void __cdecl re_SceneEvent_Reset(void)
{
    SYS_COV();
    MEM(uint32_t, 0x4d509c) = 0;
    MEM(uint32_t, 0x4d48c8) = 0x4f000000;
    SceneEvent_SelectList();
    Decal_Reset();
}

/* 0x42a180 SceneEvent_SelectList: 0x4d5098 = table[stage ctx +0x18 (short)][ctx +0xb (char)]. */
void __cdecl re_SceneEvent_SelectList(void)
{
    uint8_t *ctx = g_stageCtx;
    uint32_t *tbl = MEM(uint32_t *, 0x47fb10 + (int16_t)U16(ctx, 0x18) * 4);
    SYS_COV();
    EV_CUR = (uint32_t *)tbl[(int8_t)U8(ctx, 0xb)];
}

/* 0x42a1a0 SceneEvent_SelectListAlt: same, from the alternative table 0x47fb20, only when the stage has one. */
void __cdecl re_SceneEvent_SelectListAlt(void)
{
    uint8_t *ctx = g_stageCtx;
    uint32_t *tbl = MEM(uint32_t *, 0x47fb20 + (int16_t)U16(ctx, 0x18) * 4);
    SYS_COV();
    if (tbl != 0)
        EV_CUR = (uint32_t *)tbl[(int8_t)U8(ctx, 0xb)];
}

/* 0x42a1d0 SceneEvent_HitBox(ev): box test (0x429f40) of each active player (state 2) gun cursor against the event; remembers the player. */
uint8_t __cdecl re_SceneEvent_HitBox(uint8_t *ev)
{
    int i;
    SYS_COV();
    for (i = 0; i < 2; i++) {
        uint8_t *pl = PLAYER(i);
        if (U8(pl, 1) == 2) {
            uint8_t r = CALL(uint8_t, __cdecl, 0x429f40, (uint32_t, uint32_t, uint32_t))(U32(pl, 0xc), U32(ev, 0x10), U32(ev, 0x14));
            if (r != 0) {
                EV_PLAYER = (uint8_t *)U32(pl, 0xc);
                return 1;
            }
        }
    }
    return 0;
}

/* 0x42a230 SceneEvent_HitSphere(ev): sphere test (Shot_HitSphereWide) of each active player (state 2, port enabled) against the centre
 * ev+4..+0xc, radius ev+0x10. The original passes a pointer one float below the copy, so [0] is a stale stack slot that is never read. */
uint8_t __cdecl re_SceneEvent_HitSphere(uint8_t *ev)
{
    float part[5];
    int i;
    SYS_COV();
    part[1] = F32(ev, 4);
    part[2] = F32(ev, 8);
    part[3] = F32(ev, 12);
    part[4] = F32(ev, 0x10);
    for (i = 0; i < 2; i++) {
        uint8_t *pl = PLAYER(i);
        if (U8(pl, 1) == 2 && U8((uint8_t *)U32(pl, 0xc), 2) != 0) {
            if (Shot_HitSphereWide((uint8_t *)U32(pl, 0xc), (uint8_t *)part)) {
                EV_PLAYER = (uint8_t *)U32(pl, 0xc);
                return 1;
            }
        }
    }
    return 0;
}

/* 0x42a2b0 SceneEvent_Fire(ev): play the event's sound cue (table 0x4888b0, index ev+1) and, if flag 0x10 is set, spawn a decal at the
 * hit player's gun cursor (port +0x14 / +0x16). */
void __cdecl re_SceneEvent_Fire(uint8_t *ev)
{
    SYS_COV();
    CALL(void, __cdecl, 0x431ee0, (uint32_t))(MEM(uint32_t, 0x4888b0 + (int8_t)U8(ev, 1) * 4));
    if (U8(ev, 0) & 0x10) {
        uint8_t *pl = EV_PLAYER;
        Decal_Spawn(ev, (int16_t)S16(pl, 0x14), (int16_t)S16(pl, 0x16));
    }
}

/* |a|, the way the original does it: a is compared at x87 precision and the float copy is negated when it is not positive. */
static inline __attribute__((always_inline)) float ev_abs(long double v)
{
    float f = (float)v;
    return (v > 0) ? f : -f;
}

/* 0x42a2f0 SceneEvent_Update: advance to the next table entry when the stage timer reaches it, then hit-test every record of the list
 * and keep the one nearest to the camera (L1 distance) in EV_BEST / EV_BESTD. */
void __cdecl re_SceneEvent_Update(void)
{
    uint32_t *cur;
    uint8_t *p;

    SYS_COV();
    EV_PLAYER = 0;
    EV_BEST = 0;
    MEM(uint32_t, 0x4d48c8) = 0x4f000000;
    cur = EV_CUR;
    if (cur[0] == 0)
        return;
    if (cur[1] == G_STAGE_TIMER) {
        cur += 2;
        EV_CUR = cur;
        if (cur[0] == 0)
            return;
    }
    p = (uint8_t *)EV_CUR[0];
    if (*p == 0xff)
        return;
    do {
        uint8_t *e = p;
        PUSH();
        if (*p == 0) {
            p += 0x1c;
            if (SceneEvent_HitSphere(e)) {
                float dx = ev_abs((long double)CAM_X - F32(e, 4));
                float dy = ev_abs((long double)CAM_Y - F32(e, 8));
                float dz = ev_abs((long double)CAM_Z - F32(e, 0xc));
                long double s = (long double)dx + dy + dz;
                float sf = (float)s;
                if (s < (long double)EV_BESTD) {
                    EV_BEST = e;
                    EV_BESTD = sf;
                }
            }
        } else {
            p += 0x1c;
            TRANS(U32(e, 4), U32(e, 8), U32(e, 0xc));
            ROTY((int16_t)U16(e, 0x1a));
            ROTX((int16_t)U16(e, 0x18));
            if (SceneEvent_HitBox(e)) {
                float dx = ev_abs((long double)CAM_X - F32(e, 4));
                float dy = ev_abs((long double)CAM_Y - F32(e, 8));
                float dz = ev_abs((long double)CAM_Z - F32(e, 0xc));
                long double s = (long double)dx + dy + dz;
                float sf = (float)s;
                if (s < (long double)EV_BESTD) {
                    EV_BESTD = sf;
                    EV_BEST = e;
                    GETMAT(EV_MAT);
                }
            }
        }
        POP();
    } while (*p != 0xff);
}

/* 0x42a560 Mat2x3_Solve(m, out1, out2): Gauss-Jordan elimination of the 2x3 system m (row-major, row stride 3) in place;
 * the solution is the last column: *out1 = m[2], *out2 = m[5]. The pivot / factor is kept in a float temporary like the original. */
void __cdecl re_Mat2x3_Solve(float *m, float *out1, float *out2)
{
    int8_t i, j, k;
    SYS_COV();
    for (i = 0; i < 2; i++) {
        float pivot = m[i * 4];
        if (i < 3) {
            for (k = i; k < 3; k++)
                m[i * 3 + k] = m[i * 3 + k] / pivot;
        }
        for (j = 0; j < 2; j++) {
            if (i != j) {
                float f = m[j * 3 + i];
                if (i < 3) {
                    for (k = i; k < 3; k++)
                        m[j * 3 + k] = m[j * 3 + k] - m[i * 3 + k] * f;
                }
            }
        }
    }
    *(uint32_t *)out1 = *(uint32_t *)&m[2];
    *(uint32_t *)out2 = *(uint32_t *)&m[5];
}

/* 0x42a640 Decal_Alloc: take a node for a new decal. A full pool recycles the oldest node (moved to the tail); otherwise the first free
 * slot (+2 == -1) is linked at the tail. NULL when no slot is free. */
uint8_t *__cdecl re_Decal_Alloc(void)
{
    uint8_t *n;
    int i;
    SYS_COV();
    if (DEC_COUNT == 0x20) {
        n = DEC_HEAD;
        uint32_t *pnext = (uint32_t *)(n + 4);
        uint32_t next = *pnext;
        DEC_HEAD = (uint8_t *)next;
        U32((uint8_t *)next, 8) = 0;
        U32(DEC_TAIL, 4) = (uint32_t)n;
        U32(n, 8) = (uint32_t)DEC_TAIL;
        *pnext = 0;
        DEC_TAIL = n;
        return n;
    }
    n = DEC_POOL;
    for (i = 0; i < 0x20; i++) {
        if (S16(n, 2) == -1)
            break;
        n += 0x3c;
    }
    if (i == 0x20)
        return 0;
    if (DEC_COUNT == 0) {
        DEC_HEAD = n;
        U32(n, 8) = 0;
    } else {
        U32(DEC_TAIL, 4) = (uint32_t)n;
        U32(n, 8) = (uint32_t)DEC_TAIL;
    }
    U32(n, 4) = 0;
    DEC_COUNT++;
    DEC_TAIL = n;
    return n;
}

/* 0x42a6f0 Decal_Reset: mark all 32 nodes free (+0 = 0xff, +2 = 0xffff) and empty the list. */
void __cdecl re_Decal_Reset(void)
{
    uint8_t *n = DEC_POOL;
    SYS_COV();
    do {
        U8(n, 0) = 0xff;
        n += 0x3c;
        U16(n, -0x3a) = 0xffff;
    } while (n < (uint8_t *)0x4d5090);
    DEC_COUNT = 0;
    DEC_HEAD = 0;
    DEC_TAIL = 0;
}

/* 0x42a720 Decal_Spawn(ev, ax, ay): allocate a decal copying ev's type (+0) and expiry (+2), and store in it a matrix that places it at the
 * screen point (ax, ay): the camera matrix (scaled by 1/256 and multiplied into the current one) gives a 3x4 basis m; the 2x3 system
 *   [m0*f - m2*ax, m3*f - m5*ax, ax*m11 - m9*f]
 *   [m1*f - m2*ay, m4*f - m5*ay, ay*m11 - m10*f]
 * (f = focal length) is solved for the point (x, y) which becomes the translation of the node's matrix (z = 0). */
void __cdecl re_Decal_Spawn(uint8_t *ev, int16_t ax, int16_t ay)
{
    uint8_t *n;
    float m[12];
    float sol[6];
    float rx, ry;

    SYS_COV();
    n = Decal_Alloc();
    if (n == 0)
        return;
    U8(n, 0) = U8(ev, 0);
    U16(n, 2) = U16(ev, 2);
    PUSHUNIT();
    SCALE(0x3bcccccd, 0x3bcccccd, 0x3bcccccd);
    MULMAT(EV_MAT);
    GETMAT(m);
    POP();
    {
        float x = (float)(int)ax;
        float y = (float)(int)ay;
        sol[0] = m[0] * g_focal - m[2] * x;
        sol[1] = m[3] * g_focal - m[5] * x;
        sol[2] = x * m[11] - m[9] * g_focal;
        sol[3] = m[1] * g_focal - m[2] * y;
        sol[4] = m[4] * g_focal - m[5] * y;
        sol[5] = y * m[11] - m[10] * g_focal;
    }
    Mat2x3_Solve(sol, &rx, &ry);
    PUSH();
    LOADCAM((void *)0x4db940);
    MULMAT(EV_MAT);
    TRANS(*(uint32_t *)&rx, *(uint32_t *)&ry, 0);
    GETMAT(n + 0xc);
    POP();
}

/* 0x42a8a0 Decal_Free(n): mark the node free (+2 = -1), count--, unlink it from the list (+4 next, +8 prev). */
void __cdecl re_Decal_Free(uint8_t *n)
{
    uint32_t *pnext = (uint32_t *)(n + 4);
    SYS_COV();
    U16(n, 2) = 0xffff;
    DEC_COUNT--;
    if (U32(n, 8) == 0) {
        DEC_HEAD = (uint8_t *)*pnext;
        if (DEC_HEAD != 0)
            U32(DEC_HEAD, 8) = 0;
    } else {
        U32((uint8_t *)U32(n, 8), 4) = *pnext;
    }
    if (*pnext == 0) {
        DEC_TAIL = (uint8_t *)U32(n, 8);
        if (DEC_TAIL != 0)
            U32(DEC_TAIL, 4) = 0;
    } else {
        U32((uint8_t *)*pnext, 8) = U32(n, 8);
    }
}

/* 0x42a900 Decal_Expire(n): free the decal when its expiry (+2, a stage-timer value) is 0 or already passed. */
void __cdecl re_Decal_Expire(uint8_t *n)
{
    int16_t t = S16(n, 2);
    SYS_COV();
    if (t == 0) {
        Decal_Free(n);
    } else if ((int)G_STAGE_TIMER > (int)t) {
        Decal_Free(n);
    }
}

/* 0x42a940 Decal_DrawAll: walk the list (at most 32 nodes); visible nodes (0x42a890 test against the node matrix) are drawn with
 * object 0x606da0 for type 0x12, else 0x606dc0; invisible ones are expired. */
void __cdecl re_Decal_DrawAll(void)
{
    uint8_t *n;
    int i;
    SYS_COV();
    if (DEC_COUNT == 0)
        return;
    n = DEC_HEAD;
    i = 0;
    do {
        PUSH();
        MULMAT(n + 0xc);
        if (CALL(uint8_t, __cdecl, 0x42a890, (void))()) {
            if (U8(n, 0) == 0x12)
                DRAWOBJ((const void *)0x606da0);
            else
                DRAWOBJ((const void *)0x606dc0);
        } else {
            Decal_Expire(n);
        }
        POP();
        n = (uint8_t *)U32(n, 4);
    } while (n != 0 && ++i < 0x20);
}

/* 0x42c4a0 Hud_DecCounter: 0x4d4594 = max(0, 0x4d4594 - 1). */
void __cdecl re_Hud_DecCounter(void)
{
    SYS_COV();
    MEM(int32_t, 0x4d4594)--;
    if (MEM(int32_t, 0x4d4594) < 0)
        MEM(int32_t, 0x4d4594) = 0;
}

/* 0x42c4c0 Hud_SetCounter3: 0x4d4598 = 3. */
void __cdecl re_Hud_SetCounter3(void)
{
    SYS_COV();
    MEM(int32_t, 0x4d4598) = 3;
}

/* 0x42c600 Net_LoadDpCtrl: load DPCTRL.DLL once and fetch its 13 entry points into 0x4d44xx. Returns 0, or GetLastError when the load fails. */
DWORD __cdecl re_Net_LoadDpCtrl(void)
{
    HMODULE h;
    SYS_COV();
    if (MEM(HMODULE, 0x489d9c) != 0)
        return 0;
    h = X_LoadLibraryA((LPCSTR)0x489eb4);
    MEM(HMODULE, 0x489d9c) = h;
    if (h == 0)
        return X_GetLastError();
#define GP(str, dst) do { MEM(FARPROC, dst) = X_GetProcAddress(h, (LPCSTR)(str)); h = MEM(HMODULE, 0x489d9c); } while (0)
    MEM(FARPROC, 0x4d4460) = X_GetProcAddress(h, (LPCSTR)0x489ea0); h = MEM(HMODULE, 0x489d9c);
    GP(0x489e8c, 0x4d44b4);
    GP(0x489e7c, 0x4d446c);
    GP(0x489e68, 0x4d4450);
    GP(0x489e58, 0x4d44c8);
    GP(0x489e48, 0x4d44d0);
    GP(0x489e34, 0x4d44b0);
    GP(0x489e18, 0x4d4464);
    GP(0x489e0c, 0x4d44c0);
    GP(0x489dec, 0x4d450c);
    GP(0x489ddc, 0x4d445c);
    GP(0x489dcc, 0x4d4454);
    GP(0x489dc0, 0x4d44c4);
#undef GP
    return 0;
}

/* 0x42c730 Net_Unload: leave the net session (DestroyDirectPlay(hwnd) if connected), free DPCTRL.DLL, and when a net game had taken over
 * the player / settings state (0x489d98 == 1) restore the saved copies; then focus the game window. */
void __cdecl re_Net_Unload(void)
{
    SYS_COV();
    if (MEM(int32_t, 0x489d8c) == 1) {
        ((void (WINAPI *)(uint32_t))MEM(void *, 0x4d44b4))(MEM(uint32_t, 0x52b87c));
        MEM(int32_t, 0x489d8c) = 0;
    }
    if (MEM(HMODULE, 0x489d9c) != 0) {
        X_FreeLibrary(MEM(HMODULE, 0x489d9c));
        MEM(HMODULE, 0x489d9c) = 0;
    }
    if (MEM(int32_t, 0x489d98) == 1) {
        MEM(uint32_t, 0x786ab4) = MEM(uint32_t, 0x4d44b8);
        MEM(int32_t, 0x489d98) = 0;
        U8(MEM(uint8_t *, 0x7869f0), 0) = MEM(uint8_t, 0x4d4508);
        U8(MEM(uint8_t *, 0x7869f0), 1) = MEM(uint8_t, 0x4d4475);
        U8(MEM(uint8_t *, 0x7869f0), 2) = MEM(uint8_t, 0x4d444c);
        U8(MEM(uint8_t *, 0x786aa0), 7) = MEM(uint8_t, 0x4d4474);
        U8(MEM(uint8_t *, 0x786aa0), 8) = MEM(uint8_t, 0x4d44cc);
        U8(MEM(uint8_t *, 0x786aa0), 3) = MEM(uint8_t, 0x4d44bc);
        U8(MEM(uint8_t *, 0x786aa8), 2) = MEM(uint8_t, 0x4d44a8);
        U8(MEM(uint8_t *, 0x786aac), 2) = MEM(uint8_t, 0x4d44a9);
        U8(MEM(uint8_t *, 0x786aa8), 1) = MEM(uint8_t, 0x4d4458);
        U8(MEM(uint8_t *, 0x786aac), 1) = MEM(uint8_t, 0x4d4459);
        MEM(uint32_t, 0x4cf168) = MEM(uint32_t, 0x4d44ac);
        MEM(uint32_t, 0x455758) = MEM(uint32_t, 0x4d4470);
        MEM(uint32_t, 0x455760) = MEM(uint32_t, 0x4d4448);
        MEM(uint8_t, 0x52b483) = MEM(uint8_t, 0x4d4468);
    }
    X_SetFocus(MEM(HWND, 0x52b87c));
}

/* 0x42cc90 Net_SyncInput(p1, p2): timestamp (0x4d4480 / 0x4d4484 around the call), and when connected (0x489d8c == 1) exchange the two
 * port records with the remote player through DPCTRL's SWDataSyncSend / SWDataSyncReceive (+0x14 = rng seed, +2 = pad bits; +4 / +6 become
 * the pressed / released edges against the previous tick's bits at 0x489db8 / 0x489dbc). */
void __cdecl re_Net_SyncInput(uint8_t *p1, uint8_t *p2)
{
    SYS_COV();
    MEM(DWORD, 0x4d4480) = X_timeGetTime();
    if (MEM(int32_t, 0x489d8c) == 1) {
        int r;
        U32(p1, 0x14) = MEM(uint32_t, 0x786ab4);
        U32(p2, 0x14) = MEM(uint32_t, 0x786ab4);
        r = ((int (WINAPI *)(void *, void *))MEM(void *, 0x4d44d0))(p1, p2);
        if (r != 1) {
            MEM(int32_t, 0x489d8c) = 0;
            CALL(void, __cdecl, 0x42d2c0, (void))();
        } else {
            for (;;) {
                r = ((int (WINAPI *)(void *, void *))MEM(void *, 0x4d44b0))(p1, p2);
                if (r == 1)
                    break;
                if (r == 0x19) {
                    CALL(void, __cdecl, 0x40e7b0, (int))(1);
                    CALL(void, __cdecl, 0x42cdf0, (void))();
                    continue;
                }
                if (r == 5 || r == 0x21) {
                    Net_Unload();
                    CALL(void, __cdecl, 0x42d240, (void))();
                    break;
                }
                if (r == 0) {
                    Net_Unload();
                    if (MEM(int32_t, 0x489d90) == -2)
                        CALL(void, __cdecl, 0x42d2c0, (void))();
                    break;
                }
            }
        }
        U16(p1, 4) = (uint16_t)(~MEM(uint16_t, 0x489db8) | U16(p1, 2));
        U16(p1, 6) = (uint16_t)(~U16(p1, 2) | MEM(uint16_t, 0x489db8));
        U16(p2, 4) = (uint16_t)(~MEM(uint16_t, 0x489dbc) | U16(p2, 2));
        U16(p2, 6) = (uint16_t)(~U16(p2, 2) | MEM(uint16_t, 0x489dbc));
        MEM(uint16_t, 0x489db8) = U16(p1, 2);
        MEM(uint16_t, 0x489dbc) = U16(p2, 2);
        if (U32(p2, 0x14) != U32(p1, 0x14))
            MEM(uint32_t, 0x786ab4) = U32(p1, 0x14) + U32(p2, 0x14);
    }
    MEM(DWORD, 0x4d4484) = X_timeGetTime();
}

/* 0x42d340 Net_CheckLobby: copy 0x489da4 to 0x489d94, load DPCTRL.DLL and call its CheckLobby (0x4d44c4); unload again. 0 when the DLL
 * is missing. */
uint32_t __cdecl re_Net_CheckLobby(void)
{
    uint32_t r;
    SYS_COV();
    MEM(uint32_t, 0x489d94) = MEM(uint32_t, 0x489da4);
    if (Net_LoadDpCtrl() != 0)
        return 0;
    r = ((uint32_t (__cdecl *)(void))MEM(void *, 0x4d44c4))();
    Net_Unload();
    return r;
}
