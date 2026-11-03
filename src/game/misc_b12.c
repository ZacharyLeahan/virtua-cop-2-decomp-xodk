/* Lane MISC batch misc-b12 (coverage-driven): stage-object (0x858-byte records at 0x4dd160) helpers at 0x41b030-0x41c7a0.
 * Stage object fields used: +0 flags, +5 type, +6 part count, +8 state, +0xc/+0xd track counts, +0x18 part mask,
 * +0x8c.. pos, +0x278.. rot (3 x int16), +0x730 work area. See misc_b2.c / act_obj.c for the earlier ones. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define PT(p, o)  (*(uint8_t **)((uint8_t *)(p) + (o)))

/* inexact float constants as real floats (a literal would be folded as long double) */
static const float kRadScale = 0.00625f;

#define ACTORS ((uint8_t *)0x52bbe0)   /* 10 enemy records of 0x5d0 bytes */

/* 0x41b030: set/clear flag 0x40 (bit 6) depending on whether the object's heading toward the camera anchor
 * (0x4db8b8/0x4db8c0, angle 0x4db8b4) is within the view cone: cos(angle) > cos(limit). */
uint32_t __cdecl re_StageObj_UpdateFacingFlag(uint8_t *o)
{
    float dx = FL(o, 0x8c) - MEM(float, 0x4db8b8);
    float dz = FL(o, 0x94) - MEM(float, 0x4db8c0);
    int16_t a = Math_Atan2(dz, dx);
    float c1 = (float)Math_CosLut((int16_t)(MEM(int16_t, 0x4db8b4) - a));
    long double t = (long double)(int32_t)MEM(int16_t, 0x4db8c4) * 0.5f + (long double)(int32_t)S16(o, 0x36e);
    /* original: fild c4; fild 36e; fxch; fmul 0.5f; faddp  ->  36e + c4*0.5 */
    uint32_t fl = U32(o, 0);
    if (Math_CosLut((int16_t)(int32_t)(int64_t)t) < (long double)c1) {
        U32(o, 0) = fl & 0xffffffbf;
        return fl & 0xffffffbf & ~0xffu;
    }
    U32(o, 0) = fl | 0x40;
    return (fl | 0x40) & ~0xffu | 1;
}

/* 0x41b340: per-tick update of every active stage object. On stage 2 types 1..6 use the model animator
 * (0x43f4e0), type 0x15 a special routine (0x4281d0); everything else the generic updater 0x41ae40. */
void __cdecl re_StageObj_UpdateAll(void)
{
    uint8_t i = 0;
    uint8_t *o = (uint8_t *)0x4dd160;

    if (MEM(uint8_t, 0x4ea1fc) == 0)
        return;
    do {
        if (U32(o, 0) & 0x80) {
            if (S16(MEM(uint8_t *, 0x4cf164), 0x18) == 2) {
                uint8_t t = U8(o, 5);
                if (t < 7 && t != 0)
                    CALL(void, __cdecl, 0x43f4e0, (uint8_t *, uint8_t *))(o, o + 0x730);
                else if (t == 0x15)
                    CALL(void, __cdecl, 0x4281d0, (uint8_t *))(o);
                else
                    CALL(void, __cdecl, 0x41ae40, (uint8_t *))(o);
            } else {
                CALL(void, __cdecl, 0x41ae40, (uint8_t *))(o);
            }
        }
        i++;
        o += 0x858;
    } while (i < MEM(uint8_t, 0x4ea1fc));
}

/* 0x41b3b0: b.pos = a.pos + a.rotation * (x,y,z)  (rotation order Z, Y, X) */
void __cdecl re_StageObj_ChildPos(uint8_t *a, uint8_t *b, float x, float y, float z)
{
    Mat_PushUnit();
    Mat_RotZ(S16(a, 0x27c));
    Mat_RotY(S16(a, 0x27a));
    Mat_RotX(S16(a, 0x278));
    Mat_TransformPoint(x, y, z, (float *)(b + 0x8c));
    Mat_Pop();
    FL(b, 0x8c) = FL(a, 0x8c) + FL(b, 0x8c);
    FL(b, 0x90) = FL(a, 0x90) + FL(b, 0x90);
    FL(b, 0x94) = FL(a, 0x94) + FL(b, 0x94);
}

