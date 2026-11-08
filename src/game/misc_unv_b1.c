/* Lane UNV batch unv-b1: 25 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x403aa0..0x403eb0: the "pad cursor" page of the options/continue screen (ports 0/1): cursor sprite choice, cursor
 *    move/commit, trail buffer of the last cursor positions (0x4cfb80 + 0x2a, up to 128 {x,y} byte pairs).
 *  - 0x4092c0..0x409370: the per-port level (1..5) picker of the HUD and its two marker helpers.
 *  - 0x4096f0..0x409c00: per-tick camera steps of the (unused) cutscene scripts; they only differ in the numbers they
 *    feed to Cutscene_Offset (0x424140) / Cutscene_StepTick (0x424380).  0x4097c0 is the orbiting camera of a long scene.
 *  - 0x40b410: draws the ten parts of an object through Mat_Push / Mat_Multiply / R3d_DrawObject / Mat_Pop.
 *  - 0x40bca0, 0x40caf0, 0x40eac0, 0x40eef0: input bit folding, port lazy refresh, 0x30-byte struct copy, join prompt.
 *  - 0x40e520: dialog procedure of the "Virtua Squad 2" two-radio-button box (ids 0x429/0x42a, OK = 1, Cancel = 2).
 *
 * Float code keeps the x87 grouping of the disassembly: long double temporaries, rounded to float where the original stores.
 * Constants are the floats in .rdata (0x44d1a0...).  Not skipped: all 25 are real entries (16-aligned, nothing jumps into
 * their first 5 bytes, checked over the whole .text). */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include "sys.h"

#define SND(code)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                 /* Snd_PlayCode */
#define STEP_TICK()     CALL(int, __cdecl, 0x424380, (void))()                          /* Cutscene_StepTick */
#define CS_OFFSET(a, b, c, d, e) \
    CALL(int, __cdecl, 0x424140, (uint32_t, uint32_t, uint32_t, int32_t, int32_t))((a), (b), (c), (d), (e)) /* Cutscene_Offset */
#define CS_STEP         MEM(int32_t, 0x4db984)       /* cutscene step counter */
#define PORT_OFF(p)     ((uint32_t)(p) * 0x50)       /* InputPort records at 0x52b8f0, 0x50 bytes each */

/* ---------------------------------------------------------------- pad cursor page */

/* 0x403aa0: draw the cursor sprite of the current page (0x786ac3, 0..2) for a port; button +0x2c advances the page, button
 * 0x800 resets it and stores the page's choice (table 0x4519c4) in 0x786ac0[port]. */
void __cdecl re_Mn_PortPick(uint8_t port)
{
    uint32_t p = port;
    Hud_DrawSpriteAt((int16_t)MEM(int8_t, 0x4519d4 + p), 0x44, (const void *)(uintptr_t)MEM(uint32_t, 0x4519c8 + MEM(uint8_t, 0x786ac3) * 4));
    if (MEM(uint8_t, 0x52b91c + PORT_OFF(p)) != 0) {
        SND(0xa01103ff);
        MEM(uint8_t, 0x786ac3)++;
        if (MEM(uint8_t, 0x786ac3) > 2)
            MEM(uint8_t, 0x786ac3) = 0;
    }
    if (MEM(uint8_t, 0x52b8ff + PORT_OFF(p)) & 8) {
        uint8_t page;
        SND(0xa01102ff);
        page = MEM(uint8_t, 0x786ac3);
        MEM(uint8_t, 0x786ac3) = 0;
        MEM(uint8_t, 0x786ac0 + p) = MEM(uint8_t, 0x4519c4 + page);
    }
}

/* 0x403ce0: cursor tick.  The argument is pushed whole to Hud_DrawPortIcon (the callee only looks at its low byte).
 * Button 0x800 = cancel sound, 0x400 = confirm: fold the cursor delta (0x52b914/16) into the position (0x52b904/06), turn the
 * delta into position + screen origin (0x4cf266/68) - (0xb0, 0x78) and recentre the position on (0xb0, 0x78) minus the origin. */
