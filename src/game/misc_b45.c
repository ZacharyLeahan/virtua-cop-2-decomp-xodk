/* Lane MISC batch misc-b45 (proving-ground coverage): 19 functions of the "Proving Ground" (Pk_*) stage-select / stage / finish code
 * (modes 0xb/0xc and the select screens), 0x42b4d0..0x42c480.
 *
 * Plain C (fix-b4); the earlier generator-made asm ports (extract/tmp/b45/gen.py) were replaced after the C proved identical on all 6 recordings.
 * Tail jumps became plain calls (all targets take no arguments).
 *
 *  0x42b4d0 Pk_ModeTick42b4d0 : select-screen tick: bump 0x4d48a8, read pad (0x43a780 / Net_SyncWord 0x41e230), call state fn [0x489c30+state*4]
 *  0x42b510 Pk_ModeSelect     : state 0: draw backdrop/arrows/title, 3D object, left/right/confirm input
 *  0x42b6f0/0x42b730          : slide-out start / tick (state 2)       0x42b880/0x42b8c0: slide-in start / tick (state 4)
 *  0x42ba10/0x42ba40          : zoom start / tick (state 6), loads the chosen stage's parameters from g_pgStgList
 *  0x42bc90 Pk_DrawBackground, 0x42bcd0 Pk_DrawCenteredText (34px glyphs, y=376)
 *  0x42be00 Pk_StageStart, 0x42bee0 Pk_StageTick, 0x42bfd0 Pk_StageEndCheck, 0x42c0e0/0x42c100 finish, 0x42c110/0x42c190 update variants,
 *  0x42c210 Pk_CheckEnd (lives / timeouts / mode change), 0x42c470 Pk_SetDual */
#include <windows.h>
#include "sys.h"

/* absolute call targets in the EXE (indirect calls keep every register untouched) */
#pragma GCC optimize ("excess-precision=standard")
#include <string.h>

#define G32(a)  MEM(uint32_t, a)
#define GI(a)   MEM(int32_t, a)
#define G16(a)  MEM(uint16_t, a)
#define G8(a)   MEM(uint8_t, a)

/* EXE helpers (all cdecl).  Matrix stack = SGL slPushMatrix & co.; floats travel as raw 32-bit words. */
#define DRAW_SPRITE(r, s)    CALL(void, __cdecl, 0x4459d0, (const void *, uint32_t, uint32_t))((const void *)(uintptr_t)(r), (uint32_t)(s), 2)   /* Gfx_DrawSprite */
#define SET_LIGHT(r, g, b)   CALL(void, __cdecl, 0x437bc0, (uint32_t, uint32_t, uint32_t))((r), (g), (b))               /* Gfx_SetLight */
#define SET_PERSP(fov)       CALL(void, __cdecl, 0x442060, (uint32_t))((uint32_t)(uint16_t)(fov))                         /* Gfx_SetPerspective */
#define CAMERA_APPLY(c)      CALL(void, __cdecl, 0x4084b0, (const void *))((const void *)(uintptr_t)(c))                                             /* Camera_ApplyView */
#define MAT_PUSH()           CALL(void, __cdecl, 0x441a90, (void))()
#define MAT_POP()            CALL(void, __cdecl, 0x441a70, (void))()
#define MAT_TRANSLATE(x, y, z) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((x), (y), (z))
#define MAT_ROTX(a)          CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define MAT_ROTY(a)          CALL(void, __cdecl, 0x441c00, (uint32_t))((uint32_t)(uint16_t)(a))
#define MAT_ROTZ(a)          CALL(void, __cdecl, 0x441d00, (uint32_t))(a)
#define DRAW_OBJECT(o)       CALL(void, __cdecl, 0x4422b0, (uint32_t))(o)                                                 /* R3d_DrawObjectAlt */
#define PLAY(code)           CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                                              /* Snd_PlayCode */
#define NET_SYNC(w)          CALL(uint32_t, __cdecl, 0x41e230, (uint32_t))(w)                                             /* Net_SyncWord */
#define READ_PAD(p)          CALL(uint32_t, __cdecl, 0x43a780, (uint32_t))(p)                                             /* Pk_ReadPad */
#define VCALL0(a)            CALL(void, __cdecl, a, (void))()

