/* Backend-agnostic core of the HGL renderer: textures -> atlas pages, slot calls -> sorted, shaded,
 * batched quads. Semantics follow HGL_D3D.DLL (see docs/renderer.md); the places where HGL_D3D and
 * the software renderer (HGL_DD.DLL + DDGL.DLL) disagree are options in ROptions. */
#include "render.h"
#include <stdlib.h>
#include <string.h>

static ROptions g_opt;

/* ---------------------------------------------------------------- textures */
typedef struct RTex {
    uint8_t  valid, bank, dynamic, keyed;
    int16_t  page;
    uint16_t x, y, w, h;      /* texel rect inside the page (without the 1-texel border) */
} RTex;

static HglTexEntry g_raw[HGL_MAX_TEX];   /* what the EXE reads through GetInfo [9] */
static RTex        g_tex[HGL_MAX_TEX];
static RPage       g_pages[R_MAX_PAGES]; /* page 0 = 4x4 white system page */

void r_default_options(ROptions *o)
{
    o->shade = R_SHADE_D3D;
    o->uv_inset = 0.5f;
    o->pixel_offset = 0.5f;
    o->flip3_both = 0;
    o->page_size = 1024;
    o->perspective = 1;
    o->dilate = 1;
    o->hud_offset_x = 1.0f;   /* measured against HGL_D3D+DDGL, see docs/renderer.md section 5 */
    o->hud_offset_y = 0.5f;
    o->hud_snap = 1;
    o->hud_phase = 0;
    o->view_w = 640;
    o->view_h = 480;
}

const ROptions *r_options(void) { return &g_opt; }
const HglTexEntry *r_tex_table(void) { return g_raw; }
RPage *r_page(int i) { return (i >= 0 && i < R_MAX_PAGES) ? &g_pages[i] : NULL; }
int r_num_pages(void) { return R_MAX_PAGES; }

static void page_free(RPage *p)
{
    free(p->rgba);
    p->rgba = NULL;
    p->live = 0;
    p->dirty = 1;          /* backend sees !live && dirty: delete its texture */
    p->gen++;
}

static int page_new(int bank, int size)
{
    int i, y;
    for (i = 1; i < R_MAX_PAGES; i++) {
        RPage *p = &g_pages[i];
        if (p->live) continue;
        p->rgba = (uint8_t *)calloc((size_t)size * size, 4);
        if (!p->rgba) return -1;
        p->live = 1; p->bank = bank; p->size = size; p->dirty = 1; p->gen++;
        /* 4x4 white block at the origin: untextured quads sample it, so they batch with textured ones */
        for (y = 0; y < 4; y++) memset(p->rgba + (size_t)y * size * 4, 0xff, 16);
        p->shelf_x = 4; p->shelf_y = 0; p->shelf_h = 4;
        return i;
    }
    return -1;
}

static int shelf_alloc(RPage *p, int cw, int ch, int *ox, int *oy)
{
    if (p->shelf_x + cw > p->size) { p->shelf_y += p->shelf_h; p->shelf_x = 0; p->shelf_h = 0; }
    if (p->shelf_y + ch > p->size || cw > p->size) return 0;
    *ox = p->shelf_x; *oy = p->shelf_y;
    p->shelf_x += cw;
    if (ch > p->shelf_h) p->shelf_h = ch;
    return 1;
}

/* fill transparent texels' RGB from opaque neighbours so bilinear filtering does not pull in the
 * key colour (usually black). Alpha stays 0. */
static void dilate(uint8_t *t, int w, int h)
{
    int pass, x, y, k;
    for (pass = 0; pass < 2; pass++) {
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            uint8_t *c = t + ((size_t)y * w + x) * 4;
            int s[3] = {0, 0, 0}, n = 0;
            static const int dx[4] = {-1, 1, 0, 0}, dy[4] = {0, 0, -1, 1};
            if (c[3]) continue;
            for (k = 0; k < 4; k++) {
                int nx = x + dx[k], ny = y + dy[k];
                const uint8_t *d;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                d = t + ((size_t)ny * w + nx) * 4;
                if (d[3] || (pass && (d[0] | d[1] | d[2]))) { s[0] += d[0]; s[1] += d[1]; s[2] += d[2]; n++; }
            }
            if (n) { c[0] = (uint8_t)(s[0] / n); c[1] = (uint8_t)(s[1] / n); c[2] = (uint8_t)(s[2] / n); }
        }
    }
}

