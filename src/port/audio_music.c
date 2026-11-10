/* Music for the native port: (1) the game's MIDS songs (SE\SONGn.MDS, midiStream*) rendered by TinySoundFont into the DirectSound mixer,
 * (2) CD-audio tracks (MCI cdaudio) played from user-ripped files. See docs/port-platform.md section "Audio / music".
 *
 *   VC2_SOUNDFONT=<file.sf2>   General MIDI bank for the MIDS songs; without it midiStreamOpen fails ("no driver") and the game plays no songs.
 *   VC2_CDMUSIC=<dir>          trackNN.ogg / trackNN.wav (NN = the MCI track number the game asks for, 02..); without it MCI open fails (no CD drive).
 *
 * Threading: music_mix() runs on the SDL audio thread with the audio device locked (called from dsound_mix). Every API entry below takes the same
 * lock (plat_audio_lock) around state changes. The game's MOM_DONE callback (Midi_StreamProc, game code) is never run on the audio thread: finished
 * headers are queued and music_pump() (called from plat_pump on the game thread) invokes the callback; midiOutReset invokes it synchronously. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "plat.h"

#define TSF_IMPLEMENTATION
#include "third_party/tsf.h"
#define STB_VORBIS_NO_PUSHDATA_API
#include "third_party/stb_vorbis.c"

void plat_audio_lock(void);
void plat_audio_unlock(void);

#define OUT_RATE 44100
#define MMSYSERR_NODRIVER 6
#define MIDIERR_UNPREPARED 64
#define MIDIERR_STILLPLAYING 65
#define MHDR_DONE 1
#define MHDR_PREPARED 2
#define MHDR_INQUEUE 4
#define MOM_DONE 0x3c9

/* ------------------------------------------------------------------ MIDI stream */
static tsf *g_sf;
static int g_sf_tried;
static char g_sf_path[512];

typedef struct {
    int      open, playing;
    void    *handle;
    uint32_t cb, inst;
    uint32_t div, tempo;                 /* ticks per quarter note, microseconds per quarter note */
    uint32_t *q[64];                     /* queued MIDIHDRs (ring) */
    int      qh, qn;
    uint32_t pos;                        /* byte offset into the head header's data */
    int      loaded;                     /* the event at `pos` has its delta loaded into `wait` */
    double   wait;                       /* output frames until that event fires */
    uint32_t *doneq[256];                /* headers finished, MOM_DONE not yet delivered */
    int      dh, dn;
    uint64_t events, notes, dones;       /* statistics */
} MidiStream;
static MidiStream M;
static int g_midi_log_songs;


/* Default music location when the env vars are unset: <game dir>/MUSIC holds trackNN.ogg|wav (CD audio ripped by the player) and
 * optionally one *.sf2 General MIDI soundfont. The web page and the native build use the same layout. */
#include <dirent.h>
#include <strings.h>
static const char *music_dir(void)
{
    static char d[512]; static int done;
    if (!done) {   /* plat_game_dir() is the PROJECT folder; MUSIC sits next to it in the install root */
        const char *g = plat_game_dir(); size_t n;
        char root[480];
        done = 1;
        snprintf(root, sizeof root, "%s", g && *g ? g : ".");
        n = strlen(root);
        if (n >= 8 && !strcasecmp(root + n - 8, "/PROJECT")) root[n - 8] = 0;
        snprintf(d, sizeof d, "%s/MUSIC", root[0] ? root : "/");
    }
    return d;
}
static int music_find_sf2(char *out, size_t n)
{
    DIR *dir = opendir(music_dir()); struct dirent *e; int ok = 0;
    if (!dir) return 0;
    while ((e = readdir(dir))) { size_t l = strlen(e->d_name); if (l > 4 && !strcasecmp(e->d_name + l - 4, ".sf2")) { snprintf(out, n, "%s/%s", music_dir(), e->d_name); ok = 1; break; } }
    closedir(dir);
    return ok;
}

