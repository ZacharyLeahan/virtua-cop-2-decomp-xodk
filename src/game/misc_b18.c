/* Lane MISC batch misc-b18 (coverage-driven): the 0x4383c0..0x438bc0 DirectSound effect-channel layer and the
 * 0x438db0..0x439e50 cluster of stage-object init/state/draw functions (work area = obj+0x730 physics body).
 *
 * DirectSound layer:
 *   0x4cfc90[bank] = {WvpSlot *slots, s32 count} (see loaders_wvp.c; slot = {IDirectSoundBuffer *buf, userParam,
 *   u16 kind, u16 loop}), 0x4b40f0 = IDirectSound*, 0x4b40f8 = 40 playing-channel records {buf, key, volume}.
 *   0x4cfbf0 + ch*0x14 = per-voice state {chan, volume, pitch, baseFreq (0 = idle), soundIndex}.
 *   A "command word" is cmd = (ch << 24) | (op << 16) | (val << 8): op 0 = start/retune, 3 = restart, 5 = set volume.
 * The IDirectSoundBuffer vtable offsets used: 0x08 Release, 0x20 GetFrequency, 0x24 GetStatus, 0x30 Play,
 * 0x3c SetVolume, 0x44 SetFrequency, 0x48 Stop; IDirectSound 0x14 DuplicateSoundBuffer.
 * Headless Wine has no IDirectSound (0x4b40f0 == 0): the recordings only exercise the early-out paths. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define S32(p, o) (*(int32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)  (*(float *)((uint8_t *)(p) + (o)))
#define MF(a)     MEM(float, a)

#define STAGE_TIMER MEM(uint16_t, 0x4db8d8)

static inline uint32_t FBITS(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }

/* ---- DirectSound COM helpers (stdcall vtable calls) ---- */
#define VTP(o, off) ((*(void ***)(o))[(off) / 4])
#define SB_Release(b)       ((long (__stdcall *)(void *))(uintptr_t)VTP(b, 0x08))(b)
#define SB_GetFreq(b, p)    ((long (__stdcall *)(void *, uint32_t *))(uintptr_t)VTP(b, 0x20))(b, p)
#define SB_GetStatus(b, p)  ((long (__stdcall *)(void *, uint32_t *))(uintptr_t)VTP(b, 0x24))(b, p)
#define SB_Play(b, fl)      ((long (__stdcall *)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)VTP(b, 0x30))(b, 0, 0, fl)
#define SB_SetVol(b, v)     ((long (__stdcall *)(void *, int32_t))(uintptr_t)VTP(b, 0x3c))(b, v)
#define SB_SetFreq(b, f)    ((long (__stdcall *)(void *, uint32_t))(uintptr_t)VTP(b, 0x44))(b, f)
#define SB_Stop(b)          ((long (__stdcall *)(void *))(uintptr_t)VTP(b, 0x48))(b)
#define DS_Duplicate(ds, src, dst) ((long (__stdcall *)(void *, void *, void *))(uintptr_t)VTP(ds, 0x14))(ds, src, dst)

#define DSOUND      MEM(void *, 0x4b40f0)
#define CHAN_TBL    MEM(uint8_t *, 0x4b40f8)
#define CHAN(i)     (CHAN_TBL + (i) * 12)                 /* {buf, key, volume} */
#define BANK_SLOTS(b) MEM(uint8_t *, 0x4cfc90 + (b) * 8)
#define BANK_COUNT(b) MEM(int32_t, 0x4cfc94 + (b) * 8)
#define VOICE(ch, k)  MEM(int32_t, 0x4cfbf0 + (ch) * 20 + (k) * 4)  /* 0 chan, 1 volume, 2 pitch, 3 baseFreq, 4 sound */

#define SND_ALLOC_EX(cmd)  CALL(int32_t, __cdecl, 0x4389f0, (uint32_t))(cmd)
#define SND_SUB_C20(a)     CALL(void, __cdecl, 0x438c20, (uint32_t))(a)
#define SND_SUB_C60(a)     CALL(void, __cdecl, 0x438c60, (uint32_t))(a)
#define SND_SUB_B60(a)     CALL(void, __cdecl, 0x438b60, (uint32_t))(a)

/* clamp a pitch to [100, 100000] with the original's unsigned compares */
static uint32_t clamp_freq(uint32_t f)
{
    if (f < 0x64) return 0x64;
    if (f > 0x186a0) return 0x186a0;
    return f;
}

/* 0x4383c0: release every buffer of a loaded WVP bank and free its slot array. */
void __cdecl re_Snd_FreeWvp(int32_t bank)
{
    if (DSOUND == NULL) return;
    if (bank < 0 || bank >= 0x99) return;
    uint8_t *slot = BANK_SLOTS(bank);
    if (slot == NULL) return;
    int32_t n = BANK_COUNT(bank);
    while (n > 0) {
        void *buf = (void *)U32(slot, 0);
        if (buf != NULL) {
            SB_Release(buf);
            U32(slot, 0) = 0;
        }
        slot += 12;
        n--;
    }
    HGLOBAL h = GlobalHandle(BANK_SLOTS(bank));
    GlobalUnlock(h);
    h = GlobalHandle(BANK_SLOTS(bank));
    GlobalFree(h);
    BANK_SLOTS(bank) = NULL;
}

