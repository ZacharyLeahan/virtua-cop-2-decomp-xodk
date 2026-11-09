/* 2D submission helpers at the end of the 3D pipeline, 0x4459d0-0x445dd0.
 * Rectangles come in normalised 640x480 units: x * g_viewW / 640, y * g_viewH / 480 (the
 * constants are the floats 1/640 and 1/480, multiplied after the viewport size).
 * See r3d.h for the FP rules. */
#include <string.h>
#include "r3d.h"

static const float k1_640 = 1.0f / 640.0f;   /* .rdata 0x44de84 */
static const float k1_480 = 1.0f / 480.0f;   /* .rdata 0x44de88 */
static const float k352 = 352.0f;            /* .rdata 0x44de90: Saturn screen width */
static const float k240 = 240.0f;            /* .rdata 0x44de94 */
#define K1_352 r3d_bitsf(0x3b3a2e65u)        /* .rdata 0x44de70: 0.0028409 (not quite 1/352) */
#define K1_240 r3d_bitsf(0x3b8887f9u)        /* .rdata 0x44de74: 0.0041666 */

/* Header fields of a sprite/poly from a 4 x u16 attribute block {flagsLo, tex, flagsHi, col555}. */
static inline uint32_t attr_flags(const uint16_t *a) { return (uint32_t)a[2] << 16 | a[0]; }

/* HGL slot 12 (stdcall), called so that it returns through the original Gfx_DrawSprite epilogue
 * at 0x445aa3 (`pop esi; add esp, 0x84; ret`), which then returns here.
 * Harness shim: drawhash.c identifies the sprite builder by the slot call's return address (the
 * builders leave different fields uninitialised) and mixes it into the hash, so a direct call from
 * our DLL would hash differently although the sprite is identical. Remove once drawhash lets a
 * replacement name its builder. */
static void hgl_draw_sprite_as_445aa3(HglSprite *spr)
{
    void *fn = MEM(void *, VA_g_hgl_DrawSprite);
#ifdef VC2_PORT
    { extern uint32_t g_port_spr_ra; g_port_spr_ra = 0x445aa3; ((int (__stdcall *)(HglSprite *))fn)(spr); g_port_spr_ra = 0; }   /* port-replay: tells the draw-hash wrapper which builder called */   /* native port: no exe epilogue to return through (drawhash shim is harness-only) */
    return;
#endif
#ifndef VC2_PORT
    __asm__ volatile(
        "push $1f\n\t"
        "sub $0x84, %%esp\n\t"
        "push %%esi\n\t"
        "push %0\n\t"
        "push $0x445aa3\n\t"
        "jmp *%1\n"
        "1:"
        : : "r"(spr), "r"(fn) : "eax", "ecx", "edx", "memory", "cc");
#endif
}

/* Same through the epilogue of 0x445820 at 0x4458f3 (`pop esi; pop ebx; add esp, 0x84; ret`). */
static void hgl_draw_sprite_as_4458f3(HglSprite *spr)
{
    void *fn = MEM(void *, VA_g_hgl_DrawSprite);
#ifdef VC2_PORT
    { extern uint32_t g_port_spr_ra; g_port_spr_ra = 0x4458f3; ((int (__stdcall *)(HglSprite *))fn)(spr); g_port_spr_ra = 0; }   /* port-replay: tells the draw-hash wrapper which builder called */   /* native port: no exe epilogue to return through (drawhash shim is harness-only) */
    return;
#endif
#ifndef VC2_PORT
    __asm__ volatile(
        "push $1f\n\t"
        "sub $0x84, %%esp\n\t"
        "push %%ebx\n\t"
        "push %%esi\n\t"
        "push %0\n\t"
        "push $0x4458f3\n\t"
        "jmp *%1\n"
        "1:"
        : : "r"(spr), "r"(fn) : "eax", "ecx", "edx", "memory", "cc");
#endif
}

/* Screen sprite: rect = {x0, y0, x1, y1} in 640x480 units, w = HGL depth word (for a dynamic
 * texture: the software-sprite layer). Only the fields below are written; the rest of the
 * block is never read by the plug-ins (the original leaves them as stack garbage). */
