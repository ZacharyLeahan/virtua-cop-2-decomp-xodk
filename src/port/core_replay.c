/* VC2_PORT: deterministic input replay + per-tick state/draw hashes, in the format of the hook build's harness
 * (src/harness/input.c, statehash.c, drawhash.c, arena.c, clock.c, poke.c), so tools/replay_diff.py compares a port run with a Wine
 * baseline directly. Enabled by VC2_INPUT=<file.vc2i>; VC2_HASHOUT=<dir> receives hashes.bin and draw.bin (default ./replay-out).
 * Env: VC2_DRAWHASH=0 (off), VC2_EXCLUDE=<file> (extra exclusion list), VC2_POKES=<file|none> (default pokes.txt beside the input),
 * VC2_MAXTICKS, VC2_DUMPTICK=n (writes dump_n.bin like the harness). The hash code is a verbatim copy of the harness' (same hash functions).
 * Owner: port-replay. */
#define _GNU_SOURCE
#include "port.h"
#include "../game/game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <strings.h>
#include <sys/stat.h>
#ifndef VC2_WASM
#include <sys/personality.h>
#endif
#include <fcntl.h>

/* wasm-replay: the same file builds for wasm (docs/port.md "wasm-replay"): no ASLR re-exec, arenas inside the linear memory, no x87 / stack-transparency tricks */
#ifdef VC2_WASM
#define STDC
#else
#define STDC __attribute__((stdcall))
#endif
#define G32(va)  MEM(uint32_t, va)
#define HGL0(slot)        ((int (__stdcall *)(void))G32(slot))
#define HGL1(slot, a)     ((int (__stdcall *)(uintptr_t))G32(slot))((uintptr_t)(a))
#define C0(R, va)         CALL(R, __cdecl, va, (void))()

extern uint32_t g_reTick;
uint32_t g_port_spr_ra;                       /* set by the r3d_sprite.c shims: which exe builder is calling DrawSprite */
void (*g_port_poll_kb_hook)(void);            /* misc_unv_b5.c calls these instead of DirectInput when set */
void (*g_port_poll_ms_hook)(void);

static int g_active;
static char g_outdir[512];
static uint32_t g_maxticks, g_dumptick;
static int g_draw_on = 1;

/* Replay needs reproducible heap/stack/mmap addresses (libc and plat objects whose pointers end up in the exe's .data): disable ASLR and
 * re-exec ourselves once, before anything is mapped (the Wine harness gets this from a fixed Wine environment). */
#ifndef VC2_WASM
__attribute__((constructor)) static void rp_no_aslr(void)
{
    if (!getenv("VC2_INPUT")) return;
    int p = personality(0xffffffff);
    if (p == -1 || (p & ADDR_NO_RANDOMIZE)) return;
    if (personality(p | ADDR_NO_RANDOMIZE) == -1) return;
    char buf[8192]; int fd = open("/proc/self/cmdline", O_RDONLY); if (fd < 0) return;
    int n = (int)read(fd, buf, sizeof buf - 1); close(fd); if (n <= 0) return;
    buf[n] = 0;
    char *av[64]; int ac = 0;
    for (char *q = buf; q < buf + n && ac < 63; q += strlen(q) + 1) av[ac++] = q;
    av[ac] = NULL;
    execv("/proc/self/exe", av);
}
#endif

/* ------------------------------------------------------------------ deterministic heap (arena.c) */
typedef struct { uint32_t size, free, prev, magic; } Blk;
#define BLK_MAGIC 0x6b6c4256u
typedef struct { const char *name; uint8_t *base; uint32_t reserve, top, count; } Arena;
static Arena g_state = { "state", NULL, 32u << 20 };
static Arena g_bulk = { "bulk", NULL, 192u << 20 };
static const uint32_t g_cand[] = { 0x30000000, 0x32000000, 0x40000000, 0x50000000, 0x60000000, 0x20000000 };

#ifdef VC2_WASM
/* wasm-replay: the arenas must sit at the harness' addresses (0x30000000 / 0x32000000: pointers into them are hashed state). The linear memory is made to cover them
 * by moving the sbrk break to 0x40000000 once (malloc then continues above it, nothing else allocates in the hole; PG_STG images also go into it, see imports_pe.c). */