static void sf_load_once(void)
{
    const char *p;
    if (g_sf_tried) return;
    g_sf_tried = 1;
    p = getenv("VC2_SOUNDFONT");
    if (p && *p) snprintf(g_sf_path, sizeof g_sf_path, "%s", p);
    else if (!music_find_sf2(g_sf_path, sizeof g_sf_path)) return;
    p = g_sf_path;
    g_sf = tsf_load_filename(p);
    if (!g_sf) { plat_log("music: cannot load soundfont %s", p); return; }
    tsf_set_output(g_sf, TSF_STEREO_INTERLEAVED, OUT_RATE, -9.0f);
    tsf_set_max_voices(g_sf, 64);
    plat_log("music: soundfont %s (%d presets)", p, tsf_get_presetcount(g_sf));
}

static double spt(void) { return (double)M.tempo * OUT_RATE / (1e6 * (M.div ? M.div : 96)); }   /* output frames per tick */

static void all_sounds_off(void)
{
    int c;
    if (!g_sf) return;
    for (c = 0; c < 16; c++) tsf_channel_sounds_off_all(g_sf, c);
}

static void finish_head(void)
{
    uint32_t *h = M.q[M.qh];
    h[4] = (h[4] & ~MHDR_INQUEUE) | MHDR_DONE;
    M.qh = (M.qh + 1) % 64; M.qn--;
    M.pos = 0; M.loaded = 0;
    if (M.dn < 256) M.doneq[(M.dh + M.dn++) % 256] = h;
}

/* execute the event at M.pos of the head header and step over it */
static void fire_event(void)
{
    uint32_t *h = M.q[M.qh];
    uint32_t *e = (uint32_t *)(uintptr_t)(h[0] + M.pos);
    uint32_t ev = e[2], b = ev >> 24;
    M.events++;
    if (b & 0x80) {                                  /* long message (sysex / comment / version): skipped */
        M.pos += 12 + ((ev & 0xffffff) + 3 & ~3u);
        return;
    }
    M.pos += 12;
    if ((b & 0x3f) == 1) { M.tempo = ev & 0xffffff; if (!M.tempo) M.tempo = 500000; return; }   /* MEVT_TEMPO */
    if ((b & 0x3f) != 0) return;                     /* MEVT_NOP */
    {
        int st = ev & 0xff, d1 = (ev >> 8) & 0x7f, d2 = (ev >> 16) & 0x7f, ch = st & 15;
        switch (st & 0xf0) {
        case 0x80: tsf_channel_note_off(g_sf, ch, d1); break;
        case 0x90: if (d2) { tsf_channel_note_on(g_sf, ch, d1, d2 / 127.0f); M.notes++; } else tsf_channel_note_off(g_sf, ch, d1); break;
        case 0xb0: tsf_channel_midi_control(g_sf, ch, d1, d2); break;
        case 0xc0: tsf_channel_set_presetnumber(g_sf, ch, d1, ch == 9); break;
        case 0xe0: tsf_channel_set_pitchwheel(g_sf, ch, d1 | (d2 << 7)); break;
        default: break;
        }
    }
}

/* audio thread: add `frames` of music into acc (interleaved s32 stereo) */
static void midi_mix(int32_t *acc, int frames)
{
    static int16_t tmp[2048 * 2];
    int done = 0;
    if (!M.open || !g_sf) return;
    while (done < frames) {
        int n = frames - done, i;
        if (n > 2048) n = 2048;
        if (M.playing && M.qn) {
            uint32_t *h = M.q[M.qh];
            if (!M.loaded) {
                if (M.pos + 12 > h[2]) { finish_head(); continue; }
                M.wait = ((uint32_t *)(uintptr_t)(h[0] + M.pos))[0] * spt();
                M.loaded = 1;
            }
            if (M.wait <= 0) { fire_event(); M.loaded = 0; continue; }
            if (M.wait < n) n = (int)ceil(M.wait);
            M.wait -= n;
        }
        tsf_render_short(g_sf, tmp, n, 0);
        for (i = 0; i < n * 2; i++) acc[done * 2 + i] += tmp[i];
        done += n;
    }
}

