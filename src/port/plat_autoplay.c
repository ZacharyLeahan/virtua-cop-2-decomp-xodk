/* Headless proof-of-play helpers (port-plat): scripted SDL input and PNG screenshots. Only active when asked for by environment:
 *   VC2_AUTOPLAY=<script>   lines "<frame> <cmd> [args]" (# comments). Frames count HGL Flips (plat_frame_count()).
 *       move dx dy        SDL_MOUSEMOTION with relative motion (the gun cursor is relative: DIMOUSESTATE lX/lY)
 *       down|up [l|r|m]   mouse button (default l = the trigger)
 *       key <SDL name> down|up|tap   keyboard ("Return", "Space", "Escape", "Up", "1" ...; LAlt, LCtrl as aliases)
 *       shot <name>       PNG screenshot name.png in VC2_SHOT_DIR
 *       blur|focus        window focus lost / gained (the game then shows its PAUSE bitmap)
 *       quit              request close (WM_CLOSE path: Config_SaveIni and a clean shutdown)
 *   VC2_SHOT_DIR=<dir>, VC2_SHOT_EVERY=<n flips>   periodic screenshots (shot_<frame>.png)
 * Events go through SDL_PushEvent, i.e. the same plat_pump path as real input. Screenshots stay in the work dir, never in the repo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "plat.h"

typedef struct { uint32_t frame; char cmd[16]; char a[32]; char b[32]; } Step;
static Step *g_steps;
static int g_nsteps, g_next, g_loaded;
static int g_mx = 320, g_my = 240;
static char g_shot_pending[512];

static void load_script(void)
{
    const char *path = getenv("VC2_AUTOPLAY");
    FILE *f;
    char line[256];
    g_loaded = 1;
    if (!path || !*path || !(f = fopen(path, "r"))) { if (path && *path) plat_log("autoplay: cannot open %s", path); return; }
    while (fgets(line, sizeof line, f)) {
        Step s;
        memset(&s, 0, sizeof s);
        if (line[0] == '#' || sscanf(line, "%u %15s %31s %31s", &s.frame, s.cmd, s.a, s.b) < 2) continue;
        g_steps = realloc(g_steps, sizeof(Step) * (size_t)(g_nsteps + 1));
        g_steps[g_nsteps++] = s;
    }
    fclose(f);
    plat_log("autoplay: %d steps from %s", g_nsteps, path);
}

static void push_button(int down, const char *which)
{
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.button = which[0] == 'r' ? SDL_BUTTON_RIGHT : which[0] == 'm' ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
    e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.button.x = g_mx; e.button.y = g_my;
    SDL_PushEvent(&e);
}
static void push_key(const char *name, int down)
{
    SDL_Event e;
    static Uint16 mod;
    SDL_Scancode sc = !strcmp(name, "LAlt") ? SDL_SCANCODE_LALT : !strcmp(name, "LCtrl") ? SDL_SCANCODE_LCTRL : SDL_GetScancodeFromName(name);
    if (sc == SDL_SCANCODE_UNKNOWN) { plat_log("autoplay: unknown key %s", name); return; }
    memset(&e, 0, sizeof e);
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.scancode = sc; e.key.keysym.sym = SDL_GetKeyFromScancode(sc);
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    if (sc == SDL_SCANCODE_LALT) { if (down) mod |= KMOD_LALT; else mod &= (Uint16)~KMOD_LALT; }
    e.key.keysym.mod = mod;                 /* Alt+Enter is recognised by plat_pump through the modifier bits */
    SDL_PushEvent(&e);
}

