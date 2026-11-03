/* Lane MISC batch misc-b13 (coverage-driven): stage-object script ops (0x41d050..0x41d430), track-following helpers and
 * the two stage-object draw routines (0x41d560..0x41d780), camera/enemy bits (0x41e090, 0x41e0c0).
 *
 * Script state S (arg 2 of every op, called with the stage object O as arg 1): +4 u8 flags (0x80 = op started),
 * +8 s16 counter, +0xc pointer to the current command (0x10-byte records; an op advances it itself).
 * Stage object fields: +0 flags, +6 part count, +0x18/+0x1c part masks, +0x38 per-tick fn, +0x3c models, +0x8c pos,
 * +0x17c vel (x, y, z), +0x26c second vel, +0x278 rot (3 x s16), +0x370 matrices, +0x730 track cursor (+0x735/+0x736 u8/u16 bounds).
 * Skipped, not real entries (mid-function, live esi): 0x41d1a5, 0x41e89b, 0x41e8f4. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define FLV(p, o) (*(volatile float *)((uint8_t *)(p) + (o)))   /* reload of a just-stored float */
#define PT(p, o)  (*(uint8_t **)((uint8_t *)(p) + (o)))

#define G_STAGE_TIMER MEM(uint16_t, 0x4db8d8)
#define G_TRACK_TBL   MEM(uint8_t *, 0x4db8d4)   /* 16-byte track points (x, y, z, pad) */
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(a, b, c)
#define MAT_GET(m)            CALL(void, __cdecl, 0x4417c0, (void *))(m)
#define DRAW_MODEL(p)         CALL(void, __cdecl, 0x4421c0, (const void *))(p)
#define DRAW_PART(o, n)       CALL(void, __cdecl, 0x41bb90, (uint8_t *, uint8_t))(o, n)

#define OP_DONE(s, n) do { U8(s, 4) = (uint8_t)(U8(s, 4) & 0x7f); PT(s, 0xc) = PT(s, 0xc) + (n); } while (0)

/* 0x41d050: velocity toward a goal speed: on start speed = |(vx,vz)| / cmd.f(+0xc) and the step count = cmd(+0x10);
 * each tick the second velocity (+0x26c/+0x274) becomes the perpendicular (-vz, vx) * speed; at the end it is cleared. */
void __cdecl re_StageScr_PerpVelocity(uint8_t *o, uint8_t *s)
{
    if (!(U8(s, 4) & 0x80)) {
        long double vx = FL(o, 0x17c), vz = FL(o, 0x184);
        float sq = (float)(vx * vx + vz * vz);
        uint8_t *cmd = PT(s, 0xc);
        long double q = Math_Sqrtf(sq) / (long double)FL(cmd, 0xc);
        float t;
        S16(s, 0x3e) = (int16_t)U32(cmd, 0x10);
        FL(s, 0x1c) = (float)q;
        if (!(q > 0.0L))
            t = -FLV(s, 0x1c);
        else
            t = FLV(s, 0x1c);
        S16(s, 0x40) = (int16_t)(int32_t)(int64_t)((long double)t * (long double)MEM(float, 0x44d5b0));
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0x80);
    }
    FL(o, 0x26c) = (float)(-(long double)FL(o, 0x184) * (long double)FL(s, 0x1c));
    FL(o, 0x274) = (float)((long double)FL(o, 0x17c) * (long double)FL(s, 0x1c));
    S16(s, 0x3e) = (int16_t)(S16(s, 0x3e) - S16(s, 0x40));
    if (S16(s, 0x3e) <= 0) {
        FL(o, 0x274) = 0.0f;
        FL(o, 0x270) = 0.0f;
        FL(o, 0x26c) = 0.0f;
        OP_DONE(s, 0x18);
    }
}

/* 0x41d140: wait cmd(+8) ticks. Counter is decremented every call, the op ends when it was already <= 0. */
void __cdecl re_StageScr_Wait(uint8_t *o, uint8_t *s)
{
    int16_t c;
    (void)o;
    if (!(U8(s, 4) & 0x80)) {
        S16(s, 8) = (int16_t)U32(PT(s, 0xc), 8);
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0x80);
    }
    c = S16(s, 8);
    S16(s, 8) = (int16_t)(c - 1);
    if (!(c > 0))
        OP_DONE(s, 0x10);
}

