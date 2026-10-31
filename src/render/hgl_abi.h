/* The HGL renderer plug-in ABI of PPJ2DD.EXE (Virtua Cop 2 / Virtua Squad 2 PC, 1997).
 *
 * Recovered from HGL_D3D.DLL and HGL_DD.DLL (the two reference plug-ins) and from the EXE's callers.
 * See docs/renderer.md for the slot-by-slot semantics. Everything here is plain C with fixed-size
 * types so the same structs work in the Win32 plug-in and in a future native/WASM build.
 *
 * All 15 slot functions are __stdcall in the reference DLLs (they end in `ret N`); hFunc and
 * hGetDLLName too. Return value 0 = success, non-zero = failure, for every slot.
 */
#ifndef HGL_ABI_H
#define HGL_ABI_H

#include <stdint.h>

#define HGL_NUM_SLOTS   15
#define HGL_MAX_TEX     32768   /* global texture ids (HGL_D3D: 0x24-byte records 0x10cb2d20..0x10dd2d20) */
#define HGL_NUM_BANKS   3       /* slot 10 bank argument must be 0..2 */

/* Slot 0 Init(hInst, hWnd, bmpNames, info): info is the EXE's g_hglInfo (0x52b880). The plug-in reads
 * [0..3] and [10] (ini path) at init and fills the whole thing in slot 6 GetInfo. */
typedef struct HglInfo {
    int32_t  width, height, bpp;   /* [0..2] requested mode (ini Width/Height/Color) */
    int32_t  fullscreen;           /* [3]   current mode: 0 windowed, 1 full screen (Alt+Enter toggles) */
    int32_t  view_w, view_h;       /* [4,5] viewport size the game projects into (EXE: 0x52b890/94) */
    int32_t  display_bpp;          /* [6] */
    int32_t  zero7;                /* [7] = 0 */
    int32_t  one8;                 /* [8] = 1 */
    uint32_t tex_table;            /* [9] pointer to HglTexEntry[HGL_MAX_TEX], read by the EXE for sprite sizes */
    uint32_t ini_path;             /* [10] char* path of vcop2.ini (set by the EXE) */
    int32_t  one11;                /* [11] = 1 (set by the EXE) */
} HglInfo;

/* Slot 10 texture table entry (16 bytes, one per texture of an upload, indexed from firstId). */
typedef struct HglTexEntry {
    uint16_t w, h;                 /* texels; pixels are 8-bit palette indices, packed tightly in table order */
    uint32_t pal;                  /* palette offset in units of 16 colours (0x40 bytes) */
    uint32_t mask;                 /* 0 = 256-colour palette; else bit mask of used colours of a 16-colour one */
    uint32_t flags;                /* bit1: index 0 is transparent (colour key); bit2: "dynamic" = 2D-only
                                    * texture, drawn by the software sprite path, never as a 3D quad */
} HglTexEntry;

#define HGL_TEXF_KEY      0x2
#define HGL_TEXF_DYNAMIC  0x4

/* Projected vertex record (16 bytes), as written by the EXE's projector 0x445be0. */
typedef struct HglVtx {
    float    x, y;                 /* screen space, 640x480 (the viewport reported by GetInfo) */
    uint32_t extra;                /* unused by the renderers */
    int32_t  w;                    /* depth word: (w & 0x3ffff)/8 = view depth, w >> 18 = priority layer */
} HglVtx;

/* Slot 11 DrawPoly argument. Vertices are in perimeter order v0 v1 v2 v3; HGL_D3D draws them as the
 * strip v0 v1 v3 v2, i.e. triangles (v0 v1 v3) (v1 v2 v3). */
typedef struct HglPoly {
    uint32_t flags;                /* see HGL_PF_* */
    uint32_t tex;                  /* global texture id */
    uint32_t col555;               /* Saturn BGR555 colour (R in bits 0-4), used by type 4 */
    HglVtx   v[4];                 /* [3..18] */
    int32_t  c[3];                 /* [0x13..0x15] colour offset R, B, G (note the order); value*2-0x20,
                                    * or value/2 when HGL_PF_NOTEX */
    int32_t  pad16;                /* [0x16] */
    int32_t  g[4];                 /* [0x17..0x1a] per-vertex gouraud offset, valid with HGL_PF_GOURAUD */
} HglPoly;

/* Slot 12 DrawSprite argument (Gfx_DrawSprite 0x4459d0 builds it). Axis-aligned rectangle. */
typedef struct HglSprite {
    uint32_t flags;                /* EXE forces type 1: (flags & ~6) | 1 */
    uint32_t tex;
    uint32_t col555;
    float    x0, y0;               /* [3,4] */
    float    fdepth0;              /* [5] */
    int32_t  w0;                   /* [6] depth word; for a dynamic texture: priority 0..3 (3 = back) */
    float    x1, y1;               /* [7,8] */
    float    fdepth1;              /* [9] */
    int32_t  w1;                   /* [10] */
    uint32_t pad11[8];             /* [11..18] */
    int32_t  c[3];                 /* [0x13..0x15] raw colour offset R, B, G */
    int32_t  pad16;
} HglSprite;

/* poly/sprite flags */
#define HGL_PF_TYPE_MASK   0x7        /* 1 = flat, 2 = textured (+gouraud), 4 = RGB555 colour; others: not drawn */
#define HGL_PF_NOTEX       0x4        /* no texture (colour only) */
#define HGL_PF_FLIP_SHIFT  4          /* (flags >> 4) & 3: 0 none, 1 h-flip, 2 v-flip, 3 (D3D: h-flip; DDGL: both) */
#define HGL_PF_ZMODE_SHIFT 10         /* (flags >> 10) & 3: sort key 0 min w, 1 max w, 2 mean w, 3 previous key - 1 */
#define HGL_PF_GOURAUD     0x40000
#define HGL_PF_NOKEY       0x400000   /* software sprite path: ignore the colour key */
#define HGL_PF_TRANSLUCENT 0x1000000  /* alpha 0x80 (only types 2 and 4 draw when translucent) */

#endif