#define CAMERA          0x4db8b0   /* g_camera: byte 'active' flag at +0, view params after */
#define PG_FRAME        0x4d48a8   /* select-screen frame counter */
#define PG_STATE        0x4d4650   /* select-screen sub-state (index into the table at 0x489c30) */
#define PG_ANIM         0x4d48ac   /* slide / zoom animation frame */
#define PG_SEL          0x4d4690   /* selected stage index */
#define PG_COUNT        0x4d4688   /* number of stages in the list */
#define PG_SPIN         0x4d464c   /* turntable angle (16-bit), advanced 0x16c per tick */
#define PG_OBJS         0x4d4880   /* per-stage 3D object handles (word index = stage) */
#define PG_PATH         0x4d46a0   /* slide path: 12-byte {x,y,z} float triples, 0x1f entries */
#define STG_LIST        0x535700   /* g_pgStgList: array of pointers to stage descriptors */
#define MODE            0x4cf120   /* game mode word */

/* Draw the current select-screen stage object posed at (x,y,z) with the turntable angle: push, translate, RotZ(0), RotY(spin),
 * RotX(0), draw, pop.  x/y/z are raw float words. */
static void pk_draw_posed(uint32_t x, uint32_t y, uint32_t z, uint32_t obj)
{
    MAT_PUSH();
    MAT_TRANSLATE(x, y, z);
    MAT_ROTZ(0);
    MAT_ROTY(G16(PG_SPIN));
    MAT_ROTX(0);
    DRAW_OBJECT(obj);
    MAT_POP();
}

/* Same, with the position taken from entry i of the slide path table. */
static void pk_draw_path(int32_t i, uint32_t obj)
{
    uint32_t *p = (uint32_t *)(PG_PATH + i * 12);
    pk_draw_posed(p[0], p[1], p[2], obj);
}

/* 0x42b4d0: select-screen tick: count the frame, read the pad, fold in the net sync word and run the current state function
 * (table at 0x489c30, entry fetched before the pad/net calls), then spin the turntable. */
void __cdecl re_Pk_ModeTick42b4d0(void)
{
    void (__cdecl *state)(uint32_t);
    G32(PG_FRAME) = G32(PG_FRAME) + 1;
    state = ((void (__cdecl **)(uint32_t))0x489c30)[G32(PG_STATE)];
    state(NET_SYNC(READ_PAD(0x52b8f0)));
    G16(PG_SPIN) += 0x16c;
}

void __cdecl re_Pk_DrawBackground(void);
void __cdecl re_Pk_DrawCenteredText(const char *s);

/* 0x42b510: select state 0 (idle): backdrop, blinking arrows (every other frame, when there is more than one stage), the 3-frame
 * pulsing frame, the stage title, then the stage object on the turntable; pad left/right changes the selection, confirm
 * (0x1010) plays the select sound and starts the zoom state (5). */
void __cdecl re_Pk_ModeSelect(uint32_t pad)
{
    int32_t count;
    re_Pk_DrawBackground();
    if ((G32(PG_FRAME) & 1) && GI(PG_COUNT) > 0) {
        DRAW_SPRITE(0x4b4c78, 0x486260);
        DRAW_SPRITE(0x4b4c88, 0x486250);
    }
    DRAW_SPRITE(0x4b4c68, G32(0x4b4c08 + (GI(PG_FRAME) % 3) * 4));
    re_Pk_DrawCenteredText((const char *)G32(0x4d4660 + G32(PG_SEL) * 4));

    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    pk_draw_posed(G32(0x4d4754), G32(0x4d4758), G32(0x4d475c), G32(PG_OBJS + G32(PG_SEL) * 4));

    count = GI(PG_COUNT);
    if (count > 0 && (pad & 0x808)) {          /* left: previous stage, slide out to the right (state 1) */
        GI(PG_SEL) = GI(PG_SEL) - 1;
        if (GI(PG_SEL) < 0)
            GI(PG_SEL) = count - 1;
        G32(PG_STATE) = 1;
        return;
    }
    if (count > 0 && (pad & 0x404)) {          /* right: next stage (state 3) */
        GI(PG_SEL) = GI(PG_SEL) + 1;
        if (GI(PG_SEL) == count)
            GI(PG_SEL) = 0;
        G32(PG_STATE) = 3;
        return;
    }
    if (pad & 0x1010) {                        /* confirm */
        PLAY(0xa01129ff);
        G32(PG_STATE) = 5;
        if (G32(0x489d8c) != 0) {              /* net link: record which side confirmed (0x10 = player 2 button) */
            if (pad & 0x10)
                G32(0x4d45b4) = (G32(0x489d88) == 0) ? 1 : 0;
            else
                G32(0x4d45b4) = (G32(0x489d88) != 0) ? 1 : 0;
        } else {
            G32(0x4d45b4) = 0;
        }
    }
}

