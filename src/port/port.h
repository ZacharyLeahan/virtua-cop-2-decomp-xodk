/* Native port (VC2_PORT) core interface. Owner: port-core. See docs/port.md.
 *
 * Contract with port-plat (src/port/plat_*.c, imports_*.c):
 *   port-plat EXPORTS   port_imports[] / port_imports_n   (Win32/DDraw/DSound/DInput/winmm replacements, filled into the exe's IAT)
 *                       plat_init, plat_pump, plat_present, plat_ticks_ms, plat_shutdown
 *   port-core EXPORTS   the memory image (VAs 0x400000..), entry stubs, IAT binding (core.c), main(), WinMain loop (core_main.c).
 *   Win32 API bodies (kernel32/user32/winmm/ddraw/...) are port-plat's: src/port/imports_*.c.
 * port-core carries weak fallbacks (core_plat_stub.c) so the target links before port-plat's files land. */
#ifndef VC2_PORT_H
#define VC2_PORT_H
#include <stdint.h>

typedef struct { uint32_t iat_va; const char *dll, *name; void *fn; } PortImport;
extern const PortImport port_imports[];
extern const int port_imports_n;

int      plat_init(void);        /* 0 = ok */
int      plat_pump(void);        /* process window events into the game's input state; returns non-zero when the user asked to quit */
void     plat_present(void);     /* swap buffers (called after the game's Flip) */
uint32_t plat_ticks_ms(void);    /* monotonic milliseconds (timeGetTime) */
void     plat_shutdown(void);

/* memory image (core.c) */
#define PORT_IMG_BASE 0x400000u
int   port_image_load(const char *exe_path);   /* 0 = ok */
void  port_install_stubs(void);
void  port_bind_imports(void);
void *port_resolve(uint32_t va);
void  port_log(const char *fmt, ...);
int   port_winmain(int argc, char **argv);     /* core_main.c: WinMain + MainWndProc WM_CREATE/WM_COMMAND(0x9c50) equivalent */
const char *port_game_dir(void);               /* game install root (contains PROJECT/, BIN/) */
#endif