void __cdecl re_Gfx_DrawSprite(const float *rect, const uint16_t *attr, int32_t w)
{
    HglSprite s;
    s.x0 = rect[0] * (long double)g_viewW * k1_640;
    s.y1 = rect[3] * (long double)g_viewH * k1_480;
    s.y0 = rect[1] * (long double)g_viewH * k1_480;
    s.x1 = rect[2] * (long double)g_viewW * k1_640;
    s.w1 = s.w0 = w;
    s.fdepth1 = s.fdepth0 = (long double)(uint32_t)w;
    s.flags = (attr_flags(attr) & ~6u) | 1;      /* always type 1 (flat), textured */
    s.tex = attr[1];
    s.col555 = attr[3];
    s.c[0] = s.c[2] = s.c[1] = 0;
    hgl_draw_sprite_as_445aa3(&s);
}

/* The same rectangle as a 3D quad through slot 11 (sorted with the polygons). Corners in
 * perimeter order (x0,y0) (x1,y0) (x1,y1) (x0,y1), all at depth word w. */
void __cdecl re_Gfx_DrawRectPoly(const float *rect, const uint16_t *attr, int32_t w)
{
    HglPoly p;
    float x0 = rect[0] * (long double)g_viewW * k1_640;
    float x1 = rect[2] * (long double)g_viewW * k1_640;
    float y1 = rect[3] * (long double)g_viewH * k1_480;
    float y0 = rect[1] * (long double)g_viewH * k1_480;
    p.v[0].x = x0; p.v[0].y = y0;
    p.v[1].x = x1; p.v[1].y = y0;
    p.v[2].x = x1; p.v[2].y = y1;
    p.v[3].x = x0; p.v[3].y = y1;
    p.v[3].w = p.v[2].w = p.v[1].w = p.v[0].w = w;
    float d = (long double)(uint32_t)w;
    memcpy(&p.v[3].extra, &d, 4); memcpy(&p.v[2].extra, &d, 4);
    memcpy(&p.v[1].extra, &d, 4); memcpy(&p.v[0].extra, &d, 4);
    p.flags = attr_flags(attr);
    p.tex = attr[1];
    p.col555 = attr[3];
    p.c[0] = p.c[2] = p.c[1] = 0;
    R3D_HGL_DRAWPOLY(&p);
}

/* Model-space point -> Saturn-screen coordinates (352x240), with the current matrix and the
 * normal projection (depth bias 0). Used to place 2D effects on 3D positions. */
void __cdecl re_R3d_ProjectToSaturn(const float *p, float *out)
{
    const float *m = g_matTop;
    float view[3];
    R3dScreenVert sv;
    view[0] = (long double)m[0] * p[0] + m[9] + (long double)m[3] * p[1] + (long double)m[6] * p[2];
    view[1] = (long double)m[1] * p[0] + m[10] + (long double)m[4] * p[1] + (long double)m[7] * p[2];
    view[2] = (long double)m[2] * p[0] + m[11] + (long double)m[5] * p[1] + (long double)m[8] * p[2];
    R3d_ProjectVertex(view, &sv, 0);
    out[0] = sv.x / (long double)g_viewW * k352;
    out[1] = sv.y / (long double)g_viewH * k240;
}

/* Quad given in Saturn-screen units (352x240, centred): q = {x0, y0, z, -, x1, y1, x2, y2, x3, y3}.
 * Depth word from z: z + priority layer when z <= g_farZ, else g_farZ alone (pushed behind). */
