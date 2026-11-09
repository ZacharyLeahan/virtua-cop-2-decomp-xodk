/* DirectSound (DX5 COM vtables) as a software mixer. The game creates static secondary buffers from the SE\*.WVP banks
 * (CreateSoundBuffer, Lock/Unlock), duplicates them per voice (DuplicateSoundBuffer) and drives Play/Stop/SetVolume/SetFrequency/
 * GetStatus (misc_b18.c, loaders_wvp.c). dsound_mix() is called from the SDL audio callback (plat_sdl.c) with the audio device
 * locked; all COM entry points take the same lock. Output format: 44100 Hz s16 stereo. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "plat.h"

#define DS_OK 0
#define DSERR_INVALIDPARAM 0x80070057u
#define DSERR_UNSUPPORTED 0x80004001u
#define DSBPLAY_LOOPING 1
#define DSBSTATUS_PLAYING 1
#define DSBSTATUS_LOOPING 4
#define OUT_RATE 44100

void plat_audio_lock(void);        /* plat_sdl.c: SDL_LockAudioDevice / no-op when no device */
void plat_audio_unlock(void);

typedef struct { uint8_t *data; uint32_t size; int refs; } Pcm;
typedef struct {
    void **vtbl;
    int   refs;
    Pcm  *pcm;
    uint32_t rate; uint16_t channels, bits;
    int   primary;
    int   playing, looping;
    double pos;                    /* in source frames */
    int32_t vol, pan;              /* hundredths of a dB / pan */
    uint32_t freq;
    int   alive;
} SBuf;

#define MAXB 256
static SBuf *g_bufs[MAXB];
static int g_peak;
int dsound_peak(void) { return g_peak; }   /* statistics for the isolation test */

static void reg(SBuf *b) { int i; for (i = 0; i < MAXB; i++) if (!g_bufs[i]) { g_bufs[i] = b; return; } }
static void unreg(SBuf *b) { int i; for (i = 0; i < MAXB; i++) if (g_bufs[i] == b) g_bufs[i] = NULL; }

static float db_gain(int mb) { if (mb <= -10000) return 0.f; if (mb >= 0) return 1.f; return powf(10.f, (float)mb / 2000.f); }

/* mix `frames` stereo frames into out (s16, interleaved) */
void music_mix(int32_t *acc, int frames);   /* audio_music.c */

void dsound_mix(int16_t *out, int frames)
{
    int i, n;
    int32_t *acc = (int32_t *)calloc((size_t)frames * 2, sizeof(int32_t));
    for (i = 0; i < MAXB; i++) {
        SBuf *b = g_bufs[i];
        double step;
        float gl, gr, g;
        uint32_t bpf;
        if (!b || !b->playing || !b->pcm || b->primary || !b->pcm->size) continue;
        bpf = (uint32_t)(b->channels * (b->bits / 8));
        if (!bpf) continue;
        step = (double)(b->freq ? b->freq : b->rate) / OUT_RATE;
        g = db_gain(b->vol);
        gl = g * (b->pan > 0 ? db_gain(-b->pan) : 1.f);
        gr = g * (b->pan < 0 ? db_gain(b->pan) : 1.f);
        for (n = 0; n < frames; n++) {
            uint32_t fi = (uint32_t)b->pos, nfr = b->pcm->size / bpf;
            const uint8_t *p;
            int32_t l, r;
            if (fi >= nfr) {
                if (b->looping) { b->pos -= (double)nfr; fi = (uint32_t)b->pos; if (fi >= nfr) fi = 0; }
                else { b->playing = 0; break; }
            }
            p = b->pcm->data + fi * bpf;
            if (b->bits == 16) { l = ((const int16_t *)p)[0]; r = b->channels == 2 ? ((const int16_t *)p)[1] : l; }
            else { l = ((int)p[0] - 128) << 8; r = b->channels == 2 ? ((int)p[1] - 128) << 8 : l; }
            acc[n * 2] += (int32_t)(l * gl);
            acc[n * 2 + 1] += (int32_t)(r * gr);
            b->pos += step;
        }
    }
    music_mix(acc, frames);
    for (n = 0; n < frames * 2; n++) { int32_t v = acc[n]; out[n] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v)); if (out[n] > g_peak) g_peak = out[n]; }
    free(acc);
}

