/* Lane MISC batch misc-b21 (coverage-driven): the hit-marker event handler chain (0x4120c0..0x412360, 0x412440), the
 * CD-audio / MIDI music front end (0x412690..0x412bb0), and the small effect events at 0x412de0..0x413620.
 *
 * Event bodies (EvNode.data, allocated by Event_Alloc): word +0 = effect type (0 = inactive), word +2 = phase,
 * word +0x34 = frame counter.  A handler finishes by clearing word +0 and setting task->state = 2 (reaped).
 * MEM(0x4dcdae) is the "frozen" flag: while it is set the events draw but do not advance. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define FROZEN    MEM(uint8_t, 0x4dcdae)

#define SOUND(c)          CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_SCALE(x,y,z)  CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_MUL(p)        CALL(void, __cdecl, 0x4418a0, (const void *))(p)
#define MAT_ROTY(a)       CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define MAT_DIAG()        CALL(void, __cdecl, 0x40e9e0, (void))()
#define DRAW_OBJECT(p)    CALL(void, __cdecl, 0x4421c0, (uint32_t))(p)
#define EV_ALLOC(n)       CALL(EvNode *, __cdecl, 0x426770, (uint32_t))(n)
#define MIDI_STOP()       CALL(void, __cdecl, 0x4476a0, (void))()

static inline uint32_t FBITS(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* The EXE's own import slots: timeGetTime is virtualised by the harness through the EXE's IAT only, so call these slots
 * (not our DLL's imports). */
#define IAT(ret, args, va) (*(ret (WINAPI **) args)(uintptr_t)(va))
#define X_mciSendCommandA IAT(DWORD, (DWORD, UINT, DWORD_PTR, DWORD_PTR), 0x8074a8)
#define X_timeGetTime     IAT(DWORD, (void), 0x8074ac)
#define X_wsprintfA       IAT(int, (char *, const char *, ...), 0x807458)
#define X_CreateFileA     IAT(HANDLE, (LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE), 0x8072e8)
#define X_CloseHandle     IAT(BOOL, (HANDLE), 0x8072d8)
#define X_SetTimer        IAT(UINT_PTR, (HWND, UINT_PTR, UINT, TIMERPROC), 0x8073e4)
#define X_KillTimer       IAT(BOOL, (HWND, UINT_PTR), 0x8073d8)

static const float k005 = 0.05f, k01 = 0.1f, k012 = 0.12f, k015 = 0.15f, k018 = 0.18f, k02 = 0.2f, k075 = 0.75f;

/* ---------------------------------------------------------------------------------------------------
 * 0x4120c0 HitMarker_Run: the hit-marker task handler.  Body type 10 = flying (lifetime word +4, 0 = gone), 0 = finished
 * (reward the shooter), anything else = sliding recoil. */
void __cdecl re_HitMarker_Run(EvNode *task)
{
    uint8_t *d = task->data;
    uint8_t type = d[0];
    if (type == 10) {
        if (U16(d, 4) == 0) { task->state = 2; return; }
        CALL(void, __cdecl, 0x412110, (void *))(d);
        return;
    }
    if (type == 0) {
        CALL(void, __cdecl, 0x412360, (void *))(d);
        task->state = 2;
        return;
    }
    CALL(void, __cdecl, 0x412220, (void *))(d);
}

/* 0x412110 HitMarker_Fly: while on screen, project the marker (distance scale = focal / camera-z of the matrix) into
 * screen x/y (+0x14/+0x18, lift +0x1c), draw the 3D marker model of this player's table (0x4623d8, 0x14 bytes each)
 * and let both players' guns test for a hit.  Counts the lifetime down unless frozen. */
