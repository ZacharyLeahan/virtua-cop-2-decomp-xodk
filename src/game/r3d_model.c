/* Polygon pass of the software T&L: per-polygon culling, shading and HGL slot 11 submission.
 * 0x442530 R3d_DrawModel, 0x445dd0 R3d_DrawModelAlt, helpers 0x444240-0x444360.
 * Input: the model's view-space points (3 floats each) and their projections (R3dScreenVert),
 * produced by R3d_TransformVerts. See r3d.h for the FP rules. */
#include "r3d.h"
#ifdef VC2_PORT
/* m7-interp: polygon identity for the display-rate interpolation (render.h r_quad_id): (model, its draw count this frame, polygon index).
 * Drawing only: nothing is hashed or verified from it. */
extern uint32_t r_quad_id, r_quad_obj;
uint32_t r_model_base(const void *model);
#define QID_BASE(obj)       uint32_t qid_base = (r_quad_obj = r_model_base(obj))
#define QID_SET(i)          (r_quad_id = qid_base ? ((qid_base ^ ((uint32_t)(i) + 1u) * 0x9e3779b1u) | 1u) : 0u)
#define QID_SUB(i)          (r_quad_id = qid_base ? ((qid_base ^ ((uint32_t)(i) + 1u) * 0x9e3779b1u ^ 0x5bd1e995u) | 1u) : 0u)   /* near-plane sub-quads */
#define QID_END()           (r_quad_id = 0, r_quad_obj = 0)
#else
#define QID_BASE(obj)       (void)0
#define QID_SET(i)          (void)0
#define QID_SUB(i)          (void)0
#define QID_END()           (void)0
#endif

static const double k256 = 256.0;   /* .rdata 0x44de60 */
static const double k03 = 0.3;      /* .rdata 0x44de68 (a double constant: keep it out of long double folding) */

/* Backface test: the polygon normal (rotated into view space) dotted with the view-space position
 * of its first point. Scaled by 256, rounded to float, then to int (round to nearest); facing the
 * camera when that is <= 0. Returns 1 if facing. */
int __cdecl re_R3d_PolyFacing(const void *polyp, const float *view)
{
    const R3dPolygon *poly = polyp;
    float n[3];
    Mat_RotateVector(poly, n);
    const float *v = view + 3 * poly->v[0];
    float d = ((long double)v[2] * n[2] + (long double)v[1] * n[1] + (long double)v[0] * n[0]) * k256;
    return r3d_fistp(d) <= 0;
}

/* Same test for an object (vector at obj+8) against an arbitrary view-space point. */
int __cdecl re_R3d_VecFacing(const void *obj, const float *v)
{
    float n[3];
    Mat_RotateVector(obj, n);
    float d = ((long double)v[1] * n[1] + (long double)v[2] * n[2] + (long double)v[0] * n[0]) * k256;
    return r3d_fistp(d) <= 0;
}

/* Flat shade: the rotated normal dotted with the light direction, times 0.3, truncated.
 * The result becomes the HGL colour offset of all three channels. */
short __cdecl re_R3d_PolyShade(const void *poly)
{
    float n[3];
    Mat_RotateVector(poly, n);
    return (short)r3d_ftol(((long double)n[1] * g_lightDir[1] + (long double)n[2] * g_lightDir[2]
                            + (long double)n[0] * g_lightDir[0]) * k03);
}

/* Cohen-Sutherland style outcode of a projected point against the viewport
 * (1 = left, 2 = right, 4 = below, 8 = above). The sign tests are integer tests on the float bits
 * (anything above 0x80000000 is negative and non-zero). R3d_DrawModel and R3d_DrawModelAlt compare
 * differently against NaN (fcomp operand order), which `alt` reproduces. */
static inline uint32_t outcode(const R3dScreenVert *p, int alt)
{
    uint32_t c = 0;
    if (r3d_fbits(p->y) > 0x80000000u) c = 8;
    else if (alt ? !(g_viewH > p->y) : (p->y >= g_viewH)) c = 4;
    if (alt ? !(g_viewW > p->x) : (p->x >= g_viewW)) c |= 2;
    else if (r3d_fbits(p->x) > 0x80000000u) c |= 1;
    return c;
}

/* Edge (a, b) may cross the viewport: the .rdata table 0x44ddc0[11][11], which is (a & b) == 0
 * for every reachable outcode pair. */
