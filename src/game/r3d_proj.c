/* Projection state and the per-vertex transform/projection, 0x442060-0x442530 and 0x445bb0.
 * SGL names in comments: slPerspective, slWindow, slZdspLevel. See r3d.h for the FP rules. */
#include "r3d.h"

/* Focal lengths from the perspective angle: inv = 1/tan(fov/2), with fov/2 as a binary angle. */
static void update_focal(short half)
{
    float s = Math_SinLut(half);
    long double t = s / Math_CosLut(half);
    long double hw = (long double)(uint16_t)g_winHalfW;
    long double inv = 1.0f / t;
    g_focalHalfW = hw * inv;
    g_projScaleX = g_viewHalfW * inv;
    g_projScaleY = inv * g_viewHalfH * 1.5f;
    g_focal = g_focalHalfW;
    Gfx_SetZDisplayLevel(g_zDisplayLevel);
}

void __cdecl re_Gfx_SetPerspective(short fov)
{
    g_fov = fov;
    update_focal(fov >> 1);
}

/* Called every tick from Gfx_UpdateViewport after the HGL viewport (g_viewHalfW/H) is refreshed. */
void __cdecl re_Gfx_UpdateProjection(void)
{
    update_focal(g_fov >> 1);
    g_scrCenterX = (int16_t)r3d_ftol(g_viewHalfW);
    g_scrCenterY = (int16_t)r3d_ftol(g_viewHalfH);
}

/* slWindow(left, top, right, bottom, zlimit, cx, cy). The PC port ignores everything but zlimit;
 * each call moves to the next priority layer (the HGL w word's top bits), so later windows draw on top. */
void __cdecl re_Gfx_SetWindow(short left, short top, short right, short bottom, short zlimit, short cx, short cy)
{
    (void)left; (void)top; (void)right; (void)bottom; (void)cx; (void)cy;
    g_priorityBase -= 0x40000;
    g_farZ = (long double)zlimit + g_nearZ;
    g_scrCenterX = (int16_t)r3d_ftol(g_viewHalfW);
    g_scrCenterY = (int16_t)r3d_ftol(g_viewHalfH);
}

/* slZdspLevel: near plane at 1/2, 1/4 or 1/8 of the focal length (anything else = 1/2). */
void __cdecl re_Gfx_SetZDisplayLevel(short level)
{
    float k;
    g_zDisplayLevel = level;
    switch ((uint16_t)level) {
    case 2:  k = 0.25f; break;
    case 3:  k = 0.125f; break;
    default: k = 0.5f; break;
    }
    g_nearZ = g_focalHalfW * k;
    g_nearZx = g_projScaleX * k;
}

/* Model points -> view space with the current matrix, then projected. The model header has the
 * point table at +0 and the point count (u16) at +0xc. view: 3 floats per point, screen: 16 bytes. */
void __cdecl re_R3d_TransformVerts(const void *model, float *view, void *screen, int depthBias)
{
    const R3dModel *mdl = model;
    const float *p = mdl->points;
    R3dScreenVert *out = screen;
    uint32_t n = mdl->nPoints;
    while (n--) {
        const float *m = g_matTop;
        /* ((m_j*x + t_j) + m_3+j*y) + m_6+j*z */
        view[0] = (long double)m[0] * p[0] + m[9] + (long double)m[3] * p[1] + (long double)m[6] * p[2];
        view[1] = (long double)m[1] * p[0] + m[10] + (long double)m[4] * p[1] + (long double)m[7] * p[2];
        view[2] = (long double)m[2] * p[0] + m[11] + (long double)m[5] * p[1] + (long double)m[8] * p[2];
        p += 3;
        R3d_ProjectVertex(view, out, depthBias);
        out++;
        view += 3;
    }
}

/* Saturn leftover: treats the raw dwords x0, depth0, x1, depth1 of a projected quad as packed
 * 16-bit pairs, averages them and tests the result against the screen size. Returns 1 if inside. */
int __cdecl re_R3d_QuadCentreOnScreen(const void *quad)
{
    const uint32_t *q = quad;
    uint32_t a = ((q[0] + q[4]) >> 1) & 0x7fff7fff;
    uint32_t b = ((q[2] + q[6]) >> 1) & 0x7fff7fff;
    uint32_t c = ((a + b) >> 1) & 0x3fff3fff;
    if (c < ((uint32_t)g_scrHeight << 16) && (c & 0xffff) < g_scrWidth)
        return 1;
    return 0;
}

/* Clamp a projected offset to +-10000.0, comparing the float bit patterns as the original does. */
static inline float clamp10000(float v)
{
    uint32_t b = r3d_fbits(v);
    if (b > 0xc61c4000u) return r3d_bitsf(0xc61c4000u);
    if ((int32_t)b > 0x461c4000) return r3d_bitsf(0x461c4000u);
    return v;
}

/* View-space point -> screen. Behind the near plane: centre of the screen, depth 0, w 0 (the
 * polygon code rejects w <= 0). Far points (z > 32767) get a fixed depth word bias + 0x3fff8. */