static void wasm_hole(void)
{
    static int done;
    if (done) return;
    done = 1;
    uintptr_t cur = (uintptr_t)sbrk(0);
    if (cur >= 0x4800000u) { fprintf(stderr, "port-replay: heap already at %p, cannot reserve the arena hole\n", (void *)cur); exit(5); }
    if (sbrk((intptr_t)(0x40000000u - cur)) == (void *)-1) { fprintf(stderr, "port-replay: cannot grow the memory to 1 GB\n"); exit(5); }
}
static void arena_reserve(Arena *a)
{
    wasm_hole();
    a->base = (uint8_t *)(uintptr_t)(a == &g_state ? 0x30000000u : 0x32000000u);
}
#else
static void arena_reserve(Arena *a)
{
    for (unsigned i = 0; i < sizeof g_cand / sizeof *g_cand && !a->base; i++) {
        void *p = mmap((void *)(uintptr_t)g_cand[i], a->reserve, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
        if (p == (void *)(uintptr_t)g_cand[i]) a->base = p;
        else if (p != MAP_FAILED) munmap(p, a->reserve);
    }
    if (!a->base) { fprintf(stderr, "port-replay: %s arena not at a fixed address\n", a->name); exit(5); }
}
#endif

static void *arena_alloc(Arena *a, uint32_t n)
{
    n = (n + 15) & ~15u;
    if (n == 0) n = 16;
    uint32_t off = 0, prev = 0xffffffffu;
    while (off < a->top) {
        Blk *b = (Blk *)(a->base + off);
        if (b->free && b->size >= n) {
            if (b->size >= n + 32) {
                Blk *r = (Blk *)((uint8_t *)(b + 1) + n);
                r->size = b->size - n - sizeof(Blk); r->free = 1; r->prev = off; r->magic = BLK_MAGIC;
                uint32_t roff = (uint32_t)((uint8_t *)r - a->base);
                uint32_t noff = roff + sizeof(Blk) + r->size;
                if (noff < a->top) ((Blk *)(a->base + noff))->prev = roff;
                b->size = n;
            }
            b->free = 0; memset(b + 1, 0, b->size); a->count++;
            return b + 1;
        }
        prev = off;
        off += sizeof(Blk) + b->size;
    }
    uint32_t need = a->top + sizeof(Blk) + n;
    if (need > a->reserve) { fprintf(stderr, "port-replay: %s arena full\n", a->name); exit(5); }
    Blk *b = (Blk *)(a->base + a->top);
    b->size = n; b->free = 0; b->prev = prev; b->magic = BLK_MAGIC;
    a->top = need;
    memset(b + 1, 0, n);
    a->count++;
    return b + 1;
}

static void arena_free(Arena *a, void *p)
{
    Blk *b = (Blk *)p - 1;
    if (b->magic != BLK_MAGIC || b->free) return;
    b->free = 1; a->count--;
    memset(p, 0, b->size);
    uint32_t off = (uint32_t)((uint8_t *)b - a->base);
    uint32_t noff = off + sizeof(Blk) + b->size;
    if (noff < a->top) {
        Blk *nb = (Blk *)(a->base + noff);
        if (nb->free) {
            b->size += sizeof(Blk) + nb->size;
            memset(nb, 0, sizeof(Blk));
            uint32_t nn = off + sizeof(Blk) + b->size;
            if (nn < a->top) ((Blk *)(a->base + nn))->prev = off;
        }
    }
    if (b->prev != 0xffffffffu) {
        Blk *pb = (Blk *)(a->base + b->prev);
        if (pb->free) {
            pb->size += sizeof(Blk) + b->size;
            memset(b, 0, sizeof(Blk));
            off = (uint32_t)((uint8_t *)pb - a->base);
            b = pb;
            uint32_t nn = off + sizeof(Blk) + b->size;
            if (nn < a->top) ((Blk *)(a->base + nn))->prev = off;
        }
    }
    if (off + sizeof(Blk) + b->size == a->top) { a->top = off; memset(b, 0, sizeof(Blk)); }
}

static int in_arena(const Arena *a, const void *p) { return a->base && (const uint8_t *)p >= a->base && (const uint8_t *)p < a->base + a->top; }
static Arena *arena_of(const void *p) { return in_arena(&g_state, p) ? &g_state : in_arena(&g_bulk, p) ? &g_bulk : NULL; }

/* The game's remaining IAT GlobalAlloc callers are the 'state' ones (Tex/Snd/File/MIDI bulk callers are C using re_bulk_alloc). */
static void *STDC rp_GlobalAlloc(unsigned flags, unsigned n) { (void)flags; return arena_alloc(&g_state, n); }
static void *STDC rp_GlobalFree(void *h)
{
    Arena *a = arena_of(h);
    if (a) arena_free(a, h);
    return NULL;
}
static void *STDC rp_GlobalLock(void *h) { return h; }
static int STDC rp_GlobalUnlock(void *h) { (void)h; return 0; }
static void *STDC rp_GlobalHandle(const void *p) { return (void *)p; }

void *re_bulk_alloc_rp(uint32_t n) { return g_active ? arena_alloc(&g_bulk, n) : NULL; }
void re_bulk_free_rp(void *p) { Arena *a = arena_of(p); if (a) arena_free(a, p); }

/* PG_STG*.DLL placement: Wine maps them at these bases (handle == base); the port's loader takes plat_pe_hint and our handle is the base.
 * Handles are translated to the plat's opaque ones for GetProcAddress/FreeLibrary. */
extern uint32_t plat_pe_hint;
static uint32_t g_pg_bases[3] = { 0x4960000, 0x4e70000, 0x5320000 };   /* VC2_PGBASES=a,b,c overrides (they depend on the Wine run's heap, i.e. on its ini strings) */
static struct { uint32_t base; void *plat; } g_pgmod[8];
static int g_npg;
extern void *STDC __real_LoadLibraryA(const char *);
extern void *STDC __real_GetProcAddress(void *, const char *);
extern int STDC __real_FreeLibrary(void *);
static void *xlat(void *h) { for (int i = 0; i < g_npg; i++) if ((uintptr_t)h == g_pgmod[i].base) return g_pgmod[i].plat; return h; }
/* linked with -Wl,--wrap=LoadLibraryA,GetProcAddress,FreeLibrary (cmake/port.cmake): game C calls these directly, not through the IAT */
void *STDC __wrap_LoadLibraryA(const char *name)
{
    const char *b = name, *s;
    if (!g_active) return __real_LoadLibraryA(name);
    for (s = name; *s; s++) if (*s == '\\' || *s == '/') b = s + 1;
    int pg = strncasecmp(b, "PG_STG", 6) == 0 && g_npg < 3;
    if (pg) plat_pe_hint = g_pg_bases[g_npg];
    void *h = __real_LoadLibraryA(name);
    plat_pe_hint = 0;
    if (h && pg) { g_pgmod[g_npg].base = g_pg_bases[g_npg]; g_pgmod[g_npg].plat = h; return (void *)(uintptr_t)g_pg_bases[g_npg++]; }
    return h;
}
void *STDC __wrap_GetProcAddress(void *h, const char *n) { return __real_GetProcAddress(g_active ? xlat(h) : h, n); }
int STDC __wrap_FreeLibrary(void *h) { return __real_FreeLibrary(g_active ? xlat(h) : h); }

/* Environment the Wine baselines have and the port lacks, reproduced where it reaches the game's state:
 *  - DirectSoundCreate fails under Wine on the droplets (no audio device): Snd_Init returns 0, g_dsound stays 0, nothing is allocated.
 *  - MCI "cdaudio" opens (device id 1) and every later MCI command fails (assumption, checked by the state diff). */
static int STDC rp_DirectSoundCreate(void *g, void *pp, void *o) { (void)g; (void)o; if (pp) *(void **)pp = 0; return (int)0x88780078; }
extern uint32_t STDC __real_mciSendCommandA(uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t STDC __wrap_mciSendCommandA(uint32_t dev, uint32_t msg, uint32_t flags, uint32_t parm)
{
    if (!g_active) return __real_mciSendCommandA(dev, msg, flags, parm);
    if (msg == 0x803 /* MCI_OPEN */ && parm) { ((uint32_t *)(uintptr_t)parm)[1] = 1; return 0; }
    return 0x113 /* MCIERR_DEVICE_NOT_READY-ish: non-zero */;
}

/* MIDI: under Wine on the droplets midiStreamOpen succeeds, so Song_Play keeps its song object; the port's plat refuses (no driver). Replay mode
 * accepts every call and never calls the stream callback (assumption: the state diff shows if Wine's callbacks mattered). */
static uint32_t STDC rp_midiStreamOpen(uint32_t *ph, uint32_t *pid, uint32_t n, uint32_t cb, uint32_t inst, uint32_t fl)
{ (void)pid; (void)n; (void)cb; (void)inst; (void)fl; if (ph) *ph = 0x1234; return 0; }
static uint32_t STDC rp_midi1(uint32_t h) { (void)h; return 0; }
static uint32_t STDC rp_midi3(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; return 0; }

/* ------------------------------------------------------------------ virtual clock (clock.c) */
#define V_START 100000u
static uint32_t V = V_START;
static uint32_t STDC rp_timeGetTime(void) { return V; }

/* ------------------------------------------------------------------ input (input.c) */
#pragma pack(push, 1)
typedef struct { uint32_t tick; uint8_t kind, present; int32_t hr; } RecHdr;
#pragma pack(pop)
static uint8_t *g_in, *g_inEnd, *g_inPos;
static int g_exhausted, g_desyncWarn;

static struct { uint32_t tick, addr, size, value, from, deref; } g_poke[4096];
static int g_npoke;
static void poke_parse(char *buf)
{
    for (char *line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char *c = strchr(line, '#'); if (c) *c = 0;
        char *e; uint32_t t = strtoul(line, &e, 0);
        if (e == line) continue;
        char *p = e; uint32_t a, deref = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '*') {
            deref = strtoul(p + 1, &e, 0); if (e == p + 1) continue;
            p = e; a = 0;
            if (*p == '+') { a = strtoul(p + 1, &e, 0); if (e == p + 1) continue; p = e; }
        } else { a = strtoul(p, &e, 0); if (e == p) continue; p = e; }
        uint32_t s = strtoul(p, &e, 0); if (e == p) continue;
        p = e;
        uint32_t v, from = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '@') {
            from = strtoul(p + 1, &e, 0); if (e == p + 1) continue;
            p = e; v = 0;
            if (*p == '+') { v = strtoul(p + 1, &e, 0); if (e == p + 1) continue; }
        } else { v = strtoul(p, &e, 0); if (e == p) continue; }
        if ((s != 0 && s != 1 && s != 2 && s != 4) || g_npoke >= 4096) continue;
        g_poke[g_npoke].tick = t; g_poke[g_npoke].addr = a; g_poke[g_npoke].size = s; g_poke[g_npoke].value = v;
        g_poke[g_npoke].from = from; g_poke[g_npoke].deref = deref; g_npoke++;
    }
}
static void poke_apply(void)
{
    for (int i = 0; i < g_npoke; i++) {
        if (g_poke[i].tick != g_reTick) continue;
        void *p = (void *)(uintptr_t)(g_poke[i].addr + (g_poke[i].deref ? *(uint32_t *)(uintptr_t)g_poke[i].deref : 0));
        uint32_t v = g_poke[i].value;
        if (!g_poke[i].size) continue;
        if (g_poke[i].from) v += *(uint32_t *)(uintptr_t)g_poke[i].from;
        switch (g_poke[i].size) { case 1: *(uint8_t *)p = (uint8_t)v; break; case 2: *(uint16_t *)p = (uint16_t)v; break; default: *(uint32_t *)p = v; break; }
    }
}

