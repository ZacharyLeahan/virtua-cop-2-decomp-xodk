/* Lane ACT: stage objects ("actors") and their behaviour callbacks.  See docs/decomp-act.md section 1.
 *
 * g_stageObjs (0x4dd160) is a static array of 25 StageObj records of 0x858 bytes.  StageObj_SpawnBatch (0x41a910) fills
 * slots from a spawn script (24-byte records, see StageObjRec) and StageObj_Spawn (0x41a9d0) copies a record into a slot.
 * Every tick StageObj_RunAll (0x41ad60, or StageObj_RunAllSimple 0x4243c0) calls obj->fn(obj) for every slot with
 * flags & 0x80.  The tbl_ActorCallbacks_* tables are per-stage arrays of *initial* fn values, selected by
 * tbl_StageObjInit[g_stageCtx->stage] (0x473fc8) and indexed by rec->behaviour; an init callback sets up the object
 * (body, spring, draw flags) and stores its per-tick state function in obj->fn (often calling it once right away). */
#ifndef VC2_ACT_H
#define VC2_ACT_H
#include <stddef.h>
#include "game.h"
#include "../harness/vc2re.h"

/* Coverage probe (only with -DACT_COVERAGE): logs the first call ("COV <fn> tick <n>"); compiled out normally because the
 * cold call changes the frame (stale-stack reads below, docs/decomp-sys.md section 6). */
#ifdef ACT_COVERAGE
void sys_cov_hit(const char *fn);
#define ACT_COV() do { static int _seen; if (!_seen) { _seen = 1; sys_cov_hit(__func__); } } while (0)
#else
#define ACT_COV() do { } while (0)
#endif

typedef struct StageObj StageObj;
typedef void (__cdecl *StageObjFn)(StageObj *);

/* 0x40-byte spring / follower block, set up by Spring_Init (0x410820): state zeroed, k and damping stored.
 * Stage-wide ones live at 0x4dcde0 + 0x48*i and 0x4dd070 + 0x48*i (indexed by obj->variant, i.e. per player). */
typedef struct Spring {
    float state[9];        /* 0x00: zeroed (position / velocity / ...) */
    uint32_t pad24[3];
    float k[3];            /* 0x30 */
    float damp;            /* 0x3c */
} Spring;

struct StageObj {
    uint32_t flags;        /* 0x000: 0x80 active (run), 0x40 hidden (StageObj_Draw skips the model) */
    uint8_t slot;          /* 0x004: index in g_stageObjs */
    uint8_t type;          /* 0x005: rec[0]; selects the per-type info (+0x14) and, in 0x430c30, the model */
    int8_t nParts;         /* 0x006: sub-part count drawn by StageObj_Draw (0x41bab0) */
    int8_t variant;        /* 0x007: rec[2]; player / side index in most callbacks (0, 1, sometimes 2) */
    uint8_t b08, b09, b0a; /* 0x008: 0, 0, rec[1] (priority / group) */
    uint8_t pad0b[4];
    uint8_t b0f;           /* 0x00f */
    uint8_t pad10;
    uint8_t b11, b12, b13; /* 0x011: 0xff on spawn */
    void *typeInfo;        /* 0x014: tbl 0x473f68[stage][type] */
    uint32_t mode;         /* 0x018: bit 0 = draw the model (+0x3c); other bits per behaviour */
    uint32_t savedMode;    /* 0x01c */
    uint32_t pad20;
    uint32_t recArg;       /* 0x024: rec + 0x10 */
    uint32_t pad28[3];
    StageObj *link;        /* 0x034: another object (g_stageObjs[k]) */
    StageObjFn fn;         /* 0x038: per-tick state function */
    void *model;           /* 0x03c: drawn with R3d_DrawObject when mode & 1 */
    uint8_t pad40[0x8c - 0x40];
    float pos[3];          /* 0x08c: rec + 4..0xc */
    float pos2[3];         /* 0x098: pos2[0] / pos2[2] = pos x / z in stage 7 (0x421f70..) */
    uint8_t pad0a4[0x278 - 0xa4];
    int16_t rot[3];        /* 0x278: angles (StageObj_Draw: rotate +0x27c, +0x27a, +0x278); +0x27a = rec + 0x14 */
    uint8_t pad27e[0x36e - 0x27e];
    int16_t recArg2;       /* 0x36e: rec + 0x16 */
    float mtx[12];         /* 0x370: world matrix saved by StageObj_Draw (0x4417c0) */
    uint8_t pad3a0[0x730 - 0x3a0];
    union {                /* 0x730: behaviour work area: a RigidBody (Body_Init), a Spring, or raw bytes */
        uint8_t raw[0x128];
        Spring spring;
    } u;
};
_Static_assert(sizeof(StageObj) == 0x858, "StageObj size");
_Static_assert(offsetof(StageObj, fn) == 0x38, "fn");
_Static_assert(offsetof(StageObj, rot) == 0x278, "rot");
_Static_assert(offsetof(StageObj, u) == 0x730, "u");

/* 24-byte spawn record (StageObj_Spawn); a script is a list of these ended by rec[0] == -1 (-3 = clear the slot, -2 = skip) */
typedef struct StageObjRec {
    int8_t type;           /* 0x00 */
    uint8_t group;         /* 0x01 -> b0a */
    int8_t variant;        /* 0x02 */
    uint8_t behaviour;     /* 0x03: index into the stage's tbl_ActorCallbacks_* (initial fn) */
    float pos[3];          /* 0x04 */
    uint32_t arg;          /* 0x10 -> recArg */
    int16_t rotY;          /* 0x14 -> rot[1] */
    int16_t arg2;          /* 0x16 -> recArg2 */
} StageObjRec;

#define STAGE_OBJS ((StageObj *)(uintptr_t)VA_g_stageObjs)
#define STAGE_NUM (*(int16_t *)(g_stageCtx + 0x18))   /* g_stageCtx->stage: indexes the per-stage tables */

/* Call an original cdecl state function with the object pointer pushed directly (no outgoing-argument area). */
#ifdef VC2_WASM
#define ACT_CALL1(addr, obj) CALL(void, __cdecl, addr, (void *))((void *)(obj))
#else
#define ACT_CALL1(addr, obj) \
    __asm__ volatile("pushl %1\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $4, %%esp" :: "i"(addr), "r"(obj) : "eax", "ecx", "edx", "memory", "cc")
#endif

#endif
