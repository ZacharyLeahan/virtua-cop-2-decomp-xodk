/* Draw-call stream hash: everything the EXE sends to the HGL renderer plug-in.
 *
 * The state hash (statehash.c) covers the EXE's .data and state heap, but not what is sent to the
 * renderer. A replacement for an R3d_* / Gfx_* / Camera_* function can therefore be wrong in a way
 * that changes only the picture. This module records, per tick, a 32-bit hash of every call made
 * through the plug-in's slot table (g_hgl, 0x52b840), in call order.
 *
 * How the table is wrapped: PPJ2DD.EXE obtains the plug-in entry point with
 *   GetProcAddress(g_hglModule, "hFunc"); hFunc(&g_hgl, deviceName)     (stdcall, fills 15 slots)
 * We IAT-hook GetProcAddress, hand the EXE a wrapper for "hFunc", and after the real hFunc has filled
 * the table we replace slots 7..14 with the wrappers below. So the plug-in's own calls and the calls
 * made before the first tick (texture upload) are all seen, and unloading/reloading a plug-in is fine.
 *
 * Slot semantics (docs/re-notes.md 3.4, hgl_view.c, HGL_D3D.DLL disassembly); all slots are stdcall.
 * Pointer VALUES are never hashed (they may legitimately differ), the pointed-to data is.
 *   slot  7 DrawText(char *s)               hash: the string up to NUL (max 256)
 *   slot  8 BeginFrame()                    hash: slot number only (marks the frame boundary)
 *   slot  9 Flip(int textFlag)              hash: arg
 *   slot 10 UploadTexture(pix,pal,tab,first,count,bank)
 *                                           hash: first,count,bank; table = count x 16 bytes
 *                                           {u16 w,u16 h,u16 palOff,u16 ?,u32 ?,u32 flags}; palette 0x400
 *                                           bytes; pixels = sum(w*h) bytes (8 bpp, laid out back to back)
 *   slot 11 DrawPoly(poly *)                hash: 0x58 bytes; +16 more when flags&0x40000 (piece shades q[23..26])
 *   slot 12 DrawSprite(spr *)               hash: the dwords the builder wrote (see w12; the rest is stack garbage)
 *   slot 13 SetBackColor(int *rgb)          hash: 3 dwords (the 4th is stack garbage)
 *   slot 14 SetLight(int *rgb)              hash: 3 dwords
 * Slots 0-6 (init, mode, dialogs, GetInfo) are not wrapped: they do not carry the scene.
 *
 * Output <out>\draw.bin: "VC2W" u32 version=1, then per tick
 *   u32 'DRAW', u32 tick (same numbering as hashes.bin), u32 ncalls, u32 total
 *   u8 slot[ncalls] padded to 4, u32 callhash[ncalls]
 * `total` folds slot+hash of all calls of the tick. Calls made between the end of tick N-1 and the end
 * of tick N (Flip + BeginFrame of the previous render, then this tick's draws) belong to tick N.
 * DRAWDUMP=N additionally writes <out>\draw_N.bin: "VC2X" u32 version=1, then per call
 *   u32 slot, u32 hash, u32 arg[6], u32 datalen (<= 0x10000 dumped), data padded to 4
 * so replay_diff.py can show which field of which call differs.
 */
#include "vc2re.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NSLOTS 15
#define DUMP_CAP 0x10000u

static void *g_real[NSLOTS];
static void *g_table;
static FARPROC (WINAPI *real_GetProcAddress)(HMODULE, LPCSTR);
static DWORD (__stdcall *real_hFunc)(void *, void *);

static HANDLE g_file = INVALID_HANDLE_VALUE;
static uint8_t *g_slots; static uint32_t *g_hashes; static uint32_t g_n, g_cap;
static uint8_t *g_dump; static uint32_t g_dumpLen, g_dumpCap;   /* call list of the DRAWDUMP tick */
static int g_dumping;
static uint64_t g_calls;

/* current call */
static uint32_t g_h, g_slot, g_arg[6], g_dlen;
static uint8_t g_dstage[DUMP_CAP];

static inline uint32_t rotl(uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }
static inline void mix(uint32_t w) { g_h = rotl(g_h ^ (w * 0xcc9e2d51u), 13) * 5 + 0xe6546b64u; }