static int cmp_h_desc(const void *a, const void *b, const HglTexEntry *t)
{
    const HglTexEntry *x = &t[*(const uint32_t *)a], *y = &t[*(const uint32_t *)b];
    if (x->h != y->h) return (int)y->h - (int)x->h;
    if (x->w != y->w) return (int)y->w - (int)x->w;
    return (int)*(const uint32_t *)a - (int)*(const uint32_t *)b;
}
static const HglTexEntry *g_sort_tab;
static int cmp_h_desc_q(const void *a, const void *b) { return cmp_h_desc(a, b, g_sort_tab); }

int r_upload_textures(const uint8_t *pixels, const uint32_t *palette, const HglTexEntry *table,
                      uint32_t first_id, uint32_t count, uint32_t bank)
{
    uint32_t i, *order = NULL;
    size_t *off = NULL, o = 0;
    uint8_t *tmp = NULL;
    int cur = -1, ret = 0;

    if (bank >= HGL_NUM_BANKS || count == 0) return 1;
    /* a new upload into a bank replaces everything that bank held (HGL_D3D FUN_10006a50) */
    for (i = 1; i < R_MAX_PAGES; i++)
        if (g_pages[i].live && g_pages[i].bank == (int)bank) page_free(&g_pages[i]);
    for (i = 0; i < HGL_MAX_TEX; i++)
        if (g_tex[i].valid && g_tex[i].bank == bank) g_tex[i].valid = 0;
    if (first_id >= HGL_MAX_TEX) return 0;
    if (count > HGL_MAX_TEX - first_id) count = HGL_MAX_TEX - first_id;

    order = (uint32_t *)malloc(count * sizeof *order);
    off = (size_t *)malloc(count * sizeof *off);
    if (!order || !off) { ret = 1; goto out; }
    for (i = 0; i < count; i++) {
        g_raw[first_id + i] = table[i];
        off[i] = o;
        o += (size_t)table[i].w * table[i].h;
        order[i] = i;
    }
    g_sort_tab = table;
    qsort(order, count, sizeof *order, cmp_h_desc_q);

    for (i = 0; i < count; i++) {
        uint32_t k = order[i], id = first_id + k;
        const HglTexEntry *e = &table[k];
        int w = e->w, h = e->h, cw = w + 2, ch = h + 2, x, y, px, py;
        const uint8_t *src = pixels + off[k];
        const uint32_t *pal = palette + (size_t)e->pal * 16;
        int dyn = (e->flags & HGL_TEXF_DYNAMIC) != 0, keyed = dyn || (e->flags & HGL_TEXF_KEY);
        RPage *p;
        uint8_t *dst;
        if (w == 0 || h == 0) continue;
        if (cur < 0 || !shelf_alloc(&g_pages[cur], cw, ch, &px, &py)) {
            int size = g_opt.page_size;
            while (size < cw + 4 || size < ch + 4) size *= 2;
            cur = page_new((int)bank, size);
            if (cur < 0 || !shelf_alloc(&g_pages[cur], cw, ch, &px, &py)) { ret = 1; goto out; }
        }
        p = &g_pages[cur];
        free(tmp);
        tmp = (uint8_t *)malloc((size_t)w * h * 4);
        if (!tmp) { ret = 1; goto out; }
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            uint8_t idx = src[(size_t)y * w + x];
            uint32_t c = pal[idx];                 /* 0x00BBGGRR: byte 0 = red (DDGL FUN_10029ae0) */
            uint8_t *t = tmp + ((size_t)y * w + x) * 4;
            t[0] = (uint8_t)c; t[1] = (uint8_t)(c >> 8); t[2] = (uint8_t)(c >> 16);
            t[3] = (keyed && idx == 0) ? 0 : 255;
        }
        if (keyed && g_opt.dilate) dilate(tmp, w, h);
        /* copy with a replicated 1-texel border */
        dst = p->rgba;
        for (y = -1; y <= h; y++) {
            int sy = y < 0 ? 0 : (y >= h ? h - 1 : y);
            for (x = -1; x <= w; x++) {
                int sx = x < 0 ? 0 : (x >= w ? w - 1 : x);
                memcpy(dst + ((size_t)(py + 1 + y) * p->size + (px + 1 + x)) * 4,
                       tmp + ((size_t)sy * w + sx) * 4, 4);
            }
        }
        p->dirty = 1;
        g_tex[id].valid = 1; g_tex[id].bank = (uint8_t)bank; g_tex[id].dynamic = (uint8_t)dyn;
        g_tex[id].keyed = (uint8_t)keyed; g_tex[id].page = (int16_t)cur;
        g_tex[id].x = (uint16_t)(px + 1); g_tex[id].y = (uint16_t)(py + 1);
        g_tex[id].w = (uint16_t)w; g_tex[id].h = (uint16_t)h;
    }