/* ------------------------------------------------------------------ IDirectSoundBuffer */
static HRESULT PSTD sb_qi(SBuf *b, const void *iid, void **out) { (void)iid; b->refs++; *out = b; return DS_OK; }
static ULONG PSTD sb_addref(SBuf *b) { return (ULONG)++b->refs; }
static ULONG PSTD sb_release(SBuf *b)
{
    plat_audio_lock();
    if (--b->refs > 0) { int r = b->refs; plat_audio_unlock(); return (ULONG)r; }
    unreg(b);
    plat_audio_unlock();
    if (b->pcm && --b->pcm->refs <= 0) { free(b->pcm->data); free(b->pcm); }
    free(b);
    return 0;
}
static HRESULT PSTD sb_getcaps(SBuf *b, uint32_t *caps)
{
    if (!caps || caps[0] < 20) return DSERR_INVALIDPARAM;
    caps[1] = 0; caps[2] = b->pcm ? b->pcm->size : 0; caps[3] = 0; caps[4] = 0;
    return DS_OK;
}
static HRESULT PSTD sb_getpos(SBuf *b, uint32_t *play, uint32_t *write)
{
    uint32_t bpf = (uint32_t)(b->channels * (b->bits / 8));
    uint32_t p = (uint32_t)b->pos * bpf;
    if (play) *play = p;
    if (write) *write = p;
    return DS_OK;
}
static HRESULT PSTD sb_getvol(SBuf *b, int32_t *v) { *v = b->vol; return DS_OK; }
static HRESULT PSTD sb_getpan(SBuf *b, int32_t *v) { *v = b->pan; return DS_OK; }
static HRESULT PSTD sb_getfreq(SBuf *b, uint32_t *f) { *f = b->freq ? b->freq : b->rate; return DS_OK; }
static HRESULT PSTD sb_getstatus(SBuf *b, uint32_t *s)
{
    plat_audio_lock();
    *s = (b->playing ? DSBSTATUS_PLAYING : 0) | (b->playing && b->looping ? DSBSTATUS_LOOPING : 0);
    plat_audio_unlock();
    return DS_OK;
}
static HRESULT PSTD sb_nop(SBuf *b) { (void)b; return DS_OK; }
static HRESULT PSTD sb_lock(SBuf *b, uint32_t off, uint32_t bytes, void **p1, uint32_t *l1, void **p2, uint32_t *l2, uint32_t flags)
{
    uint32_t size = b->pcm ? b->pcm->size : 0;
    (void)flags;
    if (b->primary || !size) return DSERR_UNSUPPORTED;
    if (off >= size) return DSERR_INVALIDPARAM;
    if (flags & 2) bytes = size;                       /* DSBLOCK_ENTIREBUFFER */
    if (off + bytes <= size) { *p1 = b->pcm->data + off; *l1 = bytes; if (p2) *p2 = NULL; if (l2) *l2 = 0; }
    else { *p1 = b->pcm->data + off; *l1 = size - off; if (p2) *p2 = b->pcm->data; if (l2) *l2 = off + bytes - size; }
    return DS_OK;
}
static HRESULT PSTD sb_play(SBuf *b, uint32_t r1, uint32_t r2, uint32_t flags)
{
    (void)r1; (void)r2;
    plat_audio_lock();
    b->playing = 1; b->looping = (flags & DSBPLAY_LOOPING) != 0;
    plat_audio_unlock();
    return DS_OK;
}
static HRESULT PSTD sb_setpos(SBuf *b, uint32_t pos)
{
    uint32_t bpf = (uint32_t)(b->channels * (b->bits / 8));
    plat_audio_lock();
    b->pos = bpf ? (double)(pos / bpf) : 0;
    plat_audio_unlock();
    return DS_OK;
}
static HRESULT PSTD sb_setvol(SBuf *b, int32_t v) { plat_audio_lock(); b->vol = v; plat_audio_unlock(); return DS_OK; }
static HRESULT PSTD sb_setpan(SBuf *b, int32_t v) { plat_audio_lock(); b->pan = v; plat_audio_unlock(); return DS_OK; }
static HRESULT PSTD sb_setfreq(SBuf *b, uint32_t f) { plat_audio_lock(); b->freq = f; plat_audio_unlock(); return DS_OK; }
static HRESULT PSTD sb_stop(SBuf *b) { plat_audio_lock(); b->playing = 0; plat_audio_unlock(); return DS_OK; }
static HRESULT PSTD sb_unlock(SBuf *b, void *p1, uint32_t l1, void *p2, uint32_t l2) { (void)b; (void)p1; (void)l1; (void)p2; (void)l2; return DS_OK; }

