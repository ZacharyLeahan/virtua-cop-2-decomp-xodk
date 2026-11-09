/* Lane SYS: asset loaders, task/event system, input decode.
 * Struct layouts recovered for these subsystems; the formats are described in docs/decomp-sys.md. */
#ifndef VC2_SYS_H
#define VC2_SYS_H
#include <string.h>
#include "game.h"
#include "../harness/vc2re.h"

/* Coverage probe (only with -DSYS_COVERAGE): logs the first call of a replacement ("COV <fn> tick <n>") to vc2re.log so a
 * verification run can prove the function really executed. Compiled out of the normal build because the cold call makes the
 * compiler reserve stack, and the original callees below read stale stack (docs/decomp-sys.md section 6). */
#ifdef SYS_COVERAGE
void sys_cov_hit(const char *fn);
#define SYS_COV() do { static int _seen; if (!_seen) { _seen = 1; sys_cov_hit(__func__); } } while (0)
#else
#define SYS_COV() do { } while (0)
#endif

/* ---------------------------------------------------------------------------------------------
 * Saturn-GFS style file request list (g_gfsReq, 0x4ea220), consumed by File_ReadRequests.
 * The PC port reads each file whole into a fixed buffer; only dest and count are ever changed.
 * ------------------------------------------------------------------------------------------- */
typedef struct GfsReqEntry {
    void *dest;            /* destination buffer; NULL entries are skipped */
    uint32_t unk4;         /* 0x800 (Saturn sector size), unused */
    uint32_t count;        /* sector count; only tested for != 0 (0x200) */
    uint32_t endFlag;      /* 2 = last entry */
} GfsReqEntry;
typedef struct GfsReq {
    uint32_t head;         /* 2 = empty list */
    GfsReqEntry e[1];
} GfsReq;
#define GFS_REQ ((GfsReq *)(uintptr_t)VA_g_gfsReq)

/* {name[16], dest} file tables: g_motFileTable, g_modelFileTable, g_camMovFileTable, g_sceneFileTable */
typedef struct AssetFileEntry {
    char name[16];         /* "MOTCMN.BIN", "P_COMMON.BIN", ... */
    void *dest;            /* fixed destination buffer in .bss */
} AssetFileEntry;
#define ASSET_TABLE(va) ((AssetFileEntry *)(uintptr_t)(va))

/* Loader ring queue (g_assetQueue, 10 entries) */
typedef struct AssetQueueEntry {
    void (__cdecl *fn)(int);
    int8_t arg;
    uint8_t pad[3];
} AssetQueueEntry;
#define ASSET_QUEUE ((AssetQueueEntry *)(uintptr_t)VA_g_assetQueue)

/* ---------------------------------------------------------------------------------------------
 * Task / event-RAM system.  Event RAM is 0x1000 bytes at g_eventRam; every block is described by a
 * 16-byte header (a task node) taken from a pool of 64 (g_nodePool).  g_taskList is the address-
 * ordered list of all headers (live and free).  Task_RunPhase10/20 walk the same list.
 * ------------------------------------------------------------------------------------------- */
typedef struct EvNode {
    uint8_t state;         /* 0 = free block; low nibble 1 = live task, 2 = dead (reaped by RunPhase20).
                              0x21 on allocation; bits 0x10 / 0x20 = run in phase 10 / 20 */
    uint8_t id;            /* 0xff = none */
    uint16_t size;         /* bytes of event RAM owned (multiple of 4) */
    uint8_t *data;         /* start of the block in g_eventRam */
    void (__cdecl *fn)(struct EvNode *);   /* per-tick callback (zero when allocated) */
    struct EvNode *next;   /* next header in address order */
} EvNode;
#define EV_NODE_COUNT 64
#define EV_RAM_SIZE 0x1000

/* ---------------------------------------------------------------------------------------------
 * Texture packs (Tex_LoadPack 0x40a630).  g_texPackTable (0x458fe8) has 0x18-byte entries; the
 * loaded buffers are recorded per HGL texture bank in 32-byte slots at 0x52f610.
 * ------------------------------------------------------------------------------------------- */
typedef struct TexPackEntry {
    const char *texName;       /* "T_COMMON.BIN": 8-bit pixel data for all textures of the pack */
    const char *palName;       /* "L_COMMON.BIN": 256-entry palette(s) */
    const void *table;         /* array of 16-byte texture descriptors {u16 w, u16 h, ...} */
    uint32_t first;            /* index of the first texture */
    const uint32_t *pCount;    /* -> number of textures */
    uint32_t bank;             /* HGL texture bank id (also selects the slot) */
} TexPackEntry;
typedef struct TexSlot {
    void *pix, *pal;           /* the two loaded files (bulk arena), 0 when empty */
    uint32_t z8, zc;           /* cleared on reload, otherwise unused */
    const void *table;         /* copies of the upload arguments (for re-upload after a plug-in reload) */
    uint32_t first, count, bank;
} TexSlot;
#define TEX_PACK_TABLE ((const TexPackEntry *)(uintptr_t)VA_g_texPackTable)
#define TEX_SLOTS ((TexSlot *)(uintptr_t)0x52f610)
typedef void (__stdcall *HglUploadTextureFn)(void *pix, void *pal, const void *table, uint32_t first, uint32_t count, uint32_t bank);