void __cdecl re_HitMarker_Fly(uint8_t *d)
{
    uint8_t *tbl = (uint8_t *)(uintptr_t)(0x4623d8 + (int32_t)S8(d, 1) * 20);
    if (!FROZEN) U16(d, 4)--;
    if (!CALL(uint8_t, __cdecl, 0x412440, (uint32_t, uint32_t))(U32(d, 8), U32(d, 0x10))) return;
    MAT_PUSH();
    MAT_TRANS(U32(d, 8), U32(d, 0xc), U32(d, 0x10));
    MAT_SCALE(U32(tbl, 0xc), U32(tbl, 0xc), U32(tbl, 0xc));
    MAT_ROTY((int16_t)U16(d, 6));
    DRAW_OBJECT(U32(tbl, 0));
    if (!FROZEN) {
        float c1, c2, c0;                       /* matrix column 2: x, y, z */
        CALL(void, __cdecl, 0x40e9b0, (float *, float *, float *))(&c1, &c2, &c0);
        long double s = (long double)MEM(float, 0x4cf260) / (long double)c0;
        FL(d, 0x14) = (float)((long double)c1 * s);
        FL(d, 0x18) = (float)((long double)c2 * s);
        U16(d, 6) += 0x600;
        FL(d, 0x1c) = (float)(s * (long double)MEM(float, 0x44d334));
        CALL(void, __cdecl, 0x412300, (void *, void *, uint32_t))(d, (void *)0x52b8f0, U32(tbl, 0x10));
        CALL(void, __cdecl, 0x412300, (void *, void *, uint32_t))(d, (void *)0x52b940, U32(tbl, 0x10));
    }
    MAT_POP();
    CALL(void, __cdecl, 0x4122a0, (void *))(d);
}

/* 0x412220 HitMarker_Slide: recoil state: move by the velocity at +0x20/+0x24 (type counts down), draw the sprite
 * {x, y, focal, 1.0} from table 0x4623e0 and the icon. */
void __cdecl re_HitMarker_Slide(uint8_t *d)
{
    uint32_t pos[4];
    if (!FROZEN) {
        long double nx = (long double)FL(d, 0x20) + (long double)FL(d, 0x14);
        long double ny = (long double)FL(d, 0x24) + (long double)FL(d, 0x18);
        FL(d, 0x14) = (float)nx;
        FL(d, 0x18) = (float)ny;
        d[0]--;
    }
    pos[0] = U32(d, 0x14);
    pos[1] = U32(d, 0x18);
    pos[2] = MEM(uint32_t, 0x4cf260);
    pos[3] = 0x3f800000;
    CALL(void, __cdecl, 0x444360, (void *, uint32_t, uint32_t))(pos, MEM(uint32_t, 0x4623e0 + (int32_t)S8(d, 1) * 20), 0);
    CALL(void, __cdecl, 0x4122a0, (void *))(d);
}

/* 0x412360 HitMarker_Collect: the marker expired as a hit for player d[2] (1 = player record 0x4cf1c0, else 0x4cf204).
 * Play the cue of the marker kind, then apply its reward: kind 1 bumps the player's counter (max 9), kinds 2..6 set the
 * player object's +0x3a style (2,1,3,4,5) and refresh its cursor style. */
void __cdecl re_HitMarker_Collect(uint8_t *d)
{
    uint8_t *pl = (uint8_t *)(uintptr_t)0x4cf1c0;
    if (d[2] != 1) pl = (uint8_t *)(uintptr_t)0x4cf204;
    int32_t kind = S8(d, 1);
    SOUND(MEM(uint32_t, 0x462464 + kind * 4));
    kind = S8(d, 1);
    switch (kind) {
    case 1: {
        int8_t v = S8(pl, 2);
        if (v >= 9) return;
        pl[3] = (uint8_t)v;
        pl[2]++;
        return;
    }
    case 2: case 3: case 4: case 5: case 6: {
        static const uint8_t style[5] = { 2, 1, 3, 4, 5 };
        U8(U32(pl, 0xc), 0x3a) = style[kind - 2];
        CALL(void, __cdecl, 0x40d200, (void *))((void *)(uintptr_t)U32(pl, 0xc));
        return;
    }
    default: return;
    }
}

/* 0x412440 World_InFrontOfCamera(x, z): true when the bearing from the camera (0x4db8b0: x +8, z +0x10, yaw +4, fov
 * word +0x14) to (x, z) lies within the view cone.  All angles are 16-bit wrapping. */
