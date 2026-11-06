/* Lane MISC batch misc-b23 (coverage-driven): the high-score name-entry screen (0x4181d0..0x418830), the frame-end hook / display
 * flag setters (0x418a10..0x418b50), the three camera-orbit steppers (0x418c30..0x418d40), the enemy debris launcher (0x41a260)
 * and the 0x41a330 / 0x41a3d0 overlay enter/exit pair.
 *
 * Name-entry state (all in .bss):
 *   0x52b150 u8[2]   rank flag per player (0 = outside top 5, 5 = inside)       0x52b152 u8[2]  player active
 *   0x52b154 s8[2]   letter tile under each player's cursor (-1 = none)         0x52b158 float  tile-grid depth (90.0 = settled)
 *   0x52b15c s8[2]   letters typed so far (0..3)                                0x52b167 u8[2][3] typed letters (0x1c = blank)
 *   0x52b15e s8[2]   rank reached (insertion index + 1, 0..10)                  0x52b160 ptr    score table {u32 score, u8 name[3], u8 pad}[10]
 *   0x52b170 u32[10] working sorted score list                                  0x470c9c table of 30 tile positions (12-byte stride, x/y)
 *   0x470e00 table of letter slot positions (8-byte stride, index player*3+slot)
 * Config record pointer *0x786aa0, byte +7 == 1 selects the 2-player skin (object tables 0x470e48 vs 0x470e50). */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))

#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_SCALE(x,y,z)  CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define DRAW_OBJECT(p)    CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define SOUND(c)          CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)

#define CONFIG        MEM(uint8_t *, 0x786aa0)
#define DEPTH         MEM(uint32_t, 0x52b158)         /* tile-grid depth float, handled as raw bits like the original */
#define ACTIVE(p)     MEM(uint8_t, 0x52b152 + (p))
#define SEL(p)        MEM(int8_t, 0x52b154 + (p))
#define COUNT(p)      MEM(int8_t, 0x52b15c + (p))
#define LETTER(i)     MEM(uint8_t, 0x52b168 + (i))     /* i = player*3 + slot */
#define RANK(p)       MEM(int8_t, 0x52b15e + (p))
#define RANKFLAG(p)   MEM(uint8_t, 0x52b150 + (p))
#define SCORE(p)      MEM(uint32_t, 0x4cf1d0 + (p) * 0x44)
#define WORK(i)       MEM(uint32_t, 0x52b170 + (i) * 4)

#define TILE_X(i)     MEM(uint32_t, 0x470c9c + (i) * 12)
#define TILE_Y(i)     MEM(uint32_t, 0x470ca0 + (i) * 12)
#define SLOT_X(i)     MEM(uint32_t, 0x470e00 + (i) * 8)
#define SLOT_Y(i)     MEM(uint32_t, 0x470e04 + (i) * 8)
#define TILE_OBJ(i)   MEM(uint32_t, 0x470c20 + (i) * 4)

/* 0x4183a0 NameEntry_HitTile: does player p's shot hit the sphere at 0x470e30?  (Shot_HitSphere on the player's input port.) */
uint8_t __cdecl re_NameEntry_HitTile(uint8_t p)
{
    uint8_t r = CALL(uint8_t, __cdecl, 0x431df0, (void *, void *))((void *)(uintptr_t)(0x52b8f0 + p * 0x50), (void *)0x470e30);
    return r != 0;
}

/* 0x4183d0 NameEntry_DrawCursor: the cursor object of player p (a shared one when both cursors sit on the same tile in 2P skin). */
void __cdecl re_NameEntry_DrawCursor(uint8_t p)
{
    if (U8(CONFIG, 7) != 1) {
        DRAW_OBJECT(MEM(uint32_t, 0x470e50 + p * 4));
        return;
    }
    if (SEL(0) == SEL(1)) {
        DRAW_OBJECT(0x656bd0);
        return;
    }
    DRAW_OBJECT(MEM(uint32_t, 0x470e48 + p * 4));
}

/* 0x418430 NameEntry_DrawNextSlot: the blinking marker on the next free letter slot of player p. */
void __cdecl re_NameEntry_DrawNextSlot(uint8_t p)
{
    MAT_PUSH();
    int idx = COUNT(p) + p * 3;
    MAT_TRANS(SLOT_X(idx), SLOT_Y(idx), DEPTH);
    if (U8(CONFIG, 7) == 1)
        DRAW_OBJECT(MEM(uint32_t, 0x470e48 + p * 4));
    else
        DRAW_OBJECT(MEM(uint32_t, 0x470e50 + p * 4));
    MAT_POP();
}

