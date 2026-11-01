/* Deterministic heap for PPJ2DD.EXE.
 *
 * The game is Saturn-style (fixed buffers in .data/.bss), but it does make a handful of Win32 heap
 * allocations (GlobalAlloc/LocalAlloc; it never calls the CRT malloc):
 *   Tex_LoadPack 0x40a630      T_/L_ texture packs, handed to the renderer          -> bulk
 *   Snd_Init / Snd_LoadWvp     DirectSound channel table, WVP sample data           -> bulk
 *   File_MapWhole 0x446e70     small struct for mapped MDS song files               -> bulk
 *   FUN_00446fd0              MIDI stream buffers                                   -> bulk
 *   FUN_004175f0              a gameplay table copied out of loaded data (pointer kept in
 *                              0x470c1c)                                             -> state
 * Real heap addresses depend on what Wine's other threads allocated first, and those pointers are
 * stored in .data, so they would make the state hash nondeterministic. We route all of the EXE's
 * GlobalAlloc/LocalAlloc calls (via its IAT) into two arenas reserved at fixed addresses with a
 * deterministic first-fit allocator; memory is zero-filled on allocate and on free.
 * The 'state' arena is included in the state hash, the 'bulk' arena (read-only asset data) is not.
 * Handles are the pointers themselves (GMEM_FIXED semantics), so GlobalLock/GlobalHandle are identity.
 */
#include "vc2re.h"
#include <string.h>

typedef struct { uint32_t size, free, prev, magic; } Blk;  /* 16-byte header before each block */
#define BLK_MAGIC 0x6b6c4256u

typedef struct {
    const char *name;
    uint8_t *base;
    uint32_t reserve, top, committed;
    uint32_t count;
} Arena;

static Arena g_state = { "state", NULL, 32u << 20 };
static Arena g_bulk = { "bulk", NULL, 192u << 20 };

/* caller ranges [lo, hi) whose allocations are bulk asset data */
static const struct { uint32_t lo, hi; } g_bulkCallers[] = {
    { 0x0040a630, 0x0040a8ba },  /* Tex_LoadPack */
    { 0x00437c60, 0x00437d68 },  /* Snd_Init */
    { 0x00437ff0, 0x004383ba },  /* Snd_LoadWvp */
    { 0x00446e70, 0x00446fcb },  /* File_MapWhole */
    { 0x00446fd0, 0x004471c6 },  /* FUN_00446fd0 (MIDI stream buffers) */
};

static HGLOBAL (WINAPI *real_GlobalAlloc)(UINT, SIZE_T);
static HGLOBAL (WINAPI *real_GlobalFree)(HGLOBAL);
static LPVOID (WINAPI *real_GlobalLock)(HGLOBAL);
static BOOL (WINAPI *real_GlobalUnlock)(HGLOBAL);
static HGLOBAL (WINAPI *real_GlobalHandle)(LPCVOID);
static HLOCAL (WINAPI *real_LocalAlloc)(UINT, SIZE_T);
static HLOCAL (WINAPI *real_LocalFree)(HLOCAL);

static int in_arena(const Arena *a, const void *p)
{
    return (const uint8_t *)p >= a->base && (const uint8_t *)p < a->base + a->top;
}

/* fixed candidate addresses, tried in order (the first free one is the same in every run) */
static uint8_t *const g_candidates[] = { (uint8_t *)0x30000000, (uint8_t *)0x32000000, (uint8_t *)0x40000000,
                                         (uint8_t *)0x50000000, (uint8_t *)0x60000000, (uint8_t *)0x20000000 };

static void arena_reserve(Arena *a)
{
    void *p = NULL;
    for (unsigned i = 0; i < sizeof g_candidates / sizeof g_candidates[0] && !p; i++)
        if ((p = VirtualAlloc(g_candidates[i], a->reserve, MEM_RESERVE, PAGE_NOACCESS))) a->base = p;
    if (!p) {
        p = VirtualAlloc(NULL, a->reserve, MEM_RESERVE, PAGE_NOACCESS);
        re_log("WARNING: %s arena not at its fixed address, got %p: heap pointers will not be deterministic",
               a->name, p);
        a->base = p;
    }
}

