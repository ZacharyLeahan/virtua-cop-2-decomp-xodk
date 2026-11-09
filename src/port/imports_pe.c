/* Minimal PE32 DLL loader for the PG_STG*.DLL playfield data DLLs (x86 code + data, run natively in the -m32 process).
 * Maps the sections, applies base relocations, resolves imports by name against port_imports[] (anything unknown gets a
 * trap stub that logs). DllMain/CRT start-up is NOT run: GetPGDLLInfo only fills a record. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#ifdef VC2_WASM
#include <stdint.h>
#endif
#include "plat.h"

#pragma pack(push, 1)
typedef struct { uint16_t e_magic; uint8_t pad[58]; uint32_t e_lfanew; } DosHdr;
typedef struct { uint16_t machine, nsec; uint32_t ts, symptr, nsym; uint16_t optsz, chars; } FileHdr;
typedef struct { uint32_t va, size; } DataDir;
typedef struct {
    uint16_t magic; uint8_t lmaj, lmin; uint32_t codesz, initsz, uninitsz, entry, codebase, database, imagebase, secalign, filealign;
    uint16_t osmaj, osmin, imaj, imin, ssmaj, ssmin; uint32_t win32ver, imagesz, hdrsz, csum; uint16_t subsys, dllchars;
    uint32_t stkres, stkcom, heapres, heapcom, ldrflags, nrva; DataDir dir[16];
} OptHdr;
typedef struct { char name[8]; uint32_t vsize, va, rawsize, rawptr, a, b; uint16_t c, d; uint32_t chars; } SecHdr;
typedef struct { uint32_t charact, ts; uint16_t maj, min; uint32_t name, base, nfuncs, nnames, aof, aon, aoo; } ExpDir;
typedef struct { uint32_t oft, ts, fwd, name, ft; } ImpDesc;
#pragma pack(pop)

typedef struct { uint8_t *base; uint32_t size; ExpDir *exp; } PeMod;

static void __attribute__((stdcall)) unresolved_stub(void)
{
    plat_log("PE: call to an unresolved import");
    abort();
}

uint32_t plat_pe_hint;   /* port-replay */
void *plat_pe_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t *file, *img;
    long n;
    DosHdr *dos;
    FileHdr *fh;
    OptHdr *oh;
    SecHdr *sh;
    PeMod *m;
    int i;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    file = (uint8_t *)malloc(n);
    if (fread(file, 1, n, f) != (size_t)n) { fclose(f); free(file); return NULL; }
    fclose(f);
    dos = (DosHdr *)file;
    if (n < 0x200 || dos->e_magic != 0x5a4d || memcmp(file + dos->e_lfanew, "PE\0\0", 4)) { free(file); return NULL; }
    fh = (FileHdr *)(file + dos->e_lfanew + 4);
    oh = (OptHdr *)(fh + 1);
    if (fh->machine != 0x14c || oh->magic != 0x10b) { free(file); return NULL; }
    sh = (SecHdr *)((uint8_t *)oh + fh->optsz);
    /* port-replay: plat_pe_hint (set by core_replay.c in replay mode) asks for a fixed base, to reproduce Wine's PG_STG placement */
#ifdef VC2_WASM
    if (plat_pe_hint) { img = (uint8_t *)(uintptr_t)plat_pe_hint; memset(img, 0, oh->imagesz); }   /* wasm-replay: Wine's PG_STG base inside the sbrk hole of core_replay.c */
    else img = (uint8_t *)calloc(1, oh->imagesz);   /* wasm: plain heap block (relocations below fix the absolute addresses) */
    if (!img) { free(file); return NULL; }
