/* Lane MISC batch misc-b47 (proving-ground coverage): 19 functions that only run in the Proving Ground recording.
 *
 *  - 0x43a810/0x43a870: pad -> direction/button bit mask, and the four button-help sprites of the Pk menu.
 *  - 0x43ce20..0x43d5d3: the Proving Ground results screen. 0x43ce20 sets it up and tail-jumps to 0x43cee0 (Ghidra folded the
 *    two into one function; both are hooked here). 0x43cee0 runs one frame: until the net sync is done it draws, afterwards it
 *    dispatches through the 5-entry state table at 0x4b7388 ((pad bits ^ Net_SyncWord) -> handler); 0x43cf30 / 0x43d0a0 are the
 *    first two handlers. The rest are draw helpers built on Gfx_DrawSprite (rect*, attr*, 2|3).
 *  - 0x440f70: copy two timer words and clear two shorts.
 *  - 0x447330..0x447670: MIDS song player (midiStream* through the EXE's IAT slots 0x807480..0x80749c).
 * Every function is clean C. Draw rects are float{x0,y0,x1,y1}; the digit helpers keep the original's float order. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define MEM32(a)  MEM(int32_t, a)
#define U32(a)    MEM(uint32_t, a)
#define DRAW(r, s, n) Gfx_DrawSprite((const float *)(r), (const uint16_t *)(uintptr_t)(s), (n))
#define LANG_B()  (*(uint8_t *)(uintptr_t)(MEM32(0x786aa0) + 1))   /* byte 1 of the config block: selects the A/B sprite set */

typedef int  (__cdecl *fn_ii)(int);
typedef void (__cdecl *fn_v)(void);

/* 0x43a810 Pk_PadDirBits: stick/pad state -> bit mask. +0x22 (signed) beyond +-3: 1 / 2, else +0x20: 4 / 8; then buttons in
 * +0xe: 0xc00 -> 0x10, else 0x100 -> 0x20 */
int __cdecl re_Pk_PadDirBits(const uint8_t *pad)
{
    int bits = 0;
    int16_t y = *(const int16_t *)(pad + 0x22), x = *(const int16_t *)(pad + 0x20);
    uint16_t b = *(const uint16_t *)(pad + 0xe);
    if (y > 3) bits = 1;
    else if (y < -3) bits = 2;
    else if (x > 3) bits = 4;
    else if (x < -3) bits = 8;
    if (b & 0xc00) bits |= 0x10;
    else if (b & 0x100) bits |= 0x20;
    return bits;
}

/* 0x43a870 Pk_DrawPadHelp: four sprites (set chosen by byte 1 of the config block) */
void __cdecl re_Pk_DrawPadHelp(void)
{
    int b = LANG_B() != 0;
    DRAW(0x4b4c28, b ? 0x485c80 : 0x485c70, 2);
    DRAW(0x4b4c48, b ? 0x485c60 : 0x485c50, 2);
    DRAW(0x4b4c58, b ? 0x485c40 : 0x485c30, 2);
    DRAW(0x4b4c38, b ? 0x485ca0 : 0x485c90, 2);
}

/* 0x43ce20 Pk_ResultsInit: clear light/back colour/sprite cache, pick the title sprite for the winner of each side
 * (a side whose state is 2 counts one more win), set the results state, then tail-jump into the frame function. */
__attribute__((optimize("optimize-sibling-calls")))
void __cdecl re_Pk_ResultsInit(void)
{
    Gfx_SetLight(0, 0, 0);
    Gfx_SetBackColor(0, 0, 0);
    ((fn_v)(uintptr_t)0x429b20)();
    MEM32(0x4cf920) = 0x96;
    MEM32(0x4cf918) = 0;
    if (MEM32(0x4d4560) == 2) {
        MEM32(0x4cf918) = LANG_B() ? 0x486440 : 0x486430;
        MEM32(0x4d4574)++;
    }
    if (MEM32(0x4d4588) == 2) {
        MEM32(0x4cf918) = LANG_B() ? 0x486460 : 0x486450;
        MEM32(0x4d459c)++;
    }
    MEM32(0x4cf920) = 0x1e;
    MEM(uint16_t, 0x4cf120) = 0x17;
    MEM32(0x4cf924) = 0;
    MEM32(0x4cf91c) = 0;
    ((fn_v)(uintptr_t)0x43cee0)();
}