/* 0x41b460: does any hit sphere (list at *(o+0x14)+0xc, o+0xd entries of 0x14 bytes: xyz at +4, radius at +0x10,
 * rotated by the object's rot) contain an active enemy? Sets flag 8 and returns the enemy, else 0. The squared
 * distance stays in x87 precision; it is rounded to float only for the final compare. */
uint8_t * __cdecl re_StageObj_FindEnemyInSpheres(uint8_t *o)
{
    uint8_t *en = ACTORS;
    int8_t n = 0;

    do {
        if (*en != 0) {
            int8_t k = 0;
            uint8_t *sp = PT(PT(o, 0x14), 0xc);
            if (S8(o, 0xd) > k) {
                do {
                    float t[3];
                    long double a, b, c, sum, r;
                    float fs;
                    Mat_PushUnit();
                    Mat_RotZ(S16(o, 0x27c));
                    Mat_RotY(S16(o, 0x27a));
                    Mat_RotX(S16(o, 0x278));
                    Mat_TransformPoint(FL(sp, 4), FL(sp, 8), FL(sp, 0xc), t);
                    Mat_Pop();
                    a = (long double)FL(o, 0x8c) + t[0];
                    b = (long double)FL(o, 0x90) + t[1];
                    a = a - FL(en, 0x70);
                    c = (long double)FL(o, 0x94) + t[2];
                    b = b - FL(en, 0x74);
                    c = c - FL(en, 0x78);
                    sum = a * a + (c * c + b * b);
                    fs = (float)sum;
                    if (!(sum < 0.0L)) {
                        r = (long double)FL(sp, 0x10) * kRadScale;
                        if (!(r * r < (long double)fs)) {
                            U32(o, 0) |= 8;
                            return en;
                        }
                    }
                    k++;
                    sp += 0x14;
                } while (S8(o, 0xd) > k);
            }
        }
        en += 0x5d0;
        n++;
    } while (n < 10);
    return 0;
}

/* Raw-dword argument passing for matrix calls, so float bit patterns reach the callee untouched. */
#define MAT_PUSH()            Mat_Push()
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(a, b, c)
#define MAT_SCALE(a, b, c)     CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(a, b, c)
#define MAT_LOAD(m)           CALL(void, __cdecl, 0x441840, (const void *))(m)
#define MAT_MULT(m)           CALL(void, __cdecl, 0x4418a0, (const void *))(m)
#define MAT_GET(m)            CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define DRAW_MODEL(p)         CALL(void, __cdecl, 0x4421c0, (const void *))(p)
#define SHOT_HIT(a, b)        CALL(uint32_t, __cdecl, 0x431e90, (const void *, const void *))(a, b)
#define G_CAMWORLD            ((const void *)0x4db940)

/* abs() as the original does it: signed-int test of the float bits (<= 0 includes +0), copy if positive, else negate */
static float AbsBits(const void *p)
{
    int32_t b = *(const int32_t *)p;
    if (b > 0)
        return *(const float *)p;
    return -*(const float *)p;
}

/* 0x41b6c0: try both players' ports (0x52b8f0 / 0x52b940); the last one that hits wins. On a hit set flag 0x10, record the
 * player (+0x10) and the manhattan distance of (+0x28,+0x30) to the camera anchor into +0x20. Returns player or 0xff. */
