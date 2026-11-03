/* Lane MISC batch misc-b10 (coverage-driven): the "Prj" projectile/debris objects at 0x4191d0-0x41a150.
 * Two kinds of event task share the object layout (Event_Alloc(0xac), owner player struct at +0x7c):
 *   - the fly-to-screen object (init 0x4191d0, task 0x419330): arcs from the gun to one of three screen points;
 *   - the thrown, shootable object (init 0x4194e0, task 0x419700): flies toward a screen point from a random slot
 *     of an 8-entry table (0x419c10 picks a free one), is hit-tested against the player ports by 0x419b20 and
 *     killed by 0x419a90 when shot.
 * Object fields: +0 live, +4 model, +8 kind, +9, +0xa phase, +0xc/+0x10/+0x14 pos, +0x18..+0x20 velocity,
 * +0x30/+0x32/+0x34 rot angles (+0x36/+0x38/+0x3a their steps), +0x3c/+0x40/+0x44 scale, +0x48 matrix (3x4),
 * +0x78 hit-box table, +0x7c owner, +0x80/+0x82 total/remaining ticks, +0x84/+0x88/+0x8c target, +0x90/+0x94/+0x98 start,
 * +0xa4/+0xa8 lateral speeds. See docs/harness.md section 2. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
/* inexact float constants as real floats (a literal would be folded as long double) */
static const float kGrav = 0.0108888885f, k021 = 0.21f, k015 = 0.15f, k002 = 0.02f, k0643 = 0.64285713f, k01 = 0.1f;
static const float k000125 = 0.00125f, kC1 = 0.0056818184f, kC2 = 0.0028409092f, kC3 = 0.008333334f;
static const float k0132 = 0.132f, kN0948 = -0.948f;
#define PT(p, o)  (*(uint8_t **)((uint8_t *)(p) + (o)))


#define G_USED(i)  MEM(uint8_t, 0x4cebd4 + (i))   /* 7 "slot used" flags for the spawn table at 0x472e08 */
#define G_HUDCNT   MEM(int8_t, 0x4eb145)          /* live thrown-object counter */
#define G_FREEZE   MEM(int8_t, 0x4dcdae)          /* pause flag */

/* calls to the other members of the group go through their (hooked) original addresses */
#define PRJ_STEP_FLY(o)      CALL(void, __cdecl, 0x419400, (uint8_t *))(o)
#define PRJ_STEP_THROWN(o)   CALL(void, __cdecl, 0x419800, (uint8_t *))(o)
#define PRJ_MATRIX_THROWN(o) CALL(void, __cdecl, 0x419930, (uint8_t *))(o)
#define PRJ_DRAW(o)          CALL(void, __cdecl, 0x419a40, (uint8_t *))(o)
#define PRJ_KILL(o)          CALL(void, __cdecl, 0x419a90, (uint8_t *))(o)
#define PRJ_PICK_SLOT()      CALL(uint8_t, __cdecl, 0x419c10, (void))()
#define PRJ_SCREEN2WORLD     CALL(void, __cdecl, 0x419c80, (float, float, float *, float *, float *))
#define PRJ_MATRIX(o)        CALL(void, __cdecl, 0x419dc0, (uint8_t *))(o)
#define PRJ_DRAW2(o)         CALL(void, __cdecl, 0x419e40, (uint8_t *))(o)
#define PRJ_ALLOC(own)       CALL(uint8_t *, __cdecl, 0x419e70, (uint8_t *))(own)
#define PRJ_INIT_FLY(o)      CALL(void, __cdecl, 0x4191d0, (uint8_t *))(o)
#define PRJ_INIT_THROWN(o)   CALL(void, __cdecl, 0x4194e0, (uint8_t *))(o)

/* 0x4191d0 Prj_InitFlyToScreen(o): set up the fly-to-screen object: tick count from the table at 0x472db8 (+0x32),
 * scale 1 (kind 4: scale 3.5/2.5/3.5 and spin 0xaaa/0x71c/0), lateral speed by the owner's depth (+0x9c),
 * target = screen point x in {0x4a,0x116,0xb0} (random), y 210, start = current position. */
