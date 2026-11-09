/* Minimal PE32 DLL loader for the PG_STG*.DLL playfield data DLLs (x86 code + data, run natively in the -m32 process).
 * Maps the sections, applies base relocations, resolves imports by name against port_imports[] (anything unknown gets a
 * trap stub that logs). DllMain/CRT start-up is NOT run: GetPGDLLInfo only fills a record. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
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
    img = plat_pe_hint ? (uint8_t *)mmap((void *)(uintptr_t)plat_pe_hint, oh->imagesz, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) : MAP_FAILED;
    if (img == MAP_FAILED)
        img = (uint8_t *)mmap(NULL, oh->imagesz, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (img == MAP_FAILED) { free(file); return NULL; }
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
        if (!strcmp((const char *)(m->base + names[i]), name)) return m->base + funcs[ords[i]];
    return NULL;
}

void plat_pe_free(void *module)
{
    PeMod *m = (PeMod *)module;
    if (!m) return;
    munmap(m->base, m->size);
    free(m);
}