void __cdecl re_Gfx_DrawSaturnQuad(const float *q, const uint16_t *attr)
{
    HglPoly p;
    long double cx = (long double)g_scrCenterX, cy = (long double)g_scrCenterY;
    static const uint8_t xy[4] = { 0, 4, 6, 8 };
    for (int i = 0; i < 4; i++) {
        p.v[i].x = q[xy[i]] * (long double)g_viewW * K1_352 + cx;
        p.v[i].y = q[xy[i] + 1] * (long double)g_viewH * K1_240 + cy;
    }
    int32_t w;
    if (!(q[2] > g_farZ))
        w = r3d_ftol(q[2]) + g_priorityBase;
    else
        w = r3d_ftol(g_farZ);
    p.v[3].w = p.v[2].w = p.v[1].w = p.v[0].w = w;
    float d = (long double)w;
    memcpy(&p.v[3].extra, &d, 4); memcpy(&p.v[2].extra, &d, 4);
    memcpy(&p.v[1].extra, &d, 4); memcpy(&p.v[0].extra, &d, 4);
    p.flags = attr_flags(attr);
    p.tex = attr[1];
    p.col555 = attr[3];
    p.c[0] = p.c[2] = p.c[1] = 0;
    R3D_HGL_DRAWPOLY(&p);
}

/* Rectangle in Saturn-screen units {x0, y0, x1, y1} (not centred): a flat sprite (slot 12) when the
 * attribute type is 1, else a 4-vertex poly (slot 11). w = depth word. */
void __cdecl re_Gfx_DrawSaturnRect(const float *r, const uint16_t *attr, uint32_t w)
{
    float x0 = r[0] * (long double)g_viewW * K1_352;
    float y0 = r[1] * (long double)g_viewH * K1_240;
    float x1 = r[2] * (long double)g_viewW * K1_352;
    float y1 = r[3] * (long double)g_viewH * K1_240;
    float d = (long double)w;
    if ((attr[0] & 7) == 1) {
        HglSprite s;
        s.x0 = x0; s.y0 = y0; s.x1 = x1; s.y1 = y1;
        s.w1 = s.w0 = (int32_t)w;
        s.fdepth1 = s.fdepth0 = d;
        s.flags = attr_flags(attr);
        s.tex = attr[1];
        s.col555 = attr[3];
        s.c[0] = s.c[2] = s.c[1] = 0;
        hgl_draw_sprite_as_4458f3(&s);
        return;
    }
    HglPoly p;
    p.v[0].x = x0; p.v[0].y = y0;
    p.v[1].x = x1; p.v[1].y = y0;
    p.v[2].x = x1; p.v[2].y = y1;
    p.v[3].x = x0; p.v[3].y = y1;
    p.v[3].w = p.v[2].w = p.v[1].w = p.v[0].w = (int32_t)w;
    memcpy(&p.v[3].extra, &d, 4); memcpy(&p.v[2].extra, &d, 4);
    memcpy(&p.v[1].extra, &d, 4); memcpy(&p.v[0].extra, &d, 4);
    p.flags = attr_flags(attr);
    p.tex = attr[1];
    p.col555 = attr[3];
    p.c[0] = p.c[2] = p.c[1] = 0;
    R3D_HGL_DRAWPOLY(&p);
}

/* HUD sprite helpers, 0x404090-0x4041a2, around Gfx_DrawSpriteRot (0x444360, still original).
 * Positions are integer Saturn screen units; the sprite sits just in front of the focal plane. */
void __cdecl re_Hud_DrawSpriteAt(int16_t x, int16_t y, const void *spr)
{
    static const float one = 1.0f;                      /* .rdata 0x44d130 */
    float pos[4];
    long double z = (long double)g_focal + one;
    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 1.0f;
    if (spr == (const void *)0x4616b0)                  /* this one sprite is drawn at 1/6 scale */
        pos[3] = r3d_bitsf(0x3e2aaaabu);
    Gfx_DrawSpriteRot(pos, spr, 0);
}

/* Sprite i of a table: positions from the int8 {x, y} pairs at *0x4519b4, sprites from *0x4519ac. */
void __cdecl re_Hud_DrawTableSprite(int32_t i)
{
    const int8_t *xy = MEM(const int8_t *, 0x4519b4);
    const void *spr = MEM(const void *const *, 0x4519ac)[i];
    Hud_DrawSpriteAt(xy[2 * i], xy[2 * i + 1], spr);
}

