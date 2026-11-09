/* VC2_PORT: the few harness symbols src/game references (logging, bulk allocator, tick counter). The record/replay harness itself
 * (src/harness/*) is not part of the port. Owner: port-core. */
#include "port.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

uint32_t g_reTick;   /* the port's main loop may bump it; game code only uses it in coverage logging */

void re_log(const char *fmt, ...)
{
    if (!getenv("VC2_PORT_LOG")) return;
    va_list ap; va_start(ap, fmt); fprintf(stderr, "[game t=%u] ", g_reTick); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr);
}
extern void *re_bulk_alloc_rp(uint32_t n);   /* core_replay.c: fixed-address bulk arena (replay mode only, NULL otherwise) */
extern void re_bulk_free_rp(void *p);
extern int port_replay_active(void);
void *re_bulk_alloc(uint32_t n) { if (port_replay_active()) return re_bulk_alloc_rp(n); return calloc(1, n ? n : 1); }   /* zero-filled like the arena */
void re_bulk_free(void *p) { if (port_replay_active()) re_bulk_free_rp(p); else free(p); }