/* 0x43cee0 Pk_ResultsFrame: until the net sync reports done (0x4cf91c), draw the backdrop and poll; then run the state handler */
void __cdecl re_Pk_ResultsFrame(void)
{
    if (MEM32(0x4cf91c) == 0) {
        ((fn_v)(uintptr_t)0x43d0f0)();
        MEM32(0x4cf91c) = ((int (__cdecl *)(void))(uintptr_t)0x41e750)();
        if (MEM32(0x4cf91c) != 0) ((fn_v)(uintptr_t)0x42ce10)();
        return;
    }
    fn_ii handler = (fn_ii)(uintptr_t)U32(0x4b7388 + MEM32(0x4cf924) * 4);
    int pad = ((int (__cdecl *)(int))(uintptr_t)0x43a780)(0x52b8f0);
    int sync = ((int (__cdecl *)(int))(uintptr_t)0x41e230)(pad);
    handler(sync);
}

/* 0x43cf30 Pk_ResultsState0: draw backdrop + boxes; any of the buttons 0x1010 -> next state 4 (timer 150), else count down to state 1 */
void __cdecl re_Pk_ResultsState0(uint32_t pad)
{
    ((fn_v)(uintptr_t)0x43d0f0)();
    ((fn_v)(uintptr_t)0x43d140)();
    if (pad & 0x1010) {
        MEM32(0x4cf920) = 0x96;
        MEM32(0x4cf924) = 4;
        return;
    }
    if (--MEM32(0x4cf920) <= 0) {
        MEM32(0x4cf920) = 0x1e;
        MEM32(0x4cf924) = 1;
    }
}

/* 0x43d0a0 Pk_ResultsState1: draw the whole results page; a button press plays the confirm sound and leaves for mode 0x18 */
void __cdecl re_Pk_ResultsState1(uint32_t pad)
{
    ((fn_v)(uintptr_t)0x43d0f0)();
    ((fn_v)(uintptr_t)0x43d140)();
    ((fn_v)(uintptr_t)0x43d240)();
    ((fn_v)(uintptr_t)0x43d280)();
    ((fn_v)(uintptr_t)0x43d450)();
    ((fn_v)(uintptr_t)0x43d520)();
    MEM32(0x4cf920)--;
    if (pad & 0x1010) {
        ((void (__cdecl *)(uint32_t))(uintptr_t)0x431ee0)(0xa01129ff);   /* Snd_PlayCode */
        MEM(uint16_t, 0x4cf120) = 0x18;
    }
}

/* 0x43d0f0 Pk_DrawResultsBack: full-screen 640x480 sprite (3 = opaque), set A/B by the config byte */
void __cdecl re_Pk_DrawResultsBack(void)
{
    float r[4] = { 0.0f, 0.0f, 640.0f, 480.0f };
    DRAW(r, LANG_B() ? 0x486420 : 0x486410, 3);
}

/* 0x43d140 Pk_DrawResultsBoxes: two 40/340 x 290..450 frames; the second one's sprite depends on 0x489d8c (two players) */
void __cdecl re_Pk_DrawResultsBoxes(void)
{
    float a[4] = { 40.0f, 290.0f, 300.0f, 450.0f };
    float b[4] = { 340.0f, 290.0f, 580.0f, 450.0f };
    int two = MEM32(0x489d8c) != 0, l = LANG_B() != 0;
    DRAW(a, l ? 0x4864c0 : 0x4864b0, 3);
    DRAW(b, two ? (l ? 0x4864e0 : 0x4864d0) : 0x4864f0, 3);
}

/* 0x43d240 Pk_DrawResultsTitle: winner banner (sprite chosen in Pk_ResultsInit, 0x4cf918) */
void __cdecl re_Pk_DrawResultsTitle(void)
{
    float r[4] = { 90.0f, 76.0f, 550.0f, 126.0f };
    DRAW(r, MEM32(0x4cf918), 2);
}

/* 0x43d280 Pk_DrawWinCounts: two win counters (player 1 0x4d4574, player 2 0x4d459c) as right-aligned digit sprites (digit
 * table 0x4b7328, each digit 40 wide, the number centred on x = 192 / 448) */
void __cdecl re_Pk_DrawWinCounts(void)
{
    float a[4] = { 65.0f, 140.0f, 575.0f, 188.0f };
    float b[4] = { 300.0f, 202.0f, 340.0f, 252.0f };
    float r[4];
    int dig[20];
    DRAW(a, LANG_B() ? 0x4864a0 : 0x486490, 2);
    DRAW(b, 0x486500, 2);
    for (int p = 0; p < 2; p++) {
        int v = MEM32(p ? 0x4d459c : 0x4d4574), n = 0;
        do { dig[n++] = v % 10; v /= 10; } while (v != 0);
        float x = (float)n * 40.0f * 0.5f + (p ? 448.0f : 192.0f);
        for (int i = 0; i < n; i++) {
            r[0] = x - 40.0f;
            r[1] = 202.0f;
            r[2] = x;
            r[3] = 252.0f;
            DRAW(r, MEM32(0x4b7328 + dig[i] * 4), 2);
            x = r[0];
        }
    }
}