static void deliver_done(void)
{
    for (;;) {
        uint32_t *h = NULL;
        uint32_t cb, inst;
        void *hd;
        plat_audio_lock();
        if (M.dn) { h = M.doneq[M.dh]; M.dh = (M.dh + 1) % 256; M.dn--; }
        cb = M.cb; inst = M.inst; hd = M.handle;
        plat_audio_unlock();
        if (!h) return;
        M.dones++;
        if (cb) ((void (PSTD *)(void *, UINT, DWORD, DWORD, DWORD))(uintptr_t)cb)(hd, MOM_DONE, inst, (DWORD)(uintptr_t)h, 0);
    }
}

UINT PSTD midiStreamOpen(void *ph, UINT *pid, DWORD n, DWORD cb, DWORD inst, DWORD fl)
{
    (void)pid; (void)n;
    sf_load_once();
    if (!g_sf) return MMSYSERR_NODRIVER;
    plat_audio_lock();
    memset(&M, 0, sizeof M);
    M.open = 1;
    M.handle = (void *)(uintptr_t)0x4d494453;
    M.div = 96; M.tempo = 500000;
    if ((fl & 0x70000) == 0x30000) { M.cb = cb; M.inst = inst; }      /* CALLBACK_FUNCTION */
    tsf_reset(g_sf);
    tsf_channel_set_presetnumber(g_sf, 9, 0, 1);
    plat_audio_unlock();
    if (ph) *(void **)ph = M.handle;
    plat_log("music: midiStreamOpen (frame %u)", plat_frame_count());
    return 0;
}