static void *arena_alloc(Arena *a, uint32_t n)
{
    n = (n + 15) & ~15u;
    if (n == 0) n = 16;
    uint32_t off = 0, prev = 0xffffffffu;
    while (off < a->top) {
        Blk *b = (Blk *)(a->base + off);
        if (b->free && b->size >= n) {
            if (b->size >= n + 32) {  /* split */
                Blk *r = (Blk *)((uint8_t *)(b + 1) + n);
                r->size = b->size - n - sizeof(Blk);
                r->free = 1;
                r->prev = off;
                r->magic = BLK_MAGIC;
                uint32_t roff = (uint32_t)((uint8_t *)r - a->base);
                uint32_t noff = roff + sizeof(Blk) + r->size;
                if (noff < a->top) ((Blk *)(a->base + noff))->prev = roff;
                b->size = n;
            }
            b->free = 0;
            memset(b + 1, 0, b->size);
            a->count++;
            return b + 1;
        }
        prev = off;
        off += sizeof(Blk) + b->size;
    }
    uint32_t need = a->top + sizeof(Blk) + n;
    if (need > a->reserve) re_fatal("%s arena full (%u bytes requested)", a->name, n);
    if (need > a->committed) {
        uint32_t c = (need + 0xffff) & ~0xffffu;
        if (!VirtualAlloc(a->base + a->committed, c - a->committed, MEM_COMMIT, PAGE_READWRITE))
            re_fatal("%s arena commit failed", a->name);
        a->committed = c;
    }
    Blk *b = (Blk *)(a->base + a->top);
    b->size = n;
    b->free = 0;
    b->prev = prev;
    b->magic = BLK_MAGIC;
    a->top = need;
    memset(b + 1, 0, n);
    a->count++;
    return b + 1;
}

static void arena_free(Arena *a, void *p)
{
    Blk *b = (Blk *)p - 1;
    if (b->magic != BLK_MAGIC || b->free) { re_log("bad free %p in %s arena", p, a->name); return; }
    b->free = 1;
    a->count--;
    memset(p, 0, b->size);
    uint32_t off = (uint32_t)((uint8_t *)b - a->base);
    /* coalesce with the next block */
    uint32_t noff = off + sizeof(Blk) + b->size;
    if (noff < a->top) {
        Blk *nb = (Blk *)(a->base + noff);
        if (nb->free) {
            b->size += sizeof(Blk) + nb->size;
            memset(nb, 0, sizeof(Blk));
            uint32_t nnoff = off + sizeof(Blk) + b->size;
            if (nnoff < a->top) ((Blk *)(a->base + nnoff))->prev = off;
        }
    }
    /* coalesce with the previous block */
    if (b->prev != 0xffffffffu) {
        Blk *pb = (Blk *)(a->base + b->prev);
        if (pb->free) {
            pb->size += sizeof(Blk) + b->size;
            memset(b, 0, sizeof(Blk));
            off = (uint32_t)((uint8_t *)pb - a->base);
            b = pb;
            uint32_t nnoff = off + sizeof(Blk) + b->size;
            if (nnoff < a->top) ((Blk *)(a->base + nnoff))->prev = off;
        }
    }
    /* trailing free block: give it back to the top */
    if (off + sizeof(Blk) + b->size == a->top) {
        a->top = off;
        memset(b, 0, sizeof(Blk));
    }
}

static Arena *arena_for_caller(uint32_t ra)
{
    for (unsigned i = 0; i < sizeof g_bulkCallers / sizeof g_bulkCallers[0]; i++)
        if (ra >= g_bulkCallers[i].lo && ra < g_bulkCallers[i].hi) return &g_bulk;
    return &g_state;
}

