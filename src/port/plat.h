/* Platform layer contract (SDL2) of the portable build. Owner: port-plat. See docs/port-platform.md.
 *
 * port-core's main loop calls plat_init() once, plat_pump() once per iteration, plat_ticks_ms() for the 33 ms
 * fixed-step clock, and plat_shutdown() on exit. Presenting is done by the game itself through the HGL Flip slot
 * (slot 9), which ends in plat_present(); port-core only needs plat_present() directly for non-HGL frames.
 */
#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>
#include "plat_win32.h"

/* Optional configuration, call before plat_init(). Environment fallbacks in brackets.
 * game_dir: the PROJECT directory of the user's install (cwd of the original exe)  [VC2_GAME_DIR]
 * The parent directory (VCOP2) is found automatically; BIN\, SE\ and vcop2.ini are resolved relative to them. */
void plat_set_game_dir(const char *project_dir);
const char *plat_game_dir(void);

int      plat_init(void);               /* SDL_Init(video, audio, timer). 0 = ok. Idempotent. */
int      plat_abs_mouse(int *gx, int *gy);   /* 1 + OS cursor in 640x480 game pixels when the crosshair follows the OS cursor */
int      plat_pump(void);               /* poll SDL events into plat_input + the message queue; returns 1 once quit was requested */
void     plat_present(void);            /* rgl_present + SDL_GL_SwapWindow of the game window (no-op before the GL context exists) */
uint32_t plat_ticks_ms(void);           /* milliseconds since plat_init (timeGetTime) */
void     plat_sleep_ms(uint32_t ms);
void     plat_shutdown(void);

void plat_log(const char *fmt, ...);    /* stderr, only when VC2_PLAT_LOG is set */

/* ---- window / GL (used by imports_user.c and the HGL slot table) ---- */
int   plat_window_create(int client_w, int client_h, const char *title);  /* SDL window with GL attributes; 0 = ok */
void *plat_window_handle(void);         /* the fake HWND the game sees (non-NULL after creation) */
void *plat_sdl_window(void);            /* SDL_Window* */
void  plat_window_destroy(void);
void  plat_set_title(const char *t);
void  plat_show(int visible);
int   plat_gl_create(void);             /* GL 3.3 core context on the window + rgl_load; 0 = ok */
void  plat_gl_destroy(void);
int   plat_client_size(int *w, int *h);

/* ---- audio ---- */
int      plat_audio_open(void);         /* SDL audio device (44.1 kHz s16 stereo) feeding the DirectSound mixer; 0 = ok */
void     plat_audio_close(void);
uint64_t plat_audio_frames_mixed(void); /* statistics, used by the isolation test */

/* ---- HGL plug-in (built-in "HGL_GL.DLL"): the two exports the exe looks up with GetProcAddress ---- */
int PSTD plat_hGetDLLName(char *buf);
int PSTD plat_hFunc(void **slots, const char *device);

/* ---- internals shared between the imports files ---- */
#include "plat_imp.h"

int  plat_resolve_path(const char *win_path, char *out, size_t n);   /* Win32 path -> host path (case-insensitive walk) */
void plat_set_last_error(uint32_t e);
void *plat_import_by_name(const char *dll, const char *name);        /* port_imports lookup, for the PE loader */
void *plat_pe_load(const char *host_path);                           /* map + relocate a PE DLL; NULL on failure */
void *plat_pe_export(void *module, const char *name);
void  plat_pe_free(void *module);

/* ---- window messages (imports_user.c) ---- */
void plat_post_message(UINT msg, WPARAM w, LPARAM l);
void plat_request_close(void);          /* SDL_QUIT / window close: posts WM_CLOSE (or sets quit when no window proc is registered) */

/* ---- diagnostics (plat_sdl.c) ---- */
void plat_prof_report(uint32_t frames); /* prints and resets the HGL Flip phase timers (VC2_PORT_PROF) */
uint32_t plat_frame_count(void);        /* number of HGL Flips so far */

/* ---- m7-interp: display-rate presentation between ticks (plat_sdl.c, interp.c); all no-ops unless VC2_INTERP=1 and a GL window is up ---- */
int  plat_interp_active(void);          /* a blended picture can be shown for the current tick */
int  plat_interp_frame(void);           /* draw+present one frame at the alpha of "now" (wasm rAF); 0 = nothing drawn */
void plat_interp_wait(uint32_t until_ms);   /* native: present at the display rate until plat_ticks_ms() reaches until_ms (plain sleep when inactive) */
void plat_interp_report(void);          /* VC2_PORT_PROF: blend / draw / present time per blended frame */
void plat_interp_enable(int on);        /* page toggle (wasm) */

/* ---- DirectInput backend (imports_user.c) ---- */
void plat_mouse_capture(int on);

#endif