UINT PSTD midiStreamClose(void *h)
{
    (void)h;
    plat_audio_lock();
    if (g_sf) all_sounds_off();
    M.open = 0; M.playing = 0; M.qn = 0; M.dn = 0;
    plat_audio_unlock();
    return 0;
}
UINT PSTD midiStreamPause(void *h)
{
    (void)h;
    plat_audio_lock();
    M.playing = 0;
    all_sounds_off();
    plat_audio_unlock();
    return 0;
}
UINT PSTD midiStreamRestart(void *h)
{
    (void)h;
    plat_audio_lock();
    M.playing = 1;
    plat_audio_unlock();
    return 0;
}
UINT PSTD midiStreamOut(void *h, void *hdr, UINT n)
{
    uint32_t *p = (uint32_t *)hdr;
    (void)h; (void)n;
    if (!g_sf || !M.open) return MMSYSERR_NODRIVER;
    if (!(p[4] & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    plat_audio_lock();
    if (M.qn >= 64) { plat_audio_unlock(); return MIDIERR_STILLPLAYING; }
    p[4] = (p[4] & ~MHDR_DONE) | MHDR_INQUEUE;
    M.q[(M.qh + M.qn++) % 64] = p;
    plat_audio_unlock();
    return 0;
}
UINT PSTD midiStreamProperty(void *h, uint8_t *p, DWORD f)
{
    (void)h;
    if (!g_sf || !M.open) return MMSYSERR_NODRIVER;
    plat_audio_lock();
    if (f & 0x80000000u) {
        if (f & 1) M.div = *(DWORD *)(p + 4) & 0x7fff;          /* MIDIPROP_TIMEDIV */
        if (f & 2) { M.tempo = *(DWORD *)(p + 4); if (!M.tempo) M.tempo = 500000; }   /* MIDIPROP_TEMPO */
    } else {
        if (f & 1) *(DWORD *)(p + 4) = M.div;
        if (f & 2) *(DWORD *)(p + 4) = M.tempo;
    }
    plat_audio_unlock();
    return 0;
}
UINT PSTD midiOutPrepareHeader(void *h, void *hdr, UINT n)
{
    (void)h; (void)n;
    if (!g_sf) return MMSYSERR_NODRIVER;
    ((uint32_t *)hdr)[4] |= MHDR_PREPARED;
    return 0;
}
UINT PSTD midiOutUnprepareHeader(void *h, void *hdr, UINT n)
{
    uint32_t *p = (uint32_t *)hdr;
    (void)h; (void)n;
    if (p[4] & MHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    p[4] &= ~MHDR_PREPARED;
    return 0;
}
/* on a stream handle: stop, return every queued header (MOM_DONE, delivered synchronously like the driver does) and silence the synth */
UINT PSTD midiOutReset(void *h)
{
    (void)h;
    if (!g_sf || !M.open) return 0;
    plat_audio_lock();
    M.playing = 0;
    while (M.qn) finish_head();
    all_sounds_off();
    plat_audio_unlock();
    deliver_done();
    return 0;
}

/* ------------------------------------------------------------------ CD audio (MCI) */
typedef struct {
    int      avail;                      /* VC2_CDMUSIC set */
    int      open;
    char     dir[400];
    uint32_t timefmt;                    /* MCI_FORMAT_*: 0 ms, 10 TMSF */
    int      track;                      /* track whose PCM is loaded */
    int16_t *pcm;                        /* 44100 Hz stereo */
    size_t   frames, pos;
    int      playing, paused;
    int      last_played;
} Cd;
static Cd CDS;
static int g_cd_tried;

static void cd_env(void)
{
    const char *d;
    if (g_cd_tried) return;
    g_cd_tried = 1;
    d = getenv("VC2_CDMUSIC");
    if (d && *d) { snprintf(CDS.dir, sizeof CDS.dir, "%s", d); CDS.avail = 1; }
    else { DIR *t = opendir(music_dir()); if (t) { closedir(t); snprintf(CDS.dir, sizeof CDS.dir, "%s", music_dir()); CDS.avail = 1; } }
}

static uint8_t *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    long sz;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); sz = ftell(f); fseek(f, 0, SEEK_SET);
    b = (uint8_t *)malloc((size_t)sz + 1);
    if (!b || fread(b, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(b); return NULL; }
    fclose(f);
    *n = (size_t)sz;
    return b;
}

/* decode to 44.1 kHz stereo s16; returns malloc'd buffer + frame count */
static int16_t *decode_any(const char *base, size_t *frames_out)
{
    char path[512];
    int ch = 0, rate = 0, n;
    short *raw = NULL;
    size_t frames = 0;
    snprintf(path, sizeof path, "%s.ogg", base);
    n = stb_vorbis_decode_filename(path, &ch, &rate, &raw);
    if (n > 0 && raw) frames = (size_t)n;
    else {
        size_t sz, p = 12;
        uint8_t *b;
        snprintf(path, sizeof path, "%s.wav", base);
        b = read_file(path, &sz);
        if (!b || sz < 44 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) { free(b); return NULL; }
        ch = 0; rate = 0;
        while (p + 8 <= sz) {
            uint32_t len = b[p + 4] | b[p + 5] << 8 | b[p + 6] << 16 | (uint32_t)b[p + 7] << 24;
            if (!memcmp(b + p, "fmt ", 4) && p + 24 <= sz) {
                if ((b[p + 8] | b[p + 9] << 8) != 1 || (b[p + 22] | b[p + 23] << 8) != 16) { free(b); return NULL; }
                ch = b[p + 10] | b[p + 11] << 8;
                rate = (int)(b[p + 12] | b[p + 13] << 8 | b[p + 14] << 16 | (uint32_t)b[p + 15] << 24);
            } else if (!memcmp(b + p, "data", 4) && ch > 0 && rate > 0) {
                if (p + 8 + len > sz) len = (uint32_t)(sz - p - 8);
                frames = len / (2 * (size_t)ch);
                raw = (short *)malloc(len + 4);
                memcpy(raw, b + p + 8, frames * 2 * (size_t)ch);
                break;
            }
            p += 8 + len + (len & 1);
        }
        free(b);
        if (!raw) return NULL;
    }
    {
        size_t outn = (size_t)((double)frames * OUT_RATE / rate), i;
        int16_t *o = (int16_t *)malloc(outn * 4 + 4);
        for (i = 0; i < outn; i++) {
            double s = (double)i * rate / OUT_RATE;
            size_t i0 = (size_t)s, i1 = i0 + 1 < frames ? i0 + 1 : i0;
            double fr = s - (double)i0;
            int c;
            for (c = 0; c < 2; c++) {
                int cc = ch == 1 ? 0 : c;
                double a = raw[i0 * (size_t)ch + (size_t)cc], d = raw[i1 * (size_t)ch + (size_t)cc];
                o[i * 2 + (size_t)c] = (int16_t)(a + (d - a) * fr);
            }
        }
        free(raw);
        *frames_out = outn;
        return o;
    }
}

static int cd_load(int track)
{
    char base[512];
    int16_t *pcm;
    size_t frames;
    if (CDS.pcm && CDS.track == track) return 1;
    snprintf(base, sizeof base, "%s/track%02d", CDS.dir, track);
    pcm = decode_any(base, &frames);
    if (!pcm) { snprintf(base, sizeof base, "%s/TRACK%02d", CDS.dir, track); pcm = decode_any(base, &frames); }
    if (!pcm) { plat_log("music: no file for CD track %d in %s", track, CDS.dir); return 0; }
    plat_audio_lock();
    free(CDS.pcm);
    CDS.pcm = pcm; CDS.frames = frames; CDS.pos = 0; CDS.track = track; CDS.playing = CDS.paused = 0;
    plat_audio_unlock();
    return 1;
}

static void cd_mix(int32_t *acc, int frames)
{
    int i;
    if (!CDS.playing || CDS.paused || !CDS.pcm) return;
    for (i = 0; i < frames && CDS.pos < CDS.frames; i++, CDS.pos++) {
        acc[i * 2] += CDS.pcm[CDS.pos * 2] * 7 / 10;
        acc[i * 2 + 1] += CDS.pcm[CDS.pos * 2 + 1] * 7 / 10;
    }
    if (CDS.pos >= CDS.frames) CDS.playing = 0;
}

#define MCI_OPEN 0x803
#define MCI_CLOSE 0x804
#define MCI_PLAY 0x806
#define MCI_STOP 0x808
#define MCI_PAUSE 0x809
#define MCI_SET 0x80d
#define MCI_STATUS 0x814
#define MCI_RESUME 0x855
#define MCIERR_DEVICE_NOT_INSTALLED 0x113
#define MCIERR_OUTOFRANGE 0x111
#define MCIERR_UNSUPPORTED_FUNCTION 0x112

DWORD PSTD mciSendCommandA(UINT dev, UINT msg, DWORD flags, DWORD parm)
{
    uint32_t *p = (uint32_t *)(uintptr_t)parm;
    cd_env();
    if (!CDS.avail) return MCIERR_DEVICE_NOT_INSTALLED;
    switch (msg) {
    case MCI_OPEN:
        CDS.open = 1; CDS.timefmt = 0;
        if (p) p[1] = 1;                                   /* wDeviceID */
        plat_log("music: MCI cdaudio open (dir %s)", CDS.dir);
        return 0;
    case MCI_CLOSE:
        plat_audio_lock(); CDS.playing = CDS.paused = 0; plat_audio_unlock();
        return 0;
    case MCI_SET:
        if ((flags & 0x400) && p) CDS.timefmt = p[1];
        return 0;
    case MCI_STATUS: {
        uint32_t item = p ? p[2] : 0;
        if (!p) return MCIERR_UNSUPPORTED_FUNCTION;
        p[1] = 0;
        if (item == 1) {                                    /* MCI_STATUS_LENGTH of track p[3] */
            uint32_t ms;
            if (!cd_load((int)(p[3] & 0xff))) return MCIERR_OUTOFRANGE;
            ms = (uint32_t)((uint64_t)CDS.frames * 1000 / OUT_RATE);
            if (CDS.timefmt == 10) { uint32_t s = ms / 1000; p[1] = (s / 60) | ((s % 60) << 8) | (((ms % 1000) * 75 / 1000) << 16); }   /* MCI_MAKE_MSF */
            else p[1] = ms;
        } else if (item == 2) {                             /* POSITION */
            p[1] = (uint32_t)((uint64_t)CDS.pos * 1000 / OUT_RATE);
        } else if (item == 3) {                             /* NUMBER_OF_TRACKS */
            p[1] = 20;
        } else if (item == 4) {                             /* MODE: 525 stopped, 526 playing, 529 paused */
            p[1] = (CDS.playing && !CDS.paused) ? 526 : (CDS.paused ? 529 : 525);
        } else if (item == 7 || item == 9) {                /* READY / MEDIA_PRESENT */
            p[1] = 1;
        }
        return 0;
    }
    case MCI_PLAY:
        if (flags & 4) {                                    /* MCI_FROM: track number in the low byte (TMSF) */
            int trk = (int)(p[1] & 0xff);
            if (!cd_load(trk)) return MCIERR_OUTOFRANGE;
            plat_audio_lock(); CDS.pos = 0; CDS.playing = 1; CDS.paused = 0; plat_audio_unlock();
            plat_log("music: CD track %d play (frame %u)", trk, plat_frame_count());
            CDS.last_played = trk;
        } else if (CDS.pcm) {                                 /* resume */
            plat_audio_lock(); CDS.playing = 1; CDS.paused = 0; plat_audio_unlock();
        }
        return 0;
    case MCI_PAUSE:
        plat_audio_lock(); if (CDS.playing) CDS.paused = 1; plat_audio_unlock();
        return 0;
    case MCI_RESUME:
        plat_audio_lock(); CDS.paused = 0; plat_audio_unlock();
        return 0;
    case MCI_STOP:
        plat_audio_lock(); CDS.playing = CDS.paused = 0; plat_audio_unlock();
        return 0;
    default:
        return 0;
    }
    (void)dev;
}

/* ------------------------------------------------------------------ hooks for the mixer / pump */
/* proof statistics: RMS of the MIDI and CD contributions per second of output (printed by music_report at shutdown, VC2_PLAT_LOG) */
#define MAXSEC 900
static unsigned g_rms[2][MAXSEC];
static double g_sq[2];
static unsigned g_secframes, g_sec;

void music_mix(int32_t *acc, int frames)
{
    static int32_t *tmp; static int tmpn;
    int i;
    if (frames * 2 > tmpn) { free(tmp); tmpn = frames * 2; tmp = (int32_t *)malloc((size_t)tmpn * sizeof(int32_t)); }
    for (i = 0; i < frames * 2; i++) tmp[i] = 0;
    midi_mix(tmp, frames);
    for (i = 0; i < frames * 2; i++) { g_sq[0] += (double)tmp[i] * tmp[i]; acc[i] += tmp[i]; tmp[i] = 0; }
    cd_mix(tmp, frames);
    for (i = 0; i < frames * 2; i++) { g_sq[1] += (double)tmp[i] * tmp[i]; acc[i] += tmp[i]; }
    g_secframes += (unsigned)frames;
    while (g_secframes >= OUT_RATE) {
        if (g_sec < MAXSEC) { g_rms[0][g_sec] = (unsigned)sqrt(g_sq[0] / (OUT_RATE * 2.0)); g_rms[1][g_sec] = (unsigned)sqrt(g_sq[1] / (OUT_RATE * 2.0)); g_sec++; }
        g_sq[0] = g_sq[1] = 0; g_secframes -= OUT_RATE;
    }
}

void music_pump(void)
{
    if (M.dn) deliver_done();
}

void music_report(void)
{
    unsigned i;
    char buf[MAXSEC * 7 + 64];
    int k, n;
    if (!getenv("VC2_PLAT_LOG")) return;
    for (k = 0; k < 2; k++) {
        n = snprintf(buf, sizeof buf, "music: %s rms per second:", k ? "cd" : "midi");
        for (i = 0; i < g_sec && n < (int)sizeof buf - 8; i++) n += snprintf(buf + n, sizeof buf - (size_t)n, " %u", g_rms[k][i]);
        plat_log("%s", buf);
    }
    plat_log("music: midi events %llu notes %llu, MOM_DONE callbacks %llu, last CD track %d", M.events, M.notes, M.dones, CDS.last_played);
}
