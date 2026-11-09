/* Weak fallbacks for port-plat's interface so vc2port links before plat_*.c / imports_*.c exist (their strong symbols win). */
#include "port.h"
#include <time.h>
__attribute__((weak)) const PortImport port_imports[1] = {{0, 0, 0, 0}};
__attribute__((weak)) const int port_imports_n = 0;
__attribute__((weak)) int plat_init(void) { return 0; }
__attribute__((weak)) int plat_pump(void) { return 0; }
__attribute__((weak)) void plat_present(void) {}
__attribute__((weak)) uint32_t plat_ticks_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000u); }
__attribute__((weak)) void plat_shutdown(void) {}