static uint8_t *take(uint8_t kind, RecHdr *h)
{
    if (g_inPos + sizeof(RecHdr) > g_inEnd) { g_exhausted = 1; return NULL; }
    memcpy(h, g_inPos, sizeof *h);
    if (h->kind != kind) { fprintf(stderr, "port-replay: input file desync: expected kind %d got %d\n", kind, h->kind); exit(3); }
    if (h->tick != g_reTick && g_desyncWarn++ < 5) fprintf(stderr, "port-replay: input record tick %u replayed at tick %u\n", h->tick, g_reTick);
    g_inPos += sizeof *h;
    return g_inPos;
}

#define g_keyState_p   ((uint8_t *)0x4cee90)    /* g_keyState (256) */
#define g_mouseState_p ((uint8_t *)0x4cedf8)    /* g_mouseState (16) */
static void rp_poll_kb(void)
{
    RecHdr h = { g_reTick, 1, 0, 0 };
    poke_apply();
    uint8_t *p = take(1, &h);
    if (!p) { memset(g_keyState_p, 0, 256); return; }
    int32_t f1, f2; uint16_t n;
    if (p + 10 > g_inEnd) { g_exhausted = 1; return; }
    memcpy(&f1, p, 4); memcpy(&f2, p + 4, 4); memcpy(&n, p + 8, 2);
    p += 10;
    if (p + 2 * n > g_inEnd) { g_exhausted = 1; return; }
    g_menuReq9c51 = f1;
    g_menuReq9c42 = f2;
    if (h.present) {
        MEM(int32_t, 0x4cebe8) = h.hr;   /* g_diKeyboardHr */
        memset(g_keyState_p, 0, 256);
        for (unsigned i = 0; i < n; i++, p += 2) g_keyState_p[p[0]] = p[1];
    } else p += 2 * n;
    g_inPos = p;
}
static void rp_poll_ms(void)
{
    RecHdr h = { g_reTick, 2, 0, 0 };
    uint8_t *p = take(2, &h);
    if (!p) { memset(g_mouseState_p, 0, 16); return; }
    if (p + 16 > g_inEnd) { g_exhausted = 1; return; }
    if (h.present) { MEM(int32_t, 0x4cee18) = h.hr; memcpy(g_mouseState_p, p, 16); }   /* g_diMouseHr */
    g_inPos = p + 16;
}


/* ------------------------------------------------------------------ near-clip stale-stack residue (port-fix)
 * R3d_NearClipSubdivide's Q1 recursion passes a corner array nobody wrote (r3d_model.c); the original reads whatever the stack held, which depends on the
 * frame layouts of every function that ran before (and on HGL_D3D's own frames under Wine). The port's compiled functions leave other bytes there, and its
 * HGL (Mesa) leaves different ones every run, so the polygon differs from Wine's (arcade-stage1 t432, freeplay-all t902). With VC2_NCRESIDUE=<file>
 * (default nc_residue.txt beside the input; lines "tick ordinal w0..w11", tick = g_reTick, ordinal = n-th Q1 recursion of that tick, words in hex), replay
 * mode overwrites the array with the 12 words the Wine run read at that call. tools/port/nc_residue.py makes the file from a hook-build trace
 * (-DVC2_NCTRACE). Without a file nothing changes. */