void __cdecl re_Prj_InitFlyToScreen(uint8_t *o)
{
    uint16_t xs[4];
    int8_t t;
    int32_t r;
    uint32_t d;
    xs[0] = 0x4a; xs[1] = 0x116; xs[2] = 0xb0;
    U8(o, 9) = 2;
    t = MEM(int8_t, 0x472db8 + *MEM(int8_t *, 0x7869f0));
    U32(o, 0x3c) = 0x3f800000;
    S16(o, 0x80) = (int16_t)(t + 0x32);
    U32(o, 0x40) = 0x3f800000;
    U32(o, 0x44) = 0x3f800000;
    S16(o, 0x82) = (int16_t)(t + 0x32);
    if (U8(o, 8) == 4) {
        U32(o, 0x3c) = 0x40600000;
        U32(o, 0x40) = 0x40200000;
        U32(o, 0x44) = 0x40600000;
        U16(o, 0x36) = 0xaaa;
        U16(o, 0x38) = 0x71c;
        U16(o, 0x3a) = 0;
    } else {
        CALL(void, __cdecl, 0x419170, (uint8_t *))(o);
    }
    d = U32(PT(o, 0x7c), 0x9c);
    if (d < 0xc2200000u) {
        U32(o, 0xa8) = 0x3fd80000;
        if ((int32_t)d < 0x42200001) U32(o, 0xa8) = 0x3fcccccd;
    } else {
        U32(o, 0xa8) = 0x3f100000;
    }
    r = (int32_t)Rng_Next16() % 3;
    PRJ_SCREEN2WORLD((float)xs[r & 0xff], 210.0f, (float *)(o + 0x84), (float *)(o + 0x88), (float *)(o + 0x8c));
    U32(o, 0x90) = U32(o, 0xc);
    U32(o, 0x94) = U32(o, 0x10);
    U32(o, 0x98) = U32(o, 0x14);
    U8(PT(o, 0x7c), 0x4e6) = (uint8_t)(r + 1);
}

/* 0x419330 Prj_TaskFlyToScreen(task): phase 0/1 step the arc until the tick count hits 0, then the object ends
 * (and tells the owner, kind 4 -> 2, kind 8 -> 4 or 8 by the sign of rot +0x34); phase 2 ends at once. Always draws. */
void __cdecl re_Prj_TaskFlyToScreen(uint8_t *task)
{
    uint8_t *o = PT(task, 4);
    uint8_t ph;
    int16_t left;
    int arg;
    if (G_FREEZE == 1) {
        PRJ_MATRIX(o);
        PRJ_DRAW2(o);
        return;
    }
    ph = U8(o, 10);
    if (ph == 0 || ph == 1) {
        if (ph == 0) U8(o, 10) = 1;
        PRJ_STEP_FLY(o);
        left = S16(o, 0x82);
        S16(o, 0x82) = left - 1;
        if ((int16_t)(left - 1) == 0) {
            U8(o, 10) = U8(o, 10) + 1;
            U8(task, 0) = 2;
            U8(o, 0) = 0;
            U8(PT(o, 0x7c), 0x519) = 0;
            if (U8(o, 8) == 4) {
                arg = 2;
                FUN_00416680((int)(uintptr_t)PT(o, 0x7c), (char)arg);
            } else if (U8(o, 8) == 8) {
                arg = (S16(o, 0x34) < 1) ? 4 : 8;
                FUN_00416680((int)(uintptr_t)PT(o, 0x7c), (char)arg);
            }
        }
    } else if (ph == 2) {
        U8(task, 0) = 2;
        U8(o, 0) = 0;
        U8(o, 10) = 0;
        U8(PT(o, 0x7c), 0x519) = 0;
    }
    PRJ_MATRIX(o);
    PRJ_DRAW2(o);
}

/* 0x419400 Prj_StepFlyToScreen(o): lerp start->target by (left/total) into pos (0x419d80), spin, and add the
 * parabola term to y (x87 order of the original; all temporaries stay in registers). */