void __cdecl re_Mn_PortCursorTick(uint32_t arg)
{
    uint32_t b;
    uint32_t o;
    uint16_t flags;

    MEM(uint8_t, 0x786ac2) = 0;
    CALL(void, __cdecl, 0x4040c0, (int32_t, uint32_t))(1, arg);
    b = arg & 0xff;
    o = PORT_OFF(b);
    flags = MEM(uint16_t, 0x52b8fe + o);
    if (flags & 0x800) {
        SND(0xa01103ff);
        MEM(uint8_t, 0x786ac0 + b) = 0;
    } else if (flags & 0x400) {
        int16_t sx, sy;
        SND(0xa01102ff);
        MEM(int16_t, 0x52b904 + o) = (int16_t)(MEM(int16_t, 0x52b904 + o) + MEM(int16_t, 0x52b914 + o));
        sy = MEM(int16_t, 0x4cf268);
        MEM(int16_t, 0x52b906 + o) = (int16_t)(MEM(int16_t, 0x52b906 + o) + MEM(int16_t, 0x52b916 + o));
        sx = MEM(int16_t, 0x4cf266);
        MEM(int16_t, 0x52b914 + o) = (int16_t)(MEM(int16_t, 0x52b904 + o) + sx - 0xb0);
        MEM(int16_t, 0x52b916 + o) = (int16_t)(MEM(int16_t, 0x52b906 + o) + sy - 0x78);
        MEM(int16_t, 0x52b904 + o) = (int16_t)(0xb0 - sx);
        MEM(int16_t, 0x52b906 + o) = (int16_t)(0x78 - sy);
        MEM(uint8_t, 0x786ac0 + b) = 0;
    }
    if (g_tickCounter % 64 > 7) {
        Hud_DrawTableSprite((int32_t)(b + 4));
        Hud_DrawTableSprite((int32_t)b);
    }
}

/* 0x403de0: reset a port's cursor to (0x2d, 7) and clear its choice. */
void __cdecl re_Mn_PortCursorReset(uint8_t port)
{
    uint32_t p = port;
    MEM(uint8_t, 0x786ac0 + p) = 0;
    MEM(uint16_t, 0x52b914 + PORT_OFF(p)) = 0x2d;
    MEM(uint16_t, 0x52b916 + PORT_OFF(p)) = 7;
}

/* 0x403e10: restore a port's cursor from the saved pair 0x786ab8[port*4] / 0x786aba[port*4] and clear its choice. */
void __cdecl re_Mn_PortCursorRestore(uint8_t port)
{
    uint32_t p = port;
    uint16_t x = MEM(uint16_t, 0x786ab8 + p * 4);
    uint16_t y;
    MEM(uint8_t, 0x786ac0 + p) = 0;
    y = MEM(uint16_t, 0x786aba + p * 4);
    MEM(uint16_t, 0x52b914 + PORT_OFF(p)) = x;
    MEM(uint16_t, 0x52b916 + PORT_OFF(p)) = y;
}

/* 0x403e50: copy both ports' cursors (0x52b914/16, 0x52b964/66) into the two cursor objects at 0x4cfb70/74 (+0xa, +0xc),
 * clear 0x4cf120 and run the 0x418b50 / 0x43afe0 / 0x418b40 sequence (flag clear, pad reset, flag set). */
void __cdecl re_Mn_PortCursorsCommit(void)
{
    MEM(uint16_t, MEM(uint32_t, 0x4cfb70) + 0xa) = MEM(uint16_t, 0x52b914);
    MEM(uint16_t, MEM(uint32_t, 0x4cfb70) + 0xc) = MEM(uint16_t, 0x52b916);
    MEM(uint16_t, MEM(uint32_t, 0x4cfb74) + 0xa) = MEM(uint16_t, 0x52b964);
    MEM(uint16_t, MEM(uint32_t, 0x4cfb74) + 0xc) = MEM(uint16_t, 0x52b966);
    MEM(uint16_t, 0x4cf120) = 0;
    CALL(void, __cdecl, 0x418b50, (void))();
    CALL(void, __cdecl, 0x43afe0, (void))();
    CALL(void, __cdecl, 0x418b40, (void))();
}