uint8_t __cdecl re_Camera_InViewCone(float x, float z)
{
    float dx = (float)((long double)x - (long double)MEM(float, 0x4db8b8));
    float dz = (float)((long double)z - (long double)MEM(float, 0x4db8c0));
    int16_t ang = CALL(int16_t, __cdecl, 0x404e60, (float, float))(dz, dx);
    int32_t t = ((int32_t)MEM(int16_t, 0x4db8c4) + 0x5af) >> 1;
    int16_t half = (int16_t)t;
    if (ang > 0x4000 || ang < (int16_t)0xc000) {
        ang = (int16_t)(ang - 0x8000);
        half = (int16_t)(half - 0x8000);
    }
    int16_t yaw = MEM(int16_t, 0x4db8b4);
    int16_t hi = (int16_t)(yaw + half);
    int16_t lo = (int16_t)(yaw - half);
    if (lo > ang) return 0;
    if (ang > hi) return 0;
    return 1;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412690 Music_Request(id, arg): ids 0x24..0x2c are sound effects (bank 0xa030xx, one per id); otherwise route to the
 * music player.  With the CD device open every id goes to Music_PlayTrack; without it, ids 10..0x18, 2, 3 and 5 stop the
 * music and the rest go to Music_PlayTrack (-> MIDI songs).  Returns what the callee returned. */
int __cdecl re_Music_Request(int16_t id, int16_t arg)
{
    if (id >= 0x24 && id < 0x2d) {
        return CALL(int, __cdecl, 0x438820, (uint32_t))((uint32_t)(((int32_t)id - 0x24) << 8) | 0xa03000ffu);
    }
    if (MEM(uint32_t, 0x46c410) != 0)
        return CALL(int, __cdecl, 0x412780, (int32_t, int32_t, int32_t))(id, id, arg);
    if (!((id > 9 && id < 0x19) || id == 2 || id == 3 || id == 5))
        return CALL(int, __cdecl, 0x412780, (int32_t, int32_t, int32_t))(id, id, arg);
    return CALL(int, __cdecl, 0x412a40, (void))();
}

/* 0x412780 Music_PlayTrack(id, unused, mode): id >= 0x2d plays the MIDI song file named in table 0x46c374 (format 0x46c444, or
 * the fallback format 0x46c438 with prefix 0x455648); id < 0x2d plays CD track `id` through MCI (time format TMSF, from the
 * track start to its length) and, for mode 0xf, arms a loop timer of the track length.  Returns 0 (1 = song file missing). */
int __cdecl re_Music_PlayTrack(int32_t id, int32_t unused, int32_t mode)
{
    (void)unused;
    HWND hwnd = (HWND)(uintptr_t)MEM(uint32_t, 0x52b87c);
    if (id >= 0x2d) {
        char buf[0x100];
        CALL(uint32_t, __cdecl, 0x412a40, (void))();
        const char *name = (const char *)(uintptr_t)MEM(uint32_t, 0x46c374 + id * 4);
        X_wsprintfA(buf, (const char *)0x46c444, name);
        HANDLE h = X_CreateFileA(buf, 0x80000000u, 0, 0, 3, 0x80, 0);
        if (h == INVALID_HANDLE_VALUE) {
            name = (const char *)(uintptr_t)MEM(uint32_t, 0x46c374 + id * 4);
            X_wsprintfA(buf, (const char *)0x46c438, (const char *)0x455648, name);
            h = X_CreateFileA(buf, 0x80000000u, 0, 0, 3, 0x80, 0);
            if (h == INVALID_HANDLE_VALUE) return 1;
        }
        X_CloseHandle(h);
        CALL(void, __cdecl, 0x4475a0, (const char *, int, int))(buf, 1, 1);
        MEM(uint16_t, 0x46c418) = (uint16_t)id;
        return 0;
    }
    MIDI_STOP();
    if (MEM(uint32_t, 0x46c414) == 0) return 0;
    uint32_t dev = MEM(uint32_t, 0x52b47c);
    uint32_t setp[3] = { 0, 0, 0 };           /* MCI_SET_PARMS: time format ms */
    if (X_mciSendCommandA(dev, 0x80d, 0x402, (DWORD_PTR)setp)) return 0;
    uint32_t st[4] = { 0, 0, 1, (uint32_t)id }; /* MCI_STATUS_PARMS: item = length, track = id */
    if (X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x814, 0x112, (DWORD_PTR)st)) return 0;
    setp[1] = 10;                              /* time format TMSF */
    if (X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x80d, 0x402, (DWORD_PTR)setp)) return 0;
    int32_t secs = (int32_t)(st[1] / 1000u);
    int32_t mins = secs / 60;
    uint32_t sec = (uint32_t)(secs - mins * 60) & 0xff;
    uint32_t track = (uint8_t)id;
    uint32_t to = (sec << 16) | (((uint32_t)mins & 0xff) << 8) | track;
    uint32_t play[3] = { 0, track, to };
    MEM(uint16_t, 0x46c418) = (uint16_t)id;
    MEM(uint32_t, 0x46c41c) = to;
    if (X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x806, 0xc, (DWORD_PTR)play)) return 0;
    if (MEM(uint16_t, 0x46c420) != 0) {
        X_KillTimer(hwnd, MEM(uint16_t, 0x46c420));
        MEM(uint16_t, 0x46c420) = 0;
    }
    if (mode == 0xf) {
        MEM(uint32_t, 0x52b474) = st[1];
        MEM(uint16_t, 0x46c420) = (uint16_t)X_SetTimer(hwnd, 1, st[1], 0);
        MEM(uint32_t, 0x52b478) = 1;
        uint32_t now = X_timeGetTime();
        MEM(uint32_t, 0x52b470) = 0;
        MEM(uint32_t, 0x52b46c) = now;
    } else {
        MEM(uint32_t, 0x52b478) = 0;
    }
    return 0;
}