uint8_t __cdecl re_StageObj_PickShooter(uint8_t *o)
{
    uint8_t who = 0xff;
    long double d;
    float fx, fz;

    if (CALL(uint8_t, __cdecl, 0x41b7d0, (uint8_t *, uint32_t))(o, 0x52b8f0))
        who = 0;
    if (CALL(uint8_t, __cdecl, 0x41b7d0, (uint8_t *, uint32_t))(o, 0x52b940))
        who = 1;
    if (who != 0xff) {
        U32(o, 0) |= 0x10;
        d = (long double)FL(o, 0x28) - MEM(float, 0x4db8b8);
        fx = (float)d;
        fx = !(d > 0.0L) ? -fx : fx;
        d = (long double)FL(o, 0x30) - MEM(float, 0x4db8c0);
        fz = (float)d;
        fz = !(d > 0.0L) ? -fz : fz;
        U8(o, 0x10) = who;
        FL(o, 0x20) = fx + fz;
    }
    return who;
}

/* 0x41b7d0: pick the hit test by the object's mode byte (+0xc): bit 0 = part hit boxes (0x41b840), bit 1 = hit
 * spheres (0x41be70); with both, spheres first and boxes if that missed. Needs the port to be live (+2) and flag 0x40 clear. */
uint32_t __cdecl re_StageObj_TestPort(uint8_t *o, uint8_t *port)
{
    uint8_t m;

    if (U32(o, 0) & 0x40)
        return 0;
    if (U8(port, 2) == 0)
        return 0;
    m = U8(o, 0xc);
    if (m == 0)
        return 0;
#define HIT_SPH() CALL(uint32_t, __cdecl, 0x41be70, (uint8_t *, uint8_t *))(o, port)
#define HIT_BOX() CALL(uint32_t, __cdecl, 0x41b840, (uint8_t *, uint8_t *))(o, port)
    if (m & 2) {
        if (m & 1) {
            if ((uint8_t)HIT_SPH())
                return 1;
            return HIT_BOX();
        }
        return HIT_SPH();
    }
    if (m & 1)
        return HIT_BOX();
    return HIT_SPH();
#undef HIT_SPH
#undef HIT_BOX
}

/* 0x41b840: hit-box test of the shot port against the part boxes (list at *(o+0x14)+0xc, 0x14 bytes each, 0xff
 * terminated). Without flag 2 the first box hit wins; with it the one whose centre (in view space) has the smallest
 * manhattan norm. Records index (+0x12), box part (+0x11) and the view-space centre (+0x28). */
uint8_t __cdecl re_StageObj_HitBoxTest(uint8_t *o, uint8_t *port)
{
    uint8_t res = 0, best = 0xff, cnt = 0;
    float bestd = (float)2147483648.0;
    uint32_t mask = U32(o, 0x18);
    uint8_t *p = PT(PT(o, 0x14), 0xc);
    uint8_t *hit = 0;   /* original keeps a stale register here; only read when best != 0xff */

    Mat_Push();
    while (*p != 0xff) {
        if (mask & (1u << (*p & 31))) {
            MAT_LOAD(o + 0x370 + (int8_t)*p * 0x30);
            if ((uint8_t)SHOT_HIT(port, p)) {
                if (!(U32(o, 0) & 2)) {
                    hit = p;
                    best = cnt;
                    break;
                } else {
                    float v[3], ax, ay, az, sum;
                    long double s;
                    Mat_TransformPoint(FL(p, 4), FL(p, 8), FL(p, 0xc), v);
                    ax = AbsBits(&v[0]);
                    ay = AbsBits(&v[1]);
                    az = AbsBits(&v[2]);
                    s = (long double)ax + ay + az;
                    if (s < (long double)bestd) {
                        sum = (float)s;
                        hit = p;
                        bestd = sum;
                        best = cnt;
                    }
                }
            }
        }
        p += 0x14;
        cnt++;
    }
    U8(o, 0x12) = best;
    if (best != 0xff) {
        MAT_LOAD(G_CAMWORLD);
        MAT_MULT(o + 0x370 + (int8_t)*hit * 0x30);
        Mat_TransformPoint(FL(hit, 4), FL(hit, 8), FL(hit, 0xc), (float *)(o + 0x28));
        U8(o, 0x11) = *hit;
        res = 1;
    }
    Mat_Pop();
    return res;
}