/* 0x4185d0 NameEntry_AppendChar: store ch in the next letter slot of player p (the count saturates at 3). */
void __cdecl re_NameEntry_AppendChar(uint8_t p, uint8_t ch)
{
    int8_t c = COUNT(p) + 1;
    COUNT(p) = c;
    if (c <= 3) {
        MEM(uint8_t, 0x52b167 + p * 3 + c) = ch;
        return;
    }
    COUNT(p) = 3;
}

/* 0x418610 NameEntry_DrawLetters: draw the letters player p has typed so far (blank slots skipped). */
void __cdecl re_NameEntry_DrawLetters(uint8_t p)
{
    uint8_t i = 0;
    if (COUNT(p) > 0) {
        do {
            int idx = i + p * 3;
            if (LETTER(idx) != 0x1c) {
                MAT_PUSH();
                MAT_TRANS(SLOT_X(idx), SLOT_Y(idx), DEPTH);
                DRAW_OBJECT(TILE_OBJ(LETTER(idx)));
                MAT_POP();
            }
            i++;
        } while ((int)COUNT(p) > (int)i);
    }
}

/* 0x4184b0 NameEntry_HandleInput: player p pressed fire (port bits 0x52b8fe & 0x52b924 overlap); sel = tile under the cursor
 * (0x1b = delete, 0x1c = blank/space, 0x1d = finish, other = a letter). */
void __cdecl re_NameEntry_HandleInput(uint8_t p, int8_t sel)
{
    if ((MEM(uint16_t, 0x52b924 + p * 0x50) & MEM(uint16_t, 0x52b8fe + p * 0x50)) != 0) {
        if (ACTIVE(p) != 0)
            SOUND(0xa01100ff);
        if (sel >= 0) {
            SOUND(0xa0112fff);
            if (sel == 0x1b) {
                int8_t c = COUNT(p);
                if (c != 0)
                    MEM(uint8_t, 0x52b167 + p * 3 + c) = 0x1c;
                c--;
                COUNT(p) = c;
                if (c < 0)
                    COUNT(p) = 0;
            } else if (sel == 0x1c) {
                int8_t c = COUNT(p) + 1;
                COUNT(p) = c;
                if (c <= 3)
                    MEM(uint8_t, 0x52b167 + p * 3 + c) = 0x1c;
                else
                    COUNT(p) = 3;
            } else if (sel == 0x1d) {
                ACTIVE(p) = 0;
                MEM(uint8_t, 0x44f2d0 + p) = 0;
                CALL(void, __cdecl, 0x40ebc0, (void *))((void *)(uintptr_t)(0x52b8f0 + p * 0x50));
                MEM(uint8_t, 0x4cf1c1 + p * 0x44) = 1;
            } else {
                re_NameEntry_AppendChar(p, (uint8_t)sel);
            }
        }
    }
    if (COUNT(p) != 0)
        re_NameEntry_DrawLetters(p);
}

/* 0x4181d0 NameEntry_Update: per-tick update/draw of the name-entry screen.  Draws the 30 letter tiles (the one under a cursor
 * enlarged while the grid has settled at depth 90.0), then, once settled, handles input and draws markers, typed letters
 * and cursors.  While DEPTH > 90.0 the grid flies in (depth -= 10). */
void __cdecl re_NameEntry_Update(void)
{
    MEM(uint8_t, 0x52b155) = 0xff;
    MEM(uint8_t, 0x52b154) = 0xff;
    for (uint8_t i = 0; i < 0x1e; i++) {
        uint32_t scale = 0x3f800000;
        MAT_PUSH();
        MAT_TRANS(TILE_X(i), TILE_Y(i), DEPTH);
        if (DEPTH == 0x42b40000) {
            for (uint8_t j = 0; j < 2; j++) {
                if (ACTIVE(j) != 0 && re_NameEntry_HitTile(j) == 1) {
                    scale = 0x3f900000;
                    SEL(j) = i;
                }
            }
        }
        MAT_SCALE(scale, scale, 0x3f800000);
        DRAW_OBJECT(TILE_OBJ(i));
        MAT_POP();
    }
    if ((int32_t)DEPTH > 0x42b40000) {
        MEM(float, 0x52b158) = MEM(float, 0x52b158) - MEM(float, 0x44d470);
        return;
    }
    for (uint8_t i = 0; i < 2; i++) {
        re_NameEntry_HandleInput(i, SEL(i));
        if (ACTIVE(i) != 0 && COUNT(i) != 3)
            re_NameEntry_DrawNextSlot(i);
    }
    CALL(void, __cdecl, 0x440df0, (void))();
    for (uint8_t b = 0; b < 2; b++) {
        int8_t s = SEL(b);
        if (s >= 0) {
            MAT_PUSH();
            MAT_TRANS(TILE_X(s), TILE_Y(s), DEPTH);
            re_NameEntry_DrawCursor(b);
            MAT_POP();
        }
    }
}