/* 0x438450: free all 0x98 banks; bank 0x11 is only freed when the flag is nonzero. */
void __cdecl re_Snd_FreeAllBanks(int32_t freeAll)
{
    if (DSOUND == NULL) return;
    for (int32_t i = 0; i < 0x98; i++) {
        if (freeAll != 0 || i != 0x11) CALL(void, __cdecl, 0x4383c0, (int32_t))(i);
    }
}

/* 0x438480: sound command interpreter. cmd = ch<<24 | op<<16 | val<<8. */
void __cdecl re_Snd_Command(uint32_t cmd)
{
    uint32_t ch = (cmd & 0xf000000) >> 24;
    uint32_t op = (cmd & 0xf0000) >> 16;
    uint32_t val = (cmd >> 8) & 0xff;
    uint32_t key = (ch << 16) | 0xa02000ff;

    if (DSOUND == NULL) return;

    if (op == 0) {
        if (val == 0) {
            CALL(int32_t, __cdecl, 0x438820, (uint32_t))(key);
            VOICE(ch, 1) = 0x7f;
            VOICE(ch, 2) = 0x40;
            VOICE(ch, 3) = 0;
            VOICE(ch, 4) = 1;
            return;
        }
        if (VOICE(ch, 3) != 0) {
            /* retune the running voice */
            int32_t idx = VOICE(ch, 0);
            VOICE(ch, 2) = (int32_t)val;
            uint32_t f = clamp_freq((uint32_t)VOICE(ch, 3) + ((val - 0x40) << 6));
            void *buf = (void *)U32(CHAN(idx), 0);
            SB_SetFreq(buf, f);
            return;
        }
        /* start a new voice */
        key |= (uint32_t)VOICE(ch, 4) << 8;
        int32_t idx = SND_ALLOC_EX(key);
        if (idx == -1) return;
        VOICE(ch, 0) = idx;
        VOICE(ch, 2) = (int32_t)val;
        int32_t vol = (VOICE(ch, 1) - 0x7f) << 5;
        uint8_t *e = CHAN(idx);
        vol += (int32_t)U32(e, 8);
        void *buf = (void *)U32(e, 0);
        uint32_t base;
        SB_GetFreq(buf, &base);
        VOICE(ch, 3) = (int32_t)base;
        uint32_t f = clamp_freq(base + ((val - 0x40) << 6));
        SB_SetFreq((void *)U32(CHAN_TBL + idx * 12, 0), f);
        SB_SetVol((void *)U32(CHAN_TBL + idx * 12, 0), vol);
        SB_Play((void *)U32(CHAN_TBL + idx * 12, 0), 1);
        return;
    }

    if (op == 3) {
        VOICE(ch, 4) = (int32_t)val;
        if (VOICE(ch, 3) == 0) return;
        int32_t idx = VOICE(ch, 0);
        void *buf = (void *)U32(CHAN(idx), 0);
        if (buf == NULL) return;
        SB_Stop(buf);
        SB_Release((void *)U32(CHAN_TBL + idx * 12, 0));
        key |= (uint32_t)VOICE(ch, 4) << 8;
        uint32_t bank = (key & 0xff0000) >> 16;
        uint32_t snd = (key >> 8) & 0xff;
        uint8_t *src = BANK_SLOTS(bank) + snd * 12;
        uint8_t *e = CHAN_TBL + idx * 12;
        DS_Duplicate(DSOUND, (void *)U32(src, 0), e);
        int32_t pitch = (VOICE(ch, 2) - 0x40) << 6;
        U32(CHAN_TBL + idx * 12, 8) = U32(src, 4);
        e = CHAN_TBL + idx * 12;
        int32_t vol = ((VOICE(ch, 1) - 0x7f) << 5) + (int32_t)U32(e, 8);
        uint32_t base;
        SB_GetFreq((void *)U32(e, 0), &base);
        VOICE(ch, 3) = (int32_t)base;
        uint32_t f = clamp_freq(base + (uint32_t)pitch);
        SB_SetFreq((void *)U32(CHAN_TBL + idx * 12, 0), f);
        SB_SetVol((void *)U32(CHAN_TBL + idx * 12, 0), vol);
        SB_Play((void *)U32(CHAN_TBL + idx * 12, 0), 1);
        U32(CHAN_TBL + idx * 12, 4) = (key & 0xffff00) >> 8;
        return;
    }

    if (op == 5) {
        VOICE(ch, 1) = (int32_t)val;
        int32_t v = ((int32_t)val - 0x7f) << 5;
        if (VOICE(ch, 3) == 0) return;
        uint8_t *e = CHAN(VOICE(ch, 0));
        int32_t slotVol = (int32_t)U32(e, 8);
        void *buf = (void *)U32(e, 0);
        if (buf == NULL) return;
        SB_SetVol(buf, v + slotVol);
    }
}

/* 0x438820: start sound (bank, index) in a free channel record; returns the channel index or -1.
 * Kind 1/2 slots are redirected to the stream helpers 0x438c20 / 0x438c60. */