static void begin(uint32_t slot, const uint32_t *args)
{
    g_slot = slot; g_h = 0x9e3779b1u ^ slot; g_dlen = 0;
    memset(g_arg, 0, sizeof g_arg);
    if (args) for (int i = 0; i < 6; i++) { g_arg[i] = args[i]; mix(args[i]); }
}

static void feed(const void *p, uint32_t len)
{
    const uint8_t *b = p;
    uint32_t i = 0;
    mix(len);
    for (; i + 4 <= len; i += 4) { uint32_t w; memcpy(&w, b + i, 4); mix(w); }
    if (i < len) { uint32_t w = 0; memcpy(&w, b + i, len - i); mix(w); }
    if (g_dumping && g_dlen < DUMP_CAP) {
        uint32_t n = len < DUMP_CAP - g_dlen ? len : DUMP_CAP - g_dlen;
        memcpy(g_dstage + g_dlen, b, n);
        g_dlen += n;
    }
}

static void end(void)
{
    uint32_t h = g_h ^ (g_h >> 16); h *= 0x85ebca6bu; h ^= h >> 13;
    if (g_n == g_cap) {
        g_cap = g_cap ? g_cap * 2 : 4096;
        g_slots = realloc(g_slots, g_cap);
        g_hashes = realloc(g_hashes, g_cap * 4);
    }
    g_slots[g_n] = (uint8_t)g_slot; g_hashes[g_n++] = h;
    g_calls++;
    if (g_dumping) {
        uint32_t need = g_dumpLen + 40 + ((g_dlen + 3) & ~3u);
        if (need > g_dumpCap) { g_dumpCap = need * 2; g_dump = realloc(g_dump, g_dumpCap); }
        uint32_t hdr[2] = { g_slot, h }, dl = g_dlen;
        memcpy(g_dump + g_dumpLen, hdr, 8);
        memcpy(g_dump + g_dumpLen + 8, g_arg, 24);
        memcpy(g_dump + g_dumpLen + 32, &dl, 4);
        memset(g_dump + g_dumpLen + 36, 0, (g_dlen + 3) & ~3u);
        memcpy(g_dump + g_dumpLen + 36, g_dstage, g_dlen);
        g_dumpLen += 36 + ((g_dlen + 3) & ~3u);
    }
}

typedef DWORD (__stdcall *F0)(void);
typedef DWORD (__stdcall *F1)(uintptr_t);
typedef DWORD (__stdcall *F6)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);

static DWORD __stdcall w7(const char *s)
{
    uint32_t n = 0;
    while (n < 256 && s[n]) n++;
    begin(7, NULL); feed(s, n); end();
    return ((F1)g_real[7])((uintptr_t)s);
}

static DWORD __stdcall w8(void)
{
    begin(8, NULL); end();
    return ((F0)g_real[8])();
}

static DWORD __stdcall w9(uintptr_t flag)
{
    uint32_t a[6] = { (uint32_t)flag };
    begin(9, a); end();
    return ((F1)g_real[9])(flag);
}

static DWORD __stdcall w10(uintptr_t pix, uintptr_t pal, uintptr_t tab, uintptr_t first, uintptr_t count, uintptr_t bank)
{
    uint32_t a[6] = { 0, 0, 0, (uint32_t)first, (uint32_t)count, (uint32_t)bank };
    begin(10, a);
    if (count && count < 0x1000 && !IsBadReadPtr((void *)tab, count * 16)) {
        const uint16_t *t = (const uint16_t *)tab;
        uint32_t total = 0;
        feed(t, count * 16);
        for (uint32_t i = 0; i < count; i++) total += (uint32_t)t[i * 8] * t[i * 8 + 1];
        if (!IsBadReadPtr((void *)pal, 0x400)) feed((void *)pal, 0x400);
        if (total && total < 0x2000000 && !IsBadReadPtr((void *)pix, total)) feed((void *)pix, total);
        else mix(0xbad0bad0u);
    }
    end();
    return ((F6)g_real[10])(pix, pal, tab, first, count, bank);
}

static DWORD __stdcall w11(const uint32_t *q)
{
    begin(11, NULL);
    feed(q, 0x58);
    if (q[0] & 0x40000) feed(q + 23, 16);
    end();
    return ((F1)g_real[11])((uintptr_t)q);
}

/* The sprite block is built on the stack by three EXE functions and each leaves different dwords
 * uninitialised (stack garbage that varies run to run: in a replay, 4 of 6000 ticks differed). Hash only the dwords
 * the builder writes, chosen by return address:
 *   0x4458f3, 0x445aa3 (base builders):  dwords 0..10 and 19..21
 *   0x444a3e (the other builder):        dwords 0,1,2,4,5,7,8,9,13,14,17,18 and 19..21 */
