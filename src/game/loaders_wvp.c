/* SE\*.WVP sound bank loader (Snd_LoadWvp 0x437ff0).
 *
 * .WVP file format (all little endian):
 *   +0x00  'W' 'V' 'P' <1 byte>       magic
 *   +0x04  u32 count                  number of sounds
 *   +0x08  u32 maxId                  highest sound id in the file
 *   +0x0c  count x WvpEntry (0x28 bytes each)
 *   then   the PCM data of every entry that has dataSize != 0, back to back, in entry order
 * WvpEntry: u32 id; PCM format {u16 formatTag, u16 channels, u32 samplesPerSec, u32 avgBytesPerSec,
 *   u16 blockAlign, u16 bitsPerSample, u32 reserved(+0x14)}; u32 dataSize (+0x18); u32 loopStart (+0x1c);
 *   u32 loopEnd (+0x20); u32 userParam (+0x24).
 * Each entry becomes a static DirectSound buffer; the per-bank table g_wvpBanks[bank] points at an
 * array of (maxId+1) WvpSlot {IDirectSoundBuffer *buf; u32 userParam; u16 loopEnd; u16 loopStart}, indexed by sound id.
 * The directory of bank files is the {id, name} table at 0x4b4048 (terminated by id 0xff).
 * This function needs a DirectSound device (g_dsound != NULL); headless Wine has none, so only the
 * early-out is exercised by the replay recordings: the rest is UNVERIFIED. */
#include "sys.h"

typedef struct WvpSlot {
    void *buf;             /* IDirectSoundBuffer*, NULL for an empty entry */
    uint32_t userParam;
    uint16_t loopEnd;
    uint16_t loopStart;
} WvpSlot;

typedef struct WvpEntry {
    uint32_t id;
    uint16_t formatTag, channels;
    uint32_t samplesPerSec, avgBytesPerSec;
    uint16_t blockAlign, bitsPerSample;
    uint32_t reserved;
    uint32_t dataSize, loopStart, loopEnd, userParam;
} WvpEntry;

typedef struct SoundFile { int32_t id; const char *name; } SoundFile;
#define SOUND_FILES ((const SoundFile *)(uintptr_t)0x4b4048)
#define WVP_BANKS ((struct { WvpSlot *slots; int32_t count; } *)(uintptr_t)0x4cfc90)
#define WVP_HEADER ((uint8_t *)(uintptr_t)0x4cfbe0)   /* 12-byte header read here */

typedef struct { void **vtbl; } ComObj;
#ifdef VC2_PORT
/* gcc ignores __stdcall on variadic function types (it calls them cdecl), which leaves the stack skewed after a real COM call (callee pops).
 * The hook build never reached a real IDirectSound (Wine headless), the native port does: fixed-arity casts. */
#define VC_FN(obj, slot) ((void *)(uintptr_t)(*(void ***)(obj))[slot])
#define VC_A(x) (uintptr_t)(x)
#define VC_N(a,b,c,d,e,f,g,n,...) n
#define VC_CAT(a,b) a##b
#define VC_CAT2(a,b) VC_CAT(a,b)
#define VC_CALL3(o,s,a,b,c)           ((HRESULT (__stdcall *)(void *, uintptr_t, uintptr_t, uintptr_t))VC_FN(o, s))((o), VC_A(a), VC_A(b), VC_A(c))
#define VC_CALL4(o,s,a,b,c,d)         ((HRESULT (__stdcall *)(void *, uintptr_t, uintptr_t, uintptr_t, uintptr_t))VC_FN(o, s))((o), VC_A(a), VC_A(b), VC_A(c), VC_A(d))
#define VC_CALL7(o,s,a,b,c,d,e,f,g)   ((HRESULT (__stdcall *)(void *, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))VC_FN(o, s))((o), VC_A(a), VC_A(b), VC_A(c), VC_A(d), VC_A(e), VC_A(f), VC_A(g))
#define VCALL(obj, slot, ...) VC_CAT2(VC_CALL, VC_N(__VA_ARGS__, 7,6,5,4,3,2,1,0))(obj, slot, __VA_ARGS__)
#else
#define VCALL(obj, slot, ...) ((HRESULT (__stdcall *)(void *, ...))(uintptr_t)(*(void ***)(obj))[slot])((obj), ##__VA_ARGS__)
#endif

int __cdecl re_Snd_LoadWvp(int bank)
{
    char path[256];
    DWORD got;
    SYS_COV();
    void *dsound = (void *)M32(0x4b40f0);
    if (dsound == NULL) return 0;
    if (bank < 0 || bank >= 0x99) return 0;
    if (WVP_BANKS[bank].slots != NULL) Snd_FreeWvp(bank);

    int i = 0;
    while (SOUND_FILES[i].id != 0xff && SOUND_FILES[i].id != bank) i++;
    if (SOUND_FILES[i].id == 0xff) return 0;

    wsprintfA(path, "..\\SE\\%s", SOUND_FILES[i].name);
    HANDLE h = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wsprintfA(path, "%sSE\\%s", (const char *)(uintptr_t)VA_g_cdRoot, SOUND_FILES[i].name);
        h = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) return 0;
    }
    ReadFile(h, WVP_HEADER, 0xc, &got, NULL);
    if (WVP_HEADER[0] != 'W' || WVP_HEADER[1] != 'V' || WVP_HEADER[2] != 'P') {
        CloseHandle(h);
        return 0;
    }
    uint32_t count = M32(0x4cfbe4), maxId = M32(0x4cfbe8);
    WvpEntry *entries = re_bulk_alloc(count * sizeof(WvpEntry));
    ReadFile(h, entries, count * sizeof(WvpEntry), &got, NULL);
    WvpSlot *slots = re_bulk_alloc((maxId + 1) * sizeof(WvpSlot));
    WVP_BANKS[bank].slots = slots;
    WVP_BANKS[bank].count = (int32_t)(maxId + 1);
    for (uint32_t n = 0; n < count; n++) {
        const WvpEntry *e = &entries[n];
        WvpSlot *s = &slots[e->id];
        s->loopStart = (uint16_t)e->loopStart;
        s->loopEnd = (uint16_t)e->loopEnd;
        s->userParam = e->userParam;
        if (e->dataSize == 0) {
            s->buf = NULL;
            continue;
        }
        struct { uint16_t tag, ch; uint32_t rate, avg; uint16_t align, bits, cb; } wfx;
        wfx.tag = e->formatTag; wfx.ch = e->channels; wfx.rate = e->samplesPerSec; wfx.avg = e->avgBytesPerSec;
        wfx.align = e->blockAlign; wfx.bits = e->bitsPerSample; wfx.cb = 0;
        struct { uint32_t size, flags, bytes, reserved; void *wfx; } desc = { 0x14, 0xea, e->dataSize, 0, &wfx };
        if (VCALL(dsound, 3, &desc, &s->buf, NULL) != 0) {   /* IDirectSound::CreateSoundBuffer */
            CloseHandle(h);
            re_bulk_free(entries);
            return 0;
        }
        void *p1, *p2;
        DWORD l1, l2;
        if (VCALL(s->buf, 11, 0, e->dataSize, &p1, &l1, &p2, &l2, 0) == 0) {   /* IDirectSoundBuffer::Lock */
            ReadFile(h, p1, l1, &got, NULL);
            if (l2 != 0) ReadFile(h, p2, l2, &got, NULL);
            VCALL(s->buf, 19, p1, l1, NULL, 0);                 /* IDirectSoundBuffer::Unlock */
        }
    }
    CloseHandle(h);
    re_bulk_free(entries);
    return 1;
}