out:
    free(tmp); free(order); free(off);
    return ret;
}

/* ---------------------------------------------------------------- frame queue */
typedef struct RQuad {
    uint32_t key, flags, tex, col555;
    float    x[4], y[4];
    int32_t  w[4];
    int32_t  c[3], g[4];
    int      sprite;
    int      tag;          /* web/port: r_quad_tag when queued (1 + player for the gun sight sprite), 0 = none */
    uint32_t id, obj;      /* r_quad_id (+ sub-index) and r_quad_obj when queued */
} RQuad;

typedef struct ROver {
    uint32_t flags, tex;
    int      prio;
    float    x0, y0, x1, y1;
    int32_t  c[3];
    int      tag;          /* as RQuad.tag (the gun sight's texture can be a dynamic one: it is drawn through this path) */
} ROver;

static RQuad   *g_q;     static int g_nq, g_capq;
static ROver   *g_ov;    static int g_nov, g_capov;
static uint32_t g_prevKey;
static int32_t  g_back[4], g_light[4];
static int      g_nskip;

static RVertex *g_vtx;   static int g_capv;
static RBatch  *g_bat;   static int g_capb;
static uint32_t *g_idx, *g_idx2; static int g_capi, g_capi2;
static int *g_qsrc; static uint32_t *g_qsig; static int g_capqs, g_capqg;   /* m7-interp */
static uint8_t *g_qtag; static int g_capqt;
static uint32_t *g_qid; static int g_capqi;
static uint32_t *g_qobj; static int g_capqo;
int r_sight_xy[3];   /* port: player-1 gun sight position in cursor units (cell*8 + sub, misc_b38.c re_Cursor_Place) and a counter bumped each time it is drawn */
uint32_t r_quad_id, r_quad_obj;
static uint32_t g_lastid, g_subid;
/* per-frame draw count of each model (open addressing on the pointer, stamped with the frame number) */
#define MINST 2048
static struct { const void *m; uint32_t gen, n; } g_minst[MINST];
static uint32_t g_mgen = 1;
uint32_t r_model_base(const void *model)
{
    uint32_t h = (uint32_t)(uintptr_t)model * 2654435761u, i = h >> 21, k;
    for (k = 0; k < MINST; k++, i = (i + 1) & (MINST - 1)) {
        if (g_minst[i].gen != g_mgen) { g_minst[i].gen = g_mgen; g_minst[i].m = model; g_minst[i].n = 0; break; }
        if (g_minst[i].m == model) break;
    }
    if (k == MINST) return 0;
    k = g_minst[i].n++;
    return (h & 0xfffff800u) | ((k & 0x3ffu) << 1) | 1u;   /* model hash in bits 11..31 (interp.c matches instances per model), draw count in 1..10 */
}
int r_quad_tag;   /* set by the port around the gun sight, the lock-on rings and the classic HUD sprites (render.h); copied into each quad queued meanwhile */
float r_ring_t[4];
static RFrame   g_frame;