/* 0x403eb0: push the port's cursor (+0x14, +0x16 of the record = 0x52b904/06: x, y) as a byte pair into the trail ring
 * (block 0x4cfb80, pairs at +0x2a, 128 entries) when both lie inside (-0x5d, 0x5c). */
void __cdecl re_Mn_PortTrailPush(uint8_t port)
{
    uint32_t o = PORT_OFF(port);
    int16_t x = MEM(int16_t, 0x52b904 + o);
    if (x >= -0x5c && x < 0x5c && MEM(int16_t, 0x52b906 + o) >= -0x5c && MEM(int16_t, 0x52b906 + o) < 0x5c) {
        MEM(uint8_t, MEM(uint32_t, 0x4cfb80) + 0x2a + (MEM(uint8_t, 0x786ac2) & 0x7f) * 2) = (uint8_t)x;
        MEM(uint8_t, MEM(uint32_t, 0x4cfb80) + 0x2b + (MEM(uint8_t, 0x786ac2) & 0x7f) * 2) = MEM(uint8_t, 0x52b906 + o);
        if (MEM(uint8_t, 0x786ac2) == 0xff)
            MEM(uint8_t, 0x786ac2) = 0x7f;
        MEM(uint8_t, 0x786ac2)++;
    }
}

/* ---------------------------------------------------------------- HUD level picker */

/* 0x4092c0: per-port level in the object 0x4cfb70[port] byte +3: flag 0x400 = +1, 0x200 = -1 (compared as the whole word),
 * clamp 1..5 (a byte: 0 -> 1, then > 5 -> 5; a decrement from 0 wraps to 255 -> 5), copy to 0x52bbd0[port], mark it. */
void __cdecl re_Hud_PortLevelStep(uint16_t port)
{
    uint32_t i = port;
    uint32_t flagsAddr = 0x52b8fe + PORT_OFF(i);
    uint32_t obj;

    if (MEM(uint16_t, flagsAddr) == 0x400)
        MEM(uint8_t, MEM(uint32_t, 0x4cfb70 + i * 4) + 3)++;
    if (MEM(uint16_t, flagsAddr) == 0x200)
        MEM(uint8_t, MEM(uint32_t, 0x4cfb70 + i * 4) + 3)--;
    obj = MEM(uint32_t, 0x4cfb70 + i * 4);
    if (MEM(uint8_t, obj + 3) < 1)
        MEM(uint8_t, obj + 3) = 1;
    obj = MEM(uint32_t, 0x4cfb70 + i * 4);
    if (MEM(uint8_t, obj + 3) > 5)
        MEM(uint8_t, obj + 3) = 5;
    MEM(uint8_t, 0x52bbd0 + i) = MEM(uint8_t, MEM(uint32_t, 0x4cfb70 + i * 4) + 3);
    CALL(void, __cdecl, 0x409340, (uint16_t))(port);
}

/* 0x409340: set the marker flag 0x4ceb84[i] and update the cursor cell (i*30+1, 6, 2) via SprCache_SetCursor.  The first
 * argument is the 16-bit product (imul ax,ax,0x1e; inc ax), upper bits of the pushed dword are stale in the original. */
void __cdecl re_Hud_PortMarkOn(uint16_t i)
{
    MEM(uint8_t, 0x4ceb84 + (uint32_t)i) = 1;
    CALL(void, __cdecl, 0x429900, (int32_t, int32_t, int32_t))((int16_t)(i * 0x1e + 1), 6, 2);
}

/* 0x409370: clear the marker flag and redraw the cell when it was set. */
void __cdecl re_Hud_PortMarkOff(uint16_t i)
{
    if (MEM(uint8_t, 0x4ceb84 + (uint32_t)i) != 0) {
        MEM(uint8_t, 0x4ceb84 + (uint32_t)i) = 0;
        CALL(void, __cdecl, 0x429900, (int32_t, int32_t, int32_t))((int16_t)(i * 0x1e + 1), 6, 2);
    }
}