typedef struct { uint32_t tick, ord, w[12]; } NcRes;
static NcRes *g_ncres; static uint32_t g_nncres, g_ncTick = 0xffffffffu, g_ncOrd, g_ncHit, g_ncMiss;
static void ncres_load(const char *path)
{
    FILE *f = fopen(path, "r"); if (!f) return;
    uint32_t cap = 1 << 12; g_ncres = malloc(cap * sizeof *g_ncres);
    NcRes r;
    while (fscanf(f, "%u %u %x %x %x %x %x %x %x %x %x %x %x %x", &r.tick, &r.ord, &r.w[0], &r.w[1], &r.w[2], &r.w[3], &r.w[4], &r.w[5], &r.w[6], &r.w[7], &r.w[8], &r.w[9], &r.w[10], &r.w[11]) == 14) {
        if (g_nncres == cap) { cap *= 2; g_ncres = realloc(g_ncres, cap * sizeof *g_ncres); }
        g_ncres[g_nncres++] = r;
    }
    fclose(f);
    fprintf(stderr, "port-replay: %u near-clip residue records from %s\n", g_nncres, path);
}
void port_nc_residue(uint32_t *sub)
{
    if (!g_active || !g_nncres) return;
    if (g_reTick != g_ncTick) { g_ncTick = g_reTick; g_ncOrd = 0; }
    uint32_t ord = g_ncOrd++, lo = 0, hi = g_nncres;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (g_ncres[m].tick < g_reTick || (g_ncres[m].tick == g_reTick && g_ncres[m].ord < ord)) lo = m + 1; else hi = m; }
    if (lo < g_nncres && g_ncres[lo].tick == g_reTick && g_ncres[lo].ord == ord) { for (int i = 0; i < 12; i++) sub[i] = g_ncres[lo].w[i]; g_ncHit++; } else g_ncMiss++;
}

/* ------------------------------------------------------------------ stale-stack oracle (wasm-replay)
 * Naked originals read stack dwords nobody wrote (return addresses of earlier calls). The native port reproduces them with its naked asm entries; the wasm build has no
 * such stack and hands the C body 0. port_stale(site, v) lets a body ask for the value: a native run with VC2_STALETRACE=<file> appends "site value" (value = what the asm
 * entry passed, i.e. what Wine has), a wasm run with VC2_STALEUSE=<file> takes the next recorded value of that site (call order is identical while the state is).
 * Without either variable it returns v. Debug oracle for undefined behaviour of the original, like the near-clip residue; call sites are marked `port_stale` in src/game. */
uint32_t port_stale(int site, uint32_t v)
{
    static FILE *tr; static int init; static uint32_t *q[64]; static uint32_t n[64], pos[64], cap[64];
    if (!g_active || site < 0 || site >= 64) return v;
    if (!init) {
        init = 1;
        const char *t = getenv("VC2_STALETRACE"), *u = getenv("VC2_STALEUSE");
        if (t) tr = fopen(t, "w");
        if (u) {
            FILE *f = fopen(u, "r"); int si; unsigned val;
            while (f && fscanf(f, "%d %x", &si, &val) == 2) if (si >= 0 && si < 64) {
                if (n[si] == cap[si]) { cap[si] = cap[si] ? cap[si] * 2 : 1024; q[si] = realloc(q[si], cap[si] * 4); }
                q[si][n[si]++] = val;
            }
            if (f) fclose(f);
        }
    }
    if (tr) { fprintf(tr, "%d %x\n", site, v); fflush(tr); return v; }
    if (pos[site] < n[site]) return q[site][pos[site]++];
    return v;
}

/* ------------------------------------------------------------------ state hash (statehash.c) */
#define PAGE 4096u
typedef struct { uint32_t lo, hi; } Range;
static Range g_excl[512];
static int g_nexcl;
static uint32_t g_dataBase, g_dataSize;
static FILE *g_log, *g_drawlog;
static uint8_t *g_buf; static uint32_t g_bufCap;

static void excl_add(uint32_t lo, uint32_t hi) { if (hi > lo && g_nexcl < 512) g_excl[g_nexcl++] = (Range){ lo, hi }; }
static void load_exclusions(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\r' || !*p) continue;
        char *e; uint32_t lo = strtoul(p, &e, 0), hi;
        if (*e == '-') hi = strtoul(e + 1, &e, 0); else hi = lo + strtoul(e, &e, 0);
        excl_add(lo, hi);
    }
    fclose(f);
}

static inline uint32_t rotl(uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }
static uint64_t hash_words(const uint32_t *p, uint32_t n)
{
    uint32_t a = 0x9e3779b1u, b = 0x85ebca77u;
    for (uint32_t i = 0; i + 1 < n; i += 2) {
        a = rotl(a + p[i] * 0xcc9e2d51u, 13) * 0x1b873593u;
        b = rotl(b + p[i + 1] * 0xcc9e2d51u, 13) * 0x1b873593u;
    }
    if (n & 1) a = rotl(a + p[n - 1] * 0xcc9e2d51u, 13) * 0x1b873593u;
    a ^= a >> 16; a *= 0x85ebca6bu; a ^= a >> 13;
    b ^= b >> 16; b *= 0xc2b2ae35u; b ^= b >> 13;
    return ((uint64_t)a << 32) | b;
}
static uint64_t hash_page(uint32_t addr, uint32_t len)
{
    static uint32_t scratch[PAGE / 4];
    const uint32_t *src = (const uint32_t *)(uintptr_t)addr;
    int copied = 0;
    for (int i = 0; i < g_nexcl; i++) {
        if (g_excl[i].hi <= addr || g_excl[i].lo >= addr + len) continue;
        if (!copied) { memcpy(scratch, src, len); copied = 1; }
        uint32_t lo = g_excl[i].lo > addr ? g_excl[i].lo : addr;
        uint32_t hi = g_excl[i].hi < addr + len ? g_excl[i].hi : addr + len;
        memset((uint8_t *)scratch + (lo - addr), 0, hi - lo);
    }
    return hash_words(copied ? scratch : src, len / 4);
}
static uint32_t emit_region(uint32_t off, uint32_t base, uint32_t size, uint64_t *total)
{
    uint32_t np = (size + PAGE - 1) / PAGE, need = off + 8 + np * 8;
    if (need > g_bufCap) { g_bufCap = need * 2; g_buf = realloc(g_buf, g_bufCap); }
    memcpy(g_buf + off, &base, 4); memcpy(g_buf + off + 4, &np, 4);
    uint64_t *h = (uint64_t *)(g_buf + off + 8);
    for (uint32_t i = 0; i < np; i++) {
        uint32_t len = size - i * PAGE < PAGE ? size - i * PAGE : PAGE;
        h[i] = hash_page(base + i * PAGE, len & ~3u);
        *total = (*total ^ h[i]) * 0x100000001b3ull + i;
    }
    return need;
}
static void dump_state(void)
{
    char path[640];
    snprintf(path, sizeof path, "%s/dump_%u.bin", g_outdir, g_reTick);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t hdr[2] = { 0x44324356u, 2 }, r0[2] = { g_dataBase, g_dataSize }, r1[2] = { (uint32_t)(uintptr_t)g_state.base, g_state.top };
    fwrite(hdr, 8, 1, f); fwrite(r0, 8, 1, f); fwrite((void *)(uintptr_t)g_dataBase, g_dataSize, 1, f);
    fwrite(r1, 8, 1, f); if (r1[1]) fwrite(g_state.base, r1[1], 1, f);
    fclose(f);
}
static void hash_tick(void)
{
    uint64_t total = 0xcbf29ce484222325ull;
    uint32_t off = 32;
    if (g_bufCap < 32) { g_bufCap = 1 << 16; g_buf = malloc(g_bufCap); }
    off = emit_region(off, g_dataBase, g_dataSize, &total);
    off = emit_region(off, (uint32_t)(uintptr_t)g_state.base, g_state.top, &total);
    uint32_t rec[4] = { 0x4b434954u, g_reTick, (uint32_t)g_gameMode, (uint32_t)g_tickCounter };
    memcpy(g_buf, rec, 16); memcpy(g_buf + 16, &total, 8);
    uint32_t nreg = 2; memcpy(g_buf + 24, &nreg, 4); memset(g_buf + 28, 0, 4);
    fwrite(g_buf, off, 1, g_log);
    if (g_dumptick == g_reTick) dump_state();
}