static inline int edge_may_show(uint32_t a, uint32_t b)
{
    return MEM(uint8_t, 0x44ddc0 + a * 11 + b) != 0;
}

/* The polygon is drawn if the centre test passes, else unless every edge is trivially outside. */
static int quad_visible(const R3dScreenVert *q, int alt)
{
    if (R3d_QuadCentreOnScreen(q))
        return 1;
    uint32_t c0 = outcode(&q[0], alt), c1 = outcode(&q[1], alt);
    uint32_t c2 = outcode(&q[2], alt), c3 = outcode(&q[3], alt);
    return edge_may_show(c0, c1) || edge_may_show(c1, c2) || edge_may_show(c2, c3)
        || edge_may_show(c3, c0) || edge_may_show(c0, c2);
}

static void draw_model(const R3dModel *obj, const float *view, const R3dScreenVert *scr, int alt)
{
    const R3dPolygon *poly = (const R3dPolygon *)obj->polys;
    const R3dAttr *attr = (const R3dAttr *)obj->attrs;
    uint32_t n = obj->flags & 0xfff, n0 = n;
    QID_BASE(obj);
    for (; n != 0; n--, poly++, attr++) {
        HglPoly hp;
        g_polyCount++;
        QID_SET(n0 - n);
        if (scr[poly->v[0]].w <= 0 || scr[poly->v[1]].w <= 0 || scr[poly->v[2]].w <= 0 || scr[poly->v[3]].w <= 0)
            continue;
        if ((R3d_PolyFacing(poly, view) | (attr->flagsLo & 0x8000)) == 0)
            continue;                                   /* back face, not double-sided */
        for (int i = 0; i < 4; i++)
            hp.v[i] = *(const HglVtx *)&scr[poly->v[i]];
        if (!quad_visible((const R3dScreenVert *)hp.v, alt))
            continue;
        hp.flags = (uint32_t)attr->flagsHi << 16 | attr->flagsLo;
        hp.tex = attr->tex;
        hp.col555 = attr->col555;
        int32_t shade;
        if (alt || (g_cfgShading != 0 && !(hp.flags & 0x40000000))) {
            shade = R3d_PolyShade(poly);                /* flat shading replaces gouraud */
            hp.flags &= ~HGL_PF_GOURAUD;
        } else {
            shade = 0;
        }
        hp.c[0] = hp.c[2] = hp.c[1] = shade;
        if (hp.flags & HGL_PF_GOURAUD) {
            const int32_t *g = &g_gouraudTable[(attr->gouraud & 0x7ff) * 4];
            hp.g[0] = g[0]; hp.g[1] = g[1]; hp.g[2] = g[2]; hp.g[3] = g[3];
        }
        R3D_HGL_DRAWPOLY(&hp);
    }
    QID_END();
}

/* Shading only when [System] Shading is on and the polygon allows it (attr flag 0x40000000). */
void __cdecl re_R3d_DrawModel(const void *obj, const float *view, void *screen)
{
    draw_model(obj, view, screen, 0);
}

/* Variant used by R3d_DrawObjectAlt: always flat-shaded. */
void __cdecl re_R3d_DrawModelAlt(const void *obj, const float *view, void *screen)
{
    draw_model(obj, view, screen, 1);
}