/* 0x42b730: slide-out tick (state 2): the old stage object slides away along the path table while the next one slides in
 * from path index anim+15 (clamped to 0x1e); after 15 frames back to the idle state. */
void __cdecl re_Pk_SlideOutTick(void)
{
    int32_t i;
    re_Pk_DrawBackground();
    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    i = GI(PG_ANIM);
    if (i > 0xf)
        i = 0xf;
    pk_draw_path(i, G32(PG_OBJS + G32(PG_SEL) * 4));
    i = GI(PG_ANIM) + 0xf;
    if (i > 0x1e)
        i = 0x1e;
    /* the incoming object: the next stage's, or the first one when the selection is the last */
    pk_draw_path(i, (GI(PG_COUNT) - GI(PG_SEL) == 1) ? G32(PG_OBJS) : G32(PG_OBJS + 4 + G32(PG_SEL) * 4));
    GI(PG_ANIM) = GI(PG_ANIM) + 1;
    if (GI(PG_ANIM) >= 0xf)
        G32(PG_STATE) = 0;
}

/* 0x42b6f0: start of the slide-out: reset the animation, enter state 2, draw the first frame, play the slide sound. */
void __cdecl re_Pk_SlideOutStart(uint32_t pad)
{
    (void)pad;
    G32(PG_ANIM) = 0;
    re_Pk_DrawBackground();
    G32(PG_STATE) = 2;
    re_Pk_SlideOutTick();
    PLAY(0xa01103ff);
}

/* 0x42b8c0: slide-in tick (state 4): mirror of the slide-out, the current object slides in along the path read backwards while
 * the previous stage's object slides out. */
void __cdecl re_Pk_SlideInTick(void)
{
    int32_t i;
    re_Pk_DrawBackground();
    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    i = 0x1e - GI(PG_ANIM);
    if (i < 0xf)
        i = 0xf;
    pk_draw_path(i, G32(PG_OBJS + G32(PG_SEL) * 4));
    i = 0xf - GI(PG_ANIM);
    if (i < 0)
        i = 0;
    /* the outgoing object: the previous stage's, or the last one when the selection is the first */
    pk_draw_path(i, (G32(PG_SEL) == 0) ? G32(PG_OBJS - 4 + G32(PG_COUNT) * 4) : G32(PG_OBJS - 4 + G32(PG_SEL) * 4));
    GI(PG_ANIM) = GI(PG_ANIM) + 1;
    if (GI(PG_ANIM) >= 0xf)
        G32(PG_STATE) = 0;
}

/* 0x42b880: start of the slide-in (state 4). */
void __cdecl re_Pk_SlideInStart(uint32_t pad)
{
    (void)pad;
    G32(PG_ANIM) = 0;
    re_Pk_DrawBackground();
    G32(PG_STATE) = 4;
    re_Pk_SlideInTick();
    PLAY(0xa01103ff);
}

/* 0x42ba40: zoom tick (state 6): fade the light up (5 per frame, max 0xff), zoom the field of view from the saved value
 * (0x4db8c6) to 0x38e over 0x33 frames and draw the chosen stage's object.  On the last frame load the stage descriptor
 * (g_pgStgList[sel]) into the stage globals, upload its texture and copy its four 10-byte records, then enter mode 4. */
