/* VC2_PORT core: exe memory image at the original VAs, entry stubs, IAT binding, main(). See docs/port.md. */
#define _GNU_SOURCE
#include "port.h"
#include "../generated/port_calls.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include <strings.h>
#include <ucontext.h>

extern const struct { uint32_t va; void *fn; } port_fn_table[];
extern const int port_fn_table_n;

static const char *g_gamedir = "/work/game/VCOP2";
const char *port_game_dir(void) { return g_gamedir; }

void port_log(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr);
}

#define U16(p) (*(uint16_t *)(p))
#define U32(p) (*(uint32_t *)(p))
static uint32_t g_img_size, g_text_lo, g_text_hi;
static uint8_t *g_file;
static long g_file_len;

int port_image_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { port_log("port: cannot open %s", path); return 1; }
    fseek(f, 0, SEEK_END); g_file_len = ftell(f); fseek(f, 0, SEEK_SET);
    g_file = malloc(g_file_len);
    if (fread(g_file, 1, g_file_len, f) != (size_t)g_file_len) { port_log("port: short read"); return 1; }
    fclose(f);
    uint32_t pe = U32(g_file + 0x3c);
    if (U16(g_file) != 0x5a4d || U32(g_file + pe) != 0x4550) { port_log("port: not a PE file"); return 1; }
    uint8_t *fh = g_file + pe + 4, *oh = fh + 20;
    int nsec = U16(fh + 2);
    uint32_t base = U32(oh + 28);
    g_img_size = (U32(oh + 56) + 0xfff) & ~0xfffu;
    if (base != PORT_IMG_BASE) { port_log("port: unexpected image base %x", base); return 1; }
    void *m = mmap((void *)(uintptr_t)PORT_IMG_BASE, g_img_size, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (m != (void *)(uintptr_t)PORT_IMG_BASE) { port_log("port: cannot map image at 0x%x (+0x%x): is the link base clear of it?", PORT_IMG_BASE, g_img_size); return 1; }
    uint8_t *sh = oh + U16(fh + 16);
    for (int i = 0; i < nsec; i++, sh += 40) {
        char name[9] = {0}; memcpy(name, sh, 8);
        uint32_t vsize = U32(sh + 8), va = U32(sh + 12), rsize = U32(sh + 16), roff = U32(sh + 20), ch = U32(sh + 36);
        if (ch & 0x20) {   /* code: never loaded. Fill with int3 so a call to an unported address traps and is reported. */
            memset((void *)(uintptr_t)(PORT_IMG_BASE + va), 0xcc, vsize);
            g_text_lo = PORT_IMG_BASE + va; g_text_hi = PORT_IMG_BASE + va + vsize;
            continue;
        }
        if (!strcmp(name, ".reloc")) continue;
        uint32_t n = rsize < vsize ? rsize : vsize;
        if (roff + n > (uint32_t)g_file_len) n = g_file_len - roff;
        memcpy((void *)(uintptr_t)(PORT_IMG_BASE + va), g_file + roff, n);   /* tail up to vsize stays zero (.bss part of .data) */
        port_log("port: section %-8s va=0x%06x size=0x%06x raw=0x%06x", name, PORT_IMG_BASE + va, vsize, rsize);
    }
    return 0;
}

/* Plant `jmp re_X` at each original entry so function pointers in the exe's data tables, naked `call 0x4xxxxx` sites and
 * return-address tricks all land in our C. Entries closer than 5 bytes to the next one cannot hold a jmp (skipped, listed). */
void port_install_stubs(void)
{
    int n = 0, skipped = 0, nullfn = 0;
    for (int i = 0; i < port_fn_table_n; i++) {
        uint32_t va = port_fn_table[i].va; void *fn = port_fn_table[i].fn;
        if (!fn) { nullfn++; continue; }
        if (i + 1 < port_fn_table_n && port_fn_table[i + 1].va < va + 5) { skipped++; port_log("port: stub 0x%x too close to 0x%x", va, port_fn_table[i + 1].va); continue; }
        uint8_t *p = (uint8_t *)(uintptr_t)va;
        p[0] = 0xe9; *(int32_t *)(p + 1) = (int32_t)((uintptr_t)fn - (va + 5));
        n++;
    }
    {   /* chunk entries that are not whole functions (core_extra.c) */
        extern const struct { uint32_t va; void *fn; } port_extra_fns[];
        for (int i = 0; port_extra_fns[i].va; i++) { uint8_t *p = (uint8_t *)(uintptr_t)port_extra_fns[i].va; p[0] = 0xe9; *(int32_t *)(p + 1) = (int32_t)((uintptr_t)port_extra_fns[i].fn - (port_extra_fns[i].va + 5)); n++; }
    }
    {
        extern const struct { uint32_t va; uint32_t n; uint8_t b[8]; } port_extra_code[];
        for (int i = 0; port_extra_code[i].va; i++) memcpy((void *)(uintptr_t)port_extra_code[i].va, port_extra_code[i].b, port_extra_code[i].n);
    }
    /* `jmp [IAT slot]` thunks of the CRT area: copy the 6 bytes from the exe's .text (the slot itself is bound by port_bind_imports) */
    static const uint32_t iat_thunks[] = {0x448788, 0x44878e};
    for (unsigned i = 0; i < sizeof iat_thunks / sizeof *iat_thunks; i++)
        memcpy((void *)(uintptr_t)iat_thunks[i], g_file + 0x400 + (iat_thunks[i] - 0x401000), 6);
    port_log("port: %d entry stubs planted, %d too close, %d unlinked (no re_ symbol)", n, skipped, nullfn);
}