#ifdef VC2_NCTRACE
#ifdef VC2_PORT
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
static int nc_fd = -1;
static void __attribute__((constructor)) nc_open(void) { const char *p = getenv("VC2_NCTRACE_FILE"); if (p) nc_fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644); }
static void nc_write(const char *b, unsigned n) { if (nc_fd >= 0) { if (write(nc_fd, b, n)) {} } }
#else
#include <windows.h>
static HANDLE nc_fd = INVALID_HANDLE_VALUE;
static void __attribute__((constructor)) nc_open(void) { nc_fd = CreateFileA("Z:\\work\\port-plat\\nctrace.txt", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); }
static void nc_write(const char *b, unsigned n) { DWORD w; if (nc_fd != INVALID_HANDLE_VALUE) WriteFile(nc_fd, b, n, &w, NULL); }
#endif
/* called on the game's private near-clip stack: no printf, hand-made hex */
static void nc_trace_rec(uint32_t tick, int depth, const uint32_t *sub)
{
    char b[16 * 9 + 8]; unsigned n = 0;
    const uint32_t v[2 + 12] = { tick, (uint32_t)(uintptr_t)sub,  sub[0], sub[1], sub[2], sub[3], sub[4], sub[5], sub[6], sub[7], sub[8], sub[9], sub[10], sub[11] };
    for (int i = 0; i < 14; i++) { for (int k = 28; k >= 0; k -= 4) b[n++] = "0123456789abcdef"[v[i] >> k & 15]; b[n++] = ' '; }
    b[n++] = '\n';
    nc_write(b, n);
}
#endif
/* Kinds 1..3 of R3d_DrawObject: models that may cross the near plane (0x443c90).
 * Points are transformed and projected as in R3d_TransformVerts. A polygon with all four points in
 * front of the near plane goes the R3d_DrawModel way (visibility first, then the backface test; no
 * gouraud table copy). A polygon with some points behind goes to the recursive subdivider 0x442930
 * with its four view-space corners; one with none in front is dropped.
 *
 * Frame layout is load-bearing (see R3d_DrawObject and docs/decomp-r3d.md): 0x442930 reads stale
 * stack, and the HglPoly of the gouraud case is sent with its g[] words never written, so its stack
 * bytes are hashed. So the buffers, the HglPoly and the subdivider's corner array live at their
 * original offsets from the original stack pointer `base`, and every call is made at `base`. */
void __cdecl re_R3d_DrawModelNearClip(const void *objp, int depthBias)
{
    const R3dModel *obj = objp;
#if defined(VC2_WASM) || defined(VC2_PORTNC) /* wasm-stale: PORTNC too */   /* web-opt: buffers inside our frame (see re_R3d_DrawObject): callee frames must not overwrite view/scr/hp */
    uint8_t area[0x3d00] __attribute__((aligned(16)));
    uint8_t *ret = area + 0x3cf8;
#else
    uint8_t *ret = (uint8_t *)__builtin_frame_address(0) + 4;
#endif
    uint8_t *base = ret - 0x3cf8;                         /* esp after the original's 4 pushes */
    float *view = (float *)(base + 0xd0);                 /* 3 floats per point */
    R3dScreenVert *scr = (R3dScreenVert *)(base + 0x1a98);
    float *corners = (float *)(base + 0x24);              /* 4 view-space corners for 0x442930 */
    HglPoly *hp = (HglPoly *)(base + 0x54);               /* hp->v[] doubles as the projected quad */
    R3dFrameCall c;
    r3d_probe_stack(ret, base);

    const float *p = obj->points;
    for (uint32_t n = obj->nPoints, i = 0; i < n; i++, p += 3) {
        const float *m = g_matTop;
        float *v = view + 3 * i;
        v[0] = (long double)m[0] * p[0] + m[9] + (long double)m[3] * p[1] + (long double)m[6] * p[2];
        v[1] = (long double)m[1] * p[0] + m[10] + (long double)m[4] * p[1] + (long double)m[7] * p[2];
        v[2] = (long double)m[2] * p[0] + m[11] + (long double)m[5] * p[1] + (long double)m[8] * p[2];
        c = (R3dFrameCall){ (void *)VA_R3d_ProjectVertex, 3, { (uint32_t)v, (uint32_t)&scr[i], (uint32_t)depthBias } };
        r3d_call_at_sp(base, &c);
    }

    const R3dPolygon *poly = (const R3dPolygon *)obj->polys;
    const R3dAttr *attr = (const R3dAttr *)obj->attrs;
    QID_BASE(obj);
    uint32_t n0 = obj->flags & 0xfff;
    for (uint32_t n = n0; n != 0; n--, poly++, attr++) {
        QID_SET(n0 - n);
        for (int i = 0; i < 4; i++)
            hp->v[i] = *(const HglVtx *)&scr[poly->v[i]];
        int inFront = (hp->v[0].w > 0) + (hp->v[1].w > 0) + (hp->v[2].w > 0) + (hp->v[3].w > 0);
        if (inFront == 4) {
            c = (R3dFrameCall){ (void *)VA_R3d_QuadCentreOnScreen, 1, { (uint32_t)hp->v } };
            int visible = r3d_call_at_sp(base, &c) != 0;
            if (!visible) {
                const R3dScreenVert *q = (const R3dScreenVert *)hp->v;
                uint32_t c0 = outcode(&q[0], 0), c1 = outcode(&q[1], 0);
                uint32_t c2 = outcode(&q[2], 0), c3 = outcode(&q[3], 0);
                visible = edge_may_show(c0, c1) || edge_may_show(c1, c2) || edge_may_show(c2, c3)
                       || edge_may_show(c3, c0) || edge_may_show(c0, c2);
            }
            if (!visible)
                continue;
            c = (R3dFrameCall){ (void *)VA_R3d_PolyFacing, 2, { (uint32_t)poly, (uint32_t)view } };
            if (r3d_call_at_sp(base, &c) == 0 && !(attr->flagsLo & 0x8000))
                continue;
            hp->flags = (uint32_t)attr->flagsHi << 16 | attr->flagsLo;
            hp->tex = attr->tex;
            hp->col555 = attr->col555;
            int32_t shade = 0;
            if (g_cfgShading != 0 && !(hp->flags & 0x40000000)) {
                c = (R3dFrameCall){ (void *)VA_R3d_PolyShade, 1, { (uint32_t)poly } };
                shade = (int16_t)r3d_call_at_sp(base, &c);
                hp->flags &= ~HGL_PF_GOURAUD;
            }
            hp->c[0] = hp->c[2] = hp->c[1] = shade;
            c = (R3dFrameCall){ MEM(void *, VA_g_hgl_DrawPoly), 1, { (uint32_t)hp } };
            r3d_call_at_sp(base, &c);               /* HGL slot 11 (stdcall) */
        } else if (inFront != 0) {
            for (int i = 0; i < 4; i++) {
                const uint32_t *src = (const uint32_t *)(view + 3 * poly->v[i]);
                uint32_t *dst = (uint32_t *)(corners + 3 * i);
                dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
            }
            QID_SUB(n0 - n);
            c = (R3dFrameCall){ (void *)0x442930, 5,
                                { (uint32_t)corners, (uint32_t)poly, (uint32_t)attr, 2, (uint32_t)depthBias } };
            r3d_call_at_sp(base, &c);               /* near-plane subdivision, depth 2 */
        }
    }
    QID_END();
}