/* ---------------------------------------------------------------- cutscene camera steps */

/* 0x4096f0: until step 0xcd slide the view (+0x30 on 0x4db8b4, -3 on 0x4db8c4), then step (tail jump in the original). */
int __cdecl re_Cutscene_Step4096f0(void)
{
    if (CS_STEP < 0xcd) {
        MEM(uint16_t, 0x4db8b4) = (uint16_t)(MEM(uint16_t, 0x4db8b4) + 0x30);
        MEM(uint16_t, 0x4db8c4) = (uint16_t)(MEM(uint16_t, 0x4db8c4) - 3);
    }
    return STEP_TICK();
}

/* 0x409720: sound cue at step 100, another when the step ends. */
void __cdecl re_Cutscene_Step409720(void)
{
    if (CS_STEP == 100)
        SND(0xa01b02ff);
    if (STEP_TICK() != 0)
        SND(0xa00003ff);
}

/* 0x409750 / 0x409770 / 0x4097a0 / 0x409af0 / 0x409b10: constant camera offsets.  The float arguments are passed as their
 * bit patterns (pushed dwords). */
int __cdecl re_Cutscene_Offset409750(void)
{
    return CS_OFFSET(0xbd83fb37, 0xbd3f24d9, 0xbdcccccd, 2, -28);
}

int __cdecl re_Cutscene_Offset409770(void)
{
    MEM(uint32_t, 0x4dd178) = 0x293;
    return CS_OFFSET(0x3cca03c5, 0xbb917d6b, 0x3e064452, 0, 6);
}

int __cdecl re_Cutscene_Offset4097a0(void)
{
    return CS_OFFSET(0xbc7ed634, 0xbda3d70a, 0x3aaa64c3, -26, 0);
}

int __cdecl re_Cutscene_Offset409af0(void)
{
    return CS_OFFSET(0xbd1c347f, 0, 0x3b8ad688, 0, 0x18);
}

int __cdecl re_Cutscene_Offset409b10(void)
{
    MEM(uint32_t, 0x4dd178) = 0x1e4d;
    return CS_OFFSET(0x3da3d70a, 0, 0, -2, 0x2e);
}

/* 0x4097c0: orbiting camera of a long scene.  Radius r = 0x536014 (float), angle 0x536010 (u16), sin/cos of the angle give
 * the position; the camera then looks at a fixed point: pitch = atan2(C, A), yaw = -atan2(sqrt(C*C + A*A), B).
 * Step events (0x4db984): 0xa9 cue 5, 0x124 sound from table 0x47fef8[(int8)0x536012], 0x13f cue 0 + sound, 0x14a scene
 * setup, 0x1ae, 0x1f9 start the orbit (r = 30.0, angle 0x4000).  The compare of r against 0x405a7000 is an int compare of
 * the float bits in the original, kept as such. */