static Arena *arena_of(const void *p)
{
    return in_arena(&g_state, p) ? &g_state : in_arena(&g_bulk, p) ? &g_bulk : NULL;
}

static HGLOBAL WINAPI hk_GlobalAlloc(UINT flags, SIZE_T n)
{
    (void)flags;
    return arena_alloc(arena_for_caller((uint32_t)(uintptr_t)__builtin_return_address(0)), n);
}
static HLOCAL WINAPI hk_LocalAlloc(UINT flags, SIZE_T n)
{
    (void)flags;
    return arena_alloc(arena_for_caller((uint32_t)(uintptr_t)__builtin_return_address(0)), n);
}
static HGLOBAL WINAPI hk_GlobalFree(HGLOBAL h)
{
    Arena *a = arena_of(h);
    if (!a) return real_GlobalFree(h);
    arena_free(a, h);
    return NULL;
}
static HLOCAL WINAPI hk_LocalFree(HLOCAL h)
{
    Arena *a = arena_of(h);
    if (!a) return real_LocalFree(h);
    arena_free(a, h);
    return NULL;
}
static LPVOID WINAPI hk_GlobalLock(HGLOBAL h) { return arena_of(h) ? h : real_GlobalLock(h); }
static BOOL WINAPI hk_GlobalUnlock(HGLOBAL h) { return arena_of(h) ? FALSE : real_GlobalUnlock(h); }
static HGLOBAL WINAPI hk_GlobalHandle(LPCVOID p) { return arena_of(p) ? (HGLOBAL)p : real_GlobalHandle(p); }

void re_arena_init(void)
{
    arena_reserve(&g_state);
    arena_reserve(&g_bulk);
    real_GlobalAlloc = re_patch_iat(0x008072e0, (void *)hk_GlobalAlloc);
    real_GlobalFree = re_patch_iat(0x008072f4, (void *)hk_GlobalFree);
    real_GlobalLock = re_patch_iat(0x00807314, (void *)hk_GlobalLock);
    real_GlobalUnlock = re_patch_iat(0x00807348, (void *)hk_GlobalUnlock);
    real_GlobalHandle = re_patch_iat(0x00807340, (void *)hk_GlobalHandle);
    real_LocalAlloc = re_patch_iat(0x00807334, (void *)hk_LocalAlloc);
    real_LocalFree = re_patch_iat(0x00807328, (void *)hk_LocalFree);
    (void)real_GlobalAlloc;
    (void)real_LocalAlloc;
    re_log("deterministic heap: state arena %p, bulk arena %p", g_state.base, g_bulk.base);
}

void re_arena_stats(void)
{
    re_log("arenas: state %p top %u (%u live), bulk %p top %u (%u live)", g_state.base, g_state.top,
           g_state.count, g_bulk.base, g_bulk.top, g_bulk.count);
}

void re_arena_regions(uint32_t *state_base, uint32_t *state_top)
{
    *state_base = (uint32_t)(uintptr_t)g_state.base;
    *state_top = g_state.top;
}

/* ---- for replacement code that stands in for a bulk-asset caller (lane SYS: Tex_LoadPack,
 * Snd_LoadWvp). The EXE's own GlobalAlloc calls are routed by return address, which for code in
 * vc2re.dll would select the state arena (and an unhooked GlobalAlloc would return a real-heap
 * pointer), so such code allocates and frees through these two instead. Same arenas, same
 * first-fit order as the original call sites; zero-filled. ---- */
void *re_bulk_alloc(uint32_t n)
{
    return g_bulk.base ? arena_alloc(&g_bulk, n) : (void *)GlobalAlloc(0, n);
}

void re_bulk_free(void *p)
{
    Arena *a = arena_of(p);
    if (a) arena_free(a, p); else GlobalFree(p);
}
