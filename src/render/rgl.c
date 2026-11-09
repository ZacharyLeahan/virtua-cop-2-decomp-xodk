/* GL 3.3 core / GLES 3.0 (WebGL2) backend for the renderer core. See rgl.h. */
#include "rgl.h"
#include "rgl_gl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define G(name) RGL(name)

static void log_null(const char *fmt, ...) { (void)fmt; }
void (*rgl_log)(const char *fmt, ...) = log_null;

#ifndef RGL_GLES
#define RGL_DEF(type, name) type rgl_##name;
RGL_FUNCS(RGL_DEF)
#undef RGL_DEF
#endif

int rgl_load(RglGetProc get)
{
#ifdef RGL_GLES
    (void)get;
    return 0;
#else
    int missing = 0;
#define RGL_LOAD(type, name) \
    rgl_##name = (type)get(#name); \
    if (!rgl_##name) { rgl_log("rgl: missing GL function %s", #name); missing++; }
    RGL_FUNCS(RGL_LOAD)
#undef RGL_LOAD
    return missing;
#endif
}

static RglConfig g_cfg;
static GLuint g_prog, g_vao, g_vbo, g_ibo, g_samp3d, g_samp2d;
static GLint  g_uXform, g_uTex;
static GLuint g_tex[R_MAX_PAGES];
static uint32_t g_texGen[R_MAX_PAGES];
static GLuint g_fboRes, g_texRes, g_fboMs, g_rbMs;
static int    g_iboQuads, g_fbW, g_fbH;
static char   g_info[256];

static const char *VS =
    "in vec2 aPos; in vec2 aUV; in float aW; in vec4 aMul; in vec4 aAdd;\n"
    "uniform vec4 uXform;\n"
    "out vec2 vUV; out vec4 vMul; out vec4 vAdd;\n"
    "void main() {\n"
    "  vec2 n = aPos * uXform.xy + uXform.zw;\n"
    /* clip w = view depth: the GPU then interpolates uv and colour perspective-correctly, like a
     * D3D TLVERTEX with rhw = 1/w */
    "  gl_Position = vec4(n * aW, 0.0, aW);\n"
    "  vUV = aUV; vMul = aMul; vAdd = aAdd;\n"
    "}\n";
static const char *FS =
    "uniform sampler2D uTex;\n"
    "in vec2 vUV; in vec4 vMul; in vec4 vAdd;\n"
    "out vec4 oCol;\n"
    "void main() {\n"
    "  vec4 t = texture(uTex, vUV);\n"
    "  if (vAdd.a > 0.5 && t.a < 0.5) discard;\n"     /* colour key (palette index 0) */
    "  vec3 c = t.rgb * vMul.rgb + vAdd.rgb * (1.0 / 255.0);\n"
    "  oCol = vec4(clamp(c, 0.0, 1.0), vMul.a);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    const char *srcs[2] = { RGL_GLSL_VERSION, src };
    GLuint s = G(glCreateShader)(type);
    GLint ok = 0;
    G(glShaderSource)(s, 2, srcs, NULL);
    G(glCompileShader)(s);
    G(glGetShaderiv)(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        G(glGetShaderInfoLog)(s, sizeof log, NULL, log);
        rgl_log("rgl: shader compile failed: %s", log);
        G(glDeleteShader)(s);
        return 0;
    }
    return s;
}

