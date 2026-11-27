/* m7-interp: display-rate interpolation of the renderer's per-tick output. Port only; the simulation, the hashed draw stream (HGL slot calls)
 * and the RFrame the renderer core built are never modified: interp_push() copies the frame, interp_blend() returns a separate RFrame whose
 * 3D quads have lerped screen positions. See docs/port.md "m7-interp". */
#ifndef INTERP_H
#define INTERP_H
#include "../render/render.h"

int  interp_on(void);                 /* VC2_INTERP (env) / interp_set(): 0 off, 1 live, 2 proof mode (blend computed but the real frame is drawn), 3 live without blending (display-rate redraw, live gun sight) */
void interp_set(int on);
void interp_push(const RFrame *f, double dt_ms);        /* newest tick's frame; dt_ms = time since the previous push (stale or huge: no lerp) */
const RFrame *interp_blend(float alpha);                /* alpha 0 = previous tick's picture, 1 = newest; unmatched quads show the newest */
void interp_stats(int *matched, int *total3d, int *rejected);   /* of the last push */
void interp_report(void);
void interp_set_cursor_offset(float dx, float dy);
void interp_hide_sight(int on);                          /* 1 = do not draw the player-1 sight (web: hardware crosshair cursor) */       /* view-unit offset for the player-1 gun-sight quads (live pointer minus the tick's) */                               /* totals since start on stderr (VC2_PORT_PROF / VC2_INTERP_STATS) */
#endif