void __cdecl re_Prj_StepFlyToScreen(uint8_t *o)
{
    int tot, left;
    long double th, c1, e, p2, q;
    float ratio;
    left = S16(o, 0x82);
    tot = S16(o, 0x80);
    ratio = (float)left / (float)tot;
    FUN_00419d80((float *)(o + 0x84), (float *)(o + 0x90), (float *)(o + 0xc), ratio);
    tot = S16(o, 0x80);
    th = (float)tot * 0.5f;
    c1 = kGrav * th;
    e = (float)(tot - (int)S16(o, 0x82)) + 1.0f;
    p2 = (th * c1) * 0.5f;
    q = (e * c1 - ((e * e) * kGrav) * 0.5f) / p2;
    S16(o, 0x32) += S16(o, 0x38);
    S16(o, 0x30) += S16(o, 0x36);
    S16(o, 0x34) += S16(o, 0x3a);
    FL(o, 0x10) = (float)(q * FL(o, 0xa8) + FL(o, 0x10));
}

/* 0x4194e0 Prj_InitThrown(o): offset the start by (0.21, 0.15, -0.02), pick a spawn slot (0x419c10) whose screen
 * point (0x472e08 table, 8 bytes each) is converted to a world target; random lateral speeds (+0xa4/+0xa8) that
 * depend on the owner's +0x98 (depth); tick count and scale by stage (stage ctx +0x18 = 1/2/3). */
void __cdecl re_Prj_InitThrown(uint8_t *o)
{
    uint8_t *own;
    uint8_t slot;
    float ra, sx;
    long double rb;
    uint32_t sbits;
    int8_t t;
    int16_t n;
    int16_t stage;
    uint32_t dp;
    FL(o, 0xc) = FL(o, 0xc) + k021;
    FL(o, 0x10) = FL(o, 0x10) + k015;
    own = PT(o, 0x7c);
    U8(o, 0) = 1;
    U32(o, 0x90) = U32(o, 0xc);
    U32(o, 0x94) = U32(o, 0x10);
    U32(o, 4) = 0x607700;
    FL(o, 0x14) = FL(o, 0x14) - k002;
    U16(o, 0x3a) = 0xaaa;
    U32(o, 0x98) = U32(o, 0x14);
    slot = PRJ_PICK_SLOT();
    U32(o, 0x9c) = MEM(uint32_t, 0x472e08 + slot * 8);
    U32(o, 0xa0) = MEM(uint32_t, 0x472e0c + slot * 8);
    PRJ_SCREEN2WORLD(FL(o, 0x9c), FL(o, 0xa0), (float *)(o + 0x84), (float *)(o + 0x88), (float *)(o + 0x8c));
    ra = (float)((int32_t)Rng_Next16() % 14);
    rb = (float)((int32_t)Rng_Next16() % 9);
    dp = U32(own, 0x98);
    if (dp > 0xc28c0000u) {
        sx = (float)(ra * k0643 - 2.0f);
    } else {
        if ((int32_t)dp >= 0x428a0000) sx = (float)(ra * k0643 - 7.0f);
        else sx = (float)(ra - 7.0f);
    }
    FL(o, 0xa4) = sx * k01;
    FL(o, 0xa8) = k01 * (rb - 2.0f);
    sbits = 0x3f800000;
    t = MEM(int8_t, 0x472db8 + *MEM(int8_t *, 0x7869f0));
    n = (int16_t)(t + 0x3c);
    stage = S16(MEM(uint8_t *, 0x4cf164), 0x18);
    if (stage == 1) {
        n = (int16_t)(n + MEM(int8_t, 0x472dc4 + MEM(int8_t, 0x4cf90b)));
        n = (int16_t)(n + MEM(int8_t, 0x472dcb + MEM(int8_t, 0x4cf90d)));
    } else if (stage == 2) {
        n = (int16_t)(n + MEM(int8_t, 0x472dbc + MEM(int8_t, 0x4cf90d)));
    } else if (stage == 3) {
        if (MEM(uint8_t, 0x4d024d) == 1) {
            sbits = 0x3f4ccccd;
            U32(o, 4) = 0x656ac0;
            n = (int16_t)(t + 0x1e);
        } else {
            sbits = 0x3fc00000;
            n = (int16_t)(n - MEM(int8_t, 0x472dd4 + MEM(int8_t, 0x4cf90d)));
        }
    }
    S16(o, 0x82) = n;
    S16(o, 0x80) = n;
    U32(o, 0x3c) = sbits;
    U32(o, 0x40) = sbits;
    U32(o, 0x78) = 0x472de0;
    U32(o, 0x44) = sbits;
}

