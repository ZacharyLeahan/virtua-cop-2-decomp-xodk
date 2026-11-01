/* Polygon pass of the software T&L: per-polygon culling, shading and HGL slot 11 submission.
 * 0x442530 R3d_DrawModel, 0x445dd0 R3d_DrawModelAlt, helpers 0x444240-0x444360.
 * Input: the model's view-space points (3 floats each) and their projections (R3dScreenVert),
 * produced by R3d_TransformVerts. See r3d.h for the FP rules. */
#include "r3d.h"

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
    uint32_t n = obj->flags & 0xfff;
    for (; n != 0; n--, poly++, attr++) {
        HglPoly hp;
        g_polyCount++;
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
    uint8_t *ret = (uint8_t *)__builtin_frame_address(0) + 4;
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
    for (uint32_t n = obj->flags & 0xfff; n != 0; n--, poly++, attr++) {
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
            c = (R3dFrameCall){ (void *)0x442930, 5,
                                { (uint32_t)corners, (uint32_t)poly, (uint32_t)attr, 2, (uint32_t)depthBias } };
            r3d_call_at_sp(base, &c);               /* near-plane subdivision, depth 2 */
        }
    }
}