/* ------------------------------------------------------------------ draw-call hash (drawhash.c) */
#define NSLOTS 15
static void *g_real[NSLOTS];
static uint8_t *g_slots; static uint32_t *g_hashes; static uint32_t g_n, g_cap;
static uint32_t g_h, g_slot, g_arg[6], g_dlen, g_drawdump;
static int g_dumping;
static uint8_t g_dstage[0x10000], *g_dump; static uint32_t g_dumpLen, g_dumpCap;
static inline void mix(uint32_t w) { g_h = rotl(g_h ^ (w * 0xcc9e2d51u), 13) * 5 + 0xe6546b64u; }
static void dbegin(uint32_t slot, const uint32_t *args)
{
    g_slot = slot; g_h = 0x9e3779b1u ^ slot; g_dlen = 0; memset(g_arg, 0, sizeof g_arg);
    if (args) for (int i = 0; i < 6; i++) { g_arg[i] = args[i]; mix(args[i]); }
}
static void feed(const void *p, uint32_t len)
{
    const uint8_t *b = p; uint32_t i = 0;
    mix(len);
    for (; i + 4 <= len; i += 4) { uint32_t w; memcpy(&w, b + i, 4); mix(w); }
    if (i < len) { uint32_t w = 0; memcpy(&w, b + i, len - i); mix(w); }
    if (g_dumping && g_dlen < sizeof g_dstage) { uint32_t n = len < sizeof g_dstage - g_dlen ? len : (uint32_t)sizeof g_dstage - g_dlen; memcpy(g_dstage + g_dlen, b, n); g_dlen += n; }
}
static void dend(void)
{
    uint32_t h = g_h ^ (g_h >> 16); h *= 0x85ebca6bu; h ^= h >> 13;
    if (g_n == g_cap) { g_cap = g_cap ? g_cap * 2 : 4096; g_slots = realloc(g_slots, g_cap); g_hashes = realloc(g_hashes, g_cap * 4); }
    g_slots[g_n] = (uint8_t)g_slot; g_hashes[g_n++] = h;
    if (g_dumping) {   /* DRAWDUMP: same layout as the harness' draw_N.bin */
        uint32_t need = g_dumpLen + 40 + ((g_dlen + 3) & ~3u);
        if (need > g_dumpCap) { g_dumpCap = need * 2; g_dump = realloc(g_dump, g_dumpCap); }
        uint32_t hdr[2] = { g_slot, h }, dl = g_dlen;
        memcpy(g_dump + g_dumpLen, hdr, 8); memcpy(g_dump + g_dumpLen + 8, g_arg, 24); memcpy(g_dump + g_dumpLen + 32, &dl, 4);
        memset(g_dump + g_dumpLen + 36, 0, (g_dlen + 3) & ~3u); memcpy(g_dump + g_dumpLen + 36, g_dstage, g_dlen);
        g_dumpLen += 36 + ((g_dlen + 3) & ~3u);
    }
}
/* port-fix: stack-residue determinism. R3d_NearClipSubdivide reads stack that nobody wrote (Q1's recursion corner array, see r3d_model.c), so the draw
 * stream depends on what earlier code left below the stack pointer: game code (view-space corner arrays of earlier near-clip frames; deterministic)
 * and whatever the HGL plug-in's own frames wrote (HGL_D3D under Wine; here Mesa/libc, whose contents differ from run to run). Every call into the
 * real HGL / the present path therefore runs "stack-transparent": the 8 KB below the caller's stack pointer is saved before and restored after, so
 * only the game's own writes survive. (Plain zeroing would also erase the game's residue, which the Wine baseline still has.) The copy loops are
 * call-free, so they write nothing to the stack themselves. */
#define STK_WORDS 2048
static uint32_t g_stk[STK_WORDS];
#ifdef VC2_WASM
#define STK_SAVE()    do {} while (0)
#define STK_RESTORE() do {} while (0)
#else
#define STK_SAVE()    uint32_t *sp_; __asm__ volatile("movl %%esp, %0" : "=r"(sp_)); \
                      for (int i_ = 0; i_ < STK_WORDS; i_++) g_stk[i_] = sp_[-1 - i_]; __asm__ volatile("" ::: "memory")