static DWORD __stdcall w12(const uint32_t *s)
{
    uint32_t ra = (uint32_t)(uintptr_t)__builtin_return_address(0);
    /* dwords 0,1,2,4,5,7,8,9,13,14,17,18 */
    uint32_t m = ra == 0x444a3eu ? 0x663b7u : 0x7ffu;
    m |= 7u << 19;
    begin(12, NULL);
    mix(ra == 0x444a3eu || ra == 0x4458f3u || ra == 0x445aa3u ? ra : 0);
    for (int i = 0; i < 24; i++) if (m >> i & 1) feed(s + i, 4);
    end();
    return ((F1)g_real[12])((uintptr_t)s);
}

static DWORD __stdcall w13(const void *c)
{
    begin(13, NULL); feed(c, 12); end();
    return ((F1)g_real[13])((uintptr_t)c);
}

static DWORD __stdcall w14(const void *c)
{
    begin(14, NULL); feed(c, 12); end();
    return ((F1)g_real[14])((uintptr_t)c);
}

static void *const g_wrap[NSLOTS] = { 0, 0, 0, 0, 0, 0, 0, w7, w8, w9, w10, w11, w12, w13, w14 };

static DWORD __stdcall hk_hFunc(void *table, void *dev)
{
    DWORD r = real_hFunc(table, dev);
    if (r == 0) {
        void **t = table;
        g_table = table;
        for (int i = 7; i < NSLOTS; i++) {
            g_real[i] = t[i];
            if (t[i]) t[i] = g_wrap[i];
        }
        re_log("draw hash: wrapped HGL slots 7..14 of table %p", table);
    }
    return r;
}

static FARPROC WINAPI hk_GetProcAddress(HMODULE m, LPCSTR name)
{
    FARPROC p = real_GetProcAddress(m, name);
    if (p && (uintptr_t)name > 0xffff && !strcmp(name, "hFunc")) {
        real_hFunc = (DWORD (__stdcall *)(void *, void *))p;
        return (FARPROC)hk_hFunc;
    }
    return p;
}

void re_draw_init(void)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\draw.bin", g_re.out_dir);
    g_file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    uint32_t hdr[2] = { 0x57324356u /* VC2W */, 1 };
    DWORD w;
    WriteFile(g_file, hdr, 8, &w, NULL);
    real_GetProcAddress = re_patch_iat(0x008072c0, (void *)hk_GetProcAddress);
    g_dumping = g_re.draw_dump == 1;
    re_log("draw-call hash on, log %s", path);
}

void re_draw_tick(void)
{
    DWORD w;
    uint32_t total = 0x811c9dc5u;
    for (uint32_t i = 0; i < g_n; i++) total = (total ^ g_hashes[i] ^ (g_slots[i] << 24)) * 16777619u;
    uint32_t rec[4] = { 0x57415244u /* DRAW */, g_reTick, g_n, total }, pad = (4 - (g_n & 3)) & 3, z = 0;
    WriteFile(g_file, rec, 16, &w, NULL);
    WriteFile(g_file, g_slots, g_n, &w, NULL);
    WriteFile(g_file, &z, pad, &w, NULL);
    WriteFile(g_file, g_hashes, g_n * 4, &w, NULL);
    if (g_dumping) {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s\\draw_%u.bin", g_re.out_dir, g_reTick);
        HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        uint32_t hdr[2] = { 0x58324356u /* VC2X */, 1 };
        WriteFile(f, hdr, 8, &w, NULL);
        WriteFile(f, g_dump, g_dumpLen, &w, NULL);
        CloseHandle(f);
        re_log("dumped %u draw calls to %s", g_n, path);
        g_dumping = 0;
    }
    g_n = 0;
    /* the dump tick is DRAWDUMP: arm collection for the tick that ends with g_reTick == DRAWDUMP */
    if (g_re.draw_dump && g_reTick + 1 == g_re.draw_dump) { g_dumping = 1; g_dumpLen = 0; }
}

void re_draw_close(void)
{
    if (g_file == INVALID_HANDLE_VALUE) return;
    CloseHandle(g_file);
    g_file = INVALID_HANDLE_VALUE;
    re_log("draw hash: %llu slot calls in %u ticks", (unsigned long long)g_calls, g_reTick);
}