/* 0x442930 R3d_NearClipSubdivide(corners, poly, attr, depth, depthBias): recursive split of a quad
 * that crosses the near plane. Depth doubles per level (2 from R3d_DrawModelNearClip); above 0x20 it
 * returns. It builds 11 view-space points (the corners and edge/diagonal midpoints, 0.5 * (a + b)),
 * projects each (R3d_ProjectVertex) and handles four sub-quads in turn:
 *   Q1 = points {0,1,2,3}, Q2 = {1,4,5,6}, Q3 = {3,6,7,8}, Q4 = {2,5,9,10}
 * (0 = c0, 1 = m01, 2 = m02, 3 = m03, 4 = c1, 5 = m12, 6 = m13, 7 = m23, 8 = c3, 9 = c2, 10 = m23).
 * A sub-quad with all four points in front goes the R3d_DrawModelAlt way (centre test, else the
 * outcode edge table; fcomp order as in the Alt variant), then R3d_VecFacing on its first view
 * point, then slot 11 with the flat shade computed once per call. One with some point in front
 * recurses with the 12-float corner array at [esp+0x8c].
 *
 * ORIGINAL BUG, reproduced: the array at [esp+0x8c] is filled with the sub-quad's view points only
 * for Q2..Q4 (and Q1's facing test uses point 0 directly), but Q1's recursion passes it too. So Q1's
 * recursion reads whatever the stack held there: the previous call at the same depth (its Q4 corners),
 * or junk from deeper calls (HGL, etc.). It cannot be pinned without changing the draw stream (a
 * frame-size change in R3d_DrawObject moved one kind-1 object's polygons at stage-1 tick 432).
 * So this replacement is frame-exact instead of emulating: an asm entry builds the original's frame
 * (sub esp,0x1e0 and the same four register pushes, so even the saved-register slots match), then
 * runs the C body on a private stack. The body writes every local at its original [F+off] address in
 * the original order, and makes every call at the original esp F (r3d_call_at_sp). The stack bytes
 * below the caller then evolve exactly as with the original, apart from return-address slots and the
 * registers pushed by a nested level (neither is in any [esp+0x8c] window of this call tree).
 * The quad's c[3] dword (F+0x68) and the HglPoly g[] words are never written, as in the original. */