/* Icon for an input port whose device byte (g_port1 + port*0x50 + 1) is 0x25: x from the u16 table
 * at 0x4519a0, y = 60, sprite icon from the pointer table at 0x451998. */
void __cdecl re_Hud_DrawPortIcon(int32_t icon, uint8_t port)
{
    if (MEM(uint8_t, VA_g_port1 + 1 + port * 0x50) != 0x25)
        return;
    Hud_DrawSpriteAt(MEM(int16_t, 0x4519a0 + port * 2), 0x3c, MEM(const void *, 0x451998 + icon * 4));
}

/* Two sprites at x -/+ 200, y = 84. */
void __cdecl re_Hud_DrawSpritePair(int16_t x)
{
    Hud_DrawSpriteAt(x - 200, 0x54, (const void *)0x4764d8);
    Hud_DrawSpriteAt(x + 200, 0x54, (const void *)0x4764e8);
}

/* ---- 0x444360 Gfx_DrawSpriteRot ------------------------------------------------------------ */

/* HGL slot 12 returning through the epilogue of 0x444360 at 0x444a3e
 * (`pop edi; pop esi; pop ebx; add esp, 0x144; ret`). See hgl_draw_sprite_as_445aa3. */
static void hgl_draw_sprite_as_444a3e(HglSprite *spr)
{
    void *fn = MEM(void *, VA_g_hgl_DrawSprite);
#ifdef VC2_PORT
    { extern uint32_t g_port_spr_ra; g_port_spr_ra = 0x444a3e; ((int (__stdcall *)(HglSprite *))fn)(spr); g_port_spr_ra = 0; }   /* port-replay: tells the draw-hash wrapper which builder called */   /* native port: no exe epilogue to return through (drawhash shim is harness-only) */
    return;
#endif
#ifndef VC2_PORT
    __asm__ volatile(
        "push $1f\n\t"
        "sub $0x144, %%esp\n\t"
        "push %%ebx\n\t"
        "push %%esi\n\t"
        "push %%edi\n\t"
        "push %0\n\t"
        "push $0x444a3e\n\t"
        "jmp *%1\n"
        "1:"
        : : "r"(spr), "r"(fn) : "eax", "ecx", "edx", "memory", "cc");
#endif
}

#define K_HALF r3d_bitsf(0x3f000000u)        /* .rdata 0x44de54 */

/* Saturn units (352x240, centred on g_scrCenterX/Y) -> HGL 640x480: ((e * view) * k) + centre. */
static inline float sat_x(long double e) { return e * g_viewW * K1_352 + g_scrCenterX; }
static inline float sat_y(long double e) { return e * g_viewH * K1_240 + g_scrCenterY; }

typedef long double LD;

/* Anchor modes (attr[0] & 0xf00), axis-aligned, as {x0, y0, x1, y1} offsets from pos. The
 * original's table is not symmetric: 0x600, 0x900 and 0xb00 use the half size on one side only. */
static void sprite_rect(uint32_t mode, const float *pos, float w, float h, float hw, float hh,
                        HglPoly *p)
{
    float px = pos[0], py = pos[1];
    switch (mode) {
    case 0x500: p->v[0].x = sat_x(px);      p->v[0].y = sat_y(py);
                p->v[1].x = sat_x((LD)px + w);  p->v[1].y = sat_y((LD)py + h);  break;
    case 0x600: p->v[0].x = sat_x((LD)px - hw); p->v[0].y = sat_y(py);
                p->v[1].x = sat_x((LD)px + hw); p->v[1].y = sat_y((LD)py + hh); break;
    case 0x700: p->v[0].x = sat_x((LD)px - w);  p->v[0].y = sat_y(py);
                p->v[1].x = sat_x(px);      p->v[1].y = sat_y((LD)py + h);  break;
    case 0x900: p->v[0].x = sat_x(px);      p->v[0].y = sat_y((LD)py - hh);
                p->v[1].x = sat_x((LD)px + w);  p->v[1].y = sat_y((LD)py + hh); break;
    case 0xb00: p->v[0].x = sat_x((LD)px - w);  p->v[0].y = sat_y((LD)py - hh);
                p->v[1].x = sat_x(px);      p->v[1].y = sat_y((LD)py + hh); break;
    case 0xd00: p->v[0].x = sat_x(px);      p->v[0].y = sat_y((LD)py - h);
                p->v[1].x = sat_x((LD)px + w);  p->v[1].y = sat_y(py);          break;
    case 0xe00: p->v[0].x = sat_x((LD)px - hw); p->v[0].y = sat_y((LD)py - h);
                p->v[1].x = sat_x((LD)px + hw); p->v[1].y = sat_y(py);          break;
    case 0xf00: p->v[0].x = sat_x((LD)px - w);  p->v[0].y = sat_y((LD)py - h);
                p->v[1].x = sat_x(px);      p->v[1].y = sat_y(py);          break;
    default:    p->v[0].x = sat_x((LD)px - hw); p->v[0].y = sat_y((LD)py - hh);
                p->v[1].x = sat_x((LD)px + hw); p->v[1].y = sat_y((LD)py + hh); break;
    }
}