/* 0x419700 Prj_TaskThrown(task): thrown object task. Paused: only redraw. Dead object ends the task; phase 0/1
 * step the flight (0x419800); on the last tick the owner is told (kind 2) and the live counter drops; otherwise
 * a trail effect is spawned (0x413120 in stage 3, 0x446b60 elsewhere). Always rebuilds the matrix and draws. */
void __cdecl re_Prj_TaskThrown(uint8_t *task)
{
    uint8_t *o = PT(task, 4);
    int16_t left;
    if (G_FREEZE == 1) {
        if (U8(o, 0) != 0) {
            PRJ_MATRIX_THROWN(o);
            PRJ_DRAW(o);
        }
        return;
    }
    if (U8(o, 0) == 0) {
        U8(task, 0) = 2;
        U8(o, 10) = 0;
        return;
    }
    if (U8(o, 10) == 0) {
        PRJ_STEP_THROWN(o);
        U8(o, 10) = U8(o, 10) + 1;
    } else if (U8(o, 10) == 1) {
        PRJ_STEP_THROWN(o);
        left = S16(o, 0x82);
        S16(o, 0x82) = left - 1;
        if ((int16_t)(left - 1) == 0) {
            FUN_00416680((int)(uintptr_t)PT(o, 0x7c), 2);
            U8(o, 0) = 0;
            U8(o, 10) = 0;
            if (G_HUDCNT < 1) return;
            G_HUDCNT = G_HUDCNT - 1;
            return;
        }
        if (S16(MEM(uint8_t *, 0x4cf164), 0x18) == 3)
            FUN_00413120(U32(o, 0xc), U32(o, 0x10), U32(o, 0x14), (int)(uintptr_t)o);
        else
            FUN_00446b60(U32(o, 0xc), U32(o, 0x10), U32(o, 0x14), (int)(uintptr_t)o, 0x3e4ccccd);
    }
    PRJ_MATRIX_THROWN(o);
    PRJ_DRAW(o);
}

/* 0x419800 Prj_StepThrown(o): lerp start->target by left/total (0x419d80) into a temp point, then build the
 * object matrix: translate to that point, then by the lateral offset (a4*q, q*a8, 0) where q is the parabola
 * ratio (same shape as 0x419400); keep the resulting translation as the position. */
void __cdecl re_Prj_StepThrown(uint8_t *o)
{
    float tmp[3];
    float T, Rf, X, Y;
    long double r1, tk, th, a, d, q;
    int16_t left = S16(o, 0x82);
    int tot = S16(o, 0x80);
    S16(o, 0x34) -= S16(o, 0x3a);
    T = (float)tot;
    Rf = (float)(int)left;
    FUN_00419d80((float *)(o + 0x84), (float *)(o + 0x90), tmp, Rf / T);
    r1 = Rf + 1.0f;
    tk = T * kGrav;
    th = T * 0.5f;
    a = tk - kGrav * r1;
    d = tk - kGrav * th;
    q = (r1 * a) / (th * d);
    X = (float)(FL(o, 0xa4) * q);
    Y = (float)(q * FL(o, 0xa8));
    Mat_PushUnit();
    Mat_Translate(tmp[0], tmp[1], tmp[2]);
    Mat_Translate(X, Y, 0.0f);
    Mat_GetCurrent((float *)(o + 0x48));
    Mat_Pop();
    U32(o, 0xc) = U32(o, 0x6c);
    U32(o, 0x10) = U32(o, 0x70);
    U32(o, 0x14) = U32(o, 0x74);
}

/* 0x419930 Prj_BuildMatrixThrown(o): face the target: yaw = atan2(-dz,-dx), pitch = atan2(dist_xz, dy); model
 * 0x656ac0 only turns around (yaw - 0x8000); then roll (+0x34) and scale; keep the matrix at +0x48. */