/* 0x412a40 Music_Stop: stop MIDI, pause/stop the CD, forget the current track. */
uint32_t __cdecl re_Music_Stop(void)
{
    MIDI_STOP();
    CALL(uint32_t, __cdecl, 0x412a60, (void))();
    MEM(uint16_t, 0x46c418) = 0;
    return 0;
}

/* 0x412a60 Music_PauseCd: song tracks (>= 0x2d) pause MIDI; a CD track that is playing (status polled twice) is paused with
 * MCI_PAUSE, its loop timer killed and the elapsed play time added to 0x52b470; any other state forgets the track. */
uint32_t __cdecl re_Music_PauseCd(void)
{
    if (MEM(int16_t, 0x46c418) >= 0x2d) {
        CALL(void, __cdecl, 0x447670, (void))();
        return 0;
    }
    if (MEM(uint32_t, 0x46c414) == 0) return 0;
    CALL(uint32_t, __cdecl, 0x412bb0, (void))();
    if (CALL(uint32_t, __cdecl, 0x412bb0, (void))() != 3) {
        MEM(uint16_t, 0x46c418) = 0;
        return 0;
    }
    uint32_t parms = 0;
    X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x809, 0, (DWORD_PTR)&parms);
    if (MEM(uint16_t, 0x46c420) != 0) {
        X_KillTimer((HWND)(uintptr_t)MEM(uint32_t, 0x52b87c), MEM(uint16_t, 0x46c420));
        MEM(uint16_t, 0x46c420) = 0;
        uint32_t now = X_timeGetTime();
        MEM(uint32_t, 0x52b470) += now - MEM(uint32_t, 0x52b46c);
    }
    return 0;
}

/* 0x412b10 Music_Resume: song tracks resume MIDI; CD track >= 2: MCI_PLAY from the current position to the stored end
 * (0x46c41c) and, when looping (0x52b478 == 1), re-arm the timer for the remaining time (length 0x52b474 - played 0x52b470). */
uint32_t __cdecl re_Music_Resume(void)
{
    int16_t trk = MEM(int16_t, 0x46c418);
    if (trk >= 0x2d) {
        CALL(void, __cdecl, 0x447640, (void))();
        return 0;
    }
    if (MEM(uint32_t, 0x46c414) == 0) return 0;
    if (trk < 2) return 0;
    uint32_t play[3] = { 0, 0, MEM(uint32_t, 0x46c41c) };
    X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x806, 8, (DWORD_PTR)play);
    if (MEM(uint32_t, 0x52b478) == 1) {
        uint32_t left = MEM(uint32_t, 0x52b474) - MEM(uint32_t, 0x52b470);
        MEM(uint16_t, 0x46c420) = (uint16_t)X_SetTimer((HWND)(uintptr_t)MEM(uint32_t, 0x52b87c), 1, left, 0);
        MEM(uint32_t, 0x52b46c) = X_timeGetTime();
    }
    return 0;
}

/* 0x412bb0 CdAudio_GetMode: MCI_STATUS mode of the current track mapped to 0 not-ready/record/unknown, 1 stopped or paused,
 * 3 playing, 4 seeking; 0 when the device is not open or the query fails. */