void r_init(const ROptions *o)
{
    if (o) g_opt = *o; else r_default_options(&g_opt);
    if (g_opt.page_size < 256) g_opt.page_size = 256;
    if (g_opt.view_w <= 0 || g_opt.view_h <= 0) { g_opt.view_w = 640; g_opt.view_h = 480; }
    memset(g_tex, 0, sizeof g_tex);
    memset(g_raw, 0, sizeof g_raw);
    if (!g_pages[0].live) {
        g_pages[0].rgba = (uint8_t *)malloc(4 * 4 * 4);
        memset(g_pages[0].rgba, 0xff, 4 * 4 * 4);
        g_pages[0].live = 1; g_pages[0].bank = -1; g_pages[0].size = 4; g_pages[0].dirty = 1; g_pages[0].gen++;
    }
    r_begin_frame();
}

void r_shutdown(void)
{
    int i;
    for (i = 0; i < R_MAX_PAGES; i++) if (g_pages[i].live) page_free(&g_pages[i]);
    free(g_q); free(g_ov); free(g_vtx); free(g_bat); free(g_idx); free(g_idx2); free(g_qsrc); free(g_qsig); free(g_qtag); free(g_qid); free(g_qobj); g_qobj = NULL; g_capqo = 0; g_qsrc = NULL; g_qsig = NULL; g_qtag = NULL; g_qid = NULL; g_capqs = g_capqg = g_capqt = g_capqi = 0;
    g_q = NULL; g_ov = NULL; g_vtx = NULL; g_bat = NULL; g_idx = g_idx2 = NULL;
    g_capq = g_capov = g_capv = g_capb = g_capi = g_capi2 = 0;
    g_nq = g_nov = 0;
}

static int grow(void **p, int *cap, int need, size_t elem)
{
    int n;
    void *q;
    if (need <= *cap) return 1;
    n = *cap ? *cap : 4096;
    while (n < need) n *= 2;
    q = realloc(*p, (size_t)n * elem);
    if (!q) return 0;
    *p = q; *cap = n;
    return 1;
}

void r_begin_frame(void)
{
    g_nq = 0; g_nov = 0; g_prevKey = 0; g_nskip = 0;
    g_mgen++; g_lastid = 0; g_subid = 0;
}

void r_set_back_color(const int32_t rgb[4]) { memcpy(g_back, rgb, sizeof g_back); }
void r_set_light(const int32_t rgb[4]) { memcpy(g_light, rgb, sizeof g_light); }

static uint32_t sort_key(uint32_t flags, const int32_t *w, int n)
{
    int32_t k = w[0];
    int i;
    switch ((flags >> HGL_PF_ZMODE_SHIFT) & 3) {
    case 0: for (i = 1; i < n; i++) if (w[i] < k) k = w[i]; break;
    case 1: for (i = 1; i < n; i++) if (w[i] > k) k = w[i]; break;
    case 2: k = 0; for (i = 0; i < n; i++) k += w[i]; k = n == 4 ? k >> 2 : k >> 1; break;
    default: k = (int32_t)g_prevKey - 1; break;
    }
    g_prevKey = (uint32_t)k;
    return (uint32_t)k;
}

int r_draw_poly(const HglPoly *p)
{
    RQuad *q;
    int32_t w4[4];
    int i;
    if (p->tex < HGL_MAX_TEX && (g_raw[p->tex].flags & HGL_TEXF_DYNAMIC)) return 1;  /* as HGL_D3D */
    if (!grow((void **)&g_q, &g_capq, g_nq + 1, sizeof *g_q)) return 1;
    q = &g_q[g_nq++];
    q->flags = p->flags; q->tex = p->tex; q->col555 = p->col555; q->sprite = 0; q->tag = r_quad_tag;
    if (r_quad_id) { if (r_quad_id == g_lastid) g_subid++; else { g_lastid = r_quad_id; g_subid = 0; } q->id = r_quad_id ^ ((g_subid * 0x632be5abu) & ~1u); } else q->id = 0;
    q->obj = r_quad_obj;
    for (i = 0; i < 4; i++) { q->x[i] = p->v[i].x; q->y[i] = p->v[i].y; q->w[i] = w4[i] = p->v[i].w; }
    for (i = 0; i < 3; i++)   /* HGL_D3D: value*2-0x20, or value/2 for colour-only polys */
        q->c[i] = (p->flags & HGL_PF_NOTEX) ? p->c[i] / 2 : p->c[i] * 2 - 0x20;
    for (i = 0; i < 4; i++) q->g[i] = (p->flags & HGL_PF_GOURAUD) ? p->g[i] : 0;
    q->key = sort_key(p->flags, w4, 4);
    return 0;
}