void __cdecl re_Prj_BuildMatrixThrown(uint8_t *o)
{
    float dx, dy, dz, dist;
    int16_t yaw, pitch;
    dx = FL(o, 0x84) - FL(o, 0xc);
    dy = FL(o, 0x88) - FL(o, 0x10);
    dz = FL(o, 0x8c) - FL(o, 0x14);
    dist = (float)Math_Sqrtf(dx * dx + dz * dz);
    yaw = Math_Atan2(-dz, -dx);
    pitch = Math_Atan2(dist, dy);
    Mat_PushUnit();
    Mat_Translate(FL(o, 0xc), FL(o, 0x10), FL(o, 0x14));
    if (U32(o, 4) == 0x656ac0) {
        Mat_RotY((int16_t)(yaw - 0x8000));
    } else {
        Mat_RotY(yaw);
        Mat_RotX(pitch);
    }
    Mat_RotZ(S16(o, 0x34));
    Mat_Scale(FL(o, 0x3c), FL(o, 0x40), FL(o, 0x44));
    Mat_GetCurrent((float *)(o + 0x48));
    Mat_Pop();
}

/* 0x419a40 Prj_Draw(o): draw the model with the object's matrix. */
void __cdecl re_Prj_Draw(uint8_t *o)
{
    Mat_Push();
    Mat_Multiply((const float *)(o + 0x48));
    R3d_DrawObject(PT(o, 4));
    Mat_Pop();
}

/* 0x419a90 Prj_KillThrown(o): end the thrown object (kind 4: phase 2), drop the live counter and spawn the
 * hit effect at its position. */
void __cdecl re_Prj_KillThrown(uint8_t *o)
{
    U8(o, 0) = 0;
    if (U8(o, 8) == 4) U8(o, 10) = 2;
    S16(o, 0x82) = 0;
    if (G_HUDCNT > 0) G_HUDCNT = G_HUDCNT - 1;
    FUN_00412de0(U32(o, 0xc), U32(o, 0x10), U32(o, 0x14), 0x3f800000);
}

/* 0x419ae0 Prj_KillAllThrown: kill every type-2 task whose object still has ticks left. */
void __cdecl re_Prj_KillAllThrown(void)
{
    uint8_t *t;
    for (t = g_taskList; t != 0; t = PT(t, 0xc)) {
        if (U8(t, 1) == 2 && S16(PT(t, 4), 0x82) != 0) PRJ_KILL(PT(t, 4));
    }
}

/* 0x419b20 Prj_ShotTestEvent: for each of the 2 player ports (0x50 bytes each at 0x52b8f0) that has a shot
 * pending (+2 set, +0x2a clear), find the nearest (smallest z, unordered counts as nearer) live thrown object
 * whose hit boxes (0x14 bytes each, 0xff-terminated) the shot hits (0x431df0), and kill it. */
void __cdecl re_Prj_ShotTestEvent(void)
{
    uint8_t pi;
    uint8_t *best, *t, *o, *box;
    float bestz;
    for (pi = 0; pi < 2; pi++) {
        uint8_t *port = (uint8_t *)(0x52b8f0 + (uint32_t)pi * 0x50);
        best = 0;
        bestz = 2147483648.0f;
        if (port[2] == 0 || port[0x2a] != 0) continue;
        for (t = g_taskList; t != 0; t = PT(t, 0xc)) {
            if (U8(t, 1) == 2 && S16(o = PT(t, 4), 0x82) != 0) {
                box = PT(o, 0x78);
                while (box[0] != 0xff) {
                    Mat_Push();
                    Mat_Multiply((const float *)(o + 0x48));
                    if (FUN_00431df0((int)(uintptr_t)port, (int)(uintptr_t)box) != 0 && !(FL(o, 0x14) >= bestz)) {
                        bestz = FL(o, 0x14);
                        Mat_Pop();
                        best = t;
                        break;
                    }
                    box += 0x14;
                    Mat_Pop();
                }
            }
        }
        if (best != 0) PRJ_KILL(PT(best, 4));
    }
}

/* 0x419c10 Prj_PickSpawnSlot: random slot 0..6 whose used flag (0x4cebd4+i) is clear (scan forward with wrap, 8
 * tries; if all used, clear the 7 flags and re-roll); mark it used, return it. */