void *port_resolve(uint32_t va)
{
    if (va < PORT_IMG_BASE || va >= PORT_IMG_BASE + g_img_size) return (void *)(uintptr_t)va;   /* port-replay: CALL() on a runtime pointer (IAT value, e.g. lstrlenA), not an exe address */
    for (int i = 0; i < port_fn_table_n; i++) if (port_fn_table[i].va == va && port_fn_table[i].fn) return port_fn_table[i].fn;
    if (va >= g_text_lo && va < g_text_hi && (*(uint8_t *)(uintptr_t)va == 0xe9 || *(uint16_t *)(uintptr_t)va == 0x25ff || *(uint8_t *)(uintptr_t)va == 0xc3)) return (void *)(uintptr_t)va;   /* planted jmp stub / copied IAT thunk */
    port_log("port: UNRESOLVED exe address 0x%08x called (no re_ replacement linked)", va);
    abort();
}

/* ---- trap handler: report the exe address that was entered but is not ported ---- */
static void trap(int sig, siginfo_t *si, void *uc_)
{
    ucontext_t *uc = uc_;
    uint32_t eip = uc->uc_mcontext.gregs[REG_EIP], esp = uc->uc_mcontext.gregs[REG_ESP];
    if (sig == SIGTRAP && eip >= g_text_lo + 1 && eip <= g_text_hi)
        fprintf(stderr, "port: STOP: entered unported exe code at 0x%08x (return address 0x%08x)\n", eip - 1, *(uint32_t *)(uintptr_t)esp);
    else
        fprintf(stderr, "port: STOP: signal %d at eip=0x%08x addr=%p (esp ret 0x%08x)\n", sig, eip, si->si_addr, esp < 0xfffff000u ? *(uint32_t *)(uintptr_t)esp : 0);
    fprintf(stderr, "port: regs eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x\n",
            uc->uc_mcontext.gregs[REG_EAX], uc->uc_mcontext.gregs[REG_EBX], uc->uc_mcontext.gregs[REG_ECX], uc->uc_mcontext.gregs[REG_EDX],
            uc->uc_mcontext.gregs[REG_ESI], uc->uc_mcontext.gregs[REG_EDI], uc->uc_mcontext.gregs[REG_EBP], esp);
    _exit(3);
}

/* ---- imports ---- */
extern void port_import_missing(void);
static const char *g_miss_name[1024]; static int g_miss_n;
void port_import_missing_c(int idx) { fprintf(stderr, "port: STOP: unresolved import called: %s\n", g_miss_name[idx]); _exit(4); }
__asm__(".text\n.globl port_import_missing\nport_import_missing:\n\tcall port_import_missing_c\n");   /* idx pushed by the stub */

void port_bind_imports(void)
{
    uint8_t *img = (uint8_t *)(uintptr_t)PORT_IMG_BASE;
    uint32_t pe = U32(g_file + 0x3c);
    uint32_t imp_rva = U32(g_file + pe + 4 + 20 + 96 + 8);   /* data directory 1 */
    uint8_t *code = mmap(0, 0x10000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    int ncode = 0, bound = 0;
    for (uint8_t *d = img + imp_rva; U32(d + 12); d += 20) {
        const char *dll = (const char *)(img + U32(d + 12));
        uint32_t *oft = (uint32_t *)(img + (U32(d) ? U32(d) : U32(d + 16))), *iat = (uint32_t *)(img + U32(d + 16));
        for (; *oft; oft++, iat++) {
            char ord[16]; const char *nm;
            if (*oft & 0x80000000u) { snprintf(ord, sizeof ord, "#%u", *oft & 0xffff); nm = ord; }
            else nm = (const char *)(img + *oft + 2);
            void *fn = 0; uint32_t slot = (uint32_t)(uintptr_t)iat;
            for (int i = 0; i < port_imports_n; i++) {
                const PortImport *t = &port_imports[i];
                if (!t->fn) continue;
                if ((t->iat_va && t->iat_va == slot) || (!t->iat_va && t->name && !strcmp(t->name, nm) && (!t->dll || !strcasecmp(t->dll, dll)))) { fn = t->fn; break; }
            }
            if (fn) bound++;
            else {
                if (g_miss_n >= 1024) continue;
                g_miss_name[g_miss_n] = strdup(nm);
                uint8_t *s = code + ncode * 16; ncode++;
                s[0] = 0x68; *(int32_t *)(s + 1) = g_miss_n++;                                  /* push idx */
                s[5] = 0xe9; *(int32_t *)(s + 6) = (int32_t)((uintptr_t)port_import_missing - (uintptr_t)(s + 10));
                fn = s;
                port_log("port: import unresolved: %s!%s (IAT 0x%x)", dll, nm, slot);
            }
            *iat = (uint32_t)(uintptr_t)fn;
        }
    }
    port_log("port: %d imports bound, %d unresolved", bound, g_miss_n);
}

int main(int argc, char **argv)
{
    const char *exe = getenv("VC2_EXE");
    char path[600];
    if (argc > 1 && argv[1][0] != '-') g_gamedir = argv[1];
    else if (getenv("VC2_GAMEDIR")) g_gamedir = getenv("VC2_GAMEDIR");
    if (!exe) { snprintf(path, sizeof path, "%s/PROJECT/PPJ2DD.EXE", g_gamedir); exe = path; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = trap; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGTRAP, &sa, 0); sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);
    if (port_image_load(exe)) return 2;
    port_install_stubs();
    port_bind_imports();
    snprintf(path, sizeof path, "%s/PROJECT", g_gamedir);
    if (chdir(path)) { port_log("port: cannot chdir to %s", path); return 2; }
    if (plat_init()) { port_log("port: plat_init failed"); return 2; }
    int rc = port_winmain(argc, argv);
    plat_shutdown();
    return rc;
}
