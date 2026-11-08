/* vc2re harness: internal API shared by the harness modules and the replacement code in src/game. */
#ifndef VC2RE_H
#define VC2RE_H

#include <stdint.h>
#include <windows.h>

/* ---- configuration (env var VC2RE_<KEY>, else vc2re.ini [vc2re] KEY=, else default) ---- */
typedef enum { MODE_OFF = 0, MODE_RECORD = 1, MODE_REPLAY = 2 } Vc2Mode;

typedef struct {
    Vc2Mode mode;          /* MODE: off | record | replay */
    int fixed_step;        /* FIXEDSTEP: virtual clock, one tick + one render per loop iteration */
    int realtime;          /* REALTIME: pace the virtual clock to wall time (30.3 Hz) */
    int det_heap;          /* DETHEAP: route the EXE's GlobalAlloc/LocalAlloc into fixed-address arenas */
    int hash;              /* HASH: write the per-tick state hash log */
    uint32_t max_ticks;    /* MAXTICKS: exit after this many ticks (0 = unlimited / end of input) */
    int draw_hash;         /* DRAWHASH: per-tick hash of every HGL slot call (draw.bin) */
    uint32_t draw_dump;    /* DRAWDUMP: write the full call list of this tick as draw_N.bin */
    uint32_t dump_tick;    /* DUMPTICK: write a full state snapshot at the end of this tick (0 = never) */
    char coverage[64];     /* COVERAGE: list file (beside the exe) of function entries to int3-trace; empty = off (coverage.c) */
    char hooks[65536];     /* HOOKS: none | all | comma list of names, '-name' removes, '+name' adds */
    char out_dir[MAX_PATH];/* OUT: directory for hashes.bin / dump / log (Windows path) */
    char input[MAX_PATH];  /* INPUT: input file to write (record) or read (replay) */
    char pokes[MAX_PATH];  /* POKES: pokes file (poke.c), default pokes.txt beside the input file; none = off */
    char exclude[MAX_PATH];/* EXCLUDE: exclusion list (addr size reason), default <exe dir>\vc2re_exclude.txt */
} Vc2Config;

extern Vc2Config g_re;
extern uint32_t g_reTick;     /* number of completed ticks (state hashed after each) */

/* ---- logging to <out>\vc2re.log ---- */
void re_log(const char *fmt, ...);
void re_fatal(const char *fmt, ...);

/* ---- patching ---- */
int re_write_jmp(uint32_t from, const void *to, uint8_t saved[5]);
void *re_patch_iat(uint32_t iat_slot, void *replacement);

/* ---- hooks ---- */
void re_hooks_install(void);
void re_hooks_install_internal(void);  /* harness-owned hooks (input layer) */

/* ---- clock ---- */
void re_clock_init(void);
extern DWORD (WINAPI *re_real_timeGetTime)(void);

/* ---- input ---- */
void re_input_init(void);
int re_input_exhausted(void);
void re_input_close(void);

/* ---- memory pokes (poke.c) ---- */
void re_poke_init(void);
void re_poke_apply(void);   /* once per tick from the input poll, replay only */

/* ---- heap arenas ---- */
void re_arena_init(void);
void re_arena_regions(uint32_t *state_base, uint32_t *state_top);
void re_arena_stats(void);
void *re_bulk_alloc(uint32_t n);   /* bulk-arena allocation for replacement code (see arena.c) */
void re_bulk_free(void *p);

/* ---- state hash ---- */
void re_hash_init(void);
void re_hash_tick(void);      /* called once at the end of every logic tick */
void re_hash_close(void);

/* ---- HGL draw-call stream hash (drawhash.c) ---- */
void re_draw_init(void);
void re_draw_tick(void);      /* called at the end of every logic tick, after g_reTick++ */
void re_draw_close(void);

/* ---- opt-in function coverage of the original code (coverage.c) ---- */
void re_cov_init(const char *listname);
void re_cov_tick(void);
void re_cov_flush(void);

/* ---- tick end (called by the clock at the end-of-tick call site) ---- */
void re_on_tick_end(void);
void re_exit(int code);

#endif