uint8_t __cdecl re_Prj_PickSpawnSlot(void)
{
    uint8_t tries = 0;
    uint8_t s = (uint8_t)((int32_t)Rng_Next16() % 7);
    for (;;) {
        if (G_USED(s) == 0) break;
        s = s + 1;
        if (s >= 7) s = 0;
        if (G_USED(s) == 0) break;
        tries++;
        if (tries > 7) {
            s = (uint8_t)((int32_t)Rng_Next16() % 7);
            MEM(uint32_t, 0x4cebd4) = 0;
            MEM(uint16_t, 0x4cebd8) = 0;
            MEM(uint8_t, 0x4cebda) = 0;
            break;
        }
    }
    G_USED(s) = 1;
    return s;
}

/* 0x419c80 Prj_ScreenToWorld(x, y, outx, outy, outz): convert a 352x240 screen point to a world point using the
 * camera globals (0x4db8b2.. angles, 0x4db8b8.. position, 0x4cf260 scale, 0x4db8c4 fov) via a rotated transform. */
void __cdecl re_Prj_ScreenToWorld(float px, float py, float *ox, float *oy, float *oz)
{
    float f1, X, Y;
    long double f2;
    float out[3];
    f1 = MEM(float, 0x4cf260) * k000125;
    f2 = FUN_00405110((int16_t)(MEM(int16_t, 0x4db8c4) >> 1)) * f1;
    X = (float)(((176.0f - px) * f2) * kC1);
    Y = (float)((((f2 * 240.0f) * kC2) * (120.0f - py)) * kC3);
    Mat_PushUnit();
    Mat_Translate(MEM(float, 0x4db8b8), MEM(float, 0x4db8bc), MEM(float, 0x4db8c0));
    Mat_RotY(MEM(int16_t, 0x4db8b4));
    Mat_RotX(MEM(int16_t, 0x4db8b2));
    Mat_TransformPoint(X, Y, f1, out);
    Mat_Pop();
    *ox = out[0];
    *oy = out[1];
    *oz = out[2];
}

/* 0x419dc0 Prj_BuildMatrix(o): translate, RotY(+0x32), RotZ(+0x34), RotY(0xaaa), RotX(+0x30), scale; keep at +0x48. */
void __cdecl re_Prj_BuildMatrix(uint8_t *o)
{
    Mat_PushUnit();
    Mat_Translate(FL(o, 0xc), FL(o, 0x10), FL(o, 0x14));
    Mat_RotY(S16(o, 0x32));
    Mat_RotZ(S16(o, 0x34));
    Mat_RotY(0xaaa);
    Mat_RotX(S16(o, 0x30));
    Mat_Scale(FL(o, 0x3c), FL(o, 0x40), FL(o, 0x44));
    Mat_GetCurrent((float *)(o + 0x48));
    Mat_Pop();
}

/* 0x419e40 Prj_Draw2(o): same as Prj_Draw. */
void __cdecl re_Prj_Draw2(uint8_t *o)
{
    Mat_Push();
    Mat_Multiply((const float *)(o + 0x48));
    R3d_DrawObject(PT(o, 4));
    Mat_Pop();
}

/* 0x419e70 Prj_Alloc(owner): allocate a type-2 event with a fresh object (live, phase 0, owner, kind = owner+0x4f2),
 * and place it at the owner's gun position (0x419ec0). Returns the event or 0. */
uint8_t *__cdecl re_Prj_Alloc(uint8_t *owner)
{
    uint8_t *ev = Event_Alloc(0xac);
    uint8_t *o;
    if (ev == 0) return 0;
    o = PT(ev, 4);
    U8(ev, 1) = 2;
    o[0] = 1;
    o[10] = 0;
    PT(o, 0x7c) = owner;
    o[8] = owner[0x4f2];
    FUN_00419ec0((int)(uintptr_t)o);
    return ev;
}

/* 0x419f50 Prj_SpawnFromPlayer(pl): player state 1/2 (not 0 or 3): spawn an object; when pl+0x519 == 1 it becomes
 * a fly-to-screen object (pl+0x519 = 2). Model/hit-box table for states 1 and 2; state back to 0. */