/* debug probe (VC2_HUD_PROBE=<frame>:<frame>...): log every sprite draw of those frames with r_probe_ctx (set by the port around
 * sprite-cache entries, misc_b5.c hud_tag_entry: 0x10000 | layer << 8 | slot, def pointer in r_probe_def) */
int r_probe_ctx; uint32_t r_probe_def;
#include <stdio.h>
extern uint32_t plat_frame_count(void);
int r_probe_on(void)
{
    static const char *e; static int init;
    uint32_t f;
    if (!init) { e = getenv("VC2_HUD_PROBE"); init = 1; }
    if (!e || !*e) return 0;
    f = plat_frame_count();
    for (const char *p = e; p && *p; p = strchr(p, ':') ? strchr(p, ':') + 1 : NULL) if ((uint32_t)atoi(p) == f) return 1;
    return 0;
}
int r_draw_sprite(const HglSprite *s)
{
    int i;
    if (r_probe_on()) fprintf(stderr, "probe f%u spr tex %u dyn %d ctx %x def %x tag %d rect %d,%d-%d,%d w0 %d\n", plat_frame_count(), (unsigned)s->tex,
        s->tex < HGL_MAX_TEX && (g_raw[s->tex].flags & HGL_TEXF_DYNAMIC) ? 1 : 0, r_probe_ctx, r_probe_def, r_quad_tag, (int)s->x0, (int)s->y0, (int)s->x1, (int)s->y1, (int)s->w0);
    if (s->tex < HGL_MAX_TEX && (g_raw[s->tex].flags & HGL_TEXF_DYNAMIC)) {
        ROver *o;
        if (!grow((void **)&g_ov, &g_capov, g_nov + 1, sizeof *g_ov)) return 1;
        o = &g_ov[g_nov++];
        o->flags = s->flags; o->tex = s->tex; o->tag = r_quad_tag;
        o->prio = s->w0 < 0 ? 0 : (s->w0 > 2 ? 3 : s->w0);
        o->x0 = s->x0; o->y0 = s->y0; o->x1 = s->x1; o->y1 = s->y1;
        for (i = 0; i < 3; i++) o->c[i] = s->c[i];
        return 0;
    } else {
        RQuad *q;
        int32_t w2[2];
        if (!grow((void **)&g_q, &g_capq, g_nq + 1, sizeof *g_q)) return 1;
        q = &g_q[g_nq++];
        q->flags = s->flags & ~HGL_PF_GOURAUD; q->tex = s->tex; q->col555 = s->col555; q->sprite = 1; q->tag = r_quad_tag; q->id = 0; q->obj = 0;
        q->x[0] = s->x0; q->y[0] = s->y0;  q->x[1] = s->x1; q->y[1] = s->y0;
        q->x[2] = s->x1; q->y[2] = s->y1;  q->x[3] = s->x0; q->y[3] = s->y1;
        for (i = 0; i < 4; i++) { q->w[i] = s->w0; q->g[i] = 0; }
        for (i = 0; i < 3; i++) q->c[i] = s->c[i];    /* sprites: raw offset, no rescale */
        w2[0] = s->w0; w2[1] = s->w1;
        q->key = sort_key(s->flags, w2, 2);
        return 0;
    }
}

/* ---------------------------------------------------------------- frame build */
static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static int clampadd(int v) { return v < -510 ? -510 : (v > 510 ? 510 : v); }

/* stable LSD radix sort of quad indices by the low 24 bits of the key, descending (far first),
 * exactly the order of HGL_D3D's three 8-bit bucket passes (FUN_10006030) */
static void sort_quads(int n)
{
    int shift, i;
    uint32_t *a = g_idx, *b = g_idx2, *t;
    for (i = 0; i < n; i++) a[i] = (uint32_t)i;
    for (shift = 0; shift < 24; shift += 8) {
        int cnt[256] = {0}, pos[256], d;
        for (i = 0; i < n; i++) cnt[(g_q[a[i]].key >> shift) & 255]++;
        pos[255] = 0;
        for (d = 254; d >= 0; d--) pos[d] = pos[d + 1] + cnt[d + 1];
        for (i = 0; i < n; i++) b[pos[(g_q[a[i]].key >> shift) & 255]++] = a[i];
        t = a; a = b; b = t;
    }
    if (a != g_idx) memcpy(g_idx, a, (size_t)n * sizeof *a);
}