/* 0x418830 HiScore_InsertSorted: insert player p's score into the descending-sorted working list 0x52b170[10] (shifting the
 * lower entries down, the last one falls off); returns the insertion index + 1 (0..10). */
uint32_t __cdecl re_HiScore_InsertSorted(uint8_t p)
{
    uint32_t v = SCORE(p);
    int8_t i = 8;
    do {
        if (WORK(i) >= v)
            break;
        i--;
    } while (i >= 0);
    for (int j = 8; j >= i + 1; j--)
        WORK(j + 1) = WORK(j);
    WORK(i + 1) = v;
    return (uint32_t)(i + 1);
}

/* 0x418800 NameEntry_SetRankFlag: rank flag of player p = 5 if its rank is >= 5, else 0. */
void __cdecl re_NameEntry_SetRankFlag(uint8_t p)
{
    if ((int)RANK(p) - 5 < 0)
        RANKFLAG(p) = 0;
    else
        RANKFLAG(p) = 5;
}

/* 0x4186b0 NameEntry_Init: load the current score table (skin 1 = 0x786a94, else 0x786a90) into the working list and rank the two
 * players (the better score first); a time bonus of 300 (default 0x96) is set when player 1 misses the table and player 2 makes it. */
void __cdecl re_NameEntry_Init(void)
{
    MEM(uint8_t, 0x52b151) = 0xff;
    MEM(uint8_t, 0x52b150) = 0xff;
    MEM(uint8_t, 0x52b15f) = 0xff;
    MEM(uint8_t, 0x52b164) = 0;
    MEM(uint8_t, 0x52b15e) = 0xff;
    if (U8(CONFIG, 7) == 1)
        MEM(uint32_t, 0x52b160) = MEM(uint32_t, 0x786a94);
    else
        MEM(uint32_t, 0x52b160) = MEM(uint32_t, 0x786a90);
    MEM(uint32_t, 0x4db984) = 0x96;
    for (uint8_t i = 0; i < 10; i++)
        MEM(uint32_t, 0x52b170 + i * 4) = *(uint32_t *)(uintptr_t)(MEM(uint32_t, 0x52b160) + i * 8);
    if (MEM(uint32_t, 0x4cf1d0) < MEM(uint32_t, 0x4cf214)) {
        MEM(uint8_t, 0x52b198) = 1;
        MEM(int8_t, 0x52b15f) = (int8_t)re_HiScore_InsertSorted(1);
        re_NameEntry_SetRankFlag(1);
        if (MEM(uint32_t, 0x52b194) < MEM(uint32_t, 0x4cf1d0)) {
            MEM(uint8_t, 0x52b198) = 3;
            MEM(int8_t, 0x52b15e) = (int8_t)re_HiScore_InsertSorted(0);
            re_NameEntry_SetRankFlag(0);
            if (MEM(int8_t, 0x52b15f) < 5 && MEM(int8_t, 0x52b15e) >= 5)
                MEM(uint32_t, 0x4db984) = 300;
        }
    } else {
        MEM(uint8_t, 0x52b198) = 0;
        MEM(int8_t, 0x52b15e) = (int8_t)re_HiScore_InsertSorted(0);
        re_NameEntry_SetRankFlag(0);
        if (MEM(uint32_t, 0x52b194) < MEM(uint32_t, 0x4cf214)) {
            MEM(uint8_t, 0x52b198) = 2;
            MEM(int8_t, 0x52b15f) = (int8_t)re_HiScore_InsertSorted(1);
            re_NameEntry_SetRankFlag(1);
            if (MEM(int8_t, 0x52b15e) < 5 && MEM(int8_t, 0x52b15f) >= 5)
                MEM(uint32_t, 0x4db984) = 300;
        }
    }
}

/* 0x418a10 Gfx_InitScreen: build the reciprocal table 0x4eb150[0x10000] (1/i, 0 for i = 0), reset the matrix stack, take the
 * window size from the mode table 0x470e70[mode] (u16 w, h), set window + perspective and init the joystick. */