void __cdecl r3d_nc_body(uint8_t *F);
static uint8_t r3d_nc_stack[0x10000] __attribute__((aligned(16)));
uint8_t *r3d_nc_top = r3d_nc_stack + sizeof r3d_nc_stack;      /* 4 KB of private stack per level */
#if defined(VC2_WASM) || defined(VC2_PORTNC) || defined(VC2_PORTNC2)
/* wasm: no machine stack to rebuild; the body gets a zeroed 0x210-byte frame with the five arguments at the original offsets (+0x1f4..). */
void __cdecl re_R3d_NearClipSubdivide(const float *cn, const void *poly, const void *attr, int32_t depth, int32_t bias)
{
    /* wasm-render: one persistent frame per recursion level, not cleared between calls (the original's stack slots keep the previous call's
     * values: Q1's corner array holds the previous call's Q4 corners, hp/scr words their old values). A fresh zeroed frame per call made the
     * recursion differ from the original (junk/NaN polygons at tick 962). */
    static uint8_t frames[48][0x210] __attribute__((aligned(16)));
    static int level;
    uint8_t *frame = frames[level < 47 ? level : 47];
    level++;
    *(const float **)(frame + 0x1f4) = cn; *(const void **)(frame + 0x1f8) = poly; *(const void **)(frame + 0x1fc) = attr;
    *(int32_t *)(frame + 0x200) = depth; *(int32_t *)(frame + 0x204) = bias;
    r3d_nc_body(frame);
    level--;
}
#else
__asm__(
    ".text\n"
    ".globl _re_R3d_NearClipSubdivide\n"
    "_re_R3d_NearClipSubdivide:\n\t"
    "subl $0x1e0, %esp\n\t"                 /* the original prologue: same frame, same pushes */
    "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\t"
    "movl %esp, %ecx\n\t"                   /* F */
    "movl _r3d_nc_top, %esp\n\t"
    "pushl _r3d_nc_top\n\t"
    "pushl %ecx\n\t"
    "leal -0x1000(%esp), %eax\n\t"
    "movl %eax, _r3d_nc_top\n\t"
    "pushl %ecx\n\t"
    "call _r3d_nc_body\n\t"
    "addl $4, %esp\n\t"
    "popl %ecx\n\t"
    "popl _r3d_nc_top\n\t"
    "movl %ecx, %esp\n\t"
    "popl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\t"
    "addl $0x1e0, %esp\n\t"
    "ret\n");
#endif

static inline void nc_copy3(void *dst, const void *src)
{
    uint32_t *d = dst; const uint32_t *s = src;
    d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
}