static void put_batch(int page, int pass)
{
    RFrame *f = &g_frame;
    if (f->nbatches && g_bat[f->nbatches - 1].page == page && g_bat[f->nbatches - 1].pass == pass &&
        g_bat[f->nbatches - 1].first + g_bat[f->nbatches - 1].count == f->nquads) {
        g_bat[f->nbatches - 1].count++;
        return;
    }
    g_bat[f->nbatches].page = page; g_bat[f->nbatches].first = f->nquads;
    g_bat[f->nbatches].count = 1; g_bat[f->nbatches].pass = pass;
    f->nbatches++;
}

/* current page of the open batch of this pass, for colour-only quads (they sample the white block) */
static int white_page(int pass)
{
    RFrame *f = &g_frame;
    if (f->nbatches && g_bat[f->nbatches - 1].pass == pass) return g_bat[f->nbatches - 1].page;
    return 0;
}

static void set_uv(RVertex *v, const RTex *t, int psize, float inset, int hflip, int vflip)
{
    float u0 = (t->x + inset) / psize, u1 = (t->x + t->w - inset) / psize;
    float v0 = (t->y + inset) / psize, v1 = (t->y + t->h - inset) / psize, s;
    if (hflip) { s = u0; u0 = u1; u1 = s; }
    if (vflip) { s = v0; v0 = v1; v1 = s; }
    v[0].u = u0; v[0].v = v0;  v[1].u = u1; v[1].v = v0;
    v[2].u = u1; v[2].v = v1;  v[3].u = u0; v[3].v = v1;
}