void __cdecl re_Gfx_InitScreen(uint16_t mode)
{
    float *recip = (float *)(uintptr_t)0x4eb150;
    for (uint32_t i = 0; i < 0x10000; i++) {
        if (i == 0)
            recip[i] = 0;
        else
            recip[i] = (float)(1.0L / (long double)i);      /* fild + fdivr: extended divide, rounded at the store */
    }
    CALL(void, __cdecl, 0x441820, (void))();
    uint32_t idx = (uint32_t)mode * 4;
    uint16_t w = MEM(uint16_t, 0x470e70 + idx);
    uint16_t h = MEM(uint16_t, 0x470e72 + idx);
    MEM(uint16_t, 0x4cf250) = w;
    MEM(uint16_t, 0x4cf252) = h;
    MEM(uint16_t, 0x4cf266) = w >> 1;
    MEM(uint16_t, 0x4cf268) = h >> 1;
    CALL(void, __cdecl, 0x442310, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))
        (0, 0, w, h, 0x7fff, w >> 1, h >> 1);
    CALL(void, __cdecl, 0x442060, (uint32_t))(0x2aaa);
    CALL(uint32_t, __cdecl, 0x433310, (void))();
}

/* 0x418ac0 Game_SetFrameEndHook: install the callback that Game_FrameEndHook (0x418ad0) calls. */
void __cdecl re_Game_SetFrameEndHook(uint32_t fn)
{
    MEM(uint32_t, 0x470e6c) = fn;
}

/* 0x418b40 / 0x418b50: flag 0x470e68 on / off. */
void __cdecl re_Flag470e68_Set(void) { MEM(uint32_t, 0x470e68) = 1; }
void __cdecl re_Flag470e68_Clear(void) { MEM(uint32_t, 0x470e68) = 0; }

/* The camera angles are 16-bit, advanced by float steps (angle accumulator at +0x4db92c/+0x4db930) and rounded with +0.5 and
 * __ftol (fistp truncation). */
#define CAM_ANGLE_X   MEM(float, 0x4db92c)
#define CAM_ANGLE_Y   MEM(float, 0x4db930)

/* 0x418c30 Cam_StepLinear: advance both angle accumulators by their step, round to the 16-bit angles at 0x4db8b2/0x4db8b4, and
 * move the camera position 0x4db8b8..c0 by its velocity 0x4db910..18. The sums stay unrounded (extended) into the ftol. */
void __cdecl re_Cam_StepLinear(void)
{
    long double a = (long double)MEM(float, 0x4db92c) + (long double)MEM(float, 0x4db920);
    MEM(float, 0x4db92c) = (float)a;
    int16_t ax = (int16_t)(int64_t)(a + 0.5L);
    long double b = (long double)MEM(float, 0x4db930) + (long double)MEM(float, 0x4db924);
    MEM(int16_t, 0x4db8b2) = ax;
    MEM(float, 0x4db930) = (float)b;
    int16_t bx = (int16_t)(int64_t)(b + 0.5L);
    float px = MEM(float, 0x4db8b8) + MEM(float, 0x4db910);
    float py = MEM(float, 0x4db8bc) + MEM(float, 0x4db914);
    MEM(float, 0x4db8b8) = px;
    MEM(float, 0x4db8bc) = py;
    float pz = MEM(float, 0x4db8c0) + MEM(float, 0x4db918);
    MEM(int16_t, 0x4db8b4) = bx;
    MEM(float, 0x4db8c0) = pz;
}

/* 0x418cb0 Cam_BeginOrbit: angular step = a / n (negated when dir == -1), accumulator = current angle, orbit radius = distance
 * from the pivot (0x470ef4, 0x470ef8) to the camera.  The squared distance is summed unrounded (extended). */
void __cdecl re_Cam_BeginOrbit(int16_t a, uint32_t n, int32_t dir)
{
    float step = (float)((long double)(int)a / (long double)n);
    if (dir == -1)
        step = -step;
    long double dx = (long double)MEM(float, 0x470ef4) - (long double)MEM(float, 0x4db8b8);
    long double dz = (long double)MEM(float, 0x470ef8) - (long double)MEM(float, 0x4db8c0);
    MEM(float, 0x4db924) = step;
    MEM(float, 0x4db930) = (float)(int)MEM(int16_t, 0x4db8b4);
    long double sum = dx * dx + dz * dz;
    float r = (float)Math_Sqrtf((float)sum);
    MEM(float, 0x470ef0) = r;
}

/* 0x418d40 Cam_StepOrbit: advance the angle accumulator, then place the camera on the circle of radius 0x470ef0 around the
 * pivot (0x470ef4, 0x470ef8): x = pivot.x - sin(a) * r, z = pivot.z - cos(a) * r (cos is negated and rounded to float first). */