/* 0x41d180: move until the object has travelled at least cmd.f(+0xc) from where the op started (squared distance in xz). */
void __cdecl re_StageScr_MoveUntilDist(uint8_t *o, uint8_t *s)
{
    if (!(U8(s, 4) & 0x80)) {
        uint8_t *cmd;
        U32(s, 0x24) = U32(o, 0x8c);
        cmd = PT(s, 0xc);
        U32(s, 0x28) = U32(o, 0x90);
        U32(s, 0x2c) = U32(o, 0x94);
        FL(s, 0x20) = (float)((long double)FL(cmd, 0xc) * (long double)FL(cmd, 0xc));
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0x80);
    }
    {
        long double dx = (long double)FL(o, 0x8c) - (long double)FL(s, 0x24);
        long double dz = (long double)FL(o, 0x94) - (long double)FL(s, 0x2c);
        long double d2 = dx * dx + dz * dz;
        if (d2 >= (long double)FL(s, 0x20))   /* unordered counts as "not reached" */
            OP_DONE(s, 0x10);
    }
}

/* 0x41d200: wait until the stage timer (0x4db8d8) reaches cmd(+8). */
void __cdecl re_StageScr_WaitUntilTimer(uint8_t *o, uint8_t *s)
{
    (void)o;
    if (!(U8(s, 4) & 0x80)) {
        S16(s, 8) = (int16_t)U32(PT(s, 0xc), 8);
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0x80);
    }
    if ((int32_t)S16(s, 8) <= (int32_t)G_STAGE_TIMER)
        OP_DONE(s, 0x10);
}

/* 0x41d250: install per-tick fn tbl_ActorCallbacks_475c60[cmd(+8)] into o->fn (+0x38). */
void __cdecl re_StageScr_SetCallback(uint8_t *o, uint8_t *s)
{
    int32_t i = (int32_t)U32(PT(s, 0xc), 8);
    U32(o, 0x38) = MEM(uint32_t, 0x475c60 + i * 4);
    PT(s, 0xc) = PT(s, 0xc) + 0x10;
}

/* 0x41d280: stop all motion (both velocities = 0), skip an 8-byte command. */
void __cdecl re_StageScr_StopMotion(uint8_t *o, uint8_t *s)
{
    FL(o, 0x180) = 0.0f;
    FL(o, 0x184) = 0.0f;
    FL(o, 0x17c) = 0.0f;
    FL(o, 0x274) = 0.0f;
    FL(o, 0x270) = 0.0f;
    FL(o, 0x26c) = 0.0f;
    PT(s, 0xc) = PT(s, 0xc) + 8;
}

/* 0x41d2c0: like 0x41d200 but marks the state with flag bits 0xc0 and clears with 0x3f. */
void __cdecl re_StageScr_WaitUntilTimerC0(uint8_t *o, uint8_t *s)
{
    (void)o;
    if (!(U8(s, 4) & 0x80)) {
        S16(s, 8) = (int16_t)U32(PT(s, 0xc), 8);
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0xc0);
    }
    if ((int32_t)S16(s, 8) <= (int32_t)G_STAGE_TIMER) {
        U8(s, 4) = (uint8_t)(U8(s, 4) & 0x3f);
        PT(s, 0xc) = PT(s, 0xc) + 0x10;
    }
}

/* 0x41d310: clear the object's active flag (0x80). */
void __cdecl re_StageObj_ClearActive(uint8_t *o)
{
    U32(o, 0) &= 0xffffff7f;
}

/* 0x41d320: fire cue cmd(+8) through 0x431ee0 when non-zero. */
void __cdecl re_StageScr_Cue(uint8_t *o, uint8_t *s)
{
    uint32_t id = U32(PT(s, 0xc), 8);
    (void)o;
    if (id)
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(id);
    PT(s, 0xc) = PT(s, 0xc) + 0x10;
}