void __cdecl re_Pk_ZoomTick(void)
{
    uint32_t cnt = G32(PG_ANIM);
    int16_t light = (int16_t)(cnt * 5);
    uint32_t stg, rec, *list;
    int i;
    static const uint32_t dst[4] = { 0x4d4520, 0x4d4530, 0x4d4630, 0x4d4620 };

    if (light > 0xff)
        light = 0xff;
    SET_LIGHT((uint32_t)(uint16_t)light, (uint32_t)(uint16_t)light, (uint32_t)(uint16_t)light);
    G16(0x4db8c4) = (uint16_t)(G16(0x4db8c6) + (int16_t)(((0x38e - (int16_t)G16(0x4db8c6)) * GI(PG_ANIM)) / 0x33));
    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    pk_draw_posed(G32(0x4d4754), G32(0x4d4758), G32(0x4d475c), G32(PG_OBJS + G32(PG_SEL) * 4));
    GI(PG_ANIM) = GI(PG_ANIM) + 1;
    if (GI(PG_ANIM) <= 0x33)
        return;

    stg = G32(STG_LIST + G32(PG_SEL) * 4);
    G32(0x4d4604) = G32(stg + 0x10);
    G32(0x4d4554) = G32(stg + 0x18);
    G32(0x4d468c) = G32(stg + 0x08);
    G32(0x4d48b0) = G32(stg + 0x0c);
    G32(0x4d4654) = G32(stg + 0x14);
    G32(0x4d454c) = G32(stg + 0x1c);
    G32(0x4d45fc) = G32(stg + 0x20);
    G16(0x4d45d0) = G16(stg + 0x24);
    G16(0x4d45de) = G16(stg + 0x26);
    G16(0x4d45dc) = G16(stg + 0x28);
    G16(0x4d45f0) = G16(stg + 0x2a);
    G16(0x4d45ee) = G16(stg + 0x2c);
    G16(0x4d45ec) = G16(stg + 0x2e);
    CALL(void, __cdecl, 0x40a8c0, (uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))
        (G32(stg + 0x30), G32(stg + 0x34), G32(stg + 0x38), G32(stg + 0x3c), G32(stg + 0x40), 2);   /* Tex_UploadFromMemory */
    list = (uint32_t *)G32(G32(STG_LIST + G32(PG_SEL) * 4) + 0x44);
    G32(0x4d45e8) = (uint32_t)list;
    for (i = 0; i < 4; i++) {                  /* four {dword, dword, word} records */
        rec = list[i];
        G32(dst[i])     = G32(rec);
        G32(dst[i] + 4) = G32(rec + 4);
        G16(dst[i] + 8) = G16(rec + 8);
    }
    G32(0x4d45c0) = 0;
    G32(0x4d4560) = 0;
    G32(0x4d4588) = 0;
    G32(0x4d4578) = 0;
    G32(0x4d45a0) = 0;
    G32(0x4d45a4) = 0;
    G32(0x4d4614) = 0;
    G16(MODE) = 4;
    G32(0x4d45d8) = 0;
}

/* 0x42ba10: start of the zoom (state 6). */
void __cdecl re_Pk_ZoomStart(uint32_t pad)
{
    (void)pad;
    G32(PG_ANIM) = 0;
    G32(PG_STATE) = 6;
    re_Pk_ZoomTick();
}

/* 0x42bc90: the select-screen backdrop; the sprite variant depends on a flag byte at (*0x786aa0)+1. */
void __cdecl re_Pk_DrawBackground(void)
{
    DRAW_SPRITE(0x489c20, G8(G32(0x786aa0) + 1) ? 0x485cf0 : 0x485ce0);
}

/* 0x42bcd0: draw a string centred on x=320 at y=376..410, one 34-pixel glyph sprite per character (sprite table 0x489a20,
 * indexed by char, ASCII only; zero entries are skipped). */
