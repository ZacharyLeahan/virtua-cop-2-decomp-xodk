/* VC2_WASM glue (M6 groundwork, owner port-wasm). The native port's Linux-only mechanisms (core_replay.c: ASLR re-exec, fixed arenas, Wine-matching
 * hashes) are not built for wasm; this file supplies their no-op entry points plus the naked-asm placeholder. See docs/port.md "WASM". */
#ifdef VC2_WASM
#include "port.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <emscripten.h>
#include "port_calls.h"
uint32_t plat_frame_count(void);   /* plat.h (not included: its plat_imp.h clashes with port.h) */

/* plat_sdl.c asks for a desktop GL 3.3 core context; Emscripten's SDL2 only knows ES (-> WebGL2 = GLES 3.0). Translate those attributes
 * (link-time --wrap=SDL_GL_SetAttribute, cmake/port_wasm.cmake) so plat_sdl.c needs no change. */
int __real_SDL_GL_SetAttribute(SDL_GLattr attr, int value);
int __wrap_SDL_GL_SetAttribute(SDL_GLattr attr, int value)
{
    if (attr == SDL_GL_CONTEXT_PROFILE_MASK) value = SDL_GL_CONTEXT_PROFILE_ES;
    if (attr == SDL_GL_CONTEXT_MINOR_VERSION) value = 0;
    return __real_SDL_GL_SetAttribute(attr, value);
}

/* wasm-replay: replay mode (g_port_spr_ra, poll hooks, arenas, port_replay_*, port_nc_residue) now lives in core_replay.c, built for wasm too. */

/* A naked-asm function (docs/asm-debt.md) that has no portable C body yet: log the first call by name and return 0. */
void port_naked_todo(const char *name)
{
    static const char *seen[256]; static int n;
    for (int i = 0; i < n; i++) if (seen[i] == name || !strcmp(seen[i], name)) return;
    if (n < 256) seen[n++] = name;
    port_log("port: naked-asm function without a portable body called: %s (returns 0)", name);
}

/* m7-interp: the page's "smooth motion" toggle */
void plat_interp_enable(int on);
EMSCRIPTEN_KEEPALIVE void vc2_set_interp(int on) { plat_interp_enable(on); }
/* the page's "system crosshair" toggle: 1 = the player-1 sight sprite is not drawn, the page shows the OS cursor as a crosshair (no display latency) */
void interp_hide_sight(int on);
EMSCRIPTEN_KEEPALIVE void vc2_set_hwcursor(int on) { interp_hide_sight(on); }
/* the page's HUD mode: 0 = Classic (the game's own HUD), 1 = Modern (classic HUD sprites and lock-on rings hidden, the page draws its own HUD) */
void interp_set_hud(int modern);
EMSCRIPTEN_KEEPALIVE void vc2_set_hud(int modern) { interp_set_hud(modern); }

/* web-opt: the game writes vcop2.ini (settings, ranking tables, book keeping, all of it) only from its window-close path (Config_SaveIni, 0x406eb0);
 * a browser tab is never "closed" that way, so the page calls this periodically and on visibilitychange/pagehide, then copies the file to IndexedDB
 * (wasm_shell.html). Not before the game has finished loading (the config globals would still be defaults and overwrite the player's file). */
EMSCRIPTEN_KEEPALIVE int vc2_save_config(void)
{
    if (plat_frame_count() < 90) return 0;
    ((int (*)(void))port_fn(0x406eb0))();
    return 1;
}
#endif