/* 0x43d450 Pk_DrawStatTable: four number rows per player (x = 250 / 530, y = 324, 351, 376, 402) */
void __cdecl re_Pk_DrawStatTable(void)
{
    typedef void (__cdecl *num_fn)(float, float, int);
    num_fn num = (num_fn)(uintptr_t)0x43d550;
    num(250.0f, 324.0f, MEM32(0x4d457c));
    num(250.0f, 351.0f, MEM32(0x4d4580));
    num(250.0f, 376.0f, MEM32(0x4d4584));
    num(250.0f, 402.0f, MEM32(0x4d4578));
    if (MEM32(0x489d8c) != 0) {
        num(530.0f, 324.0f, MEM32(0x4d45a4));
        num(530.0f, 351.0f, MEM32(0x4d45a8));
        num(530.0f, 376.0f, MEM32(0x4d45ac));
        num(530.0f, 402.0f, MEM32(0x4d45a0));
    }
}

/* 0x43d520 Pk_DrawBlinkPrompt: prompt sprite cycling through 3 frames with the countdown (0x4cf920 % 3, unsigned) */
void __cdecl re_Pk_DrawBlinkPrompt(void)
{
    DRAW(0x4b4c68, MEM32(0x4b4c08 + (U32(0x4cf920) % 3) * 4), 2);
}

/* 0x43d550 Pk_DrawNumberRtl(x, y, v): draw v right-to-left, one 20-wide, 40-high digit sprite (table 0x4b7358) per decimal digit, the
 * rightmost digit's right edge at x. rect = {x-20, y, x, y+40}. */
void __cdecl re_Pk_DrawNumberRtl(float x, float y, int v)
{
    float r[4];
    do {
        r[0] = x - 20.0f;
        r[1] = y;
        r[2] = x;
        r[3] = y + 40.0f;
        DRAW(r, MEM32(0x4b7358 + (v % 10) * 4), 2);
        x = r[0];
        v /= 10;
    } while (v != 0);
}

/* 0x440f70 Pg_CopyTimerState */
void __cdecl re_Pg_CopyTimerState(void)
{
    MEM32(0x4cf83c) = MEM32(0x4d468c);
    MEM32(0x4cf834) = MEM32(0x4d48b0);
    MEM(uint16_t, 0x4cf844) = 0;
    MEM(uint16_t, 0x4cf846) = 0;
}

/* ---- MIDS song player. Song object: +0 'MDSI', +4 time division, +0x10 first MIDIHDR, +0x14 HMIDISTRM, +0x18 flags
 * (1 closing, 2 loop, 4 open), +0x1c header count, +0x20 headers queued. Win32 calls go through the EXE's import slots. */
#define MIDS_MAGIC 0x4953444du
#define IAT(a, T) ((T)(uintptr_t)MEM32(a))
typedef UINT (WINAPI *mm_open_t)(void *, UINT *, DWORD, DWORD_PTR, DWORD_PTR, DWORD);
typedef UINT (WINAPI *mm_prop_t)(void *, void *, DWORD);
typedef UINT (WINAPI *mm_hdr_t)(void *, void *, UINT);
typedef UINT (WINAPI *mm_h_t)(void *);

/* 0x447330 Midi_StreamPlay(song, flags): open the stream if needed, queue all headers, set loop flag (flags & 1), restart.
 * Returns 0 ok, 5 MMSYSTEM error, 6 bad object, 7 not open. A failure after we opened the stream closes it again. */
int __cdecl re_Midi_StreamPlay(uint8_t *song, uint32_t flags)
{
    int rc = 0, opened = 0;
    if (*(uint32_t *)song != MIDS_MAGIC) return 6;
    void **hs = (void **)(song + 0x14);
    uint32_t *sflags = (uint32_t *)(song + 0x18);
    if (*hs != NULL) {
        if (!(*sflags & 4)) return 7;
    } else {
        UINT dev = (UINT)-1;
        struct { DWORD cb, div; } prop;
        opened = 1;
        if (IAT(0x807490, mm_open_t)(hs, &dev, 1, 0x447560, 0, 0x30000)) goto fail;   /* midiStreamOpen, CALLBACK_FUNCTION */
        prop.cb = 8;
        prop.div = *(DWORD *)(song + 4);
        if (IAT(0x807494, mm_prop_t)(*hs, &prop, 0x80000001u)) goto fail;             /* midiStreamProperty SET|TIMEDIV */
        uint8_t *hdr = *(uint8_t **)(song + 0x10);
        for (int n = *(int *)(song + 0x1c); n != 0; n--) {
            if (IAT(0x80747c, mm_hdr_t)(*hs, hdr, 0x40)) goto fail;                   /* midiOutPrepareHeader */
            if (IAT(0x807498, mm_hdr_t)(*hs, hdr, 0x40)) goto fail;                   /* midiStreamOut */
            (*(int *)(song + 0x20))++;
            hdr += *(uint32_t *)(hdr + 4) + 0x40;
        }
    }
    *sflags = (*sflags & ~2u) | ((flags & 1) ? 2 : 0);
    *sflags &= ~4u;
    if (IAT(0x80749c, mm_h_t)(*hs)) goto fail;                                         /* midiStreamRestart */
    return rc;
fail:
    rc = 5;
    if (opened && *hs != NULL) ((int (__cdecl *)(void *))(uintptr_t)0x4474c0)(song);
    return rc;
}