void __cdecl re_Pk_DrawCenteredText(const char *s)
{
    uint32_t len = CALL(uint32_t, __stdcall, G32(0x80731c), (const char *))(s);   /* lstrlenA via the IAT */
    uint32_t x = (0x280 - len * 0x22) >> 1;
    uint32_t i;
    for (i = 0; i < len; i++, x += 0x22) {
        uint8_t ch = (uint8_t)s[i];
        float r[4];
        if (ch >= 0x80 || G32(0x489a20 + ch * 4) == 0)
            continue;
        r[0] = (float)x;
        r[1] = 376.0f;
        r[2] = (float)(x + 0x22);
        r[3] = 410.0f;
        DRAW_SPRITE(r, G32(0x489a20 + ch * 4));
    }
}

/* 0x42c110: stage update used while finishing (no enemy/scene-event steps). */
void __cdecl re_Pk_UpdateFinish(void)
{
    G8(0x4dcdae) = 1;
    VCALL0(0x403730);
    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    VCALL0(0x440cd0);
    VCALL0(0x41b340);
    VCALL0(0x40b510);
    VCALL0(0x41bfe0);      /* Task_RunPhase10 */
    VCALL0(0x416920);
    VCALL0(0x425b10);
    VCALL0(0x41c010);      /* Task_RunPhase20 */
    VCALL0(0x440df0);
    VCALL0(0x401f10);      /* Stage_TimedEvents */
    VCALL0(0x431920);
    VCALL0(0x401000);
    VCALL0(0x4010d0);
    VCALL0(0x42db10);
    VCALL0(0x40d300);
    VCALL0(0x4013f0);
}

/* 0x42c190: stage update used while idle (scene events but no finish steps). */
void __cdecl re_Pk_UpdateIdle(void)
{
    G8(0x4dcdae) = 1;
    VCALL0(0x403730);
    SET_PERSP(G16(0x4db8c4));
    CAMERA_APPLY(CAMERA);
    VCALL0(0x440cd0);
    VCALL0(0x41ad60);
    VCALL0(0x41af70);
    VCALL0(0x40b510);
    VCALL0(0x42a2f0);      /* SceneEvent_Update */
    VCALL0(0x42a940);
    VCALL0(0x41bfe0);      /* Task_RunPhase10 */
    VCALL0(0x416920);
    VCALL0(0x425b10);
    VCALL0(0x41c010);      /* Task_RunPhase20 */
    VCALL0(0x440df0);
    VCALL0(0x401f10);      /* Stage_TimedEvents */
    VCALL0(0x401000);
    VCALL0(0x4010d0);
    VCALL0(0x42db10);
    VCALL0(0x40d300);
}

/* 0x42c210: per-tick end conditions of a Proving Ground stage: latch the two pad flags, count lives lost (0x400000 bit of
 * the port-1 word / both 0x300000 bits), tick the stage timer (0x4d453c lives in the caller) and pick the next mode
 * (0xc = restart the actors, 0xe = timeout, 0x10 = life lost, 0x12/0x14 = abort). */