uint32_t __cdecl re_CdAudio_GetMode(void)
{
    uint32_t st[4];
    if (MEM(uint32_t, 0x46c414) == 0) return 0;
    st[0] = 0;
    st[2] = 4;                                 /* MCI_STATUS_MODE */
    st[3] = (uint32_t)(int32_t)MEM(int16_t, 0x46c418);
    if (X_mciSendCommandA(MEM(uint32_t, 0x52b47c), 0x814, 0x112, (DWORD_PTR)st)) return 0;
    switch (st[1] - 0x20c) {
    case 1: return 1;
    case 2: return 3;
    case 4: return 4;
    case 5: return 1;
    default: return 0;
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412de0 Impact_SpawnFlash(x, y, z, scale): 0x3c-byte event (handler 0x412e50) at a position; plays cue 0xa01108ff.
 * A scale of exactly 4.0f gives the task state the "run in phase 10" bit (low nibble kept). */
void __cdecl re_Impact_SpawnFlash(uint32_t x, uint32_t y, uint32_t z, uint32_t scale)
{
    EvNode *task = EV_ALLOC(0x3c);
    if (task == NULL) return;
    uint8_t *d = task->data;
    task->fn = (void (__cdecl *)(EvNode *))0x412e50;
    task->id = 1;
    SOUND(0xa01108ff);
    U16(d, 0) = 5;
    U32(d, 4) = x;
    U32(d, 8) = y;
    U32(d, 0xc) = z;
    U16(d, 0x34) = 0;
    U32(d, 0x10) = scale;
    if (scale == 0x40800000) task->state = (uint8_t)((task->state & 0x0f) | 0x10);
}

/* 0x412e50 Impact_FlashUpdate: 10 frames of a model from table 0x46c480 rising 0.05 per frame, scaled 0.75 * body+0x10. */
void __cdecl re_Impact_FlashUpdate(EvNode *task)
{
    uint8_t *d = task->data;
    if (U16(d, 0x34) >= 0xa) {
        U16(d, 0x34) = 0;
        U16(d, 0) = 0;
        task->state = 2;
        return;
    }
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    float rise = (float)((long double)(uint32_t)U16(d, 0x34) * (long double)k005);
    MAT_PUSH();
    MAT_TRANS(0x3dcccccd, FBITS(rise), 0);
    MAT_PUSH();
    MAT_DIAG();
    float s = (float)((long double)FL(d, 0x10) * (long double)k075);
    MAT_SCALE(FBITS(s), FBITS(s), FBITS(s));
    DRAW_OBJECT(MEM(uint32_t, 0x46c480 + (uint32_t)U16(d, 0x34) * 4));
    MAT_POP(); MAT_POP(); MAT_POP();
    if (FROZEN != 1) U16(d, 0x34)++;
}

/* 0x412f30 Impact_SpawnPuff(x, y, z): 0x3c-byte event (handler 0x412f80) with cue 0xa01108ff. */
void __cdecl re_Impact_SpawnPuff(uint32_t x, uint32_t y, uint32_t z)
{
    EvNode *task = EV_ALLOC(0x3c);
    if (task == NULL) return;
    uint8_t *d = task->data;
    task->fn = (void (__cdecl *)(EvNode *))0x412f80;
    task->id = 1;
    SOUND(0xa01108ff);
    U16(d, 0) = 5;
    U32(d, 4) = x;
    U32(d, 8) = y;
    U32(d, 0xc) = z;
    U16(d, 0x34) = 0;
}

/* 0x412f80 Impact_PuffUpdate: 12 frames of the models in table 0x46c4a8 at scale 0.12. */
void __cdecl re_Impact_PuffUpdate(EvNode *task)
{
    uint8_t *d = task->data;
    if (U16(d, 0x34) >= 0xc) {
        U16(d, 0x34) = 0;
        U16(d, 0) = 0;
        task->state = 2;
        return;
    }
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    MAT_DIAG();
    MAT_SCALE(0x3df5c28f, 0x3df5c28f, 0x3df5c28f);
    DRAW_OBJECT(MEM(uint32_t, 0x46c4a8 + (uint32_t)U16(d, 0x34) * 4));
    MAT_POP();
    if (FROZEN != 1) U16(d, 0x34)++;
}

/* 0x413120 Effect_SpawnE(x, y, z, owner): 0x3c-byte event (handler 0x413180) at a position, following `owner` (a stage
 * object); the model cycle starts at owner+0x82 & 3. */
void __cdecl re_Effect_SpawnE(uint32_t x, uint32_t y, uint32_t z, uint8_t *owner)
{
    EvNode *task = EV_ALLOC(0x3c);
    if (task == NULL) return;
    uint8_t *d = task->data;
    task->fn = (void (__cdecl *)(EvNode *))0x413180;
    task->id = 1;
    U16(d, 0) = 3;
    U32(d, 4) = x;
    U32(d, 8) = y;
    U32(d, 0xc) = z;
    U32(d, 0x30) = (uint32_t)(uintptr_t)owner;
    U16(d, 2) = 1;
    U16(d, 0x34) = 0;
    U32(d, 0x38) = U16(owner, 0x82) & 3;
}

/* 0x413180 Effect_UpdateE: draw one of four models (table 0x46c4d8, cycling) at the position with a per-frame scale from
 * the 12-byte table 0x46c558.  Ends one frame after the owner's first byte becomes 0 (phase 3) or after frame 1. */
void __cdecl re_Effect_UpdateE(EvNode *task)
{
    uint8_t *d = task->data;
    if (*(uint8_t *)(uintptr_t)U32(d, 0x30) == 0) U16(d, 2) = 3;
    MAT_PUSH();
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc));
    MAT_PUSH();
    MAT_DIAG();
    uint32_t k = (U16(d, 0x34) & 3) * 3;
    uint32_t sx = MEM(uint32_t, 0x46c558 + k * 4), sy = MEM(uint32_t, 0x46c55c + k * 4), sz = MEM(uint32_t, 0x46c560 + k * 4);
    MAT_SCALE(sx, sy, sz);
    uint32_t m = U32(d, 0x38);
    DRAW_OBJECT(MEM(uint32_t, 0x46c4d8 + m * 4));
    if (FROZEN != 1) U32(d, 0x38) = (m + 1) & 3;
    MAT_POP();
    MAT_POP();
    if (FROZEN != 1) {
        switch (U16(d, 2)) {
        case 1:
            if (U16(d, 0x34) != 0) U16(d, 2) = 3;
            U16(d, 0x34)++;
            return;
        case 3:
            U16(d, 0) = 0;
            task->state = 2;
            return;
        default: return;
        }
    }
}