void __cdecl re_Cam_StepOrbit(void)
{
    long double t = (long double)MEM(float, 0x4db930) + (long double)MEM(float, 0x4db924);
    MEM(float, 0x4db930) = (float)t;
    int32_t ang = (int32_t)(int64_t)(t + 0.5L);
    MEM(int16_t, 0x4db8b4) = (int16_t)ang;
    float nc = (float)(-Math_CosLut((short)ang));
    long double s = -Math_SinLut(MEM(int16_t, 0x4db8b4));
    long double x = s * (long double)MEM(float, 0x470ef0) + (long double)MEM(float, 0x470ef4);
    long double z = (long double)nc * (long double)MEM(float, 0x470ef0) + (long double)MEM(float, 0x470ef8);
    MEM(float, 0x4db8b8) = (float)x;
    MEM(float, 0x4db8c0) = (float)z;
}

/* 0x41a260 Enemy_LaunchDebris: enemy e (+0x4f1 = pending throw kind 1/2, +0x4f2 low bits = armed) spawns a bouncing debris
 * projectile (Prj_Alloc 0x419e70 + Prj_TaskBounce 0x41a150) from the gun attach point of its owner model (+0xd8 -> +0x10). */
void __cdecl re_Enemy_LaunchDebris(void *e)
{
    if (U8(e, 0x4f1) == 0 || U8(e, 0x4f1) == 3)
        return;
    if ((U8(e, 0x4f2) & 3) == 0)
        return;
    EvNode *t = CALL(EvNode *, __cdecl, 0x419e70, (void *))(e);
    if (t == 0)
        return;
    U8(t, 1) = 10;
    U8(e, 0x518) = 1;
    uint8_t *d = t->data;
    uint8_t *tbl = (uint8_t *)(uintptr_t)U32((void *)(uintptr_t)U32(e, 0xd8), 0x10);
    if (U8(e, 0x4f1) == 1) {
        U32(d, 4) = U32(tbl, 0xc);
        U32(d, 0x78) = U32(tbl, 0x14);
    } else if (U8(e, 0x4f1) == 2) {
        U32(d, 4) = U32(tbl, 0x10);
        U32(d, 0x78) = U32(tbl, 0x18);
    }
    U8(e, 0x4f1) = 0;
    CALL(void, __cdecl, 0x40bb50, (void *))(e);
    U32(d, 0x88) = U32(e, 0x4dc);
    if (U8(e, 0x500) != 0xff) {
        if (FL(e, 0x4dc) > FL(e, 0x1c))
            U32(d, 0x88) = U32(e, 0x1c);
    }
    CALL(void, __cdecl, 0x41a0b0, (void *))(d);
    U32(t, 8) = 0x41a150;
}

/* 0x41a330 Mode_InitOverlay: unless 0x40eaa0() says otherwise, reset the overlay render parameters and set flag 0x470e68
 * (the original tail-jumps to 0x418b40 for the last store). */
void __cdecl re_Mode_InitOverlay(void)
{
    if (CALL(int, __cdecl, 0x40eaa0, (void))() != 0)
        return;
    MEM(uint8_t, 0x44f2d4) = 0xff;
    CALL(void, __cdecl, 0x41a6a0, (uint32_t))(0xb);
    CALL(void, __cdecl, 0x437770, (uint32_t, uint32_t))(0x7a6ade, 0x8000);
    CALL(void, __cdecl, 0x4379a0, (uint32_t))(0x1e0001);
    CALL(void, __cdecl, 0x4125e0, (uint32_t, uint32_t, uint32_t, uint32_t))(0x4444eeee, 0x4444eeee, 0x4444eeee, 0x4444eeee);
    CALL(void, __cdecl, 0x4125d0, (uint32_t, uint32_t, uint32_t))(0x30, 2, 0x5e00000);
    CALL(void, __cdecl, 0x437ac0, (uint32_t, uint32_t))(0x3f800000, 0x3f800000);
    CALL(void, __cdecl, 0x4379f0, (uint32_t, uint32_t))(0, 0);
    CALL(void, __cdecl, 0x437ac0, (uint32_t, uint32_t))(0x3f800000, 0x3f800000);
    MEM(uint32_t, 0x470e68) = 1;
}

/* 0x41a3d0 Mode_ExitOverlay: clear flag 0x470e68 and bit 1 of word 0x52b830; 0x40eaa0() is called for its side effects (the
 * original then tail-jumps to a bare `ret` at 0x41a6b0). */
void __cdecl re_Mode_ExitOverlay(void)
{
    MEM(uint32_t, 0x470e68) = 0;
    MEM(uint16_t, 0x52b830) &= 0xfffd;
    CALL(int, __cdecl, 0x40eaa0, (void))();
}