#define STK_RESTORE() __asm__ volatile("" ::: "memory"); for (int i_ = 0; i_ < STK_WORDS; i_++) sp_[-1 - i_] = g_stk[i_]
#endif
#define REAL(F, slot, ...) ({ STK_SAVE(); uint32_t r_ = ((F)g_real[slot])(__VA_ARGS__); STK_RESTORE(); r_; })
#define STD STDC
typedef uint32_t (STD *F0)(void);
typedef uint32_t (STD *F1)(uintptr_t);
typedef uint32_t (STD *F6)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
static uint32_t STD w7(const char *s) { uint32_t n = 0; while (n < 256 && s[n]) n++; dbegin(7, NULL); feed(s, n); dend(); return REAL(F1, 7, (uintptr_t)s); }
static uint32_t STD w8(void) { dbegin(8, NULL); dend(); return REAL(F0, 8, ); }
static uint32_t STD w9(uintptr_t flag) { uint32_t a[6] = { (uint32_t)flag }; dbegin(9, a); dend(); return REAL(F1, 9, flag); }
static uint32_t STD w10(uintptr_t pix, uintptr_t pal, uintptr_t tab, uintptr_t first, uintptr_t count, uintptr_t bank)
{
    uint32_t a[6] = { 0, 0, 0, (uint32_t)first, (uint32_t)count, (uint32_t)bank };
    dbegin(10, a);
    if (count && count < 0x1000 && tab) {
        const uint16_t *t = (const uint16_t *)tab; uint32_t total = 0;
        feed(t, count * 16);
        for (uint32_t i = 0; i < count; i++) total += (uint32_t)t[i * 8] * t[i * 8 + 1];
        if (pal) feed((void *)pal, 0x400);
        if (total && total < 0x2000000 && pix) feed((void *)pix, total); else mix(0xbad0bad0u);
    }
    dend();
    return REAL(F6, 10, pix, pal, tab, first, count, bank);
}
static uint32_t STD w11(const uint32_t *q) { dbegin(11, NULL); feed(q, 0x58); if (q[0] & 0x40000) feed(q + 23, 16); dend(); return REAL(F1, 11, (uintptr_t)q); }
static uint32_t STD w12(const uint32_t *s)
{
    uint32_t ra = g_port_spr_ra;
    uint32_t m = ra == 0x444a3eu ? 0x663b7u : 0x7ffu;
    m |= 7u << 19;
    dbegin(12, NULL);
    mix(ra == 0x444a3eu || ra == 0x4458f3u || ra == 0x445aa3u ? ra : 0);
    for (int i = 0; i < 24; i++) if (m >> i & 1) feed(s + i, 4);
    dend();
    return REAL(F1, 12, (uintptr_t)s);
}
static uint32_t STD w13(const void *c) { dbegin(13, NULL); feed(c, 12); dend(); return REAL(F1, 13, (uintptr_t)c); }
static uint32_t STD w14(const void *c) { dbegin(14, NULL); feed(c, 12); dend(); return REAL(F1, 14, (uintptr_t)c); }
static void *const g_wrap[NSLOTS] = { 0, 0, 0, 0, 0, 0, 0, w7, w8, w9, w10, w11, w12, w13, w14 };

/* Called after the HGL plug-in is loaded (table filled) and every tick (a plug-in reload re-fills the table). */
void port_replay_wrap_hgl(void)
{
    if (!g_active || !g_draw_on) return;
    void **t = (void **)0x52b840;
    for (int i = 7; i < NSLOTS; i++) if (t[i] && t[i] != g_wrap[i]) { g_real[i] = t[i]; t[i] = g_wrap[i]; }
}
static void draw_tick(void)
{
    uint32_t total = 0x811c9dc5u;
    for (uint32_t i = 0; i < g_n; i++) total = (total ^ g_hashes[i] ^ (g_slots[i] << 24)) * 16777619u;
    uint32_t rec[4] = { 0x57415244u, g_reTick, g_n, total }, pad = (4 - (g_n & 3)) & 3, z = 0;
    fwrite(rec, 16, 1, g_drawlog); fwrite(g_slots, g_n, 1, g_drawlog); fwrite(&z, pad, 1, g_drawlog);
    fwrite(g_hashes, g_n * 4, 1, g_drawlog);
    g_n = 0;
    if (g_dumping) {
        char path[640]; snprintf(path, sizeof path, "%s/draw_%u.bin", g_outdir, g_reTick);
        FILE *f = fopen(path, "wb"); uint32_t hdr[2] = { 0x58324356u, 1 };
        if (f) { fwrite(hdr, 8, 1, f); fwrite(g_dump, g_dumpLen, 1, f); fclose(f); }
        g_dumping = 0;
    }
    if (g_drawdump && g_reTick + 1 == g_drawdump) { g_dumping = 1; g_dumpLen = 0; }
}

/* ------------------------------------------------------------------ init + loop */
int port_replay_active(void) { return g_active; }

static void rp_exit(int code)
{
    if (g_log) fclose(g_log);
    if (g_drawlog) fclose(g_drawlog);
    if (g_nncres) fprintf(stderr, "port-replay: near-clip residue substituted %u times, %u calls without a record\n", g_ncHit, g_ncMiss);
    fprintf(stderr, "port-replay: exit(%d) after %u ticks, g_gameMode=%d\n", code, g_reTick, (int)g_gameMode);
    _exit(code);
}