/* ---------------------------------------------------------------------------------------------
 * Input.  The PC devices are converted to a Saturn-style peripheral block per player (PadRaw,
 * g_padRaw at 0x52b490, stride 0x168, 24 bytes of which are used locally); Input_DecodePort
 * turns each block into an InputPort (0x52b8f0, 0x50 bytes) with the cursor state the game reads.
 * Button words are active-low Saturn bits: 0x8000 right, 0x4000 left, 0x2000 down, 0x1000 up,
 * 0x0800 start, 0x0400 A, 0x0200 B, 0x0100 C, ...
 * ------------------------------------------------------------------------------------------- */
typedef struct PadRaw {
    uint8_t id;            /* peripheral id: 0x02 digital pad, 0x16 analog pad, 0x25 light gun, 0xe3 mouse, 0xff none */
    uint8_t _1;
    uint16_t held;         /* +2: active-low button word this tick */
    uint16_t edge;         /* +4: ~previous | current: a 0 bit = button went down this tick */
    uint8_t _6[2];
    int16_t x;             /* +8: analog X / mouse dX / gun X */
    int16_t y;             /* +10: analog Y / mouse dY / gun Y */
    uint8_t _c[0xc];
} PadRaw;                  /* (0x168 bytes per player in g_padRaw; only the first 0x18 are used here) */
#define PADRAW(p) ((PadRaw *)(uintptr_t)(0x52b490u + (p) * 0x168u))

typedef struct InputPort {
    uint8_t player;        /* 0: index into the cursor/device tables */
    uint8_t periph;        /* +1: peripheral id copied from the raw block */
    uint8_t b2;            /* +2 */
    uint8_t active;        /* +3: cursor moved / valid */
    void (__cdecl *update)(struct InputPort *);   /* +4: per-tick cursor handler chosen by Input_DecodePort */
    PadRaw *raw;           /* +8 */
    uint16_t held;         /* +0xc: ~raw.held (active-high) */
    uint16_t edge;         /* +0xe: ~raw.edge */
    int16_t cellX, cellY;  /* +0x10, +0x12: cursor cell (8x8 pixels) */
    int16_t curX, curY;    /* +0x14, +0x16: cursor position in pixels (relative to the screen centre) */
    int16_t subX, subY;    /* +0x18, +0x1a: sub-cell offset 0..7 */
    int16_t rawX, rawY;    /* +0x1c, +0x1e: last raw gun position */
    int16_t dX, dY;        /* +0x20, +0x22: analog / mouse movement this tick */
    int16_t offX, offY;    /* +0x24, +0x26: gun calibration offset */
    int16_t w28;
    uint8_t b2a, b2b, b2c, b2d, b2e, b2f;
    float f30;
    uint16_t w34, w36, w38;   /* +0x34: gun/menu button mask, +0x38: fast-cursor button mask */
    uint8_t devType;       /* +0x3a */
    uint8_t _3b;
    void (__cdecl *cursorFn)(struct InputPort *);  /* +0x3c: cursor-style handler chosen by Input_ResetPort */
    uint32_t d40;
    int8_t cooldown;       /* +0x44 */
    uint8_t needInit;      /* +0x45 */
    uint8_t _46[7];
    uint8_t gunState;      /* +0x4d */
    uint8_t _4e[2];
} InputPort;
#define INPUT_PORT(n) ((InputPort *)(uintptr_t)(0x52b8f0u + (n) * 0x50u))


/* ---------------------------------------------------------------------------------------------
 * PG_STG*.DLL "playfield" data DLLs.  PgStg_LoadAll loads every PG_STG*.DLL in the game directory and
 * calls its only export, GetPGDLLInfo(PgStgInfo *out), which fills this 0x88-byte record with
 * pointers into the DLL's own .data (stage model/scene/motion data, textures) and a name.
 * Records are kept in g_pgStgInfo[], module handles in g_pgStgModules[], usable ones in g_pgStgList[].
 * ------------------------------------------------------------------------------------------- */
typedef struct PgStgInfo {
    uint32_t id;           /* +0x00: unique playfield id (netplay peers compare these) */
    const void *p04;       /* +0x04..+0x1c: data pointers into the DLL (model / scene / motion packs) */
    const void *p08;
    const void *p0c;
    const void *p10;
    const void *p14;
    const void *p18;
    const void *p1c;
    uint32_t d20;          /* +0x20 */
    uint16_t w24, w26, w28, w2a, w2c, w2e;   /* +0x24..+0x2e: 16-bit camera / limit values */
    const void *texPix;    /* +0x30: texture pixels, uploaded by Tex_UploadFromMemory into bank 2 */
    const void *texPal;    /* +0x34: palette */
    const void *texTable;  /* +0x38: 16-byte descriptor table */
    uint32_t texFirst;     /* +0x3c */
    uint32_t texCount;     /* +0x40 */
    const void *p44;       /* +0x44: -> 4 pointers to {u32,u32,u16} triples */
    char name[0x40];       /* +0x48: "FIELD 1" */
} PgStgInfo;
_Static_assert(sizeof(PgStgInfo) == 0x88, "PgStgInfo size");