/* Shared tail of the three burst updates: draw the model at the body position relative to the owner's (obj, +0x8c) position
 * transformed by `mtx`. */
#define BURST_DRAW_BEGIN(obj, mtx, d) \
    MAT_PUSH(); \
    MAT_TRANS(U32(obj, 0x8c), U32(obj, 0x90), U32(obj, 0x94)); \
    MAT_MUL(mtx); \
    MAT_TRANS(U32(d, 4), U32(d, 8), U32(d, 0xc)); \
    MAT_DIAG(); \
    MAT_SCALE(U32(d, 0x10), U32(d, 0x14), U32(d, 0x18));

/* 0x4132d0 Effect_UpdateA: grow 0.15/frame for 10 frames, hold to frame 14, then spawn the stage-C burst (0x4135b0) and end.
 * Drawn from model table 0x46c4f8 (16 frames in the low nibble of +0x38), hidden with the owner. */
void __cdecl re_Effect_UpdateA(EvNode *task)
{
    uint8_t *d = task->data;
    uint8_t *obj = (uint8_t *)(uintptr_t)U32(d, 0x28);
    uint8_t *mtx = (uint8_t *)(uintptr_t)U32(d, 0x2c);
    if (FROZEN != 1) {
        switch (U16(d, 2)) {
        case 1:
            FL(d, 0x10) = (float)((long double)FL(d, 0x10) + (long double)k015);
            FL(d, 0x14) = (float)((long double)FL(d, 0x14) + (long double)k015);
            FL(d, 0x18) = (float)((long double)FL(d, 0x18) + (long double)k015);
            if (U16(d, 0x34) >= 0xa) U16(d, 2) = 2;
            U16(d, 0x34)++;
            break;
        case 2:
            if (U16(d, 0x34) >= 0xe) U16(d, 2) = 3;
            U16(d, 0x34)++;
            break;
        case 3:
            CALL(void, __cdecl, 0x4135b0, (void *, void *, void *, uint32_t))(obj, mtx, d + 4, U8(d, 0x38) & 0x10);
            U16(d, 0) = 0;
            task->state = 2;
            break;
        default: break;
        }
    }
    if (!(U32(obj, 0) & 0x80)) U16(d, 2) = 3;
    if (!(U32(obj, 0) & 0x40)) {
        BURST_DRAW_BEGIN(obj, mtx, d)
        uint8_t b = U8(d, 0x38) & 0x0f;
        DRAW_OBJECT(MEM(uint32_t, 0x46c4f8 + (uint32_t)b * 4));
        if (FROZEN != 1) {
            b = (uint8_t)((b + 1) & 0x0f);
            U32(d, 0x38) = (U32(d, 0x38) & 0xf0) | b;
        }
        MAT_POP();
    }
}