/* The same anchors rotated: v0..v3 in perimeter order. The sums keep the original's grouping
 * (left to right as written); cs*a and sn*a are extended-precision products except where noted. */
static void sprite_quad(uint32_t mode, const float *pos, float w, float h, float hw, float hh,
                        float sn, float cs, HglPoly *p)
{
    float px = pos[0], py = pos[1];
#define CS(a) ((LD)cs * (a))
#define SN(a) ((LD)sn * (a))
#define V(i, ex, ey) (p->v[i].x = sat_x(ex), p->v[i].y = sat_y(ey))
    switch (mode) {
    case 0x500:
        V(0, px, py);
        V(1, px + CS(w), py - SN(w));
        V(2, px + CS(w) + SN(h), py - SN(w) + CS(h));
        V(3, px + SN(h), py + CS(h));
        break;
    case 0x600:
        V(0, px - CS(hw), py + SN(hw));
        V(1, px + CS(hw), py - SN(hw));
        V(2, px + CS(hw) + SN(h), py - SN(hw) + CS(h));
        V(3, px - CS(hw) + SN(h), py + CS(h) + SN(hw));
        break;
    case 0x700:
        V(0, px - CS(w), py + SN(w));
        V(1, px, py);
        V(2, px + SN(h), py + CS(h));
        V(3, px - CS(w) + SN(h), py + CS(h) + SN(w));
        break;
    case 0x900: {
        float snw = SN(w);                    /* spilled to a float local at 0x445049 */
        V(0, px - SN(hh), py - CS(hh));
        V(1, px - SN(hh) + CS(w), py - CS(hh) - snw);
        V(2, px + SN(hh) + CS(w), py - snw + CS(hh));
        V(3, px + SN(hh), py + CS(hh));
        break;
    }
    case 0xb00:
        V(0, px - SN(hh) - CS(w), py - CS(hh) + SN(w));
        V(1, px - SN(hh), py - CS(hh));
        V(2, px + SN(hh), py + CS(hh));
        V(3, px - CS(w) + SN(hh), py + CS(hh) + SN(w));
        break;
    case 0xd00:
        V(0, px - SN(h), py - CS(h));
        V(1, px - SN(h) + CS(w), py - CS(h) - SN(w));
        V(2, px + CS(w), py - SN(w));
        V(3, px, py);
        break;
    case 0xe00:
        V(0, px - CS(hw) - SN(h), py - CS(h) + SN(hw));
        V(1, px - SN(h) + CS(hw), py - CS(h) - SN(hw));
        V(2, px + CS(hw), py - SN(hw));
        V(3, px - CS(hw), py + SN(hw));
        break;
    case 0xf00:
        V(0, px - CS(w) - SN(h), py - CS(h) + SN(w));
        V(1, px - SN(h), py - CS(h));
        V(2, px, py);
        V(3, px - CS(w), py + SN(w));
        break;
    default:
        V(0, px - CS(hw) - SN(hh), py - CS(hh) + SN(hw));
        V(1, px - SN(hh) + CS(hw), py - CS(hh) - SN(hw));
        V(2, px + CS(hw) + SN(hh), py - SN(hw) + CS(hh));
        V(3, px - CS(hw) + SN(hh), py + CS(hh) + SN(hw));
        break;
    }
#undef V
#undef SN
#undef CS
}

