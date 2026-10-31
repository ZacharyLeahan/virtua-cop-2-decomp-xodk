/* Per-tick state hash of PPJ2DD.EXE's mutable memory.
 *
 * Regions: (0) the EXE's .data section (initialised data + .bss, 0x44f000..0x807000, ~3.7 MB),
 *          (1) the deterministic 'state' heap arena (see arena.c), used part only.
 * The IAT (.idata) and read-only sections are not hashed. Byte ranges listed in the exclusion file
 * (handles, COM pointers, CRT heap bookkeeping, timer values ... anything legitimately
 * nondeterministic) are zeroed in a scratch copy before hashing.
 *
 * Log file <out>\hashes.bin: header "VC2H" u32 version=1 u32 page_size, then one record per tick:
 *   u32 'TICK', u32 tick, i32 g_gameMode, i32 g_tickCounter, u64 total, u32 nregions,
 *   nregions x { u32 base, u32 npages, u64 page_hash[npages] }
 * Snapshot <out>\dump_<tick>.bin (DUMPTICK): "VC2D" u32 nregions, nregions x {u32 base, u32 size, bytes}.
 */
#include "vc2re.h"
#include "../generated/symbols.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAGE 4096u
#define MAX_EXCL 512

typedef struct { uint32_t lo, hi; } Range;
static Range g_excl[MAX_EXCL];
static int g_nexcl;
static uint32_t g_dataBase, g_dataSize;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static uint8_t *g_buf;     /* output buffer for one tick record */
static uint32_t g_bufCap;
static uint64_t g_hashNs;  /* total time spent hashing, for the speed report */

static void load_exclusions(void)
{
    FILE *f = fopen(g_re.exclude, "r");
    if (!f) { re_log("no exclusion file %s", g_re.exclude); return; }
    char line[512];
    while (fgets(line, sizeof line, f) && g_nexcl < MAX_EXCL) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\r' || !*p) continue;
        char *e;
        uint32_t lo = strtoul(p, &e, 0), hi;
        if (*e == '-') hi = strtoul(e + 1, &e, 0);
        else hi = lo + strtoul(e, &e, 0);
        if (hi > lo) g_excl[g_nexcl++] = (Range){ lo, hi };
    }
    fclose(f);
    re_log("%d exclusion ranges from %s", g_nexcl, g_re.exclude);
}

static inline uint32_t rotl(uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }

/* Two independent 32-bit lanes. Each step is a bijection of the lane state for a fixed input word
 * and of the input word for a fixed state, so changing any single word always changes the hash. */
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

static void put(const void *p, uint32_t n)
{
    DWORD w;
    WriteFile(g_log, p, n, &w, NULL);
}

void re_hash_init(void)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((uint8_t *)dos + dos->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++)
        if (!memcmp(s->Name, ".data", 6)) {
            g_dataBase = 0x400000 + s->VirtualAddress;
            g_dataSize = (s->Misc.VirtualSize + PAGE - 1) & ~(PAGE - 1);
        }
    if (!g_dataBase) re_fatal("no .data section");
    load_exclusions();
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\hashes.bin", g_re.out_dir);
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    uint32_t hdr[3] = { 0x48324356u /* VC2H */, 1, PAGE };
    put(hdr, sizeof hdr);
    re_log("state hash: .data %08x+%x, log %s", g_dataBase, g_dataSize, path);
}

static uint32_t emit_region(uint32_t off, uint32_t base, uint32_t size, uint64_t *total)
{
    uint32_t np = (size + PAGE - 1) / PAGE;
    uint32_t need = off + 8 + np * 8;
    if (need > g_bufCap) {
        g_bufCap = need * 2;
        g_buf = realloc(g_buf, g_bufCap);
    }
    memcpy(g_buf + off, &base, 4);
    memcpy(g_buf + off + 4, &np, 4);
    uint64_t *h = (uint64_t *)(g_buf + off + 8);
    for (uint32_t i = 0; i < np; i++) {
        uint32_t len = size - i * PAGE < PAGE ? size - i * PAGE : PAGE;
        h[i] = hash_page(base + i * PAGE, len & ~3u);
        *total = (*total ^ h[i]) * 0x100000001b3ull + i;
    }
    return need;
}

static void dump(void)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\dump_%u.bin", g_re.out_dir, g_reTick);
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    uint32_t sb, st, hdr[2] = { 0x44324356u /* VC2D */, 2 };
    DWORD w;
    re_arena_regions(&sb, &st);
    WriteFile(f, hdr, 8, &w, NULL);
    uint32_t r0[2] = { g_dataBase, g_dataSize }, r1[2] = { sb, st };
    WriteFile(f, r0, 8, &w, NULL);
    WriteFile(f, (void *)(uintptr_t)g_dataBase, g_dataSize, &w, NULL);
    WriteFile(f, r1, 8, &w, NULL);
    if (st) WriteFile(f, (void *)(uintptr_t)sb, st, &w, NULL);
    CloseHandle(f);
    re_log("dumped state to %s", path);
}

void re_hash_tick(void)
{
    LARGE_INTEGER t0, t1, fq;
    QueryPerformanceCounter(&t0);
    uint32_t sb, st;
    re_arena_regions(&sb, &st);
    uint64_t total = 0xcbf29ce484222325ull;
    uint32_t off = 32;
    if (g_bufCap < 32) { g_bufCap = 1 << 16; g_buf = malloc(g_bufCap); }
    off = emit_region(off, g_dataBase, g_dataSize, &total);
    off = emit_region(off, sb, st, &total);
    uint32_t rec[5] = { 0x4b434954u /* TICK */, g_reTick, (uint32_t)g_gameMode, (uint32_t)g_tickCounter, 0 };
    memcpy(g_buf, rec, 16);
    memcpy(g_buf + 16, &total, 8);
    uint32_t nreg = 2;
    memcpy(g_buf + 24, &nreg, 4);
    memset(g_buf + 28, 0, 4);
    put(g_buf, off);
    if (g_re.dump_tick == g_reTick) dump();
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&fq);
    g_hashNs += (uint64_t)(t1.QuadPart - t0.QuadPart) * 1000000000ull / fq.QuadPart;
}

void re_hash_close(void)
{
    if (g_log == INVALID_HANDLE_VALUE) return;
    CloseHandle(g_log);
    g_log = INVALID_HANDLE_VALUE;
    if (g_reTick)
        re_log("hashing: %u ticks, %.3f ms/tick", g_reTick, (double)g_hashNs / g_reTick / 1e6);
}