void __cdecl re_Pk_CheckEnd(void)
{
    uint32_t died;
    G32(0x4d45e4) = (G32(0x4dd14c) & 0x1000000) != 0;
    if (G32(0x4dd14c) & 0x2000000) {
        G32(0x4d45b0) = 1;
        G32(0x4d45a4)++;
    } else {
        G32(0x4d45b0) = 0;
    }
    if (G32(0x4d4510) != 0) {
        G16(MODE) = G32(0x4d4648) ? 0x14 : 0x12;
        return;
    }
    if (G32(0x4d4550) != 0)
        return;

    died = G32(0x4dd14c) & 0x400000;
    if (died) {
        GI(0x4d4564)--;
        G32(0x4d4578)++;
        G16(MODE) = 0x10;
    }
    if ((G32(0x4dd148) & 0x300000) == 0x300000) {
        GI(0x4d4564)--;
        G32(0x4d4578)++;
    }
    if ((G32(0x4dd14c) & 0x300000) == 0x300000) {
        GI(0x4d458c)--;
        G32(0x4d45a0)++;
    }
    if (GI(0x4d4564) <= 0 || GI(0x4d458c) <= 0) {
        G32(0x4d4648) = 1;
        G32(0x4d4550) = 1;
    }
    if (G32(0x4d4548) != 0)
        G32(0x4d4548)--;
    if (G32(0x4d4514) != 0)
        G32(0x4d4548) = 0x14;
    if (died)
        return;

    if (G32(0x4d4644) != 0) {                  /* restart: re-arm the surviving player actor, kill the rest */
        uint32_t a;
        for (a = 0x52bbe0; a < 0x52f600; a += 0x5d0) {
            if (G8(a) == 0)
                continue;
            if (G8(a + 0x4ce) == 7) {
                uint32_t cam = G32(0x4cf164);
                G8(cam + 1) = 1;
                G8(G32(0x4cf164) + 2) = G8(a + 1);
                G32(G32(0x4cf164) + 0x2c) = a;
                G8(a + 0x590) = 1;
                G8(CAMERA) = 1;
                G16(0x4db8e4) = 0;
                G16(0x4db8e2) = 0;
                G32(0x4db8ec) = 0x408820;
                CALL(void, __cdecl, 0x4089c0, (uint32_t, uint32_t))(a, 0);       /* Camera_StartTracking */
            } else {
                G8(a) = 0;
                G8(G32(a + 0x5c8)) = 0;
                G8(G32(a + 0x5c8) + 1) = 0xff;
            }
        }
        G32(0x4d45d8)++;
        G32(0x4d4644) = 0;
        G16(MODE) = 0xc;
        return;
    }
    if (G32(0x4d4544) == 0) {
        GI(0x4d453c)--;
        if (GI(0x4d453c) <= 0)
            G16(MODE) = 0xe;
    }
    if ((G32(0x4dd148) & 0x800000) && (G32(0x4dd14c) & 0x800000))
        G16(MODE) = 0x12;
}

/* 0x42bee0: one Proving Ground stage tick: toggle-pad check, then the full world update (odd frames after the stage has
 * ended use the shorter finish update), then net sync, end checks and the frame-end hook. */
void __cdecl re_Pk_StageTick(void)
{
    G8(0x4dcdae) = 0;
    G32(0x4d4514) = 0;
    G32(0x4dcdb4)++;
    VCALL0(0x42c520);      /* Pk_ToggleModeOnPad */
    VCALL0(0x40c7d0);
    if (!(G32(0x4dcdb4) & 1) && G32(0x4d4648) != 0) {
        SET_PERSP(G16(0x4db8c4));
        CAMERA_APPLY(CAMERA);
    } else if ((G32(0x4dcdb4) & 1) && G32(0x4d4648) != 0) {
        re_Pk_UpdateFinish();
        goto tail;
    } else {
        CALL(void, __cdecl, 0x429790, (const void *))(CAMERA);               /* Camera_UpdateNoRail */
    }
    VCALL0(0x440cd0);
    VCALL0(0x41ad60);
    VCALL0(0x41af70);
    VCALL0(0x417d70);
    VCALL0(0x4146b0);
    VCALL0(0x414b10);      /* Enemy_UpdateAll */
    VCALL0(0x42a2f0);      /* SceneEvent_Update */
    VCALL0(0x42a940);
    VCALL0(0x41bfe0);      /* Task_RunPhase10 */
    VCALL0(0x416920);
    VCALL0(0x425b10);
    VCALL0(0x41c010);      /* Task_RunPhase20 */
    VCALL0(0x440df0);
    VCALL0(0x401f10);      /* Stage_TimedEvents */
    VCALL0(0x431920);
    VCALL0(0x401000);
    VCALL0(0x4010d0);
    VCALL0(0x401340);
    VCALL0(0x42c4d0);      /* Pk_DrawHudRect */
    VCALL0(0x42db10);
    VCALL0(0x40d300);
    VCALL0(0x4013f0);
    VCALL0(0x401420);
    VCALL0(0x4014f0);
tail:
    VCALL0(0x41e410);      /* Net_SyncKind3 */
    re_Pk_CheckEnd();
    VCALL0(0x418ad0);      /* Game_FrameEndHook (was a tail jump) */
}