int g_dbg_notex;
const RFrame *r_build_frame(void)
{
    RFrame *f = &g_frame;
    int32_t L[3];
    int flash = 0, i, k, prio;
    float off = g_opt.pixel_offset * g_opt.view_w / 640.0f;
    float hox = g_opt.hud_offset_x * g_opt.view_w / 640.0f, hoy = g_opt.hud_offset_y * g_opt.view_h / 480.0f;
    int need = g_nq + g_nov + 1;

    memset(f, 0, sizeof *f);
    if (!grow((void **)&g_vtx, &g_capv, need * 4, sizeof *g_vtx) ||
        !grow((void **)&g_bat, &g_capb, need, sizeof *g_bat) ||
        !grow((void **)&g_idx, &g_capi, g_nq + 1, sizeof *g_idx) ||
        !grow((void **)&g_idx2, &g_capi2, g_nq + 1, sizeof *g_idx2)) return f;
    if (!grow((void **)&g_qsrc, &g_capqs, need, sizeof *g_qsrc) || !grow((void **)&g_qsig, &g_capqg, need, sizeof *g_qsig) || !grow((void **)&g_qtag, &g_capqt, need, sizeof *g_qtag) || !grow((void **)&g_qid, &g_capqi, need, sizeof *g_qid) || !grow((void **)&g_qobj, &g_capqo, need, sizeof *g_qobj)) return f;
    f->verts = g_vtx; f->batches = g_bat; f->qsrc = g_qsrc; f->qsig = g_qsig; f->qtag = g_qtag; f->qid = g_qid; f->qobj = g_qobj;
    f->view_w = g_opt.view_w; f->view_h = g_opt.view_h;

    /* light. HGL_D3D cannot add colour (specular is disabled), so it special-cases the red hit flash
     * (0x50,0,0): light off, translucent red full-screen quad on top of the 3D scene. */
    L[0] = g_light[0]; L[1] = g_light[1]; L[2] = g_light[2];
    if (g_opt.shade == R_SHADE_D3D && L[0] == 0x50 && L[1] == 0 && L[2] == 0) {
        flash = 1; L[0] = L[1] = L[2] = 0;
    }
    /* clear colour: back colour (R,B,G order, 5 bits used) plus light */
    f->clear[0] = clamp255((g_back[0] & 0xf8) + L[0]) / 255.0f;
    f->clear[1] = clamp255((g_back[2] & 0xf8) + L[2]) / 255.0f;
    f->clear[2] = clamp255((g_back[1] & 0xf8) + L[1]) / 255.0f;

    sort_quads(g_nq);
    for (k = 0; k < g_nq; k++) {
        const RQuad *q = &g_q[g_idx[k]];
        int type = q->flags & HGL_PF_TYPE_MASK, trans = (q->flags & HGL_PF_TRANSLUCENT) != 0;
        int notex = (q->flags & HGL_PF_NOTEX) != 0, page, fm, j;
        const RTex *t = NULL;
        RVertex *v;
        if (!(type == 2 || type == 4 || (type == 1 && !trans))) { g_nskip++; continue; }
        if (!notex) {
            if (q->tex >= HGL_MAX_TEX || !g_tex[q->tex].valid || g_tex[q->tex].dynamic) { g_nskip++; continue; }
            t = &g_tex[q->tex];
            page = t->page;
        } else {
            page = white_page(R_PASS_3D); g_dbg_notex++;
        }
        v = &g_vtx[f->nquads * 4];
        for (j = 0; j < 4; j++) {
            int32_t gv = (type == 1) ? 0 : q->g[j];
            int r = q->c[0] + L[0] + gv, b = q->c[1] + L[1] + gv, g = q->c[2] + L[2] + gv;
            int W = (q->w[j] >> 2) & 0xffff;
            v[j].x = q->x[j] + off; v[j].y = q->y[j] + off;
            v[j].w = (g_opt.perspective && W) ? (float)W : 1.0f;
            if (type == 4) {         /* Saturn BGR555 base colour, modulated, no offset */
                v[j].mul[0] = (uint8_t)clamp255(r + (int)(q->col555 & 0x1f) * 8);
                v[j].mul[1] = (uint8_t)clamp255(g + (int)((q->col555 & 0x3e0) >> 2));
                v[j].mul[2] = (uint8_t)clamp255(b + (int)((q->col555 & 0x7c00) >> 7));
                v[j].add[0] = v[j].add[1] = v[j].add[2] = 0;
            } else if (g_opt.shade == R_SHADE_D3D) {
                v[j].mul[0] = (uint8_t)clamp255(r + 255);
                v[j].mul[1] = (uint8_t)clamp255(g + 255);
                v[j].mul[2] = (uint8_t)clamp255(b + 255);
                v[j].add[0] = v[j].add[1] = v[j].add[2] = 0;
            } else {
                v[j].mul[0] = v[j].mul[1] = v[j].mul[2] = 255;
                v[j].add[0] = (int16_t)clampadd(r); v[j].add[1] = (int16_t)clampadd(g); v[j].add[2] = (int16_t)clampadd(b);
            }
            v[j].mul[3] = trans ? 0x80 : 0xff;
            v[j].add[3] = 1;
        }
        if (t) {
            fm = (q->flags >> HGL_PF_FLIP_SHIFT) & 3;
            set_uv(v, t, g_pages[page].size, g_opt.uv_inset, fm == 1 || fm == 3, fm == 2 || (fm == 3 && g_opt.flip3_both));
        } else {
            float c = 2.0f / g_pages[page].size;
            for (j = 0; j < 4; j++) { v[j].u = c; v[j].v = c; }
        }
        put_batch(page, R_PASS_3D);
        g_qsrc[f->nquads] = (int)g_idx[k]; g_qsig[f->nquads] = (q->flags * 2654435761u) ^ (q->tex * 40503u + 1u) ^ (q->sprite ? 0x80000000u : 0u); g_qtag[f->nquads] = (uint8_t)q->tag; g_qid[f->nquads] = q->id; g_qobj[f->nquads] = q->obj;
        f->nquads++;
        if (q->sprite) f->n_sprite++; else f->n_poly++;
    }
    if (flash) {   /* 0x80ff0000: translucent red over the whole 640x480 screen */
        RVertex *v = &g_vtx[f->nquads * 4];
        int page = white_page(R_PASS_3D), j;
        float c = 2.0f / g_pages[page].size;
        float px[4] = {0, 0, 0, 0}, py[4] = {0, 0, 0, 0};
        px[1] = px[2] = (float)g_opt.view_w; py[2] = py[3] = (float)g_opt.view_h;
        for (j = 0; j < 4; j++) {
            v[j].x = px[j]; v[j].y = py[j]; v[j].u = c; v[j].v = c; v[j].w = 1.0f;
            v[j].mul[0] = 255; v[j].mul[1] = 0; v[j].mul[2] = 0; v[j].mul[3] = 0x80;
            v[j].add[0] = v[j].add[1] = v[j].add[2] = 0; v[j].add[3] = 1;
        }
        put_batch(page, R_PASS_3D);
        g_qsrc[f->nquads] = -1; g_qsig[f->nquads] = 0; g_qtag[f->nquads] = 0; g_qid[f->nquads] = 0; g_qobj[f->nquads] = 0;
        f->nquads++;
    }
    /* software-sprite overlay ("dynamic" textures): priority 3 first, 0 last (front). DDGL adds the
     * colour offset to the palette (FUN_10029ae0); layers 2 and 3 also get the light. */
    for (prio = 3; prio >= 0; prio--) {
        for (i = 0; i < g_nov; i++) {
            const ROver *o = &g_ov[i];
            const RTex *t;
            RVertex *v;
            int fm, j, r, g, b;
            if (o->prio != prio) continue;
            if (o->tex >= HGL_MAX_TEX || !g_tex[o->tex].valid) { g_nskip++; continue; }
            t = &g_tex[o->tex];
            r = o->c[0] + (prio >= 2 ? L[0] : 0);
            b = o->c[1] + (prio >= 2 ? L[1] : 0);
            g = o->c[2] + (prio >= 2 ? L[2] : 0);
            v = &g_vtx[f->nquads * 4];
            {   /* HGL_D3D hands DDGL __ftol'd (truncated) shorts */
                float x0 = o->x0, y0 = o->y0, x1 = o->x1, y1 = o->y1;
                if (g_opt.hud_snap) { x0 = (float)(int)x0; y0 = (float)(int)y0; x1 = (float)(int)x1; y1 = (float)(int)y1; }
                v[0].x = x0; v[0].y = y0;  v[1].x = x1; v[1].y = y0;
                v[2].x = x1; v[2].y = y1;  v[3].x = x0; v[3].y = y1;
            }
            for (j = 0; j < 4; j++) {
                v[j].x += hox; v[j].y += hoy; v[j].w = 1.0f;
                v[j].mul[0] = v[j].mul[1] = v[j].mul[2] = v[j].mul[3] = 255;
                v[j].add[0] = (int16_t)clampadd(r); v[j].add[1] = (int16_t)clampadd(g); v[j].add[2] = (int16_t)clampadd(b);
                v[j].add[3] = (o->flags & HGL_PF_NOKEY) ? 0 : 1;
            }
            fm = (o->flags >> HGL_PF_FLIP_SHIFT) & 3;
            set_uv(v, t, g_pages[t->page].size, 0.0f, fm & 1, (fm & 2) != 0);
            if (g_opt.hud_phase) {   /* DDGL steps u from the left edge of the first pixel */
                float dx = v[1].x - v[0].x, dy = v[3].y - v[0].y;
                float su = dx != 0 ? 0.5f * (g_opt.view_w / 640.0f) * (v[1].u - v[0].u) / dx : 0;
                float sv = dy != 0 ? 0.5f * (g_opt.view_h / 480.0f) * (v[3].v - v[0].v) / dy : 0;
                for (j = 0; j < 4; j++) { v[j].u -= su; v[j].v -= sv; }
            }
            put_batch(t->page, R_PASS_2D);
            g_qtag[f->nquads] = (uint8_t)o->tag; g_qid[f->nquads] = 0; g_qobj[f->nquads] = 0; g_qsrc[f->nquads] = 0x100000 + i; g_qsig[f->nquads] = (o->flags * 2654435761u) ^ ((uint32_t)(int)(o->x1 - o->x0) * 40503u + 7u) ^ ((uint32_t)(int)(o->y1 - o->y0) * 69069u) ^ ((uint32_t)o->prio << 28);   /* size, not texture id: software sprites change texture slot between ticks */
            f->nquads++;
            f->n_overlay++;
        }
    }
    f->n_skipped = g_nskip;
    return f;
}