/* 0x41d350: move to track point (cmd(+8) - timer) over (cmd.8 - cmd.0x10 - timer) ticks: velocity = delta / ticks (xz). */
void __cdecl re_StageScr_MoveToTrack(uint8_t *o, uint8_t *s)
{
    int16_t c;
    if (!(U8(s, 4) & 0x80)) {
        uint8_t *cmd = PT(s, 0xc);
        uint32_t timer = G_STAGE_TIMER;
        uint32_t c8 = U32(cmd, 8);
        uint8_t *pt = (uint8_t *)(uintptr_t)((uint32_t)(uintptr_t)G_TRACK_TBL + ((c8 - timer) << 4));
        int16_t n = (int16_t)(c8 - U16(cmd, 0x10) - timer);
        long double ld = (long double)(int32_t)n;
        long double x0 = FL(pt, 0), z0 = FL(pt, 8);
        S16(s, 8) = n;
        z0 = z0 - (long double)FL(o, 0x94);
        x0 = x0 - (long double)FL(o, 0x8c);
        FL(o, 0x17c) = (float)(x0 / ld);
        FL(o, 0x184) = (float)(z0 / ld);
        U8(s, 4) = (uint8_t)(U8(s, 4) | 0x80);
    }
    c = S16(s, 8);
    S16(s, 8) = (int16_t)(c - 1);
    if (c == 0)
        OP_DONE(s, 0x18);
}

/* 0x41d430: set velocity (x, y, z) from the three floats at cmd(+0xc/+0x14/+0x1c); skip 0x20 bytes. */
void __cdecl re_StageScr_SetVel(uint8_t *o, uint8_t *s)
{
    uint8_t *cmd = PT(s, 0xc);
    U32(o, 0x17c) = U32(cmd, 0xc);
    U32(o, 0x180) = U32(cmd, 0x14);
    U32(o, 0x184) = U32(cmd, 0x1c);
    PT(s, 0xc) = PT(s, 0xc) + 0x20;
}

/* 0x41d560: put the object on track point o[0x735] (pos x, z), clear rot z and set the cursor (+0x730) to that point. */
void __cdecl re_StageObj_SnapToTrackPoint(uint8_t *o)
{
    uint8_t *pt = G_TRACK_TBL + ((uint32_t)U8(o, 0x735) << 4);
    U32(o, 0x8c) = U32(pt, 0);
    S16(o, 0x27c) = 0;
    U32(o, 0x94) = U32(pt, 8);
    PT(o, 0x730) = pt;
}

/* 0x41d5a0: per-tick track following: while timer + o[0x735] < o[0x736] step to the next track point (cursor +0x730):
 * vel = point delta, pos += vel, yaw (+0x27a) = atan2(dz, dx), pitch (+0x278) = -atan2(|dxz|, dy); when the end is
 * reached switch o->fn to 0x41c2a0. Then fix up limbs, update the facing flag and draw via 0x41d780. */
void __cdecl re_StageObj_StepAlongTrack(uint8_t *o)
{
    uint8_t *cur = PT(o, 0x730);
    uint8_t *prev = cur - 0x10;

    if ((int32_t)U8(o, 0x735) + (int32_t)G_STAGE_TIMER < (int32_t)U16(o, 0x736)) {
        float a, b, c;
        long double dz;
        a = (float)((long double)FL(cur, 0) - (long double)FL(prev, 0));
        FL(o, 0x17c) = a;
        cur = PT(o, 0x730);
        b = (float)((long double)FL(cur, 4) - (long double)FL(prev, 4));
        FL(o, 0x180) = b;
        cur = PT(o, 0x730);
        dz = (long double)FL(cur, 8) - (long double)FL(prev, 8);
        {
            long double nx = (long double)FL(o, 0x8c) + (long double)a;
            long double ny = (long double)FL(o, 0x90) + (long double)b;
            FL(o, 0x184) = (float)dz;
            c = (float)dz;
            FL(o, 0x8c) = (float)nx;
            FL(o, 0x90) = (float)ny;
        }
        {
            long double nz = (long double)FL(o, 0x94) + (long double)c;
            FL(o, 0x94) = (float)nz;
        }
        {
            int16_t yaw = Math_Atan2(c, a);
            float sq = (float)((long double)c * (long double)c + (long double)a * (long double)a);
            S16(o, 0x27a) = yaw;
            {
                float r = (float)Math_Sqrtf(sq);
                int16_t pitch = Math_Atan2(r, b);
                S16(o, 0x278) = (int16_t)-pitch;
            }
        }
        PT(o, 0x730) = PT(o, 0x730) + 0x10;
    }
    if ((int32_t)U8(o, 0x735) + (int32_t)G_STAGE_TIMER == (int32_t)U16(o, 0x736))
        U32(o, 0x38) = 0x41c2a0;
    CALL(void, __cdecl, 0x41c410, (uint8_t *, uint8_t *))(o, o + 0x730);
    CALL(uint32_t, __cdecl, 0x41b030, (uint8_t *))(o);
    CALL(void, __cdecl, 0x41d780, (uint8_t *))(o);
}

