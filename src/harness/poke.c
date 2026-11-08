/* Deterministic memory pokes, applied at a fixed point of the tick (replay only).
 *
 * Purpose: reach code the shipped game never enters by itself (e.g. the mode 8/9 front-end menu pages, non-mouse
 * pointer-device HUD styles) without touching input.vc2i. The same pokes file applies identically to the baseline
 * (HOOKS=none) and the hooked replay, so state + draw hashes stay comparable. A poke-driven path is synthetic: code the
 * shipped game may never run.
 *
 * ADDR may be *PTR+OFF: the dword at PTR plus OFF (a field of a pointed-to struct); 0 deref is not guarded.
 * SIZE 0 = peek: only log the dword at ADDR (VALUE ignored but required).
 * VALUE may also be @SRC or @SRC+ADD: the dword at address SRC (plus ADD) read at apply time.
 * Pokes file, one per line, '#' starts a comment:   TICK ADDR SIZE VALUE      (numbers: 0x.. hex or decimal; SIZE 1/2/4)
 * Which file: vc2re.ini POKES=name (relative to the exe dir, like HOOKS=@name), else "pokes.txt" in the directory of
 * the INPUT file (a recording's own side file; nothing to deploy). POKES=none disables. No file = inert (no handle is
 * opened, so existing recordings are bit-identical).
 * Applied from DInput_PollKeyboard (input.c), once per tick before the game reads input; TICK is g_reTick at that
 * point, i.e. the same tick number as the input record of that tick. Replay mode only.
 */
#include "vc2re.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define MAXPOKE 4096
static struct { uint32_t tick, addr, size, value, from, deref; } g_poke[MAXPOKE];   /* from != 0: value = *(u32 *)from + value */
static int g_npoke;

static void parse(char *buf)
{
    for (char *line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char *c = strchr(line, '#');
        if (c) *c = 0;
        char *e;
        uint32_t t = strtoul(line, &e, 0);
        if (e == line) continue;
        char *p = e;
        uint32_t a, deref = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '*') {                      /* ADDR = *PTR+OFF: the address is the dword at PTR plus OFF (e.g. a heap struct field) */
            deref = strtoul(p + 1, &e, 0); if (e == p + 1) continue;
            p = e; a = 0;
            if (*p == '+') { a = strtoul(p + 1, &e, 0); if (e == p + 1) continue; p = e; }
        } else { a = strtoul(p, &e, 0); if (e == p) continue; p = e; }
        uint32_t s = strtoul(p, &e, 0); if (e == p) continue;
        p = e;
        uint32_t v, from = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '@') {                      /* VALUE = @SRC[+ADD]: copy the dword at SRC (+ADD) when applied */
            from = strtoul(p + 1, &e, 0); if (e == p + 1) continue;
            p = e; v = 0;
            if (*p == '+') { v = strtoul(p + 1, &e, 0); if (e == p + 1) continue; }
        } else { v = strtoul(p, &e, 0); if (e == p) continue; }
        if ((s != 0 && s != 1 && s != 2 && s != 4) || g_npoke >= MAXPOKE) { re_log("poke: bad line ignored: %s", line); continue; }
        g_poke[g_npoke].tick = t; g_poke[g_npoke].addr = a; g_poke[g_npoke].size = s; g_poke[g_npoke].value = v; g_poke[g_npoke].from = from; g_poke[g_npoke].deref = deref;
        g_npoke++;
    }
}

void re_poke_init(void)
{
    if (g_re.mode != MODE_REPLAY) return;
    char path[MAX_PATH];
    if (!_stricmp(g_re.pokes, "none")) return;
    if (g_re.pokes[0]) {
        if (strchr(g_re.pokes, ':')) snprintf(path, sizeof path, "%s", g_re.pokes);
        else {
            GetModuleFileNameA(NULL, path, sizeof path);
            char *sl = strrchr(path, '\\');
            snprintf(sl ? sl + 1 : path, path + sizeof path - (sl ? sl + 1 : path), "%s", g_re.pokes);
        }
    } else {
        snprintf(path, sizeof path, "%s", g_re.input);
        char *sl = strrchr(path, '\\');
        if (!sl) return;
        snprintf(sl + 1, path + sizeof path - (sl + 1), "pokes.txt");
    }
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    static char buf[262144];
    DWORD got = 0;
    if (!ReadFile(h, buf, sizeof buf - 1, &got, NULL)) got = 0;
    CloseHandle(h);
    buf[got] = 0;
    parse(buf);
    re_log("pokes: %d from %s", g_npoke, path);
}

void re_poke_apply(void)
{
    for (int i = 0; i < g_npoke; i++) {
        if (g_poke[i].tick != g_reTick) continue;
        void *p = (void *)(uintptr_t)(g_poke[i].addr + (g_poke[i].deref ? *(uint32_t *)(uintptr_t)g_poke[i].deref : 0));
        uint32_t v = g_poke[i].value;
        if (!g_poke[i].size) { re_log("peek tick %u: [%#x] = %#x", g_reTick, g_poke[i].addr, *(uint32_t *)p); continue; }
        if (g_poke[i].from) v += *(uint32_t *)(uintptr_t)g_poke[i].from;
        switch (g_poke[i].size) {
        case 1: *(uint8_t *)p = (uint8_t)v; break;
        case 2: *(uint16_t *)p = (uint16_t)v; break;
        default: *(uint32_t *)p = v; break;
        }
        re_log("poke tick %u: [%#x] <- %#x (%u)", g_reTick, g_poke[i].addr, v, g_poke[i].size);
    }
}