#else
    img = plat_pe_hint ? (uint8_t *)mmap((void *)(uintptr_t)plat_pe_hint, oh->imagesz, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) : MAP_FAILED;
    if (img == MAP_FAILED)
        img = (uint8_t *)mmap(NULL, oh->imagesz, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (img == MAP_FAILED) { free(file); return NULL; }
#endif
    memcpy(img, file, oh->hdrsz);
    for (i = 0; i < fh->nsec; i++)
        if (sh[i].rawsize && sh[i].rawptr + sh[i].rawsize <= (uint32_t)n)
            memcpy(img + sh[i].va, file + sh[i].rawptr, sh[i].rawsize < sh[i].vsize || !sh[i].vsize ? sh[i].rawsize : sh[i].vsize);
    /* relocations */
    {
        uint32_t delta = (uint32_t)(uintptr_t)img - oh->imagebase;
        DataDir rd = oh->dir[5];
        uint32_t off = 0;
        while (delta && rd.va && off + 8 <= rd.size) {
            uint32_t page = *(uint32_t *)(img + rd.va + off), blk = *(uint32_t *)(img + rd.va + off + 4);
            uint16_t *e = (uint16_t *)(img + rd.va + off + 8);
            uint32_t k, cnt = (blk - 8) / 2;
            if (blk < 8) break;
            for (k = 0; k < cnt; k++)
                if ((e[k] >> 12) == 3) *(uint32_t *)(img + page + (e[k] & 0xfff)) += delta;
            off += blk;
        }
    }
    /* imports */
    {
        DataDir id = oh->dir[1];
        ImpDesc *d = id.va ? (ImpDesc *)(img + id.va) : NULL;
        for (; d && d->name; d++) {
            const char *dll = (const char *)(img + d->name);
            uint32_t *thunk = (uint32_t *)(img + (d->oft ? d->oft : d->ft)), *iat = (uint32_t *)(img + d->ft);
            for (; *thunk; thunk++, iat++) {
                void *fn = NULL;
                if (!(*thunk & 0x80000000u)) fn = plat_import_by_name(dll, (const char *)(img + *thunk + 2));
                *iat = (uint32_t)(uintptr_t)(fn ? fn : (void *)unresolved_stub);
            }
        }
    }
    m = (PeMod *)calloc(1, sizeof *m);
    m->base = img; m->size = oh->imagesz;
    plat_log("PE %s mapped at %p size 0x%x", path, (void *)img, (unsigned)oh->imagesz);
    if (oh->dir[0].va) m->exp = (ExpDir *)(img + oh->dir[0].va);
    free(file);
    return m;
}

#ifdef VC2_WASM
/* ---- wasm: PG_STG*.DLL's GetPGDLLInfo(PgStgInfo *) as portable C (docs/decomp-sys.md 2.7) ----------------------------------------------
 * x86 DLL code cannot run in wasm. The function is a straight line of stores into the 0x88-byte record (mov [ecx+d], imm / ax,
 * add ecx, call wsprintfA(name, fmt, arg)): data pointers are the DLL's own (already relocated) addresses. A 25-opcode interpreter over
 * the exported function's bytes in the mapped image fills the record, so the DLL data section is read in place and no game data is embedded. */