/* 0x41b9e0: draw the stage object under parent matrix m (translate to pos, multiply m, save the matrix at +0x370, draw the
 * main model if mask bit 0, the parts 2..n-1), then its ground shadow (0x41bcb0). */
uint8_t __cdecl re_StageObj_DrawWithShadow(uint8_t *o, const uint8_t *m)
{
    Mat_Push();
    MAT_TRANSLATE(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MAT_MULT(m);
    MAT_GET(o + 0x370);
    if (!(U32(o, 0) & 0x40)) {
        if (U32(o, 0x18) & 1)
            R3d_DrawObject(PT(o, 0x3c));
        CALL(void, __cdecl, 0x41bab0, (uint8_t *, uint8_t, uint8_t))(o, 2, (uint8_t)(U8(o, 6) - 1));
    }
    Mat_Pop();
    if (!(U32(o, 0) & 0x40))
        CALL(void, __cdecl, 0x41bcb0, (uint8_t *, const uint8_t *, uint8_t))(o, m, 1);
    return 0;
}

/* 0x41ba70: like 0x41b9e0 but the main model goes through 0x41bc40 first. */
uint8_t __cdecl re_StageObj_DrawWithShadow2(uint8_t *o, const uint8_t *m)
{
    CALL(void, __cdecl, 0x41bc40, (uint8_t *, const uint8_t *))(o, m);
    if (!(U32(o, 0) & 0x40)) {
        CALL(void, __cdecl, 0x41bab0, (uint8_t *, uint8_t, uint8_t))(o, 2, (uint8_t)(U8(o, 6) - 1));
        CALL(void, __cdecl, 0x41bcb0, (uint8_t *, const uint8_t *, uint8_t))(o, m, 1);
    }
    return 0;
}

/* 0x41bab0: draw parts first..last of the object that are present in the mask (+0x18): translate to the part's offset
 * (+0x8c + 12 i), rotate Z, Y, X by its angles (+0x278 + 6 i), save the matrix (+0x370 + 0x30 i), draw model +0x3c + 4 i. */
void __cdecl re_StageObj_DrawParts(uint8_t *o, uint8_t first, uint8_t last)
{
    uint8_t n = first;
    uint32_t mask;

    if (last < n)
        return;
    mask = U32(o, 0x18);
    do {
        if (mask & (1u << (n & 31))) {
            uint8_t *pos = o + 0x8c + n * 12;
            uint8_t *rot = o + 0x278 + n * 6;
            Mat_Push();
            MAT_TRANSLATE(U32(pos, 0), U32(pos, 4), U32(pos, 8));
            Mat_RotZ(S16(rot, 4));
            Mat_RotY(S16(rot, 2));
            Mat_RotX(S16(rot, 0));
            MAT_GET(o + 0x370 + n * 0x30);
            DRAW_MODEL(PT(o, 0x3c + n * 4));
            Mat_Pop();
        }
        n++;
    } while (last >= n);
}

/* 0x41bb90: draw one part n (same as one iteration of 0x41bab0). */
void __cdecl re_StageObj_DrawPart(uint8_t *o, uint8_t n)
{
    uint8_t *pos = o + 0x8c + n * 12;
    uint8_t *rot = o + 0x278 + n * 6;

    if (U32(o, 0x18) & (1u << (n & 31))) {
        Mat_Push();
        MAT_TRANSLATE(U32(pos, 0), U32(pos, 4), U32(pos, 8));
        Mat_RotZ(S16(rot, 4));
        Mat_RotY(S16(rot, 2));
        Mat_RotX(S16(rot, 0));
        MAT_GET(o + 0x370 + n * 0x30);
        DRAW_MODEL(PT(o, 0x3c + n * 4));
        Mat_Pop();
    }
}

/* 0x41bcb0: draw part n as a flat shadow: translate to (x, ground y at +0x24, z), scale y by 0.01, then under matrix m. */
void __cdecl re_StageObj_DrawShadow(uint8_t *o, const uint8_t *m, uint8_t n)
{
    if (U32(o, 0x18) & (1u << (n & 31))) {
        Mat_Push();
        MAT_TRANSLATE(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        MAT_SCALE(0x3f800000, 0x3c23d70a, 0x3f800000);
        MAT_MULT(m);
        MAT_GET(o + 0x370 + n * 0x30);
        DRAW_MODEL(PT(o, 0x3c + n * 4));
        Mat_Pop();
    }
}

/* 0x41bd40: like the shadow above but scaled by 2 * |matrix m scale terms| (m +0x84/+0x88/+0x8c), a size-matched shadow. */
void __cdecl re_StageObj_DrawShadowScaled(uint8_t *o, const uint8_t *m, uint8_t n)
{
    if (U32(o, 0x18) & (1u << (n & 31))) {
        float z, y, x;
        Mat_Push();
        MAT_TRANSLATE(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        MAT_SCALE(0x3f800000, 0x3c23d70a, 0x3f800000);
        MAT_MULT(m);
        z = AbsBits(m + 0x8c);
        y = AbsBits(m + 0x88);
        x = AbsBits(m + 0x84);
        Mat_Scale(x * 2.0f, y * 2.0f, z * 2.0f);
        MAT_GET(o + 0x370 + n * 0x30);
        DRAW_MODEL(PT(o, 0x3c + n * 4));
        Mat_Pop();
    }
}

/* 0x41be70: sphere hit test of the port against the object's hit spheres (list at *(o+0x14)+0x10, 0x1c bytes each, -1
 * terminated; dword index, pos +4.., rot Y at +0x1a, X at +0x18). Records the sphere count (+0x13), part (+0x11) and the
 * view-space centre (+0x28) of the first hit. Returns the last test result. */
uint8_t __cdecl re_StageObj_HitSphereTest(uint8_t *o, uint8_t *port)
{
    uint8_t res = 0, cnt = 0;
    uint32_t mask = U32(o, 0x18);
    uint8_t *p = PT(PT(o, 0x14), 0x10);

    U8(o, 0x13) = 0xff;
    Mat_Push();
    while (U32(p, 0) != 0xffffffffu) {
        uint32_t idx = U32(p, 0);
        if (mask & (1u << (idx & 31))) {
            MAT_LOAD(o + 0x370 + idx * 0x30);
            MAT_TRANSLATE(U32(p, 4), U32(p, 8), U32(p, 0xc));
            Mat_RotY(S16(p, 0x1a));
            Mat_RotX(S16(p, 0x18));
            res = (uint8_t)CALL(uint32_t, __cdecl, 0x41bf80, (const uint8_t *, const uint8_t *))(port, p);
            if (res) {
                U8(o, 0x13) = cnt;
                U8(o, 0x11) = (uint8_t)idx;
                MAT_LOAD(G_CAMWORLD);
                MAT_MULT(o + 0x370 + idx * 0x30);
                Mat_TransformPoint(FL(p, 4), FL(p, 8), FL(p, 0xc), (float *)(o + 0x28));
                break;
            }
        }
        p += 0x1c;
        cnt++;
    }
    Mat_Pop();
    return res;
}

/* 0x41bf80: thin wrapper: 0x429f40(port, sphere+0x10, sphere+0x14). Returns its eax unchanged. */
uint32_t __cdecl re_StageObj_SphereHit(uint8_t *port, uint8_t *s)
{
    return CALL(uint32_t, __cdecl, 0x429f40, (uint32_t, uint32_t, uint32_t))((uint32_t)(uintptr_t)port, U32(s, 0x10), U32(s, 0x14));
}

/* 0x41c2f0: motion step of a flying piece: run the per-kind callback (table 0x475c90, kind = dword at *(p+0xc)), vel += accel
 * (+0x26c), pos += vel; if moving remember vel in p+0x10, then face the move direction: yaw (+0x27a) = atan2(vz, vx),
 * pitch (+0x278) = -atan2(sqrt(vx^2+vz^2), vy), yaw delta -> +0x2f2. */
void __cdecl re_StageObj_StepFlight(uint8_t *o, uint8_t *p)
{
    int16_t oldyaw, yaw;
    float vx, vy, vz;
    uint32_t kind = U32(PT(p, 0xc), 0);

    ((void (__cdecl *)(uint8_t *, uint8_t *))MEM(uint32_t, 0x475c90 + kind * 4))(o, p);
    FL(o, 0x17c) = FL(o, 0x26c) + FL(o, 0x17c);
    FL(o, 0x180) = FL(o, 0x270) + FL(o, 0x180);
    FL(o, 0x184) = FL(o, 0x274) + FL(o, 0x184);
    FL(o, 0x8c) = FL(o, 0x17c) + FL(o, 0x8c);
    FL(o, 0x90) = FL(o, 0x180) + FL(o, 0x90);
    FL(o, 0x94) = FL(o, 0x184) + FL(o, 0x94);
    if ((U32(o, 0x17c) & 0x7fffffff) || (U32(o, 0x180) & 0x7fffffff) || (U32(o, 0x184) & 0x7fffffff)) {
        U32(p, 0x10) = U32(o, 0x17c);
        U32(p, 0x14) = U32(o, 0x180);
        U32(p, 0x18) = U32(o, 0x184);
    }
    vx = FL(p, 0x10);
    vy = FL(p, 0x14);
    vz = FL(p, 0x18);
    oldyaw = S16(o, 0x27a);
    yaw = Math_Atan2(vz, vx);
    S16(o, 0x27a) = yaw;
    S16(o, 0x278) = -Math_Atan2((float)Math_Sqrtf((float)((long double)vz * vz + (long double)vx * vx)), vy);
    S16(o, 0x2f2) = (int16_t)(S16(o, 0x27a) - oldyaw);
}

/* 0x41c410: per-tick type/variant fixups of a stage object (stage 0 and stage 2 only). Stage 0 (the first stage object
 * table): the object type (+5) picks a limb-swing helper (0x41c670 / 0x41c6d0, plus 0x41c7a0 / 0x41cae0 / 0x41cc30), then the
 * variant (+7, 9..15) picks a one-off fix: link two objects (+0x34/+0x38), set the ground y (+0x24) from y - 0.8, or script
 * the part mask (+0x18) at fixed ticks of 0x4db8d8. Stage 2: types 0x19, 0x20..0x22 use the 4-limb swing. */
void __cdecl re_StageObj_TypeFixups(uint8_t *o, uint8_t *a)
{
    int16_t stage = S16(MEM(uint8_t *, 0x4cf164), 0x18);
    uint32_t t, k;

#define SWING2(x, y)       CALL(void, __cdecl, 0x41c670, (uint8_t *, uint8_t, uint8_t))(o, x, y)
#define SWING4(w, x, y, z) CALL(void, __cdecl, 0x41c6d0, (uint8_t *, uint8_t, uint8_t, uint8_t, uint8_t))(o, w, x, y, z)
#define LIMBS()            do { SWING4(3, 4, 5, 6); \
                                CALL(void, __cdecl, 0x41c7a0, (uint8_t *, uint8_t *))(o, a); \
                                CALL(void, __cdecl, 0x41cae0, (uint8_t *, uint8_t *))(o, a); } while (0)
    if (stage == 0) {
        static const uint8_t kind[27] = { 0, 8, 8, 8, 8, 1, 2, 3, 8, 8, 4, 8, 8, 8, 8, 8, 5, 8, 8, 8, 6, 6, 8, 8, 8, 8, 7 };
        t = (uint32_t)U8(o, 5) - 3;
        if (t <= 0x1a) {
            switch (kind[t]) {
            case 0: case 3:
                SWING2(2, 3);
                CALL(void, __cdecl, 0x41cc30, (uint8_t *))(o);
                break;
            case 1: case 2: case 4:
                LIMBS();
                break;
            case 5:
                SWING4(2, 3, 4, 5);
                break;
            case 6:
                SWING2(1, 2);
                break;
            case 7:
                SWING2(2, 3);
                break;
            default:
                break;
            }
        }
        k = (uint32_t)(int32_t)S8(o, 7) - 9;
        if (k > 6)
            return;
        switch (k) {
        case 0:
            if ((uint8_t)CALL(uint32_t, __cdecl, 0x41b640, (uint8_t *, uint32_t, uint8_t *, uint32_t))(o, 0x40800000, PT(o, 0x34), 0x40233333)) {
                U32(o, 0x38) = 0x439d60;
                U32(PT(o, 0x34), 0x38) = 0x439e50;
            }
            break;
        case 4:
            if (MEM(uint16_t, 0x4db8d8) >= 0xde3) {
                U32(o, 0x24) = 0xc1100000;
                return;
            }
            FL(o, 0x24) = FL(o, 0x90) - 0.8f;
            break;
        case 5:
            FL(o, 0x24) = FL(o, 0x90) - 0.8f;
            break;
        case 6:
            if (MEM(uint16_t, 0x4db8d8) == 0x14)
                U32(o, 0x18) = 0x7b;
            if (MEM(uint16_t, 0x4db8d8) == 0x14f) {
                U32(o, 0x18) = 0x11;
                S16(o, 0x36e) = 0x1000;
            }
            if (MEM(uint16_t, 0x4db8d8) == 0x159)
                U32(o, 0x18) = 1;
            if (MEM(uint16_t, 0x4db8d8) == 0x352)
                U32(o, 0x18) = 0x7b;
            if (MEM(uint16_t, 0x4db8d8) == 0x3c5)
                U32(o, 0x18) = 0x7f;
            break;
        default:
            break;
        }
    } else if (stage == 2) {
        t = U8(o, 5);
        if (t == 0x19 || ((int32_t)t >= 0x20 && (int32_t)t <= 0x22))
            LIMBS();
    }
#undef SWING2
#undef SWING4
#undef LIMBS
}

/* 0x41c670: if the object is moving (any |vel| bit in +0x17c..), swing limbs a and b forward (+0x2600 on rot index a/b, x component). */
void __cdecl re_StageObj_SwingPair(uint8_t *o, uint8_t a, uint8_t b)
{
    if ((U32(o, 0x17c) & 0x7fffffff) || (U32(o, 0x180) & 0x7fffffff) || (U32(o, 0x184) & 0x7fffffff)) {
        S16(o, 0x278 + a * 6) = (int16_t)(S16(o, 0x278 + a * 6) + 0x2600);
        S16(o, 0x278 + b * 6) = (int16_t)(S16(o, 0x278 + b * 6) + 0x2600);
    }
}

/* 0x41c6d0: moving: limbs a, c forward (+0x2600), b, d back (-0x2600). */
void __cdecl re_StageObj_SwingQuad(uint8_t *o, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    if ((U32(o, 0x17c) & 0x7fffffff) || (U32(o, 0x180) & 0x7fffffff) || (U32(o, 0x184) & 0x7fffffff)) {
        S16(o, 0x278 + a * 6) = (int16_t)(S16(o, 0x278 + a * 6) + 0x2600);
        S16(o, 0x278 + b * 6) = (int16_t)(S16(o, 0x278 + b * 6) - 0x2600);
        S16(o, 0x278 + c * 6) = (int16_t)(S16(o, 0x278 + c * 6) + 0x2600);
        S16(o, 0x278 + d * 6) = (int16_t)(S16(o, 0x278 + d * 6) - 0x2600);
    }
}

/* 0x41c750: clear the 11 bytes at p+0x8c and, for mode 0 / 1, fill p+0x97.. from the byte table 0x475c40 / 0x475c50. */
void __cdecl re_StageObj_InitTrackBytes(uint8_t *unused, uint8_t *p, uint8_t mode)
{
    uint8_t i = 0;

    (void)unused;
    do {
        p[i + 0x8c] = 0;
        if (mode == 0)
            p[i + 0x97] = MEM(uint8_t, 0x475c40 + i);
        else if (mode == 1)
            p[i + 0x97] = MEM(uint8_t, 0x475c50 + i);
        i++;
    } while (i <= 10);
}
