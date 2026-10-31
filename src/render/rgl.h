/* GL backend of the renderer core: uploads atlas pages and draws an RFrame into an offscreen
 * framebuffer at any internal resolution, then presents it letterboxed. Uses only the common subset
 * of OpenGL 3.3 core and OpenGL ES 3.0 / WebGL2 (VAO, VBO, IBO, GLSL 330/300es, FBO, sampler
 * objects, glBlitFramebuffer, multisampled renderbuffers).
 *
 * Function loading is the platform's job: on Windows rgl_gl.h declares function pointers that the
 * platform fills in through rgl_load(); under Emscripten (RGL_GLES) the GLES3 headers are used
 * directly and rgl_load() is a no-op.
 */
#ifndef RGL_H
#define RGL_H

#include "render.h"

typedef void *(*RglGetProc)(const char *name);

typedef struct RglConfig {
    int   width, height;      /* internal render size; the 640x480 scene is letterboxed to 4:3 inside */
    int   msaa;               /* 0, 2, 4, 8 */
    int   filter3d;           /* 1 = bilinear, 0 = nearest (3D quads + 3D-path sprites) */
    int   filter2d;           /* the software-sprite overlay (HUD) */
    int   present_filter;     /* 1 = bilinear scale to the window */
    int   keep_aspect;        /* letterbox the 4:3 image in the window */
} RglConfig;

int  rgl_load(RglGetProc get);          /* 0 = ok; logs missing functions through rgl_log */
int  rgl_init(const RglConfig *c);      /* create programs, buffers, FBO; 0 = ok */
void rgl_resize(int width, int height); /* change internal size */
void rgl_shutdown(void);
void rgl_draw(const RFrame *f);         /* sync dirty pages, render into the FBO */
void rgl_present(int win_w, int win_h); /* blit the FBO to the default framebuffer */
/* read the internal image (after rgl_draw) as bottom-up RGBA8; returns width/height */
int  rgl_read(uint8_t **rgba, int *w, int *h);
void rgl_finish(void);                 /* wait for the GPU (timing) */
const char *rgl_info(void);             /* GL_RENDERER / GL_VERSION */

extern void (*rgl_log)(const char *fmt, ...);

#endif