static int pe_getinfo(PeMod *m, uint32_t *rec_unused, uint8_t *rec0)
{
    const uint8_t *ip = (const uint8_t *)rec_unused;   /* function entry */
    uint32_t r[8] = {0}, stack[16]; int sp = 0;       /* eax ecx edx ebx esp ebp esi edi */
    (void)m;
    for (int guard = 0; guard < 400; guard++) {
        uint8_t op = *ip; int o16 = 0;
        if (op == 0x66) { o16 = 1; op = *++ip; }
        #define IMM32(p) (*(const uint32_t *)(p))
        #define MEMW(a) (*(uint32_t *)(uintptr_t)(a))
        if (op == 0xc2) return 1;                                              /* ret n */
        if (op == 0xc3) return 1;
        if (op >= 0xb8 && op <= 0xbf) { r[op - 0xb8] = IMM32(ip + 1); ip += 5; continue; }   /* mov r32, imm32 */
        if (op >= 0x50 && op <= 0x57) { stack[sp++] = r[op - 0x50]; ip += 1; continue; }     /* push r32 */
        if (op == 0x68) { stack[sp++] = IMM32(ip + 1); ip += 5; continue; }                  /* push imm32 */
        if (op == 0xff && ip[1] == 0x15) {                                                   /* call [abs] = wsprintfA(dst, fmt, arg) */
            uint32_t dst = stack[sp - 1], fmt = stack[sp - 2], a = stack[sp - 3]; sp -= 3;
            snprintf((char *)(uintptr_t)dst, 32, (const char *)(uintptr_t)fmt, (uint32_t)a);
            ip += 6; continue;
        }
        if (op == 0x83 && ip[1] == 0xc4) { ip += 3; continue; }                             /* add esp, imm8 */
        if (op == 0x83 && (ip[1] & 0xf8) == 0xc0) { r[ip[1] & 7] += (int8_t)ip[2]; ip += 3; continue; }  /* add r32, imm8 */
        if (op == 0x03 && (ip[1] & 0xc0) == 0xc0) { r[(ip[1] >> 3) & 7] += r[ip[1] & 7]; ip += 2; continue; }   /* add r32, r32 */
        if (op == 0x33 && (ip[1] & 0xc0) == 0xc0) { r[(ip[1] >> 3) & 7] ^= r[ip[1] & 7]; ip += 2; continue; }
        /* modrm forms: 8b (load), 89 (store), c7 (store imm) */
        if (op == 0x8b || op == 0x89 || op == 0xc7) {
            uint8_t mr = ip[1]; int mod = mr >> 6, reg = (mr >> 3) & 7, rm = mr & 7; const uint8_t *q = ip + 2; uint32_t addr;
            if (mod == 0 && rm == 5) { addr = IMM32(q); q += 4; }
            else if (rm == 4) { uint8_t sib = *q++; (void)sib; addr = 0; if (mod == 1) q++; addr = 0xffffffffu; }   /* [esp+4]: the record pointer argument */
            else { addr = r[rm]; if (mod == 1) { addr += (int8_t)*q; q++; } else if (mod == 2) { addr += IMM32(q); q += 4; } }
            if (op == 0x8b) { r[reg] = (addr == 0xffffffffu) ? (uint32_t)(uintptr_t)rec0 : MEMW(addr); }
            else if (op == 0x89) { if (o16) *(uint16_t *)(uintptr_t)addr = (uint16_t)r[reg]; else MEMW(addr) = r[reg]; }
            else { if (o16) { *(uint16_t *)(uintptr_t)addr = *(const uint16_t *)q; q += 2; } else { MEMW(addr) = IMM32(q); q += 4; } }
            ip = q; continue;
        }
        plat_log("PE: GetPGDLLInfo emulation: unknown opcode %02x at %p", op, (const void *)ip);
        return 0;
    }
    return 0;
}
#define PGI_N 8
static PeMod *g_pgi_mod[PGI_N]; static const uint8_t *g_pgi_fn[PGI_N];
#define PGI_STUB(i) static int pgi_stub_##i(uint8_t *rec) { return pe_getinfo(g_pgi_mod[i], (uint32_t *)g_pgi_fn[i], rec); }
PGI_STUB(0) PGI_STUB(1) PGI_STUB(2) PGI_STUB(3) PGI_STUB(4) PGI_STUB(5) PGI_STUB(6) PGI_STUB(7)
static int (*const g_pgi_stubs[PGI_N])(uint8_t *) = { pgi_stub_0, pgi_stub_1, pgi_stub_2, pgi_stub_3, pgi_stub_4, pgi_stub_5, pgi_stub_6, pgi_stub_7 };
#endif

void *plat_pe_export(void *module, const char *name)
{
    PeMod *m = (PeMod *)module;
    uint32_t i, *names, *funcs;
    uint16_t *ords;
    if (!m || !m->exp) return NULL;
    names = (uint32_t *)(m->base + m->exp->aon);
    ords = (uint16_t *)(m->base + m->exp->aoo);
    funcs = (uint32_t *)(m->base + m->exp->aof);
    for (i = 0; i < m->exp->nnames; i++)
        if (!strcmp((const char *)(m->base + names[i]), name)) {
#ifdef VC2_WASM
            for (int k = 0; k < PGI_N; k++)
                if (!g_pgi_mod[k] || g_pgi_mod[k] == m) { g_pgi_mod[k] = m; g_pgi_fn[k] = m->base + funcs[ords[i]]; return (void *)g_pgi_stubs[k]; }
            return NULL;
#else
            return m->base + funcs[ords[i]];
#endif
        }
    return NULL;
}

void plat_pe_free(void *module)
{
    PeMod *m = (PeMod *)module;
    if (!m) return;
#ifdef VC2_WASM
    for (int k = 0; k < PGI_N; k++) if (g_pgi_mod[k] == m) g_pgi_mod[k] = NULL;
    free(m->base);
#else
    munmap(m->base, m->size);
#endif
    free(m);
}