/* 0x413490 Effect_UpdateB: grow (0.18, 0.12, 0.18) per frame for 5 frames, hold to frame 7, end.  Model table 0x46c538
 * (8 frames in +0x38). */
void __cdecl re_Effect_UpdateB(EvNode *task)
{
    uint8_t *d = task->data;
    uint8_t *mtx = (uint8_t *)(uintptr_t)U32(d, 0x2c);
    uint8_t *obj = (uint8_t *)(uintptr_t)U32(d, 0x28);
    if (FROZEN != 1) {
        switch (U16(d, 2)) {
        case 1:
            FL(d, 0x10) = (float)((long double)FL(d, 0x10) + (long double)k018);
            FL(d, 0x14) = (float)((long double)FL(d, 0x14) + (long double)k012);
            FL(d, 0x18) = (float)((long double)FL(d, 0x18) + (long double)k018);
            if (U16(d, 0x34) >= 5) U16(d, 2) = 2;
            U16(d, 0x34)++;
            break;
        case 2:
            if (U16(d, 0x34) >= 7) U16(d, 2) = 3;
            U16(d, 0x34)++;
            break;
        case 3:
            U16(d, 0) = 0;
            task->state = 2;
            break;
        default: break;
        }
    }
    if (!(U32(obj, 0) & 0x40)) {
        BURST_DRAW_BEGIN(obj, mtx, d)
        uint8_t b = U8(d, 0x38);
        DRAW_OBJECT(MEM(uint32_t, 0x46c538 + (uint32_t)b * 4));
        if (FROZEN != 1) U32(d, 0x38) = (uint8_t)((b + 1) & 7);
        MAT_POP();
    }
}

/* 0x413620 Effect_UpdateC: rise 0.1 and grow 0.2 per frame for 10 frames, sink 0.05 per frame to frame 14, end.  Model
 * tables 0x46c580 / 0x46c5c0 (selected by bit 4 of +0x38), 16 frames in the low nibble. */
void __cdecl re_Effect_UpdateC(EvNode *task)
{
    uint8_t *d = task->data;
    uint8_t *mtx = (uint8_t *)(uintptr_t)U32(d, 0x2c);
    uint8_t *obj = (uint8_t *)(uintptr_t)U32(d, 0x28);
    if (FROZEN != 1) {
        switch (U16(d, 2)) {
        case 1:
            FL(d, 8) = (float)((long double)FL(d, 8) + (long double)k01);
            FL(d, 0x10) = (float)((long double)FL(d, 0x10) + (long double)k02);
            FL(d, 0x14) = (float)((long double)FL(d, 0x14) + (long double)k02);
            FL(d, 0x18) = (float)((long double)FL(d, 0x18) + (long double)k02);
            if (U16(d, 0x34) >= 0xa) U16(d, 2) = 2;
            U16(d, 0x34)++;
            break;
        case 2:
            FL(d, 8) = (float)((long double)FL(d, 8) - (long double)k005);
            if (U16(d, 0x34) >= 0xe) U16(d, 2) = 3;
            U16(d, 0x34)++;
            break;
        case 3:
            U16(d, 0) = 0;
            task->state = 2;
            break;
        default: break;
        }
    }
    if (!(U32(obj, 0) & 0x40)) {
        BURST_DRAW_BEGIN(obj, mtx, d)
        uint8_t b = U8(d, 0x38);
        uint32_t model;
        if (b & 0x10) model = MEM(uint32_t, 0x46c5c0 + (uint32_t)(b & 0x0f) * 4);
        else          model = MEM(uint32_t, 0x46c580 + (uint32_t)b * 4);
        DRAW_OBJECT(model);
        if (FROZEN != 1) U32(d, 0x38) = (U32(d, 0x38) & 0xf0) | (uint8_t)((b + 1) & 0x0f);
        MAT_POP();
    }
}