static void rp_wmcmd_load(const char *inp);
void port_replay_init(void)
{
    const char *inp = getenv("VC2_INPUT");
    if (!inp) return;
#ifdef VC2_WASM
    wasm_hole();   /* before the first big malloc (input file, residue records): they must land above the arena hole */
#endif
    FILE *f = fopen(inp, "rb");
    if (!f) { fprintf(stderr, "port-replay: cannot open %s\n", inp); exit(3); }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    g_in = malloc(sz + 16);
    if (fread(g_in, 1, sz, f) != (size_t)sz || sz < 8 || memcmp(g_in, "VC2I", 4)) { fprintf(stderr, "port-replay: bad input file\n"); exit(3); }
    fclose(f);
    g_inPos = g_in + 8; g_inEnd = g_in + sz;
    const char *o = getenv("VC2_HASHOUT");
    snprintf(g_outdir, sizeof g_outdir, "%s", o ? o : "replay-out");
    char path[640];
    {   /* mkdir -p */
        snprintf(path, sizeof path, "%s", g_outdir);
        for (char *q = path + 1; ; q++) { if (*q == '/' || !*q) { char c = *q; *q = 0; mkdir(path, 0777); *q = c; if (!c) break; } }
    }
    g_maxticks = getenv("VC2_MAXTICKS") ? (uint32_t)atoi(getenv("VC2_MAXTICKS")) : 0;
    g_dumptick = getenv("VC2_DUMPTICK") ? (uint32_t)atoi(getenv("VC2_DUMPTICK")) : 0;
    g_drawdump = getenv("VC2_DRAWDUMP") ? (uint32_t)atoi(getenv("VC2_DRAWDUMP")) : 0;
    g_dumping = g_drawdump == 1;
    g_draw_on = !getenv("VC2_DRAWHASH") || atoi(getenv("VC2_DRAWHASH"));
    /* .data = 0x44f000 + 0x3b8000 (same as the harness reads from the PE header of PPJ2DD.EXE) */
    g_dataBase = 0x44f000; g_dataSize = 0x3b8000;
    excl_add(0x52b85c, 0x52b85c + 0x20);   /* g_hgl slots 7..14 (code pointers) */
    excl_add(0x52b8d4, 0x52b8d4 + 4);      /* hFunc pointer */
    if (getenv("VC2_EXCLUDE")) load_exclusions(getenv("VC2_EXCLUDE"));
    /* pokes */
    const char *pk = getenv("VC2_POKES");
    char ppath[640] = "";
    if (!pk) { snprintf(ppath, sizeof ppath, "%s", inp); char *sl = strrchr(ppath, '/'); if (sl) snprintf(sl + 1, sizeof ppath - (sl + 1 - ppath), "pokes.txt"); else snprintf(ppath, sizeof ppath, "pokes.txt"); }
    else if (strcmp(pk, "none")) snprintf(ppath, sizeof ppath, "%s", pk);
    if (ppath[0] && (f = fopen(ppath, "rb"))) { static char pb[262144]; size_t got = fread(pb, 1, sizeof pb - 1, f); pb[got] = 0; fclose(f); poke_parse(pb); fprintf(stderr, "port-replay: %d pokes from %s\n", g_npoke, ppath); }
    {   /* near-clip residue file */
        char npath[640];
        if (getenv("VC2_NCRESIDUE")) snprintf(npath, sizeof npath, "%s", getenv("VC2_NCRESIDUE"));
        else { snprintf(npath, sizeof npath, "%s", inp); char *sl = strrchr(npath, '/'); if (sl) snprintf(sl + 1, sizeof npath - (sl + 1 - npath), "nc_residue.txt"); else snprintf(npath, sizeof npath, "nc_residue.txt"); }
        if (strcmp(npath, "none")) ncres_load(npath);
    }
    rp_wmcmd_load(inp);
    snprintf(path, sizeof path, "%s/hashes.bin", g_outdir);
    g_log = fopen(path, "wb");
    uint32_t hdr[3] = { 0x48324356u, 1, PAGE };
    fwrite(hdr, sizeof hdr, 1, g_log);
    if (g_draw_on) {
        snprintf(path, sizeof path, "%s/draw.bin", g_outdir);
        g_drawlog = fopen(path, "wb");
        uint32_t dh[2] = { 0x57324356u, 1 };
        fwrite(dh, 8, 1, g_drawlog);
    }
    /* deterministic heap + virtual clock + input layer */
    arena_reserve(&g_state); arena_reserve(&g_bulk);
    G32(0x8072e0) = (uint32_t)(uintptr_t)rp_GlobalAlloc;
    G32(0x8072f4) = (uint32_t)(uintptr_t)rp_GlobalFree;
    G32(0x807314) = (uint32_t)(uintptr_t)rp_GlobalLock;
    G32(0x807348) = (uint32_t)(uintptr_t)rp_GlobalUnlock;
    G32(0x807340) = (uint32_t)(uintptr_t)rp_GlobalHandle;
    G32(0x8074ac) = (uint32_t)(uintptr_t)rp_timeGetTime;
    G32(0x8072b0) = (uint32_t)(uintptr_t)rp_DirectSoundCreate;
    G32(0x807490) = (uint32_t)(uintptr_t)rp_midiStreamOpen;
    G32(0x80747c) = G32(0x807484) = G32(0x807494) = G32(0x807498) = (uint32_t)(uintptr_t)rp_midi3;   /* PrepareHeader, UnprepareHeader, StreamProperty, StreamOut */
    G32(0x807480) = G32(0x807488) = G32(0x80748c) = G32(0x80749c) = (uint32_t)(uintptr_t)rp_midi1;   /* Reset, StreamClose, StreamPause, StreamRestart */
    G32(0x8074a8) = (uint32_t)(uintptr_t)__wrap_mciSendCommandA;
    if (getenv("VC2_PGBASES")) sscanf(getenv("VC2_PGBASES"), "%i,%i,%i", (int *)&g_pg_bases[0], (int *)&g_pg_bases[1], (int *)&g_pg_bases[2]);
    G32(0x8072c4) = (uint32_t)(uintptr_t)__wrap_LoadLibraryA; G32(0x8072c0) = (uint32_t)(uintptr_t)__wrap_GetProcAddress; G32(0x8072d0) = (uint32_t)(uintptr_t)__wrap_FreeLibrary;
    g_port_poll_kb_hook = rp_poll_kb; g_port_poll_ms_hook = rp_poll_ms;
    {   /* Windows processes start with the x87 in 53-bit precision (control word 0x27f); Linux starts with 64-bit (0x37f). The game's float code depends on it. */
        uint16_t cw = getenv("VC2_FPUCW") ? (uint16_t)strtoul(getenv("VC2_FPUCW"), NULL, 0) : 0x27f;
#ifndef VC2_WASM
        __asm__ volatile("fldcw %0" : : "m"(cw));
#else
        (void)cw;
#endif
    }
    /* the exe CRT (never run here) stores the module file name at 0x4cefd0 (a 260-byte buffer; hashed state) */
    { static const char mod[] = "C:\\vcop2\\PROJECT\\PPJ2DD.EXE"; memcpy((void *)0x4cefd0, mod, sizeof mod); }
    g_active = 1;
    fprintf(stderr, "port-replay: replaying %s -> %s (state arena %p, bulk arena %p)\n", inp, g_outdir, g_state.base, g_bulk.base);
}


/* ------------------------------------------------------------------ window-message injection (wmcmd.c)
 * <recording dir>/wmcmd.txt: "TICK CMD id [actions]" / "TICK MSG msg wparam lparam [actions]", sent to the main window after tick TICK's hash (g_reTick == TICK),
 * before the next tick; same file and timing as the hook build's harness. The dialog actions (click:ID sel:ID:N[:CODE] tab:ID:N text:ID:s ok cancel close N)
 * are executed by the dialog model of imports_dialog.c (a dialog opened by the command runs its proc with them, one action per "pump"). */