int32_t __cdecl re_Snd_StartEffect(uint32_t cmd)
{
    uint32_t flags = 0;
    if (DSOUND == NULL) return -1;
    int32_t bank = (int32_t)(cmd & 0xff0000) >> 16;
    uint8_t *slots = BANK_SLOTS(bank);
    if (slots == NULL) return -1;
    int32_t idx = (int32_t)((cmd >> 8) & 0xff);
    if (BANK_COUNT(bank) <= idx) return -1;
    uint8_t *s = slots + idx * 12;
    if (U16(s, 8) == 1) {
        SND_SUB_C20(((cmd & 0xffff00) >> 8) - 1);
        return -1;
    }
    if (U16(s, 8) == 2) {
        SND_SUB_C60((uint32_t)((int32_t)(cmd & 0xff0000) >> 8));
        return -1;
    }
    if (U16(s, 0xa) == 1) flags = 1;
    if (U32(s, 0) == 0) return -1;

    int32_t i = 0;
    for (int32_t off = 0; off < 0x1e0; off += 12, i++) {
        void *b = (void *)U32(CHAN_TBL + off, 0);
        if (b == NULL) break;
        SB_GetStatus(b, &MEM(uint32_t, 0x4cef94));
        if ((MEM(uint32_t, 0x4cef94) & 1) == 0) {
            SB_Release((void *)U32(CHAN_TBL + i * 12, 0));
            break;
        }
    }
    if (i == 0x28) return -1;
    int32_t off = i * 12;
    if (DS_Duplicate(DSOUND, (void *)U32(s, 0), CHAN_TBL + off) != 0) return -1;
    void *buf = (void *)U32(CHAN_TBL + off, 0);
    if (buf == NULL) return -1;
    SB_SetVol(buf, (int32_t)U32(s, 4));
    U32(CHAN_TBL + off, 8) = U32(s, 4);
    SB_Play((void *)U32(CHAN_TBL + off, 0), flags);
    U32(CHAN_TBL + off, 4) = (cmd & 0xffff00) >> 8;
    return i;
}

/* 0x438bc0: stop/free all 40 channel records and reset the 8 voice states. */
void __cdecl re_Snd_ResetChannels(void)
{
    if (DSOUND == NULL) return;
    for (int32_t i = 0; i < 0x28; i++) SND_SUB_B60(i);
    for (uint32_t a = 0x4cfbf4; a < 0x4cfc94; a += 0x14) {
        MEM(uint32_t, a) = 0x7f;
        MEM(uint32_t, a + 4) = 0x40;
        MEM(uint32_t, a + 8) = 0;
        MEM(uint32_t, a + 12) = 1;
    }
    MEM(uint32_t, 0x4b4104) = 0;
}

/* ---- stage-object helpers ---- */
#define MAT_PUSH()        CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()         CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_PUSHUNIT()    CALL(int, __cdecl, 0x441ac0, (void))()
#define MAT_ROTX(a)       CALL(void, __cdecl, 0x441af0, (int16_t))(a)
#define MAT_ROTY(a)       CALL(void, __cdecl, 0x441c00, (int16_t))(a)
#define MAT_TRANS(x,y,z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define MAT_XFORM(x,y,z,out) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))(x, y, z, out)
#define MAT_GET(p)        CALL(void, __cdecl, 0x4417c0, (void *))(p)
#define MAT_MUL(p)        CALL(void, __cdecl, 0x4418a0, (const void *))(p)
#define DRAW_OBJ(m)       CALL(void, __cdecl, 0x4421c0, (uint32_t))(m)
#define BODY_INIT(o,w,p)  CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))(o, w, p)
#define BODY_UPDATE(o,w)  CALL(void, __cdecl, 0x404640, (void *, void *))(o, w)
#define ADDFORCE(w,f,r)   CALL(void, __cdecl, 0x4041b0, (void *, const void *, const void *))(w, f, r)
#define SET_ANIM(o,a,b)   CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, a, b)
#define SET_MODEL(o,p,a,b) CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(o, p, a, b)
#define OBJ_B030(o)       CALL(void, __cdecl, 0x41b030, (void *))(o)
#define OBJ_D6E0(o)       CALL(void, __cdecl, 0x41d6e0, (void *))(o)
#define OBJ_C670(o,a,b)   CALL(void, __cdecl, 0x41c670, (void *, uint32_t, uint32_t))(o, a, b)
#define OBJ_C6D0(o,a,b,c,d) CALL(void, __cdecl, 0x41c6d0, (void *, uint32_t, uint32_t, uint32_t, uint32_t))(o, a, b, c, d)
#define OBJ_B160(o,y,a,b) CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, y, a, b)
#define OBJ_BAB0(o,a,b)   CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(o, a, b)
#define OBJ_BCB0(o,w,f)   CALL(void, __cdecl, 0x41bcb0, (void *, void *, uint32_t))(o, w, f)
#define OBJ_B3B0(p,o,x,y,z) CALL(void, __cdecl, 0x41b3b0, (void *, void *, uint32_t, uint32_t, uint32_t))(p, o, x, y, z)
#define OBJ_B770(o)       CALL(uint8_t, __cdecl, 0x41b770, (void *))(o)
#define OBJ_BFA0()        CALL(void, __cdecl, 0x41bfa0, (void))()
#define OBJ_BB90(o,a)     CALL(void, __cdecl, 0x41bb90, (void *, uint32_t))(o, a)
#define OBJ_B9E0(o,w)     CALL(void, __cdecl, 0x41b9e0, (void *, void *))(o, w)
#define OBJ_BA70(o,w)     CALL(void, __cdecl, 0x41ba70, (void *, void *))(o, w)
#define OBJ_D560(o)       CALL(void, __cdecl, 0x41d560, (void *))(o)
#define OBJ_D5A0(o)       CALL(void, __cdecl, 0x41d5a0, (void *))(o)
#define SET_POS3(x,y,z)   CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(x, y, z)
#define PLAY_CUE(c)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(c)
#define LUT_4000(a)       CALL(long double, __cdecl, 0x405110, (int16_t))(a)
#define SPAWN_13260(o,w,v,x) CALL(void, __cdecl, 0x413260, (void *, void *, const void *, uint32_t))(o, w, v, x)
#define SPAWN_13420(o,w,v)   CALL(void, __cdecl, 0x413420, (void *, void *, const void *))(o, w, v)
#define SPAWN_13780(o,w,v,x) CALL(void, __cdecl, 0x413780, (void *, void *, const void *, uint32_t))(o, w, v, x)