static void *g_sb_vtbl[21] = {
    (void *)sb_qi, (void *)sb_addref, (void *)sb_release, (void *)sb_getcaps, (void *)sb_getpos,
    (void *)sb_nop /* GetFormat */, (void *)sb_getvol, (void *)sb_getpan, (void *)sb_getfreq, (void *)sb_getstatus,
    (void *)sb_nop /* Initialize */, (void *)sb_lock, (void *)sb_play, (void *)sb_setpos, (void *)sb_nop /* SetFormat */,
    (void *)sb_setvol, (void *)sb_setpan, (void *)sb_setfreq, (void *)sb_stop, (void *)sb_unlock, (void *)sb_nop /* Restore */
};

/* ------------------------------------------------------------------ IDirectSound */
typedef struct { void **vtbl; int refs; } DSObj;
typedef struct { uint16_t tag, ch; uint32_t rate, avg; uint16_t align, bits, cb; } WaveFmt;
typedef struct { uint32_t size, flags, bytes, reserved; const WaveFmt *wfx; } BufDesc;

static HRESULT PSTD ds_qi(DSObj *d, const void *iid, void **out) { (void)iid; d->refs++; *out = d; return DS_OK; }
static ULONG PSTD ds_addref(DSObj *d) { return (ULONG)++d->refs; }
static ULONG PSTD ds_release(DSObj *d)
{
    if (--d->refs > 0) return (ULONG)d->refs;
    free(d);
    return 0;
}
static HRESULT PSTD ds_createbuffer(DSObj *d, const BufDesc *desc, void **out, void *outer)
{
    SBuf *b;
    (void)d; (void)outer;
    if (!desc || desc->size < 16) return DSERR_INVALIDPARAM;
    b = (SBuf *)calloc(1, sizeof *b);
    b->vtbl = g_sb_vtbl; b->refs = 1; b->alive = 1;
    if (desc->flags & 1) { b->primary = 1; b->rate = OUT_RATE; b->channels = 2; b->bits = 16; }
    else {
        if (!desc->wfx || !desc->bytes) { free(b); return DSERR_INVALIDPARAM; }
        b->rate = desc->wfx->rate; b->channels = desc->wfx->ch ? desc->wfx->ch : 1; b->bits = desc->wfx->bits ? desc->wfx->bits : 8;
        b->pcm = (Pcm *)calloc(1, sizeof *b->pcm);
        b->pcm->data = (uint8_t *)calloc(1, desc->bytes + 8);
        b->pcm->size = desc->bytes; b->pcm->refs = 1;
    }
    plat_audio_open();
    plat_audio_lock();
    reg(b);
    plat_audio_unlock();
    *out = b;
    return DS_OK;
}
static HRESULT PSTD ds_getcaps(DSObj *d, void *caps) { (void)d; (void)caps; return DS_OK; }
static HRESULT PSTD ds_duplicate(DSObj *d, SBuf *src, void **out)
{
    SBuf *b;
    (void)d;
    if (!src || !src->pcm) return DSERR_INVALIDPARAM;
    b = (SBuf *)calloc(1, sizeof *b);
    *b = *src;
    b->refs = 1; b->playing = 0; b->pos = 0;
    plat_audio_lock();
    b->pcm->refs++;
    reg(b);
    plat_audio_unlock();
    *out = b;
    return DS_OK;
}
static HRESULT PSTD ds_setcoop(DSObj *d, HWND w, DWORD level) { (void)d; (void)w; (void)level; return DS_OK; }
static HRESULT PSTD ds_nop(DSObj *d) { (void)d; return DS_OK; }

static void *g_ds_vtbl[11] = {
    (void *)ds_qi, (void *)ds_addref, (void *)ds_release, (void *)ds_createbuffer, (void *)ds_getcaps, (void *)ds_duplicate,
    (void *)ds_setcoop, (void *)ds_nop /* Compact */, (void *)ds_nop, (void *)ds_nop, (void *)ds_nop /* Initialize */
};

HRESULT PSTD DirectSoundCreate(const void *guid, void **out, void *outer)
{
    DSObj *d;
    (void)guid; (void)outer;
    if (plat_init() != 0 || plat_audio_open() != 0) { *out = NULL; return 0x88780078u; }    /* DSERR_NODRIVER: the game continues silent */
    d = (DSObj *)calloc(1, sizeof *d);
    d->vtbl = g_ds_vtbl; d->refs = 1;
    *out = d;
    return DS_OK;
}