void __cdecl r3d_nc_body(uint8_t *F)
{
    const float *cn = *(const float **)(F + 0x1f4);
    const void *poly = *(const void **)(F + 0x1f8);
    const R3dAttr *attr = *(const R3dAttr **)(F + 0x1fc);
    int32_t depth = *(int32_t *)(F + 0x200), bias = *(int32_t *)(F + 0x204);
    if (depth > 0x20)
        return;
    HglPoly *hp = (HglPoly *)(F + 0x10);
    float *sub = (float *)(F + 0x8c);                      /* 4 x 3 floats, the recursion's corners */
    float *view = (float *)(F + 0xbc);                     /* 11 x 3 floats */
    R3dScreenVert *scr = (R3dScreenVert *)(F + 0x140);     /* 11 x 16 bytes */
    const float half = MEM(float, 0x44de54);               /* 0.5f */
    /* point k: corner index (copy) or the midpoint of two corners */
    static const int8_t pa[11] = { 0, 0, 0, 0, 1, 2, 3, 3, 3, 2, 3 };
    static const int8_t pb[11] = { -1, 1, 2, 3, -1, 1, 1, 2, -1, -1, 2 };
    static const uint8_t quad[4][4] = { { 0, 1, 2, 3 }, { 1, 4, 5, 6 }, { 3, 6, 7, 8 }, { 2, 5, 9, 10 } };
    R3dFrameCall c;

    for (int k = 0; k < 11; k++) {
        float *v = view + 3 * k;
        const float *a = cn + 3 * pa[k];
        if (pb[k] < 0) {
            nc_copy3(v, a);
        } else {
            const float *b = cn + 3 * pb[k];
            v[0] = ((long double)a[0] + b[0]) * half;
            v[1] = ((long double)a[1] + b[1]) * half;
            v[2] = ((long double)a[2] + b[2]) * half;
        }
        c = (R3dFrameCall){ (void *)VA_R3d_ProjectVertex, 3, { (uint32_t)v, (uint32_t)&scr[k], (uint32_t)bias } };
        r3d_call_at_sp(F, &c);
    }

    int32_t shade = 0;
    for (int q = 0; q < 4; q++) {
        for (int i = 0; i < 4; i++)
            hp->v[i] = *(const HglVtx *)&scr[quad[q][i]];
        if (q == 0) {
            hp->flags = (uint32_t)attr->flagsHi << 16 | attr->flagsLo;
            hp->tex = attr->tex;
            hp->col555 = attr->col555;
            if (g_cfgShading != 0 && !(hp->flags & 0x40000000)) {
                c = (R3dFrameCall){ (void *)VA_R3d_PolyShade, 1, { (uint32_t)poly } };
                shade = (int16_t)r3d_call_at_sp(F, &c);
            }
        }
#if defined(VC2_WASM) || defined(VC2_PORTNC) || defined(VC2_PORTNC3)
        /* wasm-b2: no persistent private stack to reproduce the original bug (Q1's recursion reading stale stack): give Q1 its own corners
         * too (the evident intent). The zeroed frame made every Q1 recursion degenerate and dropped most near-plane ground polygons. */
        if (1)
#else
        else
#endif
        {
            for (int i = 0; i < 4; i++)
                nc_copy3(sub + 3 * i, view + 3 * quad[q][i]);
        }
        int inFront = (hp->v[0].w > 0) + (hp->v[1].w > 0) + (hp->v[2].w > 0) + (hp->v[3].w > 0);
        if (inFront == 4) {
            c = (R3dFrameCall){ (void *)VA_R3d_QuadCentreOnScreen, 1, { (uint32_t)hp->v } };
            int visible = r3d_call_at_sp(F, &c) != 0;
            if (!visible) {
                const R3dScreenVert *s = (const R3dScreenVert *)hp->v;
                uint32_t c0 = outcode(&s[0], 1), c1 = outcode(&s[1], 1);
                uint32_t c2 = outcode(&s[2], 1), c3 = outcode(&s[3], 1);
                visible = edge_may_show(c0, c1) || edge_may_show(c1, c2) || edge_may_show(c2, c3)
                       || edge_may_show(c3, c0) || edge_may_show(c0, c2);
            }
            if (!visible)
                continue;
            c = (R3dFrameCall){ (void *)VA_R3d_VecFacing, 2, { (uint32_t)poly, (uint32_t)(q == 0 ? view : sub) } };
            if (r3d_call_at_sp(F, &c) == 0 && !(attr->flagsLo & 0x8000))
                continue;
            hp->c[0] = hp->c[2] = hp->c[1] = shade;
            c = (R3dFrameCall){ MEM(void *, VA_g_hgl_DrawPoly), 1, { (uint32_t)hp } };
            r3d_call_at_sp(F, &c);                  /* HGL slot 11 (stdcall) */
        } else if (inFront != 0) {
#ifdef VC2_NCTRACE   /* debug only (not defined in any shipped build): log the stale corner array a Q1 recursion reads */
            if (q == 0) { extern uint32_t g_reTick; nc_trace_rec(g_reTick, (int)depth, (const uint32_t *)sub); }
#endif
#ifdef VC2_PORT      /* port replay: the array is uninitialised stack; replay mode substitutes the value the Wine run saw (core_replay.c, docs/port.md) */
            if (q == 0) { extern void port_nc_residue(uint32_t *sub12); port_nc_residue((uint32_t *)sub); }
#endif
            c = (R3dFrameCall){ (void *)VA_R3d_NearClipSubdivide, 5,
                                { (uint32_t)sub, (uint32_t)poly, (uint32_t)attr, (uint32_t)(depth * 2), (uint32_t)bias } };
            r3d_call_at_sp(F, &c);                  /* Q1: sub[] not written yet (original bug) */
        }
    }
}