#define ST_ATTACH(f)  do { U32(o, 0x38) = (f); } while (0)

/* 0x438db0: place a follower at the parent's heading: rotate by the camera yaw/pitch globals, transform (0,-1.15,0.6)
 * into pos (+0x8c), then add the global offset (0x4db8b8..c0). */
void __cdecl re_Follower_UpdatePos(uint8_t *o)
{
    MAT_PUSHUNIT();
    int16_t yaw = MEM(int16_t, 0x4db8b4);
    S16(o, 0x27a) = yaw;
    MAT_ROTY(yaw);
    int16_t pitch = MEM(int16_t, 0x4db8b2);
    S16(o, 0x278) = pitch;
    MAT_ROTX(pitch);
    MAT_XFORM(0, 0xbf933333, 0x3f19999a, o + 0x8c);
    MAT_POP();
    FL(o, 0x8c) = FL(o, 0x8c) + MF(0x4db8b8);
    FL(o, 0x90) = FL(o, 0x90) + MF(0x4db8bc);
    FL(o, 0x94) = FL(o, 0x94) + MF(0x4db8c0);
}

/* 0x438e40: while the parent (+0x34) still has bit 7 set, track it; otherwise clear our bit 7. */
void __cdecl re_Follower_State(uint8_t *o)
{
    uint8_t *p = (uint8_t *)U32(o, 0x34);
    if (U32(p, 0) & 0x80) {
        CALL(void, __cdecl, 0x438db0, (void *))(o);
        return;
    }
    U32(o, 0) &= 0xffffff7f;
}

/* 0x438e70: init: byte +0xb = 0x10, parent = 0x4dea68, state = Follower_State, run it. */
void __cdecl re_Follower_Init(uint8_t *o)
{
    U8(o, 0xb) = 0x10;
    U32(o, 0x34) = 0x4dea68;
    U32(o, 0x38) = 0x438e40;
    CALL(void, __cdecl, 0x438e40, (void *))(o);
}

/* 0x438ec0: init with work-area timer byte 0x46 and a variant-dependent halfword. */
void __cdecl re_StageObj_Init438ec0(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    U8(w, 5) = 0x46;
    int32_t k = S8(o, 7);
    if (k == 0) {
        U16(w, 6) = 0x834;
    } else if (k >= 1 && k <= 2) {
        U16(w, 6) = 0x13fd;
    }
    OBJ_D560(o);
    U32(o, 0x38) = 0x438f10;
    CALL(void, __cdecl, 0x438f10, (void *))(o);
}

/* 0x438f10: calls 0x41d5a0(o). Naked: the original's `call` leaves its return address 0x438f1a on the stack and
 * 0x41d5a0 / later callees copy that stale slot into the object (diverged freeplay-beginner t6581 with a C call), so
 * push the same return address and jump; the unhooked `add esp,4; ret` at 0x438f1a finishes it. */
#ifdef VC2_WASM
void __cdecl re_StageObj_State438f10(uint8_t *o)
{
    CALL(void, __cdecl, 0x41d5a0, (void *))(o);
}
#else
__attribute__((naked)) void __cdecl re_StageObj_State438f10(uint8_t *o)
{
    __asm__ volatile("pushl 4(%esp)\n\t"
                     "pushl $0x438f1a\n\t"
                     "movl $0x41d5a0, %eax\n\t"
                     "jmp *%eax");
}
#endif

/* 0x438f20: switch to 0x41c2a0 when the stage index is one above the stage context's, then update/draw. */
void __cdecl re_StageObj_State438f20(uint8_t *o)
{
    int32_t d = (int32_t)S8(o, 7) - (int32_t)S8(MEM(uint8_t *, 0x4cf164), 0xb);
    if (d == 1) U32(o, 0x38) = 0x41c2a0;
    OBJ_B030(o);
    OBJ_D6E0(o);
}

/* 0x438f60: a prop that drifts to a target (-383.9, ?, -161.94) until the stage timer reaches 0x843, then
 * becomes a physics body that is kicked and tumbles until its life flag (bit 6) is set. */