void __cdecl re_Prj_SpawnFromPlayer(uint8_t *pl)
{
    uint8_t *ev, *o;
    if (pl[0x4f1] != 0 && pl[0x4f1] != 3) {
        ev = PRJ_ALLOC(pl);
        if (ev != 0) {
            o = PT(ev, 4);
            if (pl[0x519] == 1) {
                pl[0x519] = 2;
                PRJ_INIT_FLY(o);
                U32(ev, 8) = 0x419330;
            }
            if (pl[0x4f1] == 1 || pl[0x4f1] == 2) {
                U32(o, 4) = 0x606af0;
                U32(o, 0x78) = 0x472de0;
            }
            pl[0x4f1] = 0;
            FUN_0040bb50((int)(uintptr_t)pl);
        }
    }
}

/* 0x419fd0 Prj_SpawnThrown(pl): player state != 0: set kind 0x20, spawn, count it (pl+0x51a, live counter),
 * init as thrown object. */
void __cdecl re_Prj_SpawnThrown(uint8_t *pl)
{
    uint8_t *ev, *o;
    if (pl[0x4f1] != 0) {
        pl[0x4f2] = 0x20;
        ev = PRJ_ALLOC(pl);
        if (ev != 0) {
            o = PT(ev, 4);
            pl[0x51a] = pl[0x51a] + 1;
            G_HUDCNT = G_HUDCNT + 1;
            PRJ_INIT_THROWN(o);
            U32(ev, 8) = 0x419700;
        }
    }
}

/* 0x41a020 Prj_SpawnThrownDefault(pl): spawn an object owned by the first actor and place it at the point
 * (+-0.512, 0.132, -0.948) transformed by the camera and the player's matrix (pl+0x580); the sign of x alternates
 * with the live counter. */
void __cdecl re_Prj_SpawnThrownDefault(uint8_t *pl)
{
    uint8_t *ev, *o;
    ev = PRJ_ALLOC((uint8_t *)0x52bbe0);
    if (ev != 0) {
        uint32_t xb;
        o = PT(ev, 4);
        Mat_Push();
        Camera_CopyToRender((const uint32_t *)0x4db940);
        Mat_Multiply((const float *)(pl + 0x580));
        xb = ((G_HUDCNT & 1) == 0) ? 0x3f03126fu : 0xbf03126fu;
        { float xf; memcpy(&xf, &xb, 4); Mat_TransformPoint(xf, k0132, kN0948, (float *)(o + 0xc)); }
        Mat_Pop();
        G_HUDCNT = G_HUDCNT + 1;
        PRJ_INIT_THROWN(o);
        U32(ev, 8) = 0x419700;
    }
}

/* 0x41a150 Prj_TaskBounce(task): falling debris task. Phase 0/1 step (0x41a1f0); when y reaches the floor (+0x88)
 * (unordered counts as reached) play sound 0xa01133ff, clamp y, halve+flip vy and advance the phase; an
 * owner whose first byte is 0 ends the phase (2). Phase 2 ends the task. Always rebuilds the matrix and draws. */
void __cdecl re_Prj_TaskBounce(uint8_t *task)
{
    uint8_t *o = PT(task, 4);
    int8_t ph;
    if (G_FREEZE == 0 && (ph = S8(o, 10)) >= 0) {
        if (ph < 2) {
            FUN_0041a1f0((int)(uintptr_t)o);
            if (!(FL(o, 0x10) > FL(o, 0x88))) {
                FUN_00431ee0(0xa01133ff);
                U32(o, 0x10) = U32(o, 0x88);
                FL(o, 0x1c) = FL(o, 0x1c) * -0.5f;
                U8(o, 10) = U8(o, 10) + 1;
            }
            if (PT(o, 0x7c)[0] == 0) U8(o, 10) = 2;
        } else if (ph == 2) {
            U8(PT(o, 0x7c), 0x518) = 0;
            U8(o, 0) = 0;
            U8(task, 0) = 2;
        }
    }
    PRJ_MATRIX(o);
    PRJ_DRAW2(o);
}