/* 0x4474c0 Midi_StreamClose(song): stop, unprepare every header, close the stream, clear handle + flags */
int __cdecl re_Midi_StreamClose(uint8_t *song)
{
    if (*(uint32_t *)song != MIDS_MAGIC) return 6;
    void *hs = *(void **)(song + 0x14);
    if (hs == NULL) return 7;
    *(uint32_t *)(song + 0x18) |= 1;
    if (IAT(0x807480, mm_h_t)(hs)) {                                                   /* midiStreamStop */
        *(uint32_t *)(song + 0x18) &= ~1u;
        return 5;
    }
    uint8_t *hdr = *(uint8_t **)(song + 0x10);
    for (int n = *(int *)(song + 0x1c); n != 0; n--) {
        IAT(0x807484, mm_hdr_t)(hs, hdr, 0x40);                                        /* midiOutUnprepareHeader */
        hdr += *(uint32_t *)(hdr + 4) + 0x40;
    }
    IAT(0x807488, mm_h_t)(hs);                                                         /* midiStreamClose */
    *(uint32_t *)(song + 0x14) = 0;
    *(uint32_t *)(song + 0x18) = 0;
    return 0;
}

/* 0x447560 Midi_StreamProc: MidiOutProc callback (stdcall, 5 args). On MOM_DONE (0x3c9) requeue the header when looping and
 * not closing; otherwise (or if the requeue failed) one fewer header is outstanding. */
void __stdcall re_Midi_StreamProc(void *h, uint32_t msg, uint32_t inst, uint8_t *hdr, uint32_t p2)
{
    if (msg == 0x3c9) {
        uint8_t *song = *(uint8_t **)(hdr + 0xc);
        uint32_t f = *(uint32_t *)(song + 0x18);
        if ((f & 2) && !(f & 1)) {
            if (IAT(0x807498, mm_hdr_t)(*(void **)(song + 0x14), hdr, 0x40) == 0) return;
        }
        (*(int *)(song + 0x20))--;
    }
}

/* 0x4475a0 Song_Play(name, start, flags): replace the current song (0x4ccd34 -> object at 0x4cf110) with the MIDS file `name`;
 * with start != 0 begin playing it. Returns 1 on success. */
int __cdecl re_Song_Play(const char *name, int start, uint32_t flags)
{
    if (MEM32(0x4ccd34) != 0) ((void (__cdecl *)(void))(uintptr_t)0x4476a0)();
    MEM32(0x4ccd34) = 0x4cf110;
    if (File_MapWhole((void **)0x4cf110, name, 0, 1)) {
        MEM32(0x4ccd34) = 0;
        return 0;
    }
    int32_t *cur = (int32_t *)(uintptr_t)MEM32(0x4ccd34);
    cur[1] = 0;
    if (start) {
        int rc = ((int (__cdecl *)(void *, uint32_t))(uintptr_t)0x447330)((void *)(uintptr_t)cur[0], flags);
        cur = (int32_t *)(uintptr_t)MEM32(0x4ccd34);
        if (rc) {
            Mids_Free((void *)(uintptr_t)cur[0]);
            MEM32(0x4ccd34) = 0;
            return 0;
        }
        cur[1] = 1;
    }
    MEM32(0x4ccd30) = 0;
    return 1;
}

/* 0x447670 Midi_PauseCurrent: pause the current song's stream; on success clear its "playing" word (+4) */
void __cdecl re_Midi_PauseCurrent(void)
{
    int32_t *cur = (int32_t *)(uintptr_t)MEM32(0x4ccd34);
    if (cur != NULL) {
        if (((int (__cdecl *)(int))(uintptr_t)0x447470)(cur[0]) == 0)
            ((int32_t *)(uintptr_t)MEM32(0x4ccd34))[1] = 0;
    }
}