void __cdecl re_StageObj_State438f60(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    uint8_t st = U8(o, 8);
    switch (st) {
    case 0: {
        int32_t n = (int32_t)(0x843 - (uint32_t)STAGE_TIMER);
        U8(o, 8) = st + 1;
        FL(o, 0x184) = (MF(0x44db30) - FL(o, 0x94)) / (float)n;
        FL(o, 0x17c) = (MF(0x44db2c) - FL(o, 0x8c)) / (float)n;
        break;
    }
    case 1: {
        if (STAGE_TIMER == 0x843) U8(o, 8) = st + 1;
        float x = FL(o, 0x17c) + FL(o, 0x8c);
        float z = FL(o, 0x184) + FL(o, 0x94);
        FL(o, 0x8c) = x;
        FL(o, 0x94) = z;
        break;
    }
    case 2: {
        uint32_t force[3], at[3];
        BODY_INIT(o, w, 0x480520);
        force[1] = 0;
        U32(o, 0x40) = 0x656ec0;
        force[0] = 0xc3278000;
        force[2] = 0xc0dd70a4;
        at[0] = 0xbefae148;
        at[1] = 0x3f333333;
        at[2] = 0x400ccccd;
        ADDFORCE(w, force, at);
        U32(o, 0x180) = 0;
        U32(o, 0x184) = 0;
        U32(o, 0x17c) = 0;
        SET_ANIM(o, 4, 5);
        SET_MODEL(o, 0x48b038, 4, 5);
        SET_POS3(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        U8(o, 9) = 2;
        U8(o, 8) = U8(o, 8) + 1;
        break;
    }
    case 3: {
        if (U32(o, 0) & 0x40) U8(o, 8) = st + 1;
        uint8_t c = U8(o, 9);
        U8(o, 9) = c + 1;
        if ((c & 3) == 0) {
            float v[3];
            v[1] = MF(0x4ea204) * MF(0x44db44);
            v[0] = MF(0x4ea200) * MF(0x44db48) - MF(0x44db4c);
            v[2] = MF(0x4ea208) * MF(0x44db50) - MF(0x44db54);
            SPAWN_13260(o, w, v, 0);
        }
        OBJ_B160(o, U32(o, 0x24), 4, 5);
        break;
    }
    case 4:
        U32(o, 0) &= 0xffffff7f;
        break;
    default:
        break;
    }
    OBJ_C670(o, 2, 3);
    switch (U8(o, 8)) {
    case 0: case 1: case 2:
        OBJ_B030(o);
        OBJ_D6E0(o);
        return;
    case 3: case 4:
        BODY_UPDATE(o, w);
        OBJ_B030(o);
        MAT_PUSH();
        MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
        MAT_MUL(w);
        MAT_GET(o + 0x370);
        if ((U32(o, 0) & 0x40) == 0) {
            if (U32(o, 0x18) & 1) DRAW_OBJ(U32(o, 0x3c));
            OBJ_BAB0(o, 2, 3);
        }
        MAT_POP();
        if ((U32(o, 0) & 0x40) == 0) {
            OBJ_BAB0(o, 4, 5);
            OBJ_BCB0(o, w, 1);
        }
        return;
    default:
        return;
    }
}

/* 0x439250: init: two trail anchors (0x4cfbd0 = 4 behind, 0x4cfbc0 = 3 behind the parent heading), then run 0x439320. */
void __cdecl re_StageObj_Init439250(uint8_t *o)
{
    uint8_t *p = (uint8_t *)U32(o, 0x34);
    MAT_PUSHUNIT();
    MAT_ROTY(S16(p, 0x27a));
    MAT_XFORM(0, 0, 0xc0800000, &MEM(float, 0x4cfbd0));
    MAT_XFORM(0, 0, 0xc0400000, &MEM(float, 0x4cfbc0));
    MF(0x4cfbd0) = FL(p, 0x8c) + MF(0x4cfbd0);
    MF(0x4cfbd4) = FL(p, 0x90) + MF(0x4cfbd4);
    MF(0x4cfbd8) = FL(p, 0x94) + MF(0x4cfbd8);
    MF(0x4cfbc0) = FL(p, 0x8c) + MF(0x4cfbc0);
    MF(0x4cfbc4) = FL(p, 0x90) + MF(0x4cfbc4);
    MF(0x4cfbc8) = FL(p, 0x94) + MF(0x4cfbc8);
    MAT_POP();
    U32(o, 0x38) = 0x439320;
    CALL(void, __cdecl, 0x439320, (void *))(o);
}

/* 0x439320: follow the parent: heading from the trail anchor, velocity from the last position. */
void __cdecl re_StageObj_State439320(uint8_t *o)
{
    uint8_t *p = (uint8_t *)U32(o, 0x34);
    if ((U32(p, 0) & 0x80) == 0) {
        U32(o, 0x38) = 0x41c2a0;
        return;
    }
    if (OBJ_B770(o) != 0) OBJ_BFA0();
    OBJ_B3B0(p, o, 0, 0, 0xc03004ea);
    int16_t ang = CALL(int16_t, __cdecl, 0x404e60, (float, float))(FL(o, 0x94) - MF(0x4cfbd8),
                                                                     FL(o, 0x8c) - MF(0x4cfbd0));
    float vx = FL(o, 0x8c) - MF(0x4cfbc0);
    float vy = FL(o, 0x90) - MF(0x4cfbc4);
    float vz = FL(o, 0x94) - MF(0x4cfbc8);
    S16(o, 0x27a) = ang;
    FL(o, 0x17c) = vx;
    FL(o, 0x180) = vy;
    FL(o, 0x184) = vz;
    MEM(uint32_t, 0x4cfbd0) = MEM(uint32_t, 0x4cfbc0);
    MEM(uint32_t, 0x4cfbd8) = MEM(uint32_t, 0x4cfbc8);
    MEM(uint32_t, 0x4cfbc0) = U32(o, 0x8c);
    MEM(uint32_t, 0x4cfbc8) = U32(o, 0x94);
    OBJ_B030(o);
    OBJ_C670(o, 1, 2);
    OBJ_D6E0(o);
}

/* 0x439420: a child that mirrors the parent's flags and plays a short scripted animation. */
void __cdecl re_StageObj_State439420(uint8_t *o)
{
    uint8_t *p = (uint8_t *)U32(o, 0x34);
    uint8_t st = U8(o, 8);
    switch (st) {
    case 0:
        U32(o, 0) = U32(p, 0);
        OBJ_B3B0(p, o, 0x3f9e353f, 0x3fb8d4fe, 0xc11fdf3b);
        if (STAGE_TIMER == 0xcfd) U8(o, 8) = U8(o, 8) + 1;
        break;
    case 1:
        U32(o, 0) = U32(p, 0);
        SET_MODEL(o, 0x4b4be0, 0, 0);
        U8(o, 8) = U8(o, 8) + 1;
        break;
    case 2:
        U32(o, 0) = U32(p, 0);
        OBJ_B160(o, U32(o, 0x24), 0, 0);
        if ((U32(o, 0x18) & 1) == 0) U8(o, 8) = U8(o, 8) + 1;
        break;
    case 3:
        U32(o, 0) &= 0xffffff7f;
        break;
    default:
        break;
    }
    OBJ_BB90(o, 0);
}

/* 0x4394e0: init: parent = 0x4dc908 + slot(+4) * 0x858, state = 0x439420. */
void __cdecl re_StageObj_Init4394e0(uint8_t *o)
{
    U32(o, 0x38) = 0x439420;
    U32(o, 0x34) = 0x4dc908 + (uint32_t)U8(o, 4) * 0x858;
    CALL(void, __cdecl, 0x439420, (void *))(o);
}

/* 0x439520: a pair of thrown props (kind 0x17 = right, 0x18 = left) that swing round an arc (angle step table in
 * +0x2f2), then become physics bodies that are kicked, bounce and finally explode with cue sounds.
 * Counters: 0x4cfbcc (kind 0x17) and 0x4cfbcd (kind 0x18). */
void __cdecl re_StageObj_State439520(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    uint8_t st = U8(o, 8);
    switch (st) {
    case 0:
        if (S8(o, 7) == 0x17)      MEM(uint8_t, 0x4cfbcc) = 0;
        else if (S8(o, 7) == 0x18) MEM(uint8_t, 0x4cfbcd) = 0;
        U32(o, 0x18) = 0x3f;
        U8(o, 8) = U8(o, 8) + 1;
        break;
    case 1:
        if (S8(o, 7) == 0x17) {
            int16_t dx = (int16_t)(U16(o, 0x2f2) + U16(o, 0x27a));
            S16(o, 0x27a) = dx;
            if (dx > 0x5c00) U8(o, 8) = st + 1;
            FL(o, 0x17c) = FL(o, 0x17c) * MF(0x44db70);
            long double r = LUT_4000((int16_t)(0x4000 - dx));
            long double u = r * FL(o, 0x17c);
            float wx = FL(o, 0x8c) + FL(o, 0x17c);
            FL(o, 0x184) = u;
            FL(o, 0x8c) = wx;
            FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            U16(o, 0x2f2) = (uint16_t)((uint16_t)MEM(uint8_t, 0x4cfbcc) << 5);
            MEM(uint8_t, 0x4cfbcc) = MEM(uint8_t, 0x4cfbcc) + 1;
        } else if (S8(o, 7) == 0x18) {
            int16_t dx = (int16_t)(U16(o, 0x2f2) + U16(o, 0x27a));
            S16(o, 0x27a) = dx;
            if (dx < 0x2c00) U8(o, 8) = st + 1;
            FL(o, 0x17c) = FL(o, 0x17c) * MF(0x44db74);
            long double r = LUT_4000((int16_t)(0x4000 - dx));
            long double u = r * FL(o, 0x17c);
            float wx = FL(o, 0x8c) + FL(o, 0x17c);
            long double u2 = u * MF(0x44db78);
            FL(o, 0x8c) = wx;
            FL(o, 0x184) = u2;
            FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            U16(o, 0x2f2) = (uint16_t)((uint16_t)MEM(uint8_t, 0x4cfbcd) * 0xffd0);
            MEM(uint8_t, 0x4cfbcd) = MEM(uint8_t, 0x4cfbcd) + 1;
        }
        break;
    case 2:
        if (S8(o, 7) == 0x17) {
            int16_t dx = (int16_t)(U16(o, 0x2f2) + U16(o, 0x27a));
            S16(o, 0x27a) = dx;
            if (dx > 0x616a) U8(o, 8) = st + 1;
            FL(o, 0x17c) = FL(o, 0x17c) * MF(0x44db70);
            long double r = LUT_4000((int16_t)(0x4000 - dx));
            long double u = r * FL(o, 0x17c);
            float wx = FL(o, 0x8c) + FL(o, 0x17c);
            FL(o, 0x184) = u;
            FL(o, 0x8c) = wx;
            FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            U16(o, 0x2f2) = (uint16_t)((uint16_t)MEM(uint8_t, 0x4cfbcc) * 0x50);
            MEM(uint8_t, 0x4cfbcc) = MEM(uint8_t, 0x4cfbcc) + 1;
        } else if (S8(o, 7) == 0x18) {
            int16_t dx = (int16_t)(U16(o, 0x2f2) + U16(o, 0x27a));
            S16(o, 0x27a) = dx;
            if (dx < 0x10dd) U8(o, 8) = st + 1;
            FL(o, 0x17c) = FL(o, 0x17c) * MF(0x44db74);
            long double r = LUT_4000((int16_t)(0x4000 - dx));
            long double u = r * FL(o, 0x17c);
            float wx = FL(o, 0x8c) + FL(o, 0x17c);
            long double u2 = u * MF(0x44db7c);
            FL(o, 0x8c) = wx;
            FL(o, 0x184) = u2;
            FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            U16(o, 0x2f2) = (uint16_t)(-(int16_t)((uint16_t)MEM(uint8_t, 0x4cfbcd) << 6));
            MEM(uint8_t, 0x4cfbcd) = MEM(uint8_t, 0x4cfbcd) + 1;
        }
        break;
    case 3:
        if (S8(o, 7) == 0x17 || S8(o, 7) == 0x18) {
            int is17 = (S8(o, 7) == 0x17);
            FL(o, 0x17c) = FL(o, 0x17c) * MF(0x44db80);
            int32_t sbits = S32(o, 0x17c);
            long double t = FL(o, 0x17c) * MF(0x44db80);
            FL(o, 0x17c) = t;
            uint32_t lb;
            if (sbits > 0) lb = U32(o, 0x17c);
            else           lb = FBITS(-FL(o, 0x17c));
            if ((int32_t)lb < 0x3c23d70a) U8(o, 8) = st + 1;
            long double r = LUT_4000((int16_t)(0x4000 - S16(o, 0x27a)));
            if (is17) {
                long double u = r * FL(o, 0x17c);
                float wx = FL(o, 0x8c) + FL(o, 0x17c);
                FL(o, 0x184) = u;
                FL(o, 0x8c) = wx;
                FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            } else {
                long double u = r * FL(o, 0x17c);
                float wx = FL(o, 0x8c) + FL(o, 0x17c);
                long double u2 = u * MF(0x44db88);
                FL(o, 0x8c) = wx;
                FL(o, 0x184) = u2;
                FL(o, 0x94) = FL(o, 0x94) + FL(o, 0x184);
            }
        }
        break;
    case 4:
        if (S8(o, 7) == 0x17) {
            if (STAGE_TIMER == 0x843) U8(o, 8) = st + 1;
        } else if (S8(o, 7) == 0x18) {
            if (STAGE_TIMER == 0x844) U8(o, 8) = st + 1;
        }
        break;
    case 5: {
        uint32_t force[3], at[3];
        U32(o, 0x18) = 0xff;
        SET_ANIM(o, 2, (uint8_t)(U8(o, 6) - 1));
        SET_MODEL(o, 0x48af20, 2, (uint8_t)(U8(o, 6) - 1));
        BODY_INIT(o, w, 0x480de0);
        U32(o, 0x3c) = 0x656f10;
        U32(o, 0x40) = 0x656a90;
        if (S8(o, 7) == 0x17) {
            force[0] = 0x4377c396; force[1] = 0; force[2] = 0x4328ea7f;
            at[0] = 0xbefae148; at[1] = 0x3f333333; at[2] = 0x3fe66666;
            PLAY_CUE(0xa01108ff);
            PLAY_CUE(0xa01107ff);
        } else if (S8(o, 7) == 0x18) {
            force[0] = 0xc38ea937; force[1] = 0; force[2] = 0xc2b873b6;
            at[0] = 0x3efae148; at[1] = 0x3f333333; at[2] = 0x3fe66666;
            PLAY_CUE(0xa0110aff);
        } else {
            /* the original passes uninitialised stack here; only kinds 0x17/0x18 use this state */
            force[0] = force[1] = force[2] = 0;
            at[0] = at[1] = at[2] = 0;
        }
        ADDFORCE(w, force, at);
        U32(o, 0x184) = 0;
        U32(o, 0x180) = 0;
        U32(o, 0x17c) = 0;
        SET_POS3(U32(o, 0x8c), U32(o, 0x24), U32(o, 0x94));
        {
            uint8_t b8 = U8(o, 8);
            U8(o, 9) = (uint8_t)(U8(o, 7) * 6);
            U8(o, 8) = b8 + 1;
        }
        break;
    }
    case 6: {
        OBJ_B160(o, 0, 2, (uint8_t)(U8(o, 6) - 1));
        U32(o, 0x18) |= 2;
        uint8_t c = U8(o, 9);
        U8(o, 9) = c + 1;
        if ((c & 3) == 0) {
            float v[3];
            v[1] = MF(0x4ea204) * MF(0x44dba4);
            v[0] = MF(0x4ea200) * MF(0x44db48) - MF(0x44db4c);
            v[2] = MF(0x4ea208) * MF(0x44db50) - MF(0x44db54);
            long double d = (long double)MF(0x4ea200) * MF(0x44dba8);
            uint32_t q = (uint32_t)(int64_t)d;
            if ((q & 3) == 0) SPAWN_13260(o, w, v, 0);
            else              SPAWN_13420(o, w, v);
        }
        if (U32(o, 0) & 0x40) {
            U32(o, 0x184) = 0;
            U32(o, 0x180) = 0;
            U32(o, 0x17c) = 0;
            U32(w, 0x68) = 0;
            U32(w, 0x64) = 0;
            U32(w, 0x60) = 0;
            U8(o, 8) = U8(o, 8) + 1;
        }
        break;
    }
    case 7: {
        uint8_t c = U8(o, 9);
        U8(o, 9) = c + 1;
        if ((c & 7) == 0) {
            float v[3];
            v[1] = MF(0x4ea204) * MF(0x44dba4);
            v[0] = MF(0x4ea200) * MF(0x44db48) - MF(0x44db4c);
            v[2] = MF(0x4ea208) * MF(0x44db50) - MF(0x44db54);
            SPAWN_13780(o, w, v, 0);
        }
        int32_t sub = S8(MEM(uint8_t *, 0x4cf164), 0xb);
        uint32_t force[3];
        const void *at;
        if (sub == 0) {
            if (STAGE_TIMER != 0xb16 || U8(o, 7) != 0x17) break;
            force[0] = 0xc2c80000; force[1] = 0; force[2] = 0x42200000;
            at = w + 0x84;
        } else if (sub == 1) {
            if (STAGE_TIMER != 0xb4f || U8(o, 7) != 0x18) break;
            force[0] = 0; force[1] = 0xc2c80000; force[2] = 0x42480000;
            at = w + 0xc0;
        } else {
            break;
        }
        ADDFORCE(w, force, at);
        PLAY_CUE(0xa01108ff);
        break;
    }
    default:
        break;
    }
    uint8_t s2 = U8(o, 8);
    if (s2 > 7) return;
    if (s2 <= 5) {
        OBJ_B030(o);
        OBJ_D6E0(o);
        return;
    }
    BODY_UPDATE(o, w);
    OBJ_B030(o);
    OBJ_BA70(o, w);
}

/* 0x439d60: a one-shot body prop: init body (if the parent is alive), halve the velocity, wait for the life flag. */
void __cdecl re_StageObj_State439d60(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    uint8_t st = U8(o, 8);
    switch (st) {
    case 0:
        if ((U32((uint8_t *)U32(o, 0x34), 0) & 0x80) == 0) {
            U32(o, 0x38) = 0x41c2a0;
        } else {
            BODY_INIT(o, w, 0x480b30);
        }
        U8(o, 8) = U8(o, 8) + 1;
        break;
    case 1: {
        float a = FL(o, 0x17c) * MF(0x44db78);
        float b = FL(o, 0x180) * MF(0x44db78);
        float c = FL(o, 0x184) * MF(0x44db78);
        FL(o, 0x17c) = a;
        FL(o, 0x180) = b;
        FL(o, 0x184) = c;
        U32(w, 0x68) = 0x3ca3d70a;
        U8(o, 8) = U8(o, 8) + 1;
        break;
    }
    case 2:
        if (U32(o, 0) & 0x40) U8(o, 8) = st + 1;
        break;
    case 3:
        U32(o, 0) &= 0xffffffbf;
        break;
    default:
        break;
    }
    OBJ_C6D0(o, 2, 3, 4, 5);
    BODY_UPDATE(o, w);
    OBJ_B030(o);
    OBJ_B9E0(o, w);
}

/* 0x439e50: a bigger body prop (kicked at 0.5 speed, random wobble sprays), drawn through matrix push/pop. */
void __cdecl re_StageObj_State439e50(uint8_t *o)
{
    uint8_t *w = o + 0x730;
    uint8_t st = U8(o, 8);
    switch (st) {
    case 0:
        BODY_INIT(o, w, 0x480798);
        U32(o, 0x40) = 0x656a90;
        U8(o, 8) = U8(o, 8) + 1;
        break;
    case 1: {
        uint32_t force[3], at[3];
        float a = FL(o, 0x17c) * MF(0x44db78);
        float b = FL(o, 0x180) * MF(0x44db78);
        float c = FL(o, 0x184) * MF(0x44db78);
        FL(o, 0x17c) = a;
        FL(o, 0x180) = b;
        FL(o, 0x184) = c;
        force[0] = 0; force[1] = 0x42200000; force[2] = 0;
        at[0] = 0x3f000000; at[1] = 0; at[2] = 0x3f000000;
        ADDFORCE(w, force, at);
        PLAY_CUE(0xa01108ff);
        U8(o, 9) = 0;
        for (uint8_t i = 7; i <= 10; i++) {
            uint32_t bit = 1u << i;
            if (U32(o, 0x1c) & bit) {
                SET_ANIM(o, i, i);
                SET_MODEL(o, 0x48afe8 + (uint32_t)i * 20, i, i);
                U32(o, 0x1c) &= ~bit;
            }
        }
        U8(o, 8) = U8(o, 8) + 1;
        break;
    }
    case 2: {
        if (U32(o, 0) & 0x40) U8(o, 8) = st + 1;
        uint8_t c = U8(o, 9);
        U8(o, 9) = c + 1;
        if ((c & 3) == 0) {
            float v[3];
            v[1] = MF(0x4ea204) * MF(0x44dbc0);
            v[0] = MF(0x4ea200) * MF(0x44db44) - MF(0x44dbbc);
            v[2] = MF(0x4ea208) * MF(0x44dbc4) - MF(0x44dbc8);
            SPAWN_13260(o, w, v, 0);
        }
        OBJ_B160(o, U32(o, 0x24), 7, 10);
        break;
    }
    case 3:
        U32(o, 0) &= 0xffffffbf;
        break;
    default:
        break;
    }
    OBJ_C6D0(o, 3, 4, 5, 6);
    BODY_UPDATE(o, w);
    OBJ_B030(o);
    MAT_PUSH();
    MAT_TRANS(U32(o, 0x8c), U32(o, 0x90), U32(o, 0x94));
    MAT_MUL(w);
    MAT_GET(o + 0x370);
    if ((U32(o, 0) & 0x40) == 0) {
        if (U32(o, 0x18) & 1) DRAW_OBJ(U32(o, 0x3c));
        OBJ_BAB0(o, 2, 6);
    }
    MAT_POP();
    if ((U32(o, 0) & 0x40) == 0) {
        OBJ_BAB0(o, 7, 10);
        OBJ_BCB0(o, w, 1);
    }
}