typedef struct { char kind; int a1, a2, a3; char str[64]; } DlgAct;    /* = imports_dialog.c */
extern void port_dlg_script(DlgAct *acts, int n); extern void port_dlg_script_end(void);
typedef struct { uint32_t tick, msg, wp, lp; int special; int nact; DlgAct act[16]; } WmCmd;
static WmCmd g_wm[256]; static int g_nwm, g_nextwm;
extern int port_window_destroyed;
extern intptr_t STDC SendMessageA(void *, unsigned, uintptr_t, intptr_t);
static void rp_wmcmd_load(const char *inp)
{
    char path[640]; snprintf(path, sizeof path, "%s", inp);
    char *sl = strrchr(path, '/'); if (sl) snprintf(sl + 1, sizeof path - (sl + 1 - path), "wmcmd.txt"); else snprintf(path, sizeof path, "wmcmd.txt");
    FILE *f = fopen(path, "r"); if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f) && g_nwm < 256) {
        char *c = strchr(line, '#'); if (c) *c = 0;
        char *sv, *tok = strtok_r(line, " \t\r\n", &sv); if (!tok) continue;
        WmCmd *w = &g_wm[g_nwm]; memset(w, 0, sizeof *w);
        w->tick = (uint32_t)strtoul(tok, NULL, 0);
        tok = strtok_r(NULL, " \t\r\n", &sv); if (!tok) continue;
        if (!strcasecmp(tok, "CMD")) { w->msg = 0x111; tok = strtok_r(NULL, " \t\r\n", &sv); w->wp = tok ? (uint32_t)strtoul(tok, NULL, 0) : 0; }
        else if (!strcasecmp(tok, "MSG")) {
            tok = strtok_r(NULL, " \t\r\n", &sv); w->msg = tok ? (uint32_t)strtoul(tok, NULL, 0) : 0;
            const char *wp = strtok_r(NULL, " \t\r\n", &sv), *lp = strtok_r(NULL, " \t\r\n", &sv);
            if (wp && !strcasecmp(wp, "hmenu")) w->special |= 1; else w->wp = wp ? (uint32_t)strtoul(wp, NULL, 0) : 0;
            if (lp && !strcasecmp(lp, "wndpos")) w->special |= 2; else w->lp = lp ? (uint32_t)strtoul(lp, NULL, 0) : 0;
        } else continue;
        for (tok = strtok_r(NULL, " \t\r\n", &sv); tok && w->nact < 16; tok = strtok_r(NULL, " \t\r\n", &sv)) {
            DlgAct *a = &w->act[w->nact++]; memset(a, 0, sizeof *a);
            char *e;
            if (!strcasecmp(tok, "ok")) { a->kind = 'c'; a->a1 = 1; }
            else if (!strcasecmp(tok, "cancel")) { a->kind = 'c'; a->a1 = 2; }
            else if (!strcasecmp(tok, "close")) a->kind = 'k';
            else if (!strcasecmp(tok, "wait")) a->kind = 'w';
            else if (!strncasecmp(tok, "click:", 6)) { a->kind = 'i'; a->a1 = (int)strtoul(tok + 6, NULL, 0); }
            else if (!strncasecmp(tok, "sel:", 4)) { a->kind = 's'; a->a1 = (int)strtoul(tok + 4, &e, 0); a->a3 = 1; if (*e == ':') a->a2 = (int)strtoul(e + 1, &e, 0); if (*e == ':') a->a3 = (int)strtoul(e + 1, &e, 0); }
            else if (!strncasecmp(tok, "tab:", 4)) { a->kind = 'b'; a->a1 = (int)strtoul(tok + 4, &e, 0); if (*e == ':') a->a2 = (int)strtoul(e + 1, NULL, 0); }
            else if (!strncasecmp(tok, "text:", 5)) { a->kind = 't'; a->a1 = (int)strtoul(tok + 5, &e, 0); if (*e == ':') strncpy(a->str, e + 1, 63); }
            else { a->kind = 'c'; a->a1 = (int)strtoul(tok, NULL, 0); }
        }
        g_nwm++;
    }
    fclose(f);
    fprintf(stderr, "port-replay: %d window-message commands from %s \n", g_nwm, path);
}
static void rp_wmcmd_tick(void)
{
    while (g_nextwm < g_nwm && g_wm[g_nextwm].tick <= g_reTick) {
        WmCmd *w = &g_wm[g_nextwm++];
        static uint32_t wpos[7];                       /* WINDOWPOS: hwnd, after, x, y, cx, cy, flags */
        uint32_t wp = w->wp, lp = w->lp;
        if (w->special & 1) wp = 0x7001;               /* GetMenu(main) */
        if (w->special & 2) { memset(wpos, 0, sizeof wpos); wpos[4] = wpos[5] = 2000; lp = (uint32_t)(uintptr_t)wpos; }
        port_dlg_script(w->act, w->nact);
        SendMessageA((void *)(uintptr_t)G32(0x52b87c), w->msg, wp, (intptr_t)lp);
        port_dlg_script_end();
        if (port_window_destroyed) {                   /* File > Exit: hash the post-shutdown state as one extra tick, then end (as the harness does) */
            /* the deactivation made DInput_Acquire(0) record DIERR_INPUTLOST for each device the Wine run had; the port has no device objects (0x4ced84 / 0x4cee54 stay 0) */
            if (!G32(0x4ced84)) G32(0x4cee18) = 0x8007001e;
            if (!G32(0x4cee54)) G32(0x4cebe8) = 0x8007001e;
            g_reTick++;
            hash_tick();
            if (g_drawlog) draw_tick();
            fprintf(stderr, "port-replay: main window destroyed, replay ends after tick %u\n", g_reTick);
            rp_exit(0);
        }
    }
}

/* The fixed-step main loop: one Game_Frame + one render per iteration, virtual time (clock.c). Mirrors core_main.c's loop body. */
int port_replay_loop(void)
{
    uint32_t fps_t = 0, fps_n = 0x7bb90000u;   /* the original keeps both in registers (esi, ebp) that are not initialised at loop entry: ebp holds this residue under Wine */
    for (;;) {
        G32(VA_g_appActive) = 1;
        G32(VA_g_tickStartTime) = V;
        G32(VA_g_cfgFrameSkip) = 0;
        G32(VA_g_nextTickTime) = G32(VA_g_tickStartTime) + 0x21;
        HGL0(VA_g_hgl_BeginFrame)();
        C0(void, VA_Gfx_UpdateViewport);
        G32(VA_g_skipDraw) = 0;
        C0(void, VA_Game_Frame);
        C0(void, VA_Sprite_FlushBuckets);
        /* --- end of logic tick (RA_TICK_END) --- */
        g_reTick++;
        if (g_exhausted) { g_reTick--; fprintf(stderr, "port-replay: input exhausted\n"); rp_exit(0); }
        hash_tick();
        if (g_drawlog) draw_tick();
        rp_wmcmd_tick();
        port_replay_wrap_hgl();
        G32(VA_g_mainMs) = V - G32(VA_g_tickStartTime);
        int dbg = 0;
        if (G32(VA_g_showFps)) {
            char buf[80];
            if (G32(VA_g_fpsCount) > 0x1e) G32(VA_g_fpsCount) = 0x1e;
            if (G32(VA_g_debugString) == 0) snprintf(buf, sizeof buf, "%2d FPS", G32(VA_g_fpsCount));
            else snprintf(buf, sizeof buf, "%2d FPS Main:%4dms", G32(VA_g_fpsCount), G32(VA_g_mainMs));
            HGL1(VA_g_hgl_DrawText, buf);
            dbg = G32(VA_g_debugString) + 1;
        }
        fps_n++;
        HGL1(VA_g_hgl_Flip, dbg);
        { STK_SAVE(); plat_present(); STK_RESTORE(); }
        if ((int32_t)(G32(VA_g_nextTickTime) - V) > 0) V = G32(VA_g_nextTickTime);
        G32(VA_g_nextTickTime) += 0x21;
        if (fps_t + 1000 < V) { G32(VA_g_fpsCount) = fps_n; fps_t = V; fps_n = 0; }
        if (g_maxticks && g_reTick >= g_maxticks) rp_exit(0);
    }
}