/* raw access helpers for not-yet-named globals (address -> lvalue) */
#define M8(a)  MEM(uint8_t, a)
#define M16(a) MEM(uint16_t, a)
#define M32(a) MEM(uint32_t, a)


/* Same, with the argument read from a 16-bit (zero-extended) or 32-bit global at a fixed address. */
#ifdef VC2_WASM
#define PUSHCALL1_M16(addr, from) CALL(void, __cdecl, addr, (uint32_t))((uint32_t)*(volatile uint16_t *)(uintptr_t)(from))
#define PUSHCALL1_M32(addr, from) CALL(void, __cdecl, addr, (uint32_t))(*(volatile uint32_t *)(uintptr_t)(from))
#else
#define PUSHCALL1_M16(addr, from) \
    __asm__ volatile("movzwl %1, %%eax\n\tpushl %%eax\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $4, %%esp" :: "i"(addr), "m"(*(volatile uint16_t *)(uintptr_t)(from)) : "eax", "ecx", "edx", "memory", "cc")
#define PUSHCALL1_M32(addr, from) \
    __asm__ volatile("pushl %1\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $4, %%esp" :: "i"(addr), "m"(*(volatile uint32_t *)(uintptr_t)(from)) : "eax", "ecx", "edx", "memory", "cc")
#endif
/* Call an original cdecl function with ONE argument by pushing it directly, as MSVC does (no padding / outgoing-argument
 * area). Use it instead of CALL() in functions that sit above callees which read uninitialised stack: a compiler-made frame
 * shifts the stack depth they see and changes what they pick up (seen in Arc_CommonTick, docs/decomp-sys.md section 6). */
#ifdef VC2_WASM
#define PUSHCALL1(addr, arg) CALL(void, __cdecl, addr, (uint32_t))((uint32_t)(arg))
#else
#define PUSHCALL1(addr, arg) \
    __asm__ volatile("pushl %1\n\tmovl %0, %%eax\n\tcall *%%eax\n\taddl $4, %%esp" :: "i"(addr), "i"(arg) : "eax", "ecx", "edx", "memory", "cc")
#endif

/* sys_selftest.c: differential self-test of the replacements against the originals */
void sys_selftest_run(void);


/* replacement entry points (also referenced by sys_selftest.c) */
void __cdecl re_Task_InitPools(void);
uint8_t *__cdecl re_Event_Alloc(uint32_t size);
void __cdecl re_Task_Free(uint8_t *task);
void __cdecl re_EvList_Compact(void);
void __cdecl re_Asset_QueuePush(void (__cdecl *loader)(int), int8_t arg);
int __cdecl re_Asset_QueuePump(void);
void __cdecl re_Asset_RememberHandle(void);
void __cdecl re_Asset_LoadWithRemember(void (__cdecl *loader)(int), int8_t arg);
int __cdecl re_Gfs_PollStatus(void);
void __cdecl re_Input_DecodePort(InputPort *port);
void __cdecl re_Input_DecPad(InputPort *port, PadRaw *raw);
void __cdecl re_Input_DecMouse(InputPort *port, PadRaw *raw);
void __cdecl re_Input_DecAnalog(InputPort *port, PadRaw *raw);
void __cdecl re_Input_DecGun(InputPort *port, PadRaw *raw);
void __cdecl re_Cursor_UpdatePad(InputPort *port);
void __cdecl re_Cursor_UpdateMouse(InputPort *port);
void __cdecl re_Cursor_UpdateGun(InputPort *port);
void __cdecl re_Cursor_UpdateNone(InputPort *port);
void __cdecl re_Input_ResetPort(InputPort *port);
void __cdecl re_Input_ResetPorts(void);
void __cdecl re_Input_PortLazyInit(InputPort *port);
void __cdecl re_Input_InitCursorStyle(InputPort *port);
void __cdecl re_Input_ClearTable(void);
void __cdecl re_Input_Update(void);
void __cdecl re_Input_ReadPort(PadRaw *raw, int player);


int __cdecl re_Port_SoftResetCombo(const uint8_t *port);
void __cdecl re_Mode_SoftReset(void);
void __cdecl re_Arc_Exit(void);
void __cdecl re_Arc_PlayerTick(void);
void __cdecl re_Arc_ResultsInit(void);
void __cdecl re_Arc_Results(void);
void __cdecl re_Title_State0(void);
void __cdecl re_Title_State1(void);
void __cdecl re_Demo_State2(void);
void __cdecl re_Demo_State4(void);
void __cdecl re_Arc_CourseIntroWait(void);
void __cdecl re_Arc_Menu(void);
void __cdecl re_Demo_State0(void);

#endif