/* Sprite at pos = {x, y, z, scale} in Saturn screen units, attr = {flagsLo, tex, flagsHi, col555}.
 * The size is the texture's (w+1, h+1) * scale; a negative scale s instead gives a square of
 * side -s / depth * g_focalHalfW (depth clamped to [g_nearZ, g_farZ]). attr[0] & 0xf00 picks the
 * anchor. angle 0: an axis-aligned slot 12 sprite; otherwise a rotated slot 11 quad. */
void __cdecl re_Gfx_DrawSpriteRot(const float *pos, const void *attr_, int16_t angle)
{
    const uint16_t *attr = attr_;
    float sn = Math_SinLut(angle);
    float cs = Math_CosLut(angle);
    const uint16_t *texrec = (const uint16_t *)(MEM(uint8_t *, 0x52b8a4) + (uint32_t)attr[1] * 16);
    float w = (int32_t)(texrec[0] + 1);
    float h = (int32_t)(texrec[1] + 1);
    if (r3d_fbits(pos[3]) > 0x80000000u) {
        float depth = !(pos[2] >= g_nearZ) ? g_nearZ : pos[2] > g_farZ ? g_farZ : pos[2];
        w = h = -(LD)pos[3] / depth * g_focalHalfW;
    } else {
        w = (LD)pos[3] * w;
        h = (LD)pos[3] * h;
    }
    float hw = (LD)w * K_HALF;
    float hh = (LD)h * K_HALF;
    uint32_t mode = attr[0] & 0xf00;
    HglPoly p;
    int32_t d;
    int far_leak = 0;

    if (angle == 0) {
        sprite_rect(mode, pos, w, h, hw, hh, &p);
        if (pos[2] > g_farZ) {
            /* `fld g_farZ; fist`: rounded, no priority base, and the value is left on the x87
             * stack (re-pushed below, after the call). */
            d = r3d_fistp(g_farZ);
            far_leak = 1;
        } else {
            d = r3d_ftol(pos[2]) + g_priorityBase;
        }
        p.v[3].w = p.v[2].w = p.v[1].w = p.v[0].w = d;
        float fd = (LD)d;
        memcpy(&p.v[3].extra, &fd, 4); memcpy(&p.v[2].extra, &fd, 4);
        memcpy(&p.v[1].extra, &fd, 4); memcpy(&p.v[0].extra, &fd, 4);
        p.flags = (attr_flags(attr) & ~6u) | 1;
        p.tex = attr[1];
        p.col555 = attr[3];
        p.c[0] = p.c[2] = p.c[1] = 0;
        hgl_draw_sprite_as_444a3e((HglSprite *)&p);   /* v[2], v[3] x/y stay unset, as in the original */
        if (far_leak) {
#ifndef VC2_WASM
            __asm__ volatile("flds %0" : : "m"(g_farZ));
#endif
        }
        return;
    }

    sprite_quad(mode, pos, w, h, hw, hh, sn, cs, &p);
    d = pos[2] > g_farZ ? r3d_ftol(g_farZ) : r3d_ftol(pos[2]) + g_priorityBase;
    p.v[3].w = p.v[2].w = p.v[1].w = p.v[0].w = d;
    float fd = (LD)d;
    memcpy(&p.v[3].extra, &fd, 4); memcpy(&p.v[2].extra, &fd, 4);
    memcpy(&p.v[1].extra, &fd, 4); memcpy(&p.v[0].extra, &fd, 4);
    p.flags = attr_flags(attr);
    p.tex = attr[1];
    p.col555 = attr[3];
    p.c[0] = p.c[2] = p.c[1] = 0;
    R3D_HGL_DRAWPOLY(&p);
}