void __cdecl re_Cutscene_OrbitCam(void)
{
    static const float kShrinkR = 0.141419753f;     /* 0x44d1a0 */
    static const float kShrinkY = 0.0343145318f;    /* 0x44d1a4 */
    static const float kNear = -1.5f;               /* 0x44d1a8 */
    static const float kFar = -3.5f;                /* 0x44d1ac */
    static const float kCamZ = 484.799988f;         /* 0x44d1b0 */
    static const float kLookX = 1.89999998f;        /* 0x44d1b4 */
    static const float kLookY = -9.05000019f;       /* 0x44d1b8 */
    static const float kLookZ = -485.700012f;       /* 0x44d1bc */
    int32_t step = CS_STEP;
    uint16_t ang;
    float f6, r, l0, l3, a, b, c, rr;

    if (step <= 0x124) {
        if (step == 0x124) {
            SND(MEM(uint32_t, 0x47fef8 + (int32_t)MEM(int8_t, 0x536012) * 4));
        } else if (step == 0xa9) {
            CALL(void, __cdecl, 0x4463d0, (uint32_t))(5);
        }
    } else {
        switch (step) {
        case 0x13f:
            CALL(void, __cdecl, 0x4463d0, (uint32_t))(0);
            SND(0xa01b05ff);
            break;
        case 0x14a:
            MEM(uint32_t, 0x4dd178) = 0x33fd7;
            MEM(uint32_t, 0x4dd1b4) = 0x659620;
            MEM(uint32_t, 0x4dd1dc) = 0x656e00;
            MEM(uint32_t, 0x4dd2b0) = 0x3fba5e35;
            MEM(uint32_t, 0x4dd2b4) = 0xbf010625;
            MEM(uint32_t, 0x4dd1e0) = 0x659630;
            MEM(uint32_t, 0x4dd2b8) = 0;
            MEM(uint32_t, 0x4dd2bc) = 0;
            MEM(uint32_t, 0x4dd2c0) = 0;
            break;
        case 0x1ae:
            MEM(uint32_t, 0x4dd178) = 0x3fd7;
            SND(0xa01b09ff);
            break;
        case 0x1f9:
            MEM(uint32_t, 0x536014) = 0x41f00000;      /* 30.0f */
            MEM(uint16_t, 0x536010) = 0x4000;
            SND(0xa01b04ff);
            break;
        default:
            break;
        }
    }

    if (MEM(int32_t, 0x536014) > 0x405a7000) {
        float nr = (float)((long double)MEM(float, 0x536014) - kShrinkR);
        float ny = (float)((long double)MEM(float, 0x4db8bc) - kShrinkY);
        MEM(float, 0x536014) = nr;
        MEM(float, 0x4db8bc) = ny;
        ang = (uint16_t)(MEM(uint16_t, 0x536010) - 0x88);
    } else {
        ang = MEM(uint16_t, 0x536010);
    }
    f6 = (float)((long double)(CS_STEP < 0x141 ? kNear : kFar) + MEM(float, 0x4dd1ec));
    MEM(uint16_t, 0x536010) = ang;
    r = MEM(float, 0x536014);
    l0 = (float)(Math_SinLut((int16_t)ang) * (long double)r + (long double)f6);
    ang = MEM(uint16_t, 0x536010);
    l3 = (float)(Math_CosLut((int16_t)ang) * (long double)MEM(float, 0x536014) - (long double)kCamZ);
    a = (float)(((long double)f6 + kLookX) - (long double)l0);
    b = (float)((long double)kLookY - (long double)MEM(float, 0x4db8bc));
    c = (float)((long double)kLookZ - (long double)l3);
    MEM(float, 0x4db8b8) = l0;
    MEM(float, 0x4db8c0) = l3;
    MEM(int16_t, 0x4db8b4) = Math_Atan2(c, a);
    rr = (float)Math_Sqrtf((float)((long double)c * c + (long double)a * a));
    MEM(int16_t, 0x4db8b2) = (int16_t)-Math_Atan2(rr, b);

    if (STEP_TICK() != 0) {
        CALL(void, __cdecl, 0x4366a0, (int32_t, int32_t))(2, 3);
        CALL(void, __cdecl, 0x4366a0, (int32_t, int32_t))(2, 2);
        CALL(void, __cdecl, 0x418b30, (void))();
    }
}

/* 0x409b30: steps 0x11 0x41 0x55 0x5f 0x6e play cue 0xa01b0aff and count (0x4dd9c7); every step lifts z by 0.9. */
int __cdecl re_Cutscene_Step409b30(void)
{
    static const float kLift = 0.899999976f;        /* 0x44d1cc */
    switch (CS_STEP) {
    case 0x11: case 0x41: case 0x55: case 0x5f: case 0x6e:
        SND(0xa01b0aff);
        MEM(uint8_t, 0x4dd9c7)++;
        break;
    default:
        break;
    }
    MEM(float, 0x4db8c0) = (float)((long double)MEM(float, 0x4db8c0) + kLift);
    return STEP_TICK();
}