void plat_autoplay_step(void)
{
    uint32_t fr = plat_frame_count();
    {   /* while the game is suspended (focus lost) no frames are flipped: let the script clock run on the pump count so "focus" can still fire */
        static uint32_t last_fr, stall;
        if (fr != last_fr) { last_fr = fr; stall = 0; } else stall++;
        fr += stall / 30;
    }
    if (!g_loaded) load_script();
    while (g_next < g_nsteps && g_steps[g_next].frame <= fr) {
        Step *s = &g_steps[g_next++];
        if (!strcmp(s->cmd, "move")) {
            SDL_Event e;
            memset(&e, 0, sizeof e);
            e.type = SDL_MOUSEMOTION;
            e.motion.xrel = atoi(s->a); e.motion.yrel = atoi(s->b);
            g_mx += e.motion.xrel; g_my += e.motion.yrel;
            if (g_mx < 0) g_mx = 0; if (g_mx > 639) g_mx = 639; if (g_my < 0) g_my = 0; if (g_my > 479) g_my = 479;
            e.motion.x = g_mx; e.motion.y = g_my;
            SDL_PushEvent(&e);
        } else if (!strcmp(s->cmd, "down")) push_button(1, s->a);
        else if (!strcmp(s->cmd, "up")) push_button(0, s->a);
        else if (!strcmp(s->cmd, "key")) {
            if (!strcmp(s->b, "tap")) { push_key(s->a, 1); push_key(s->a, 0); }       /* same pump: the game sees it only if it polls between; use down/up with a gap for holds */
            else push_key(s->a, strcmp(s->b, "up") != 0);
        } else if (!strcmp(s->cmd, "shot")) {
            const char *d = getenv("VC2_SHOT_DIR");
            snprintf(g_shot_pending, sizeof g_shot_pending, "%s/%s.png", d && *d ? d : ".", s->a);
        } else if (!strcmp(s->cmd, "blur") || !strcmp(s->cmd, "focus")) {     /* window focus lost / regained (pause splash) */
            SDL_Event e;
            memset(&e, 0, sizeof e);
            e.type = SDL_WINDOWEVENT;
            e.window.event = s->cmd[0] == 'b' ? SDL_WINDOWEVENT_FOCUS_LOST : SDL_WINDOWEVENT_FOCUS_GAINED;
            SDL_PushEvent(&e);
        } else if (!strcmp(s->cmd, "quit")) plat_request_close();
    }
}

/* consumed by the HGL Flip after drawing; also handles VC2_SHOT_EVERY */
const char *plat_autoplay_shot_request(uint32_t frame)
{
    static char every[512];
    const char *n = getenv("VC2_SHOT_EVERY"), *d = getenv("VC2_SHOT_DIR");
    if (g_shot_pending[0]) { snprintf(every, sizeof every, "%s", g_shot_pending); g_shot_pending[0] = 0; return every; }
    if (n && atoi(n) > 0 && frame % (uint32_t)atoi(n) == 0) { snprintf(every, sizeof every, "%s/shot_%05u.png", d && *d ? d : ".", frame); return every; }
    return NULL;
}

/* ---- minimal PNG writer (stored deflate blocks; no zlib dependency). rgba is bottom-up (OpenGL order) ---- */
static uint32_t crc_tab[256];
static uint32_t crc32_update(uint32_t c, const uint8_t *p, size_t n)
{
    if (!crc_tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1; crc_tab[i] = v; }
    c = ~c;
    while (n--) c = crc_tab[(c ^ *p++) & 255] ^ (c >> 8);
    return ~c;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n)
{
    uint8_t h[8]; uint32_t crc;
    be32(h, n); memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n) fwrite(data, 1, n, f);
    crc = crc32_update(0, (const uint8_t *)type, 4);
    if (n) crc = crc32_update(crc, data, n);
    be32(h, crc); fwrite(h, 1, 4, f);
}
int plat_write_png(const char *path, const uint8_t *rgba, int w, int h)
{
    size_t rowb = (size_t)w * 3 + 1, rawn = rowb * (size_t)h, i;
    uint8_t *raw = malloc(rawn), *z, ihdr[13];
    uint32_t a = 1, b = 0;
    size_t zn = 2, off = 0;
    FILE *f;
    if (!raw) return 1;
    for (int y = 0; y < h; y++) {
        uint8_t *r = raw + rowb * (size_t)y;
        const uint8_t *s = rgba + (size_t)(h - 1 - y) * (size_t)w * 4;
        *r++ = 0;
        for (int x = 0; x < w; x++, s += 4) { *r++ = s[0]; *r++ = s[1]; *r++ = s[2]; }
    }
    z = malloc(rawn + rawn / 65535 * 5 + 64);
    if (!z) { free(raw); return 1; }
    z[0] = 0x78; z[1] = 0x01;
    while (off < rawn) {
        size_t n = rawn - off > 65535 ? 65535 : rawn - off;
        z[zn++] = off + n >= rawn; z[zn++] = (uint8_t)n; z[zn++] = (uint8_t)(n >> 8); z[zn++] = (uint8_t)~n; z[zn++] = (uint8_t)(~n >> 8);
        memcpy(z + zn, raw + off, n); zn += n; off += n;
    }
    for (i = 0; i < rawn; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    be32(z + zn, (b << 16) | a); zn += 4;
    f = fopen(path, "wb");
    if (!f) { free(raw); free(z); return 1; }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(ihdr, (uint32_t)w); be32(ihdr + 4, (uint32_t)h); ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13); chunk(f, "IDAT", z, (uint32_t)zn); chunk(f, "IEND", NULL, 0);
    fclose(f); free(raw); free(z);
    return 0;
}