void __cdecl re_R3d_ProjectVertex(const float *v, void *outp, int depthBias)
{
    R3dScreenVert *out = outp;
    float sx, sy;
    if (!(v[2] >= g_nearZ)) {
        sy = 0; sx = 0;
        ((uint32_t *)out)[2] = 0;
        out->w = 0;
    } else if ((int32_t)r3d_fbits(v[2]) > 0x46fffe00) {
        long double inv = 1.0L / v[2];
        out->w = depthBias + 0x3fff8;
        out->depth = (long double)out->w;
        sy = v[1] * (long double)g_projScaleY * inv;
        sx = v[0] * (long double)g_projScaleX * inv;
    } else {
        long double inv = 1.0L / v[2];
        long double d = v[2] * (long double)g_depthScale + (long double)depthBias;
        out->depth = d;
        out->w = r3d_fistp(d);
        sy = v[1] * (long double)g_projScaleY * inv;
        sx = v[0] * (long double)g_projScaleX * inv;
    }
    sx = clamp10000(sx);
    sy = clamp10000(sy);
    out->x = (long double)g_scrCenterX + sx;
    out->y = (long double)g_scrCenterY + sy;
}

/* Per-object draw entry. obj->flags >> 14 picks the kind: 0 = polygon model (transform all points,
 * then the polygon pass), 1..3 = models that may cross the near plane, drawn by R3d_DrawModelNearClip
 * (0x443c90, which subdivides through 0x442930) on priority sub-layers.
 *
 * Stack layout is load-bearing here. The original keeps a 0x36b0-byte frame: the projected points
 * at [ret-0x36b0], the view-space points at [ret-0x1770]. 0x442930's first recursive call passes a
 * 12-float quad it has not written yet (an original bug: the array is filled only for the later
 * quadrants), so the output of R3d_DrawModelNearClip depends on stale stack bytes at a fixed depth below
 * this frame. To keep that garbage identical, every call is made with the original esp and the
 * buffers live at their original addresses; our own frame stays small (above the buffers). */
void __cdecl re_R3d_DrawObject(const void *objp)
{
    const R3dModel *obj = objp;
#if defined(VC2_WASM) || defined(VC2_PORTNC)   /* wasm-stale: PORTNC (plain calls on the real stack) needs it too */
  /* web-opt: the buffers must be INSIDE our frame. Below the frame address they are free stack, which the callees' frames (shadow stack) overwrite:
                   * junk vertices after the first DrawPoly of a model, different at every optimisation level. */
    uint8_t area[0x36c0] __attribute__((aligned(16)));
    uint8_t *ret = area + 0x36b8;
#else
    uint8_t *ret = (uint8_t *)__builtin_frame_address(0) + 4;   /* where our return address is */
#endif
    uint8_t *sp = ret - 0x36b4;                                  /* original esp after `push esi` */
    float *view = (float *)(ret - 0x1770);                       /* 5996 bytes */
    R3dScreenVert *screen = (R3dScreenVert *)(ret - 0x36b0);     /* 8000 bytes */
    R3dFrameCall c;
    if (obj == 0 || g_skipDraw != 0)
        return;
    r3d_probe_stack(ret, sp);
    switch (obj->flags >> 14) {
    case 0:
        c = (R3dFrameCall){ (void *)VA_R3d_TransformVerts, 4,
                            { (uint32_t)obj, (uint32_t)view, (uint32_t)screen, (uint32_t)g_priorityBase } };
        r3d_call_at_sp(sp, &c);                     /* R3d_TransformVerts(obj, view, screen, g_priorityBase) */
        c = (R3dFrameCall){ (void *)VA_R3d_DrawModel, 3, { (uint32_t)obj, (uint32_t)view, (uint32_t)screen } };
        r3d_call_at_sp(sp, &c);                     /* R3d_DrawModel(obj, view, screen) */
        break;
    case 1: case 2: case 3:
        c = (R3dFrameCall){ (void *)VA_R3d_DrawModelNearClip, 2,
                            { (uint32_t)obj, (uint32_t)(g_priorityBase + (obj->flags >> 14) * 0x100000) } };
        r3d_call_at_sp(sp, &c);                     /* R3d_DrawModelNearClip(obj, g_priorityBase + kind * 0x100000) */
        break;
    }
}

void __cdecl re_R3d_DrawObjectAlt(const void *obj)
{
    float view[4499];                 /* 17996 bytes */
    R3dScreenVert screen[1500];       /* 24000 bytes */
    if (obj == 0 || g_skipDraw != 0)
        return;
    R3d_TransformVerts(obj, view, screen, g_priorityBase);
    R3d_DrawModelAlt(obj, view, screen);
}

/* 0x445cd0 Gfx_SetBackColor(r, g, b): HGL slot 13 (stdcall) with a 4-dword block {r, b, g, ?}
 * (sign-extended shorts, in the HGL R, B, G order). The 4th dword is never written, as in the
 * original (drawhash hashes only the first 3). */
void __cdecl re_Gfx_SetBackColor(int16_t r, int16_t g, int16_t b)
{
    int32_t c[4];
    c[1] = b;
    c[2] = g;
    c[0] = r;
    typedef uint32_t (__stdcall *HglFn)(void *);
    MEM(HglFn, VA_g_hgl_SetBackColor)(c);   /* HGL slot 13 */
}
