/* Opt-in function-level coverage of the ORIGINAL game (COVERAGE=<listfile>, run with HOOKS=none).
 * The list file (beside the exe, one hex address per line) names function entries. Each entry gets an int3.
 * A vectored handler records (address, tick, game mode), restores the original byte and resumes at the
 * entry, so every breakpoint fires once. Nothing writes game data, so the state hash is unchanged. All
 * storage is static (no heap allocation, which would shift Wine's heap layout). Output: <out>\coverage.txt
 * with lines "0xADDR tick mode", written at exit and every 600 ticks. */
#include "vc2re.h"
#include "../generated/symbols.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXF 8192
static uint32_t cv_addr[MAXF];
static uint8_t s_orig[MAXF];
static int32_t s_hit_tick[MAXF];     /* -1 = not hit */
static int32_t s_hit_mode[MAXF];
static int s_n;
static char s_buf[MAXF * 11 + 64];
static volatile LONG s_hits;

static int find(uint32_t a)
{
    int lo = 0, hi = s_n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (cv_addr[m] == a) return m;
        if (cv_addr[m] < a) lo = m + 1; else hi = m - 1;
    }
    return -1;
}

static int cmp(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* The body must run on a private stack: the exception dispatcher and this C code would otherwise
 * push onto the game's own stack and overwrite uninitialised stack slots that some functions read
 * (e.g. 0x41c070 reads the stale dwords at entry esp-8 / esp-0xc). That would change the game's
 * behaviour and the state hash. veh() switches to s_priv_stack first, so the game stack is untouched. */
LONG CALLBACK veh_body(EXCEPTION_POINTERS *ep)
{
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    /* Windows leaves Eip after the int3, Wine at it: ExceptionAddress is the int3 in both */
    uint32_t a = (uint32_t)(uintptr_t)ep->ExceptionRecord->ExceptionAddress;
    int i = find(a);
    if (i < 0) i = find(a -= 1);
    if (i < 0) return EXCEPTION_CONTINUE_SEARCH;
    *(volatile uint8_t *)a = s_orig[i];
    FlushInstructionCache(GetCurrentProcess(), (void *)a, 1);
    s_hit_tick[i] = (int32_t)g_reTick;
    s_hit_mode[i] = g_gameMode;
    InterlockedIncrement(&s_hits);
    ep->ContextRecord->Eip = a;
    return EXCEPTION_CONTINUE_EXECUTION;
}

uint8_t s_priv_stack[0x10000];
uint32_t s_veh_esp;

__attribute__((naked)) static LONG CALLBACK veh(EXCEPTION_POINTERS *ep)
{
    __asm__ volatile(
        "movl 4(%esp), %eax\n\t"          /* ep */
        "movl %esp, _s_veh_esp\n\t"
        "movl $_s_priv_stack+0x10000, %esp\n\t"
        "pushl %eax\n\t"
        "call _veh_body\n\t"
        "addl $4, %esp\n\t"
        "movl _s_veh_esp, %esp\n\t"
        "ret\n\t");
}

void re_cov_init(const char *listname)
{
    char exe[MAX_PATH], path[MAX_PATH], *p;
    DWORD got = 0;
    GetModuleFileNameA(NULL, exe, sizeof exe);
    p = strrchr(exe, '\\');
    if (p) p[1] = 0;
    snprintf(path, sizeof path, "%s%s", exe, listname);
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { re_log("coverage: cannot open %s", path); return; }
    if (!ReadFile(h, s_buf, sizeof s_buf - 1, &got, NULL)) got = 0;
    CloseHandle(h);
    s_buf[got] = 0;
    for (char *q = strtok(s_buf, "\r\n \t,"); q && s_n < MAXF; q = strtok(NULL, "\r\n \t,"))
        cv_addr[s_n++] = (uint32_t)strtoul(q, NULL, 0);
    qsort(cv_addr, s_n, sizeof cv_addr[0], cmp);
    int m = 0;   /* keep in-.text, unique entries (stays sorted for find()) */
    for (int i = 0; i < s_n; i++)
        if (cv_addr[i] >= 0x401000 && cv_addr[i] < 0x44f000 && (!m || cv_addr[m - 1] != cv_addr[i])) cv_addr[m++] = cv_addr[i];
    s_n = m;
    AddVectoredExceptionHandler(1, veh);
    int ok = 0;
    for (int i = 0; i < s_n; i++) {
        s_hit_tick[i] = -1;
        DWORD old;
        if (!VirtualProtect((void *)cv_addr[i], 1, PAGE_EXECUTE_READWRITE, &old)) { s_orig[i] = 0xCC; continue; }
        s_orig[i] = *(uint8_t *)cv_addr[i];
        *(volatile uint8_t *)cv_addr[i] = 0xCC;
        ok++;
    }
    re_log("coverage: %d breakpoints from %s", ok, listname);
}

void re_cov_flush(void)
{
    if (!s_n) return;
    char path[MAX_PATH], line[48];
    snprintf(path, sizeof path, "%s\\coverage.txt", g_re.out_dir);
    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    for (int i = 0; i < s_n; i++) {
        if (s_hit_tick[i] < 0) continue;
        int n = snprintf(line, sizeof line, "0x%08x %d %d\n", cv_addr[i], s_hit_tick[i], s_hit_mode[i]);
        DWORD w;
        WriteFile(h, line, n, &w, NULL);
    }
    CloseHandle(h);
}

void re_cov_tick(void)
{
    if (s_n && g_reTick % 600 == 0) re_cov_flush();
}