/* 0x42be00: start of a Proving Ground stage: clear the frame counter and light, init the stage, load the start camera
 * (position from the 12-byte table 0x4d4600, angles/fov from the 8-byte table 0x4d4518, both indexed by the chosen marker 0x4d45b8),
 * reset the timer to 150 and enter mode 0xb, then run the first tick. */
void __cdecl re_Pk_StageStart(void)
{
    uint32_t idx, p, q;
    G32(0x4dcdb4) = 0;
    SET_LIGHT(0, 0, 0);
    G8(0x4dcdd9) = 0xff;
    CALL(void, __cdecl, 0x417a20, (uint32_t))(G32(0x4d4564));
    VCALL0(0x413950);
    VCALL0(0x40a990);
    VCALL0(0x42dab0);
    idx = G32(0x4d45b8);
    p = G32(0x4d4600) + idx * 12;
    G32(0x4db8b8) = G32(p);
    G32(0x4db8bc) = G32(p + 4);
    G32(0x4db8c0) = G32(p + 8);
    q = G32(0x4d4518) + G32(0x4d45b8) * 8;
    G16(0x4db8b4) = G16(q);
    G16(0x4db8b2) = G16(q + 2);
    G16(0x4db8c4) = G16(q + 4);
    G32(0x4d453c) = 0x96;
    G32(0x4d4648) = 0;
    G32(0x4d4550) = 0;
    G32(0x4dd148) = 0;
    G32(0x4dd14c) = 0;
    G16(MODE) = 0xb;
    G16(0x4db8c6) = G16(0x4db8c4);
    G16(0x4db8dc) = G16(0x4db8b2);
    G16(0x4db8de) = G16(0x4db8b4);
    re_Pk_StageTick();
}

/* 0x42bfd0: the stage ended (mode 0xd): flag the end, sync, and charge a life to whoever lost (bit 0x400000 of the port words,
 * or both 0x300000 bits), then run the common end checks. */
void __cdecl re_Pk_StageEndCheck(void)
{
    G16(MODE) = 0xd;
    G32(0x4d45bc) = 1;
    G32(0x4d4544) = 1;
    G32(0x4d4550) = 1;
    VCALL0(0x41e410);
    if (G32(0x4dd148) & 0x400000) {
        GI(0x4d458c)--;
        G32(0x4d45a0)++;
        G8(0x4dcdae) = 0;
        G16(MODE) = 0xb;
    }
    if (G32(0x4dd14c) & 0x400000) {
        GI(0x4d4564)--;
        G32(0x4d4578)++;
        G16(MODE) = 0x10;
    }
    if ((G32(0x4dd148) & 0x300000) == 0x300000) {
        GI(0x4d4564)--;
        G32(0x4d4578)++;
    }
    if ((G32(0x4dd14c) & 0x300000) == 0x300000) {
        GI(0x4d458c)--;
        G32(0x4d45a0)++;
    }
    if (GI(0x4d4564) <= 0 || GI(0x4d458c) <= 0) {
        G32(0x4d4648) = 1;
        G32(0x4d4550) = 1;
    }
    re_Pk_CheckEnd();
}

/* 0x42c100: finish tick: the finish update, net sync, end checks. */
void __cdecl re_Pk_FinishTick(void)
{
    re_Pk_UpdateFinish();
    VCALL0(0x41e410);
    re_Pk_CheckEnd();
}

/* 0x42c0e0: start of the finish (mode 0xf). */
void __cdecl re_Pk_FinishStart(void)
{
    G16(MODE) = 0xf;
    G32(0x4d45c8) = 1;
    G32(0x4d4544) = 1;
    re_Pk_FinishTick();
}

/* 0x42c470: store one value in both dual-player slots. */
void __cdecl re_Pk_SetDual(uint32_t v)
{
    G32(0x4d4590) = v;
    G32(0x4d4594) = v;
}