/* 0x409c00: camera of a short scene: for steps > 0x37 only an offset, otherwise fixed placement relative to 0x4dd1ec/f4. */
void __cdecl re_Cutscene_Cam409c00(void)
{
    static const float kDx = 4.4852294921875f;      /* 0x44d1d8 */
    static const float kDz = 1.9535675048828125f;   /* 0x44d1e0 */
    float x, z;

    MEM(uint32_t, 0x52cbdc) = 0x658e10;
    if (CS_STEP > 0x37) {
        CS_OFFSET(0x3b919ef9, 0, 0xbb919ef9, 0, -8);
        return;
    }
    x = (float)((long double)MEM(float, 0x4dd1ec) - kDx);
    z = (float)((long double)MEM(float, 0x4dd1f4) + kDz);
    MEM(float, 0x4db8b8) = x;
    MEM(float, 0x4db8c0) = z;
    MEM(uint16_t, 0x4db8b2) = 0x458;
    MEM(uint32_t, 0x4dd178) = 0xb0001;
    MEM(uint32_t, 0x4dd19c) = 0x6596e0;
    MEM(uint32_t, 0x4db8bc) = 0xc1066650;
    MEM(uint16_t, 0x4db8b4) = 0x50fc;
    if (CS_STEP == 0xf)
        SND(0xa01102ff);
    if (STEP_TICK() != 0)
        MEM(uint16_t, 0x4cf120) = 4;
}

/* ---------------------------------------------------------------- misc */

/* 0x40b410: draw the ten parts of an object: obj+0xd8 -> +8 -> +4 is an array of 10 part objects, the matrix of part i is
 * obj + 0x13c + (int8)0x490a78[i] * 0x30. */
void __cdecl re_Obj_DrawParts40b410(uint8_t *obj)
{
    uint32_t *parts = (uint32_t *)(uintptr_t)MEM(uint32_t, MEM(uint32_t, MEM(uint32_t, (uint32_t)(uintptr_t)obj + 0xd8) + 8) + 4);
    const int8_t *order = (const int8_t *)(uintptr_t)0x490a78;
    int n;

    for (n = 10; n != 0; n--) {
        CALL(int, __cdecl, 0x441a90, (void))();                                           /* Mat_Push */
        CALL(void, __cdecl, 0x4418a0, (const float *))((const float *)(obj + 0x13c + (int32_t)*order * 0x30));
        CALL(void, __cdecl, 0x4421c0, (const void *))((const void *)(uintptr_t)*parts); /* R3d_DrawObject */
        parts++;
        order++;
        CALL(int, __cdecl, 0x441a70, (void))();                                           /* Mat_Pop */
    }
}

/* 0x40bca0: fold two button bytes (a = first stick/pad, b = second) into one nibble:
 *   t1 = ((a << 1) | a) & 0xa,  t2 = ((b >> 1) | b) & 5
 *   result = (t2 & 4) >> 1 | (t1 & 2) << 1 | (t2 & 1) | (t1 & 8)
 * The original returns it in AL only (callers compare the byte with '\n'); the upper bits of EAX are left as they were. */
uint8_t __cdecl re_Input_FoldButtons(uint8_t a, uint8_t b)
{
    uint8_t t1 = (uint8_t)(((uint8_t)(a << 1) | a) & 0xa);
    uint8_t t2 = (uint8_t)(((b >> 1) | b) & 5);
    return (uint8_t)(((t2 & 4) >> 1) | (uint8_t)((t1 & 2) << 1) | (t2 & 1) | (t1 & 8));
}

/* 0x40caf0: for a port record whose byte +1 is 2: its sub-record at +0xc is initialised first when its byte +3 is 0
 * (0x40ebc0), then Input_PortLazyInit refreshes it. */
void __cdecl re_Input_PortRefreshType2(uint8_t *port)
{
    if (port[1] == 2) {
        uint32_t sub = MEM(uint32_t, (uint32_t)(uintptr_t)port + 0xc);
        if (MEM(uint8_t, sub + 3) == 0)
            CALL(void, __cdecl, 0x40ebc0, (uint32_t))(sub);
        CALL(void, __cdecl, 0x40cac0, (uint32_t))(sub);
    }
}