/* 0x41d6e0: draw the object: translate to pos, rot Y (+0x27a), X (+0x278), Z (+0x27c), save the matrix at +0x370, then
 * (unless flag 0x40) the main model when mask bit 0 and parts 1..n-1 through 0x41bab0. */
int __cdecl re_StageObj_DrawAll(uint8_t *o)
{
    Mat_Push();
    MAT_TRANSLATE(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    Mat_RotY(S16(o, 0x27a));
    Mat_RotX(S16(o, 0x278));
    Mat_RotZ(S16(o, 0x27c));
    MAT_GET(o + 0x370);
    if (!(U32(o, 0) & 0x40)) {
        if (U32(o, 0x18) & 1)
            DRAW_MODEL(PT(o, 0x3c));
        CALL(void, __cdecl, 0x41bab0, (uint8_t *, uint8_t, uint8_t))(o, 1, (uint8_t)(U8(o, 6) - 1));
    }
    return Mat_Pop();
}

/* 0x41d780: like 0x41d6e0, but parts 1..n-1 whose bit is set in the second mask (+0x1c) are drawn inside the matrix,
 * and the ones whose bit is clear are drawn after the matrix is popped. */
void __cdecl re_StageObj_DrawSplit(uint8_t *o)
{
    uint8_t n;
    Mat_Push();
    MAT_TRANSLATE(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    Mat_RotY(S16(o, 0x27a));
    Mat_RotX(S16(o, 0x278));
    Mat_RotZ(S16(o, 0x27c));
    MAT_GET(o + 0x370);
    if (!(U32(o, 0) & 0x40)) {
        if (U32(o, 0x18) & 1)
            DRAW_MODEL(PT(o, 0x3c));
        n = 1;
        if (U8(o, 6) > n) {
            do {
                if (U32(o, 0x1c) & (1u << (n & 31)))
                    DRAW_PART(o, n);
                n++;
            } while (U8(o, 6) > n);
        }
    }
    Mat_Pop();
    if (!(U32(o, 0) & 0x40)) {
        n = 1;
        if (U8(o, 6) > n) {
            do {
                if (!(U32(o, 0x1c) & (1u << (n & 31))))
                    DRAW_PART(o, n);
                n++;
            } while (U8(o, 6) > n);
        }
    }
}

/* 0x41e090: remember the camera anchor angles (0x4db8b2/b4 -> 0x4db8dc/de) and reset the two view limits to 0x182d. */
void __cdecl re_Camera_SaveAnchorAngles(void)
{
    uint16_t a = MEM(uint16_t, 0x4db8b2);
    uint16_t b = MEM(uint16_t, 0x4db8b4);
    MEM(uint16_t, 0x4db8dc) = a;
    MEM(uint16_t, 0x4db8de) = b;
    MEM(uint16_t, 0x4db8c4) = 0x182d;
    MEM(uint16_t, 0x4db8c6) = 0x182d;
}

/* 0x41e0c0: spawn enemy slot idx (0x5d0-byte records at 0x52bbe0) at pos[3] (raw float bits), heading from
 * table 0x4b5cf8[stage*2 + stageCtx->+0xb], then set its +0xa2 byte to 0x80. */
void __cdecl re_Enemy_SpawnAt(uint8_t idx, const uint32_t *pos)
{
    uint8_t *ctx = g_stageCtx;
    int32_t k = (int32_t)(int8_t)ctx[0xb] + (int32_t)S16(ctx, 0x18) * 2;
    uint16_t rot = MEM(uint16_t, 0x4b5cf8 + k * 2);
    int32_t off = (int32_t)(int8_t)idx * 0x5d0;
    CALL(void, __cdecl, 0x40a9b0, (uint8_t *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))
        ((uint8_t *)0x52bbe0 + off, idx, pos[0], pos[1], pos[2], rot);
    MEM(uint8_t, 0x52bc82 + off) = 0x80;
}