static int make_fbo(void)
{
    if (g_fboRes) { G(glDeleteFramebuffers)(1, &g_fboRes); G(glDeleteTextures)(1, &g_texRes); g_fboRes = g_texRes = 0; }
    if (g_fboMs) { G(glDeleteFramebuffers)(1, &g_fboMs); G(glDeleteRenderbuffers)(1, &g_rbMs); g_fboMs = g_rbMs = 0; }
    g_fbW = g_cfg.width; g_fbH = g_cfg.height;
    G(glGenTextures)(1, &g_texRes);
    G(glBindTexture)(GL_TEXTURE_2D, g_texRes);
    G(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA8, g_fbW, g_fbH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    G(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    G(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    G(glGenFramebuffers)(1, &g_fboRes);
    G(glBindFramebuffer)(GL_FRAMEBUFFER, g_fboRes);
    G(glFramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_texRes, 0);
    if (G(glCheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        rgl_log("rgl: framebuffer %dx%d incomplete", g_fbW, g_fbH);
        return 1;
    }
    if (g_cfg.msaa > 1) {
        G(glGenRenderbuffers)(1, &g_rbMs);
        G(glBindRenderbuffer)(GL_RENDERBUFFER, g_rbMs);
        G(glRenderbufferStorageMultisample)(GL_RENDERBUFFER, g_cfg.msaa, GL_RGBA8, g_fbW, g_fbH);
        G(glGenFramebuffers)(1, &g_fboMs);
        G(glBindFramebuffer)(GL_FRAMEBUFFER, g_fboMs);
        G(glFramebufferRenderbuffer)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g_rbMs);
        if (G(glCheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            rgl_log("rgl: %dx MSAA framebuffer incomplete, MSAA off", g_cfg.msaa);
            G(glDeleteFramebuffers)(1, &g_fboMs); G(glDeleteRenderbuffers)(1, &g_rbMs);
            g_fboMs = g_rbMs = 0;
        }
    }
    G(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    return 0;
}

static void ensure_ibo(int quads)
{
    uint32_t *ix;
    int q;
    if (quads <= g_iboQuads) return;
    if (quads < 65536) quads = 65536;
    ix = (uint32_t *)malloc((size_t)quads * 6 * sizeof *ix);
    if (!ix) return;
    for (q = 0; q < quads; q++) {   /* HGL_D3D strip v0 v1 v3 v2 = triangles (0 1 3) (1 2 3) */
        uint32_t b = (uint32_t)q * 4;
        ix[q * 6 + 0] = b + 0; ix[q * 6 + 1] = b + 1; ix[q * 6 + 2] = b + 3;
        ix[q * 6 + 3] = b + 1; ix[q * 6 + 4] = b + 2; ix[q * 6 + 5] = b + 3;
    }
    G(glBindBuffer)(GL_ELEMENT_ARRAY_BUFFER, g_ibo);
    G(glBufferData)(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)quads * 6 * sizeof *ix, ix, GL_STATIC_DRAW);
    free(ix);
    g_iboQuads = quads;
}

static GLuint make_sampler(int linear)
{
    GLuint s;
    G(glGenSamplers)(1, &s);
    G(glSamplerParameteri)(s, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    G(glSamplerParameteri)(s, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    G(glSamplerParameteri)(s, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    G(glSamplerParameteri)(s, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return s;
}

int rgl_init(const RglConfig *c)
{
    GLuint vs, fs;
    GLint ok = 0;
    g_cfg = *c;
    snprintf(g_info, sizeof g_info, "%s | %s", (const char *)G(glGetString)(GL_RENDERER),
             (const char *)G(glGetString)(GL_VERSION));
    vs = compile(GL_VERTEX_SHADER, VS);
    fs = compile(GL_FRAGMENT_SHADER, FS);
    if (!vs || !fs) return 1;
    g_prog = G(glCreateProgram)();
    G(glAttachShader)(g_prog, vs);
    G(glAttachShader)(g_prog, fs);
    G(glBindAttribLocation)(g_prog, 0, "aPos");
    G(glBindAttribLocation)(g_prog, 1, "aUV");
    G(glBindAttribLocation)(g_prog, 2, "aW");
    G(glBindAttribLocation)(g_prog, 3, "aMul");
    G(glBindAttribLocation)(g_prog, 4, "aAdd");
    G(glLinkProgram)(g_prog);
    G(glGetProgramiv)(g_prog, GL_LINK_STATUS, &ok);
    G(glDeleteShader)(vs); G(glDeleteShader)(fs);
    if (!ok) {
        char log[2048];
        G(glGetProgramInfoLog)(g_prog, sizeof log, NULL, log);
        rgl_log("rgl: link failed: %s", log);
        return 1;
    }
    g_uXform = G(glGetUniformLocation)(g_prog, "uXform");
    g_uTex = G(glGetUniformLocation)(g_prog, "uTex");

    G(glGenVertexArrays)(1, &g_vao);
    G(glBindVertexArray)(g_vao);
    G(glGenBuffers)(1, &g_vbo);
    G(glGenBuffers)(1, &g_ibo);
    G(glBindBuffer)(GL_ARRAY_BUFFER, g_vbo);
    G(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, sizeof(RVertex), (void *)0);
    G(glVertexAttribPointer)(1, 2, GL_FLOAT, GL_FALSE, sizeof(RVertex), (void *)8);
    G(glVertexAttribPointer)(2, 1, GL_FLOAT, GL_FALSE, sizeof(RVertex), (void *)16);
    G(glVertexAttribPointer)(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(RVertex), (void *)20);
    G(glVertexAttribPointer)(4, 4, GL_SHORT, GL_FALSE, sizeof(RVertex), (void *)24);
    G(glEnableVertexAttribArray)(0); G(glEnableVertexAttribArray)(1); G(glEnableVertexAttribArray)(2);
    G(glEnableVertexAttribArray)(3); G(glEnableVertexAttribArray)(4);
    ensure_ibo(65536);   /* binds the IBO into the VAO */
    G(glBindVertexArray)(0);

    g_samp3d = make_sampler(g_cfg.filter3d);
    g_samp2d = make_sampler(g_cfg.filter2d);
    if (make_fbo()) return 1;
    rgl_log("rgl: %s; internal %dx%d msaa %d", g_info, g_fbW, g_fbH, g_fboMs ? g_cfg.msaa : 0);
    return 0;
}

void rgl_resize(int w, int h)
{
    if (w == g_cfg.width && h == g_cfg.height) return;
    g_cfg.width = w; g_cfg.height = h;
    make_fbo();
}

void rgl_shutdown(void)
{
    int i;
    for (i = 0; i < R_MAX_PAGES; i++) if (g_tex[i]) { G(glDeleteTextures)(1, &g_tex[i]); g_tex[i] = 0; }
    if (g_fboRes) { G(glDeleteFramebuffers)(1, &g_fboRes); G(glDeleteTextures)(1, &g_texRes); }
    if (g_fboMs) { G(glDeleteFramebuffers)(1, &g_fboMs); G(glDeleteRenderbuffers)(1, &g_rbMs); }
    if (g_vbo) G(glDeleteBuffers)(1, &g_vbo);
    if (g_ibo) G(glDeleteBuffers)(1, &g_ibo);
    if (g_vao) G(glDeleteVertexArrays)(1, &g_vao);
    if (g_samp3d) G(glDeleteSamplers)(1, &g_samp3d);
    if (g_samp2d) G(glDeleteSamplers)(1, &g_samp2d);
    if (g_prog) G(glDeleteProgram)(g_prog);
    g_fboRes = g_texRes = g_fboMs = g_rbMs = g_vbo = g_ibo = g_vao = g_samp3d = g_samp2d = g_prog = 0;
    g_iboQuads = 0;
}

static void sync_pages(void)
{
    int i;
    for (i = 0; i < r_num_pages(); i++) {
        RPage *p = r_page(i);
        if (!p->dirty) continue;
        if (!p->live) {
            if (g_tex[i]) { G(glDeleteTextures)(1, &g_tex[i]); g_tex[i] = 0; }
            p->dirty = 0;
            continue;
        }
        if (!g_tex[i] || g_texGen[i] != p->gen) {
            if (!g_tex[i]) G(glGenTextures)(1, &g_tex[i]);
            G(glBindTexture)(GL_TEXTURE_2D, g_tex[i]);
            G(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            G(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            G(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
            G(glPixelStorei)(GL_UNPACK_ALIGNMENT, 4);
            G(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA8, p->size, p->size, 0, GL_RGBA, GL_UNSIGNED_BYTE, p->rgba);
            g_texGen[i] = p->gen;
        } else {
            G(glBindTexture)(GL_TEXTURE_2D, g_tex[i]);
            G(glTexSubImage2D)(GL_TEXTURE_2D, 0, 0, 0, p->size, p->size, GL_RGBA, GL_UNSIGNED_BYTE, p->rgba);
        }
        p->dirty = 0;
    }
}

/* the 4:3 scene rectangle inside a w x h target */
static void fit43(int w, int h, int *x, int *y, int *vw, int *vh)
{
    if (w * 3 > h * 4) { *vh = h; *vw = h * 4 / 3; } else { *vw = w; *vh = w * 3 / 4; }
    *x = (w - *vw) / 2; *y = (h - *vh) / 2;
}

void rgl_draw(const RFrame *f)
{
    int b, x, y, vw, vh;
    { static int stat = -1, n; if (stat < 0) stat = getenv("VC2_DRAWSTAT") != NULL; if (stat && ++n % 15 == 0) { extern int g_dbg_notex; fprintf(stderr, "drawstat: poly %d sprite %d overlay %d skipped %d quads %d notex %d\n", f->n_poly, f->n_sprite, f->n_overlay, f->n_skipped, f->nquads, g_dbg_notex); g_dbg_notex = 0; } }
    sync_pages();
    G(glBindFramebuffer)(GL_FRAMEBUFFER, g_fboMs ? g_fboMs : g_fboRes);
    G(glDisable)(GL_SCISSOR_TEST);
    G(glViewport)(0, 0, g_fbW, g_fbH);
    G(glClearColor)(0, 0, 0, 1);
    G(glClear)(GL_COLOR_BUFFER_BIT);
    fit43(g_fbW, g_fbH, &x, &y, &vw, &vh);
    G(glEnable)(GL_SCISSOR_TEST);
    G(glScissor)(x, y, vw, vh);
    G(glViewport)(x, y, vw, vh);
    G(glClearColor)(f->clear[0], f->clear[1], f->clear[2], 1);
    G(glClear)(GL_COLOR_BUFFER_BIT);
    G(glDisable)(GL_DEPTH_TEST);
    G(glDisable)(GL_CULL_FACE);
    G(glEnable)(GL_BLEND);
    G(glBlendFunc)(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (f->nquads) {
        G(glUseProgram)(g_prog);
        G(glUniform4f)(g_uXform, 2.0f / f->view_w, -2.0f / f->view_h, -1.0f, 1.0f);
        G(glUniform1i)(g_uTex, 0);
        G(glActiveTexture)(GL_TEXTURE0);
        G(glBindVertexArray)(g_vao);
        ensure_ibo(f->nquads);
        G(glBindBuffer)(GL_ARRAY_BUFFER, g_vbo);
        G(glBufferData)(GL_ARRAY_BUFFER, (GLsizeiptr)f->nquads * 4 * sizeof(RVertex), f->verts, GL_STREAM_DRAW);
        for (b = 0; b < f->nbatches; b++) {
            const RBatch *bt = &f->batches[b];
            G(glBindTexture)(GL_TEXTURE_2D, g_tex[bt->page]);
            G(glBindSampler)(0, bt->pass == R_PASS_2D ? g_samp2d : g_samp3d);
            G(glDrawElements)(GL_TRIANGLES, bt->count * 6, GL_UNSIGNED_INT,
                              (void *)((size_t)bt->first * 6 * sizeof(uint32_t)));
        }
        G(glBindSampler)(0, 0);
        G(glBindVertexArray)(0);
        G(glUseProgram)(0);
    }
    G(glDisable)(GL_BLEND);
    G(glDisable)(GL_SCISSOR_TEST);
    if (g_fboMs) {
        G(glBindFramebuffer)(GL_READ_FRAMEBUFFER, g_fboMs);
        G(glBindFramebuffer)(GL_DRAW_FRAMEBUFFER, g_fboRes);
        G(glBlitFramebuffer)(0, 0, g_fbW, g_fbH, 0, 0, g_fbW, g_fbH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    G(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
}

void rgl_present(int ww, int wh)
{
    int x = 0, y = 0, vw = ww, vh = wh, sx = 0, sy = 0, sw = g_fbW, sh = g_fbH;
    if (ww <= 0 || wh <= 0) return;
    if (g_cfg.keep_aspect) {
        fit43(ww, wh, &x, &y, &vw, &vh);
        fit43(g_fbW, g_fbH, &sx, &sy, &sw, &sh);   /* only the 4:3 scene part of the FBO */
    }
    G(glBindFramebuffer)(GL_DRAW_FRAMEBUFFER, 0);
    G(glViewport)(0, 0, ww, wh);
    G(glClearColor)(0, 0, 0, 1);
    G(glClear)(GL_COLOR_BUFFER_BIT);
    G(glBindFramebuffer)(GL_READ_FRAMEBUFFER, g_fboRes);
    G(glBlitFramebuffer)(sx, sy, sx + sw, sy + sh, x, y, x + vw, y + vh, GL_COLOR_BUFFER_BIT,
                         g_cfg.present_filter ? GL_LINEAR : GL_NEAREST);
    G(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
}

int rgl_read(uint8_t **rgba, int *w, int *h)
{
    uint8_t *buf = (uint8_t *)malloc((size_t)g_fbW * g_fbH * 4);
    if (!buf) return 1;
    G(glBindFramebuffer)(GL_READ_FRAMEBUFFER, g_fboRes);
    G(glPixelStorei)(GL_PACK_ALIGNMENT, 4);
    G(glReadPixels)(0, 0, g_fbW, g_fbH, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    G(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    *rgba = buf; *w = g_fbW; *h = g_fbH;
    return 0;
}

void rgl_finish(void) { G(glFinish)(); }
const char *rgl_info(void) { return g_info; }
