/* Window-level extras of the built-in HGL plug-in that the game asks for but the render core does not draw (docs/port-platform.md, "Visuals"):
 *  - the two splash bitmaps the exe hands to slot 0 (opening.bmp = "PAUSE...", please.bmp = "PLEASE WAIT..."), blitted aspect-correct into the window,
 *  - the debug text queue of slot 7 (the FPS counter), drawn as a 2x text box in the top-left corner of the window.
 * Everything uses glBlitFramebuffer from a texture-backed FBO onto the default framebuffer, so no shader or vertex state is needed and the render
 * core's own state is left alone. All entry points need the GL context current. The bitmaps are game data: they are read from the install at run time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "../render/rgl_gl.h"
#include "third_party/stb_easy_font.h"

#define MAXLINES 32

typedef struct { unsigned tex; int w, h; int tried; } Img;
static Img g_img[2];                 /* 0 = pause (opening.bmp), 1 = wait (please.bmp) */
static unsigned g_fbo, g_texttex;
static char g_lines[MAXLINES][256];
static int g_nlines;

static void ensure_fbo(void)
{
    if (!g_fbo) RGL(glGenFramebuffers)(1, &g_fbo);
}

static unsigned upload(const uint8_t *rgba, int w, int h)
{
    unsigned t = 0;
    RGL(glGenTextures)(1, &t);
    RGL(glBindTexture)(GL_TEXTURE_2D, t);
    RGL(glPixelStorei)(GL_UNPACK_ALIGNMENT, 4);
    RGL(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    RGL(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    RGL(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return t;
}

/* BMP (8 bit palettised or 24/32 bit, uncompressed) -> RGBA, rows kept bottom-up as in the file = GL texture row order */
static uint8_t *load_bmp(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    uint8_t hd[54], *pal = NULL, *rowbuf = NULL, *out = NULL;
    uint32_t off, hsz, ncol;
    int bpp, bw, bh, y, x, topdown;
    size_t rowsz;
    if (!f) return NULL;
    if (fread(hd, 1, 54, f) != 54 || hd[0] != 'B' || hd[1] != 'M') goto fail;
    off = hd[10] | hd[11] << 8 | hd[12] << 16 | (uint32_t)hd[13] << 24;
    hsz = hd[14] | hd[15] << 8 | hd[16] << 16 | (uint32_t)hd[17] << 24;
    bw = (int)(hd[18] | hd[19] << 8 | hd[20] << 16 | (uint32_t)hd[21] << 24);
    bh = (int)(hd[22] | hd[23] << 8 | hd[24] << 16 | (uint32_t)hd[25] << 24);
    bpp = hd[28] | hd[29] << 8;
    ncol = hd[46] | hd[47] << 8 | hd[48] << 16 | (uint32_t)hd[49] << 24;
    if (hd[30] || hd[31] || hd[32] || hd[33]) goto fail;                 /* compressed */
    topdown = bh < 0; if (topdown) bh = -bh;
    if (bw <= 0 || bw > 4096 || bh <= 0 || bh > 4096 || (bpp != 8 && bpp != 24 && bpp != 32)) goto fail;
    if (bpp == 8) {
        if (!ncol) ncol = 256;
        pal = (uint8_t *)malloc(1024);
        fseek(f, (long)(14 + hsz), SEEK_SET);
        memset(pal, 0, 1024);
        if (fread(pal, 4, ncol > 256 ? 256 : ncol, f) == 0) goto fail;
    }
    rowsz = ((size_t)bw * (size_t)bpp / 8 + 3) & ~(size_t)3;
    rowbuf = (uint8_t *)malloc(rowsz);
    out = (uint8_t *)malloc((size_t)bw * (size_t)bh * 4);
    fseek(f, (long)off, SEEK_SET);
    for (y = 0; y < bh; y++) {
        uint8_t *o = out + (size_t)(topdown ? bh - 1 - y : y) * (size_t)bw * 4;
        if (fread(rowbuf, 1, rowsz, f) != rowsz) goto fail;
        for (x = 0; x < bw; x++) {
            if (bpp == 8) { const uint8_t *p = pal + rowbuf[x] * 4; o[x * 4] = p[2]; o[x * 4 + 1] = p[1]; o[x * 4 + 2] = p[0]; }
            else { const uint8_t *p = rowbuf + x * (bpp / 8); o[x * 4] = p[2]; o[x * 4 + 1] = p[1]; o[x * 4 + 2] = p[0]; }
            o[x * 4 + 3] = 255;
        }
    }
    fclose(f); free(pal); free(rowbuf);
    *w = bw; *h = bh;
    return out;
fail:
    fclose(f); free(pal); free(rowbuf); free(out);
    return NULL;
}

static int img_load(int which, const char *win_path)
{
    char host[512];
    uint8_t *px;
    Img *im = &g_img[which];
    if (im->tex) return 1;
    if (im->tried) return 0;
    im->tried = 1;
    if (!win_path || !plat_resolve_path(win_path, host, sizeof host)) { plat_log("overlay: cannot resolve %s", win_path ? win_path : "(null)"); return 0; }
    px = load_bmp(host, &im->w, &im->h);
    if (!px) { plat_log("overlay: cannot load %s", host); return 0; }
    im->tex = upload(px, im->w, im->h);
    free(px);
    plat_log("overlay: splash %d = %s (%dx%d)", which, host, im->w, im->h);
    return 1;
}

/* names = the exe's bmpNames array: {"opening.bmp" / "please.bmp"} in either order; matched by file name */
void plat_ov_set_bmps(const char **names)
{
    int i;
    if (!names) return;
    for (i = 0; i < 4 && names[i] && (uintptr_t)names[i] > 0x1000; i++) {
        const char *n = names[i];
        plat_log("overlay: bmp name %d = %s", i, n);
        if (strstr(n, "opening") || strstr(n, "OPENING")) img_load(0, n);
        else if (strstr(n, "please") || strstr(n, "PLEASE")) img_load(1, n);
    }
}

/* largest 4:3 rectangle centred in ww x wh */
static void fit43(int ww, int wh, int *x, int *y, int *w, int *h)
{
    if (ww * 3 > wh * 4) { *h = wh; *w = wh * 4 / 3; } else { *w = ww; *h = ww * 3 / 4; }
    *x = (ww - *w) / 2; *y = (wh - *h) / 2;
}

/* draw splash `which` (0 pause, 1 wait) over a black window; returns 0 when the image is not available */
int plat_ov_splash(int which, int ww, int wh)
{
    Img *im = &g_img[which];
    int x, y, w, h;
    if (!im->tex || ww <= 0 || wh <= 0) return 0;
    ensure_fbo();
    fit43(ww, wh, &x, &y, &w, &h);
    RGL(glBindFramebuffer)(GL_DRAW_FRAMEBUFFER, 0);
    RGL(glViewport)(0, 0, ww, wh);
    RGL(glClearColor)(0, 0, 0, 1);
    RGL(glClear)(GL_COLOR_BUFFER_BIT);
    RGL(glBindFramebuffer)(GL_READ_FRAMEBUFFER, g_fbo);
    RGL(glFramebufferTexture2D)(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, im->tex, 0);
    RGL(glBlitFramebuffer)(0, 0, im->w, im->h, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    RGL(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    return 1;
}

/* ---- debug text (slot 7) ---- */
void plat_ov_text_add(const char *s)
{
    if (g_nlines < MAXLINES) { strncpy(g_lines[g_nlines], s, 255); g_lines[g_nlines][255] = 0; g_nlines++; }
}
int plat_ov_text_pending(void) { return g_nlines; }

/* rasterise the queued lines into a white-on-black box and blit it 2x into the top-left corner; clears the queue */
void plat_ov_text_draw(int ww, int wh)
{
    static char vb[16384];
    int i, maxw = 0, lh = 12, bw, bh, n;
    uint8_t *px;
    if (!g_nlines) return;
    for (i = 0; i < g_nlines; i++) { int w = stb_easy_font_width(g_lines[i]); if (w > maxw) maxw = w; }
    bw = maxw + 8; bh = g_nlines * lh + 4;
    px = (uint8_t *)malloc((size_t)bw * (size_t)bh * 4);
    for (i = 0; i < bw * bh; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 0; px[i * 4 + 3] = 255; }
    for (i = 0; i < g_nlines; i++) {
        unsigned char col[4] = { 255, 255, 255, 255 };
        int q, nq = stb_easy_font_print(4, (float)(2 + i * lh), g_lines[i], col, vb, (int)sizeof vb);
        for (q = 0; q < nq; q++) {
            const float *a = (const float *)(vb + q * 64), *c = (const float *)(vb + q * 64 + 32);   /* vertex 0 and 2 of the quad (16 bytes each) */
            int x0 = (int)(a[0] + 0.5f), y0 = (int)(a[1] + 0.5f), x1 = (int)(c[0] + 0.5f), y1 = (int)(c[1] + 0.5f), x, y;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            for (y = y0; y < y1; y++) for (x = x0; x < x1; x++)
                if (x >= 0 && x < bw && y >= 0 && y < bh) { uint8_t *p = px + ((size_t)y * (size_t)bw + (size_t)x) * 4; p[0] = p[1] = p[2] = 255; }
        }
    }
    n = g_nlines; g_nlines = 0; (void)n;
    ensure_fbo();
    if (g_texttex) RGL(glDeleteTextures)(1, &g_texttex);
    g_texttex = upload(px, bw, bh);
    free(px);
    RGL(glBindFramebuffer)(GL_DRAW_FRAMEBUFFER, 0);
    RGL(glBindFramebuffer)(GL_READ_FRAMEBUFFER, g_fbo);
    RGL(glFramebufferTexture2D)(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_texttex, 0);
    /* texture row 0 is the top of the box: blit with a flipped destination (y1 < y0) to keep it upright */
    RGL(glBlitFramebuffer)(0, 0, bw, bh, 8, wh - 8, 8 + bw * 2, wh - 8 - bh * 2, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    RGL(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    (void)ww;
}

/* read the window's back buffer (what the user sees, after the overlay) as RGBA, bottom-up */
int plat_ov_read_back(uint8_t **rgba, int ww, int wh)
{
    uint8_t *buf = (uint8_t *)malloc((size_t)ww * (size_t)wh * 4);
    if (!buf) return 1;
    RGL(glBindFramebuffer)(GL_READ_FRAMEBUFFER, 0);
    RGL(glPixelStorei)(GL_PACK_ALIGNMENT, 4);
    RGL(glReadPixels)(0, 0, ww, wh, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    RGL(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    *rgba = buf;
    return 0;
}

void plat_ov_shutdown(void)
{
    int i;
    for (i = 0; i < 2; i++) { if (g_img[i].tex) RGL(glDeleteTextures)(1, &g_img[i].tex); memset(&g_img[i], 0, sizeof g_img[i]); }
    if (g_texttex) RGL(glDeleteTextures)(1, &g_texttex);
    if (g_fbo) RGL(glDeleteFramebuffers)(1, &g_fbo);
    g_texttex = g_fbo = 0; g_nlines = 0;
}