/* 0x40eac0: copy 12 dwords (0x30 bytes) from src to dst, in ascending order. */
void __cdecl re_Mem_Copy30(const uint32_t *src, uint32_t *dst)
{
    int i;
    for (i = 0; i < 12; i++)
        dst[i] = src[i];
}

/* 0x40eef0: join prompt.  Sets the sprite cursor (0x11, 0x18, 1); when neither player port (0x4cf1c0, 0x4cf204) reports
 * "present" (0x40ef60) it draws the blinking prompt 0x4578b0 for the counter 0x4dcdb9, or clears it (0x429ac0).
 * The tail jump to 0x429ac0 is a plain call here (void). */
void __cdecl re_Hud_JoinPrompt(void)
{
    int8_t cnt;

    CALL(void, __cdecl, 0x429900, (int32_t, int32_t, int32_t))(0x11, 0x18, 1);
    if (CALL(int, __cdecl, 0x40ef60, (uint32_t))(0x4cf1c0) != 0)
        return;
    if (CALL(int, __cdecl, 0x40ef60, (uint32_t))(0x4cf204) != 0)
        return;
    cnt = MEM(int8_t, 0x4dcdb9);
    if (cnt <= 0 || g_tickCounter % 16 <= 5) {
        CALL(void, __cdecl, 0x429ac0, (void))();
        return;
    }
    CALL(void, __cdecl, 0x429a20, (uint32_t, uint32_t))(0x4578b0, (uint16_t)(int16_t)(cnt - 1));
}

/* ---------------------------------------------------------------- dialog */

typedef int  (__stdcall *dlg_settext_t)(void *, const char *);
typedef int  (__stdcall *dlg_radio_t)(void *, int, int, int);
typedef int  (__stdcall *dlg_enddlg_t)(void *, int);
#define DLG_IAT(a, T)  ((T)(uintptr_t)MEM(uint32_t, a))

/* 0x40e520: dialog procedure (stdcall, 16 bytes of arguments).  WM_INITDIALOG (0x110): set the title, clear the result 0x459648
 * and the choice 0x4cebc4, check radio 0x429.  WM_COMMAND (0x111): ids 0x429/0x42a select the radio (choice 0/1), IDOK (1)
 * stores choice + 1 and ends the dialog with 1, IDCANCEL (2) stores 0 and ends with 0.  WM_SYSCOMMAND/0x48 return 1
 * (0x48 with wParam == 1 returns -1); every other message returns 0. */
int __stdcall re_Dlg_SquadChoiceProc(void *hwnd, uint32_t msg, uint32_t wparam, uint32_t lparam)
{
    (void)lparam;
    switch (msg) {
    case 0x48:
        if (wparam == 1)
            return -1;
        return 1;
    case 0x110:
        DLG_IAT(0x8073d4, dlg_settext_t)(hwnd, (const char *)(uintptr_t)0x459784);
        MEM(uint32_t, 0x459648) = 0;
        MEM(uint32_t, 0x4cebc4) = 0;
        DLG_IAT(0x807468, dlg_radio_t)(hwnd, 0x429, 0x42a, 0x429);
        return 1;
    case 0x111: {
        uint32_t id = wparam & 0xffff;
        if (id > 0x429) {
            if (id == 0x42a) {
                MEM(uint32_t, 0x4cebc4) = 1;
                DLG_IAT(0x807468, dlg_radio_t)(hwnd, 0x429, 0x42a, 0x42a);
            }
            return 1;
        }
        if (id == 0x429) {
            MEM(uint32_t, 0x4cebc4) = 0;
            DLG_IAT(0x807468, dlg_radio_t)(hwnd, 0x429, 0x42a, 0x429);
            return 1;
        }
        if (id == 1) {
            MEM(uint32_t, 0x459648) = MEM(uint32_t, 0x4cebc4) + 1;
            DLG_IAT(0x807420, dlg_enddlg_t)(hwnd, 1);
            return 1;
        }
        if (id == 2) {
            MEM(uint32_t, 0x459648) = 0;
            DLG_IAT(0x807420, dlg_enddlg_t)(hwnd, 0);
            return 1;
        }
        return 1;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
}
