/* VC2_WASM glue (M6 groundwork, owner port-wasm). The native port's Linux-only mechanisms (core_replay.c: ASLR re-exec, fixed arenas, Wine-matching
 * hashes) are not built for wasm; this file supplies their no-op entry points plus the naked-asm placeholder. See docs/port.md "WASM". */
#ifdef VC2_WASM
#include "port.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <SDL2/SDL.h>

/* plat_sdl.c asks for a desktop GL 3.3 core context; Emscripten's SDL2 only knows ES (-> WebGL2 = GLES 3.0). Translate those attributes
 * (link-time --wrap=SDL_GL_SetAttribute, cmake/port_wasm.cmake) so plat_sdl.c needs no change. */
int __real_SDL_GL_SetAttribute(SDL_GLattr attr, int value);
int __wrap_SDL_GL_SetAttribute(SDL_GLattr attr, int value)
{
    if (attr == SDL_GL_CONTEXT_PROFILE_MASK) value = SDL_GL_CONTEXT_PROFILE_ES;
    if (attr == SDL_GL_CONTEXT_MINOR_VERSION) value = 0;
    return __real_SDL_GL_SetAttribute(attr, value);
}

uint32_t g_port_spr_ra;                  /* r3d_sprite.c shims: draw-hash builder id (replay only) */
void (*g_port_poll_kb_hook)(void);       /* misc_unv_b5.c: replay input hooks (unused here) */
void (*g_port_poll_ms_hook)(void);
void *re_bulk_alloc_rp(uint32_t n) { (void)n; return NULL; }
void re_bulk_free_rp(void *p) { (void)p; }
int  port_replay_active(void) { return 0; }
void port_nc_residue(uint32_t *sub12) { (void)sub12; }   /* port-fix added the hook in core_replay.c (replay residue substitution): no-op here, r3d_model.c fills Q1's corners itself */
void port_replay_init(void) {}
int  port_replay_loop(void) { return 0; }
void port_replay_wrap_hgl(void) {}

/* A naked-asm function (docs/asm-debt.md) that has no portable C body yet: log the first call by name and return 0. */
void port_naked_todo(const char *name)
{
    static const char *seen[256]; static int n;
    for (int i = 0; i < n; i++) if (seen[i] == name || !strcmp(seen[i], name)) return;
    if (n < 256) seen[n++] = name;
    port_log("port: naked-asm function without a portable body called: %s (returns 0)", name);
}
#endif
