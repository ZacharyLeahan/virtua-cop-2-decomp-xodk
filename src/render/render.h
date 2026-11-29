/* Backend-agnostic core of our HGL renderer.
 *
 * It turns the game's slot calls (texture uploads, DrawPoly, DrawSprite, light, clear colour) into
 *   - texture atlas pages (RGBA8, CPU side, with dirty flags), and
 *   - per frame: one vertex array of quads plus a list of batches (page + quad range + pass).
 * A graphics backend (rgl.c: GL 3.3 core / GLES 3.0 / WebGL2) uploads dirty pages and draws the
 * batches; the platform layer (src/hgl_gl: Win32/WGL) owns the window, context and present.
 * Nothing in here depends on Windows or GL.
 */
#ifndef RENDER_H
#define RENDER_H

#include <stdint.h>
#include "hgl_abi.h"

/* ---- options ---- */
typedef enum { R_SHADE_D3D = 0, R_SHADE_ADDITIVE = 1 } RShadeMode;

typedef struct ROptions {
    RShadeMode shade;      /* d3d: texture * clamp(c+255)/255 like HGL_D3D (specular off, red-flash overlay);
                            * additive: texture + c, like DDGL/HGL_DD and the Saturn original */
    float uv_inset;        /* texel inset at the edges of 3D textures: 0.5 = texel centres (DDGL), 1.0 = HGL_D3D */
    float pixel_offset;    /* added to screen x/y (640x480 units): 0.5 maps D3D's integer pixel centres to GL's */
    int   flip3_both;      /* flip mode 3 on 3D quads: 0 = h-flip only (HGL_D3D), 1 = h+v (DDGL) */
    int   page_size;       /* atlas page size (power of two, >= 256) */
    int   perspective;     /* perspective-correct texturing from the w word (HGL_D3D ini bit 0) */
    int   dilate;          /* fill colour-keyed texels with neighbour colours (no dark fringes when filtering) */
    int   view_w, view_h;  /* viewport reported to the game (GetInfo [4],[5]); the game projects into it */
    float hud_offset_x, hud_offset_y; /* screen offset of the software-sprite layer */
    int   hud_snap;        /* truncate software-sprite rectangles to integers like HGL_D3D's __ftol (1) */
    int   hud_phase;       /* sample at the left/top edge of each 640x480 pixel like DDGL, not the centre */
} ROptions;

void r_default_options(ROptions *o);

/* ---- atlas pages ---- */
#define R_MAX_PAGES 64
typedef struct RPage {
    int      live;
    int      bank;         /* owning upload bank, -1 = system page */
    int      size;         /* size x size texels */
    uint8_t *rgba;         /* CPU copy */
    int      dirty;        /* needs (re)upload */
    int      shelf_x, shelf_y, shelf_h;
    uint32_t gen;          /* bumped on every change, lets a backend notice re-creation */
} RPage;

/* ---- frame output ---- */
typedef struct RVertex {
    float   x, y;          /* 640x480 screen space */
    float   u, v;          /* atlas page coordinates 0..1 */
    float   w;             /* homogeneous w (view depth); 1 = no perspective */
    uint8_t mul[4];        /* modulate colour + alpha */
    int16_t add[4];        /* additive colour offset (-510..510, in 1/255 units); add[3] = 1: discard keyed texels */
} RVertex;

enum { R_PASS_3D = 0, R_PASS_2D = 1 };   /* 2D = software-sprite overlay: nearest filter by default */

typedef struct RBatch {
    int page;
    int first;             /* first quad */
    int count;             /* quads */
    int pass;
} RBatch;

typedef struct RFrame {
    float    clear[3];     /* 0..1 */
    int      view_w, view_h; /* coordinate space of the vertices */
    RVertex *verts;        /* 4 per quad, perimeter order */
    int      nquads;
    RBatch  *batches;
    int      nbatches;
    /* m7-interp: per output quad, the draw-call index it came from (0x100000 + overlay sprite index for the HUD layer, -1 = flash) and a signature of its flags+texture; the port's
     * display-rate interpolation (src/port/interp.c) matches quads of consecutive ticks with them. Read-only extras, nothing else uses them. */
    const int      *qsrc;
    const uint32_t *qsig;
    const uint8_t  *qtag;  /* per output quad: 1 + player for the gun-sight sprite (live cursor at presentation), else 0 */
    const uint32_t *qobj;  /* per output quad: the model instance it belongs to (r_quad_obj), 0 = none */
    const uint32_t *qid;   /* per output quad: identity of the model polygon it came from (model, polygon, instance, sub-quad; r_quad_id), 0 = none */
    /* stats */
    int      n_poly, n_sprite, n_overlay, n_skipped;
} RFrame;

/* ---- API (one global renderer instance; the game has one) ---- */
void r_init(const ROptions *o);
void r_shutdown(void);
const ROptions *r_options(void);

/* slot 10 */
int  r_upload_textures(const uint8_t *pixels, const uint32_t *palette, const HglTexEntry *table,
                       uint32_t first_id, uint32_t count, uint32_t bank);
const HglTexEntry *r_tex_table(void);   /* for GetInfo [9] */

/* slot 8 */
void r_begin_frame(void);
/* slot 11 / 12 */
int  r_draw_poly(const HglPoly *p);
int  r_draw_sprite(const HglSprite *s);
/* slot 13 / 14 */
void r_set_back_color(const int32_t rgb[4]);
void r_set_light(const int32_t rgb[4]);
/* slot 9: sort, shade and batch everything queued since r_begin_frame */
const RFrame *r_build_frame(void);
extern uint32_t r_quad_obj;  /* port: model instance of the polygons queued from now on (r_model_base), 0 = none */
extern uint32_t r_quad_id;  /* port: identity of the polygon(s) queued from now on (r3d_model.c), 0 = none; repeats get a running sub-index */
uint32_t r_model_base(const void *model);   /* port: identity base for this draw of `model` = (model, how many times it was drawn before in this frame) */
extern int r_quad_tag;      /* port: tag for quads queued from now on (0 = none; 1 = player-1 gun sight, 2 = player 2; 3..6 = lock-on ring of cursor
                              * record 0..3 (misc_b35.c re_Cursor_Draw, r_ring_t); classic HUD sprites (misc_b5.c hud_tag_entry): 7 revolver drum, 8 life
                              * heart, 9 RELOAD, 10 credits, 11 PRESS START, 12 hit-score popup digits, 13 JUSTICE SHOT text, 14 continue SCORE label) */
extern float r_ring_t[4];   /* port: per cursor record, the lock-on ring's progress 0..1 (shot timer) as of its last draw */
extern int r_sight_xy[3];   /* port: player-1 sight position, cursor units (misc_b38.c re_Cursor_Place), + draw counter */

RPage *r_page(int i);   /* NULL if out of range */
int    r_num_pages(void);

#endif
