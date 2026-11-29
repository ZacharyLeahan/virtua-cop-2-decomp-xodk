/* m7-interp: interpolated presentation (docs/port.md "m7-interp").
 *
 * The game projects in software and hands screen-space quads to the HGL slots at the tick rate (33 ms). r_build_frame() sorts them by depth,
 * so consecutive ticks cannot be matched by output position. render.c therefore also reports, per output quad, the index of the draw call it
 * came from (qsrc, increasing with the game's own traversal order) and a signature of its flags + texture (qsig). Here:
 *   push:  copy the new tick's frame; walk the previous and the new quads in draw-call order and pair equal signatures (greedy, a small look-ahead
 *          re-synchronises after a quad appears or disappears); drop pairs whose vertices moved further than a bound (cut, teleport, clip flip).
 *   blend: out = newest frame, with x/y/w of every paired quad replaced by lerp(previous, newest, alpha).
 * Overlay (software-sprite/HUD) quads and unpaired quads are the newest tick's, unchanged. */
#include "interp.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }

typedef struct Slot {
    RVertex  *v;  int capv;
    RBatch   *b;  int capb;
    int      *src; uint32_t *sig; int capq;
    uint8_t  *tag; int capt;      /* 1 + player for the gun-sight quads */
    uint32_t *id; int capid;      /* model polygon identity (render.h RFrame.qid), 0 = none */
    uint32_t *obj; int capobj;    /* model instance (RFrame.qobj), 0 = none */
    int      *ord; int cap_ord;     /* output indices of the 3D quads in draw-call order, then (from nord) the overlay/HUD quads in theirs */
    int       nord, nov;
    RFrame    f;
} Slot;

static Slot g_s[2];                 /* g_s[g_cur] = newest tick, the other = previous */
static int g_cur, g_have;           /* g_have: number of pushed frames (0, 1, 2+) */
static int g_on = -1;
static int g_dbg = -1;   /* VC2_INTERP_DBG bits (experiments): 1 = no UV signature, 2 = no coherence check, 4 = no shape check, 8 = no polygon identities, 16 = no rigid instances, 32 = log rigid / renumbered instances per tick, 64 = no instance matching (draw-order numbers) */
static RVertex *g_out; static int g_capout;
static RFrame g_of;
static int *g_pair; static int g_cappair, g_npair;   /* pairs: [2k] = index in newest, [2k+1] = index in previous */
static int *g_scr; static int g_capscr;
static float *g_est; static int g_capest;           /* per newest quad: mean screen displacement since the previous tick (dx, dy) and a valid flag */
static float g_cdx, g_cdy;
static int g_hide_sight;                             /* 1: the player-1 sight is not drawn (the page shows the OS cursor as the crosshair: no display latency) */                           /* live gun-sight offset (view units) applied to tag-1 quads at presentation */
static uint32_t g_hide_mask;                         /* web Modern HUD: quads with these tags (bit = tag, render.h r_quad_tag) are not drawn */
static int *g_hid; static int g_caphid, g_nhid;      /* quads moved off screen by the last interp_blend (restored from the newest tick at the next) */
static int32_t g_hud[64];                            /* what the hidden classic HUD showed in the last presented picture (interp.h interp_hud) */
static int g_n3d;                                    /* pairs [0, g_n3d) are 3D quads, the rest HUD quads */
static int g_lerp_ok;                                /* this interval may be blended */
static int g_st_match, g_st_total, g_st_rej, g_st_shape;
static double g_tot[10];   /* pushes, blended pushes, 3D quads, 3D pairs, rejected pairs, cut frames, HUD pairs, push ms, shape-rejected */

int interp_on(void)
{
    if (g_on < 0) { const char *h = getenv("VC2_HWCURSOR"); g_hide_sight = h && *h && *h != '0'; }
    if (g_on < 0) { const char *e = getenv("VC2_INTERP"); g_on = e && *e ? atoi(e) : 0; }   /* 1 = live smooth presentation, 2 = proof mode (blend built in replay too, never shown), 3 = present at the display rate without blending (live gun sight only) */
    return g_on;
}
void interp_set(int on) { g_on = on; }

static void *grow_(void *p, int *cap, int need, size_t el)
{
    if (need <= *cap) return p;
    int n = *cap ? *cap : 2048;
    while (n < need) n *= 2;
    p = realloc(p, (size_t)n * el);
    *cap = n;
    return p;
}

#define SRC_OV 0x100000
/* fill s->ord: the 3D quads of s in draw-call order, followed by the overlay quads in theirs */
static void order_quads(Slot *s, int nq)
{
    int i, pass, maxsrc, n = 0;
    s->ord = (int *)grow_(s->ord, &s->cap_ord, nq + 1, sizeof *s->ord);
    for (pass = 0; pass < 2; pass++) {
        int base = pass ? SRC_OV : 0;
        maxsrc = -1;
        for (i = 0; i < nq; i++) if (s->src[i] >= base && (pass || s->src[i] < SRC_OV) && s->src[i] - base > maxsrc) maxsrc = s->src[i] - base;
        g_scr = (int *)grow_(g_scr, &g_capscr, maxsrc + 2, sizeof *g_scr);
        for (i = 0; i <= maxsrc; i++) g_scr[i] = -1;
        for (i = 0; i < nq; i++) if (s->src[i] >= base && (pass || s->src[i] < SRC_OV)) g_scr[s->src[i] - base] = i;
        for (i = 0; i <= maxsrc; i++) if (g_scr[i] >= 0) s->ord[n++] = g_scr[i];
        if (!pass) s->nord = n;
    }
    s->nov = n - s->nord;
}

#define LOOK 16
/* pair the quads pord[0..pn) / cord[0..cn) (output indices in draw-call order) of both ticks by signature; appends to g_pair, returns the pair count */
static int pair_seq(const Slot *p, const int *pord, int pn, const Slot *c, const int *cord, int cn, int n)
{
    int i = 0, j = 0, d;
    while (i < pn && j < cn) {
        uint32_t sj = c->sig[cord[j]];
        if (p->sig[pord[i]] == sj) { g_pair[2 * n] = cord[j]; g_pair[2 * n + 1] = pord[i]; n++; i++; j++; continue; }
        for (d = 1; d <= LOOK; d++) {   /* quads of the previous tick that vanished, or new quads in this one: the smaller gap wins */
            if (i + d < pn && p->sig[pord[i + d]] == sj) { i += d; break; }
            if (j + d < cn && c->sig[cord[j + d]] == p->sig[pord[i]]) { j += d; break; }
        }
        if (d > LOOK) { i++; j++; }
    }
    return n;
}
/* exact pairing by polygon identity (r3d_model.c: model, its draw count in the frame, polygon index): the same polygon in both ticks, whatever
 * appeared or vanished around it, so neighbours share their in-between vertices (no seams) and look-alike faces (wheels, shadows) never cross.
 * Pairs go to g_pair in the newest tick's draw order; the quads without an identity are left in g_rp / g_rc (draw order) for pair_seq. */
static int *g_rp, *g_rc, g_caprp, g_caprc, g_nrp, g_nrc, g_nid;
static int pair_ids(const Slot *p, const Slot *c)
{
    static int *ht; static int capht;
    int size = 1, k, n = 0;
    while (size < 2 * p->nord + 2) size <<= 1;
    ht = (int *)grow_(ht, &capht, size, sizeof *ht);
    for (k = 0; k < size; k++) ht[k] = -1;
    g_rp = (int *)grow_(g_rp, &g_caprp, p->nord + 1, sizeof *g_rp);
    g_rc = (int *)grow_(g_rc, &g_caprc, c->nord + 1, sizeof *g_rc);
    g_nrp = g_nrc = 0;
    for (k = 0; k < p->nord; k++) {
        int q = p->ord[k]; uint32_t id = p->id[q], h;
        if (!id) { g_rp[g_nrp++] = q; continue; }
        for (h = (id * 2654435761u) & (uint32_t)(size - 1); ht[h] >= 0; h = (h + 1) & (uint32_t)(size - 1)) if (p->id[ht[h]] == id) break;
        if (ht[h] < 0) ht[h] = q;   /* (a duplicate identity keeps the first) */
    }
    for (k = 0; k < c->nord; k++) {
        int q = c->ord[k]; uint32_t id = c->id[q], h;
        if (!id) { g_rc[g_nrc++] = q; continue; }
        for (h = (id * 2654435761u) & (uint32_t)(size - 1); ht[h] >= 0; h = (h + 1) & (uint32_t)(size - 1))
            if (p->id[ht[h]] == id) { g_pair[2 * n] = q; g_pair[2 * n + 1] = ht[h]; n++; break; }
    }
    return n;
}
/* Model instances that spin too fast to blend (a wheel turns > ~35 degrees a tick): if any identity face of an instance fails the shape test,
 * none of its faces are blended; the whole instance shows the newest pose moved by its mean motion (the mean over all its matched faces:
 * rotation cancels out, the hub's travel is left), so it glides with its car instead of tearing into half-blended, half-snapped faces. */
static uint32_t *g_rkey; static float *g_rsum; static int g_caprk, g_caprs, g_rsize, g_nrigid;
static int rigid_slot(uint32_t ob)
{
    uint32_t h = (ob * 2654435761u) & (uint32_t)(g_rsize - 1);
    while (g_rkey[h] && g_rkey[h] != ob) h = (h + 1) & (uint32_t)(g_rsize - 1);
    return (int)h;
}
static int id_shape_ok(const RVertex *cv, const RVertex *pv, float maxd)
{
    float ac = 0, ap = 0, px2 = maxd * (3.0f / 120.0f);
    int a;
    for (a = 0; a < 4; a++) {
        int b2 = (a + 1) & 3;
        float ecx = cv[b2].x - cv[a].x, ecy = cv[b2].y - cv[a].y, epx = pv[b2].x - pv[a].x, epy = pv[b2].y - pv[a].y;
        float lc = sqrtf(ecx * ecx + ecy * ecy), lp = sqrtf(epx * epx + epy * epy);
        if (lc > px2 && lp > px2 && ecx * epx + ecy * epy < 0.82f * lc * lp) return 0;
        ac += cv[a].x * cv[b2].y - cv[b2].x * cv[a].y; ap += pv[a].x * pv[b2].y - pv[b2].x * pv[a].y;
    }
    return !((ac > 0) != (ap > 0) && fabsf(ac) > 8.f && fabsf(ap) > 8.f);
}
static void pair_quads(const Slot *p, const Slot *c, float maxd)
{
    int n;
    g_pair = (int *)grow_(g_pair, &g_cappair, 2 * (c->nord + c->nov + 1), sizeof *g_pair);
    n = g_nid = pair_ids(p, c);
    {   /* rigid instances (above): per instance the sum of its matched faces' mean motion, and whether any of them spun too far */
        int k, a;
        g_rsize = 64; while (g_rsize < 2 * n + 2) g_rsize <<= 1;
        g_rkey = (uint32_t *)grow_(g_rkey, &g_caprk, g_rsize, sizeof *g_rkey);
        g_rsum = (float *)grow_(g_rsum, &g_caprs, 4 * g_rsize, sizeof *g_rsum);
        memset(g_rkey, 0, (size_t)g_rsize * sizeof *g_rkey);
        g_nrigid = 0;
        for (k = 0; k < n && !(g_dbg & 16); k++) {
            int cq = g_pair[2 * k];
            uint32_t ob = c->obj[cq];
            const RVertex *cv = &c->v[cq * 4], *pv = &p->v[g_pair[2 * k + 1] * 4];
            float mx = 0, my = 0; int h, fin = 1;
            if (!ob) continue;
            for (a = 0; a < 4; a++) { float dx = cv[a].x - pv[a].x, dy = cv[a].y - pv[a].y; if (!(fabsf(dx) < maxd && fabsf(dy) < maxd)) fin = 0; mx += dx; my += dy; }
            if (!fin) continue;
            h = rigid_slot(ob);
            if (!g_rkey[h]) { g_rkey[h] = ob; g_rsum[4 * h] = g_rsum[4 * h + 1] = g_rsum[4 * h + 2] = g_rsum[4 * h + 3] = 0.f; }
            g_rsum[4 * h] += 0.25f * mx; g_rsum[4 * h + 1] += 0.25f * my; g_rsum[4 * h + 2] += 1.f;
            if (g_rsum[4 * h + 3] == 0.f && !id_shape_ok(cv, pv, maxd)) { g_rsum[4 * h + 3] = 1.f; g_nrigid++; }
        }
        if ((g_dbg & 32) && g_nrigid) { extern uint32_t plat_frame_count(void); fprintf(stderr, "interp: flip %u: %d rigid instances\n", plat_frame_count(), g_nrigid); }
    }
    n = pair_seq(p, g_rp, g_nrp, c, g_rc, g_nrc, n);
    g_n3d = n;
    n = pair_seq(p, p->ord + p->nord, p->nov, c, c->ord + c->nord, c->nov, n);
    /* reject pairs that moved too far or deformed (near-plane flips, cuts, teleports) */
    {
        int k, m = 0, m3 = 0, mid = 0, n3 = g_n3d;
        for (k = 0; k < n; k++) {
            const RVertex *cv = &c->v[g_pair[2 * k] * 4], *pv = &p->v[g_pair[2 * k + 1] * 4];
            float mx = 0, my = 0, dx[4], dy[4];
            int a, ok = 1;
            for (a = 0; a < 4; a++) {
                dx[a] = cv[a].x - pv[a].x; dy[a] = cv[a].y - pv[a].y;
                mx += dx[a]; my += dy[a];
                if (!(fabsf(dx[a]) < maxd && fabsf(dy[a]) < maxd)) ok = 0;          /* also rejects NaN */
                if (!(fabsf(cv[a].x) < 8192.f && fabsf(cv[a].y) < 8192.f)) ok = 0;
            }
            mx *= 0.25f; my *= 0.25f;
            for (a = 0; a < 4 && ok; a++) if (fabsf(dx[a] - mx) > maxd * 0.5f || fabsf(dy[a] - my) > maxd * 0.5f) ok = 0;
            if (ok && k < g_nid) {   /* identity pair: the same polygon. Rejected only when it flipped (turned away, crossed the near plane) or spun so far
                                      * (> ~35 degrees an edge) that a straight-line blend would visibly shrink it, and then with its whole model instance */
                uint32_t ob = c->obj[g_pair[2 * k]];
                if (ob && g_nrigid) { int h = rigid_slot(ob); if (g_rkey[h] == ob && g_rsum[4 * h + 3] != 0.f) ok = 0; }
                if (ok && !id_shape_ok(cv, pv, maxd)) ok = 0;
                if (!ok) g_st_shape++;
            } else if (ok && !(g_dbg & 4)) {   /* shape: a true pair keeps its edges (length + direction) and winding between two ticks; a mismatch (a wheel/tire face, a shadow
                         * piece, a re-clipped poly paired with a differently oriented one) lerps into a twisted bow-tie = black spikes / flickering textures */
                float ac = 0, ap = 0, px2 = maxd * (3.0f / 120.0f);
                for (a = 0; a < 4 && ok; a++) {
                    int b2 = (a + 1) & 3;
                    float ecx = cv[b2].x - cv[a].x, ecy = cv[b2].y - cv[a].y, epx = pv[b2].x - pv[a].x, epy = pv[b2].y - pv[a].y;
                    float lc = sqrtf(ecx * ecx + ecy * ecy), lp = sqrtf(epx * epx + epy * epy), dl = sqrtf((ecx - epx) * (ecx - epx) + (ecy - epy) * (ecy - epy));
                    if (dl > 0.3f * (lc > lp ? lc : lp) + px2) ok = 0;
                    ac += cv[a].x * cv[b2].y - cv[b2].x * cv[a].y; ap += pv[a].x * pv[b2].y - pv[b2].x * pv[a].y;
                }
                if (ok && ((ac > 0) != (ap > 0) || fabsf(ac) > 2.5f * fabsf(ap) + 8.f || fabsf(ap) > 2.5f * fabsf(ac) + 8.f)) ok = 0;
                if (!ok) g_st_shape++;
            }
            if (ok) { g_pair[2 * m] = g_pair[2 * k]; g_pair[2 * m + 1] = g_pair[2 * k + 1]; m++; if (k < n3) m3++; if (k < g_nid) mid++; }
        }
        g_st_rej = n - m; n = m; g_n3d = m3; g_nid = mid;
    }
    /* coherence: a 3D pair whose displacement disagrees with both neighbours in draw order (same object, as a rule) is a mismatch (repeated texture,
     * sequence shifted by a quad that appeared/vanished): drop it; it then moves with its neighbours (estimate below) instead of sliding to another tile */
    {
        int k, m = 0, m3 = 0, n3 = g_n3d;
        float tol = maxd * (12.0f / 120.0f);
        static float *dd; static int capdd;
        dd = (float *)grow_(dd, &capdd, 2 * n + 2, sizeof *dd);
        for (k = 0; k < n; k++) {
            const RVertex *cv = &c->v[g_pair[2 * k] * 4], *pv = &p->v[g_pair[2 * k + 1] * 4];
            dd[2 * k] = 0.25f * ((cv[0].x - pv[0].x) + (cv[1].x - pv[1].x) + (cv[2].x - pv[2].x) + (cv[3].x - pv[3].x));
            dd[2 * k + 1] = 0.25f * ((cv[0].y - pv[0].y) + (cv[1].y - pv[1].y) + (cv[2].y - pv[2].y) + (cv[3].y - pv[3].y));
        }
        for (k = 0; k < n; k++) {
            int keep = 1;
            if (k >= g_nid && k < n3 && n3 >= 3 && !(g_dbg & 2)) {   /* (identity pairs are exact) */
                int a = k > 0 ? k - 1 : k + 2, b = k + 1 < n3 ? k + 1 : k - 2;
                int fa = fabsf(dd[2 * k] - dd[2 * a]) > tol || fabsf(dd[2 * k + 1] - dd[2 * a + 1]) > tol;
                int fb = fabsf(dd[2 * k] - dd[2 * b]) > tol || fabsf(dd[2 * k + 1] - dd[2 * b + 1]) > tol;
                keep = !(fa && fb);
            }
            if (keep) { g_pair[2 * m] = g_pair[2 * k]; g_pair[2 * m + 1] = g_pair[2 * k + 1]; m++; if (k < n3) m3++; }
        }
        g_st_rej += n - m; n = m; g_n3d = m3;
    }
    g_npair = n;
}

/* per newest 3D quad: displacement estimate. Paired: its own mean motion. Unpaired (new, re-clipped, rejected): the nearest paired quad's in draw
 * order (within 8), so it moves with its object instead of standing at the new position while its neighbours glide (tears, flicker). */
static void estimate(const Slot *p, const Slot *c, int nq)
{
    int i, k;
    static int *pi; static int cappi;
    g_est = (float *)grow_(g_est, &g_capest, 3 * nq + 3, sizeof *g_est);
    pi = (int *)grow_(pi, &cappi, nq + 1, sizeof *pi);
    for (i = 0; i < nq; i++) { pi[i] = -1; g_est[3 * i + 2] = 0.f; }
    for (k = 0; k < g_n3d; k++) pi[g_pair[2 * k]] = g_pair[2 * k + 1];
    for (k = 0; k < c->nord; k++) {
        int q = c->ord[k], j = pi[q];
        if (j < 0) continue;
        const RVertex *cv = &c->v[q * 4], *pv = &p->v[j * 4];
        g_est[3 * q] = 0.25f * ((cv[0].x - pv[0].x) + (cv[1].x - pv[1].x) + (cv[2].x - pv[2].x) + (cv[3].x - pv[3].x));
        g_est[3 * q + 1] = 0.25f * ((cv[0].y - pv[0].y) + (cv[1].y - pv[1].y) + (cv[2].y - pv[2].y) + (cv[3].y - pv[3].y));
        g_est[3 * q + 2] = 1.f;
    }
    for (k = 0; k < c->nord; k++) {
        int q = c->ord[k], d, src = -1;
        if (pi[q] >= 0) continue;
        uint32_t ob = c->obj[q];   /* a model polygon borrows only from its own model instance (never from the next object in draw order) */
        if (ob && g_nrigid) { int h = rigid_slot(ob); if (g_rkey[h] == ob && g_rsum[4 * h + 3] != 0.f) {
            g_est[3 * q] = g_rsum[4 * h] / g_rsum[4 * h + 2]; g_est[3 * q + 1] = g_rsum[4 * h + 1] / g_rsum[4 * h + 2]; g_est[3 * q + 2] = 2.f; continue; } }
        for (d = 1; d <= (ob ? 64 : 8) && src < 0; d++) {
            if (k - d >= 0 && pi[c->ord[k - d]] >= 0 && c->obj[c->ord[k - d]] == ob) src = c->ord[k - d];
            else if (k + d < c->nord && pi[c->ord[k + d]] >= 0 && c->obj[c->ord[k + d]] == ob) src = c->ord[k + d];
        }
        if (src >= 0) { g_est[3 * q] = g_est[3 * src]; g_est[3 * q + 1] = g_est[3 * src + 1]; g_est[3 * q + 2] = 2.f; }
    }
}

/* Instance matching. render.c numbers the instances of a model by draw order (obj = model hash in bits 11..31, draw count in bits 1..10), so
 * when one of several look-alike enemies is skipped for a tick (a dying one blinks), the ones drawn after it take each other's numbers and their
 * polygons would pair with a different enemy's. Here every instance of the newest tick is renumbered to the previous tick's instance of the same
 * model nearest on screen (greedy, closest first, within maxd); one with no partner gets a number unused in the previous tick (it appears
 * unblended). Its polygon identities follow (id = obj ^ an even per-polygon term, render.c / r3d_model.c). */
typedef struct Inst { uint32_t ob, nob; float x, y, w; int n; } Inst;
static int inst_collect(const Slot *s, Inst **pi, int *cap)
{
    static int *ht; static int capht;
    int size = 64, k, n = 0;
    while (size < 2 * s->nord + 2) size <<= 1;
    ht = (int *)grow_(ht, &capht, size, sizeof *ht);
    for (k = 0; k < size; k++) ht[k] = -1;
    for (k = 0; k < s->nord; k++) {
        int q = s->ord[k], a; uint32_t ob = s->obj[q], h;
        if (!ob) continue;
        for (h = (ob * 2654435761u) & (uint32_t)(size - 1); ht[h] >= 0; h = (h + 1) & (uint32_t)(size - 1)) if ((*pi)[ht[h]].ob == ob) break;
        if (ht[h] < 0) {
            *pi = (Inst *)grow_(*pi, cap, n + 1, sizeof **pi);
            ht[h] = n; (*pi)[n].ob = (*pi)[n].nob = ob; (*pi)[n].x = (*pi)[n].y = (*pi)[n].w = 0.f; (*pi)[n].n = 0; n++;
        }
        Inst *in = &(*pi)[ht[h]];
        for (a = 0; a < 4; a++) { const RVertex *v = &s->v[q * 4 + a]; if (fabsf(v->x) < 8192.f && fabsf(v->y) < 8192.f) { in->x += v->x; in->y += v->y; in->w += v->w; in->n++; } }
    }
    for (k = 0; k < n; k++) if ((*pi)[k].n) { float r = 1.f / (float)(*pi)[k].n; (*pi)[k].x *= r; (*pi)[k].y *= r; (*pi)[k].w *= r; }
    return n;
}
static int inst_cmp(const void *a, const void *b) { uint32_t x = ((const Inst *)a)->ob, y = ((const Inst *)b)->ob; return x < y ? -1 : x > y; }
typedef struct ICand { float d; int i, j; } ICand;
static int icand_cmp(const void *a, const void *b) { float x = ((const ICand *)a)->d, y = ((const ICand *)b)->d; return x < y ? -1 : x > y; }
static int g_nremap, g_nswap;
static void match_instances(const Slot *p, Slot *c, float maxd)
{
    static Inst *ip, *ic; static int capip, capic;
    static ICand *cd; static int capcd;
    static uint8_t *usedp; static int capu;
    int np = inst_collect(p, &ip, &capip), nc = inst_collect(c, &ic, &capic), a = 0, b = 0, k;
    g_nremap = g_nswap = 0;
    if (!nc) return;
    qsort(ip, (size_t)np, sizeof *ip, inst_cmp);
    qsort(ic, (size_t)nc, sizeof *ic, inst_cmp);
    usedp = (uint8_t *)grow_(usedp, &capu, np + 1, 1);
    memset(usedp, 0, (size_t)np + 1);
    while (b < nc) {   /* per model: the instances [a0, a) of the previous tick and [b0, b) of the newest */
        uint32_t m = ic[b].ob >> 11;
        int b0 = b, a0, nn = 0, i, j;
        while (a < np && (ip[a].ob >> 11) < m) a++;
        a0 = a;
        while (a < np && (ip[a].ob >> 11) == m) a++;
        while (b < nc && (ic[b].ob >> 11) == m) b++;
        if (a == a0 || (a - a0 == 1 && b - b0 == 1 && ip[a0].ob == ic[b0].ob)) { if (a > a0) usedp[a0] = 1; continue; }   /* the usual cases: a new model, or one instance with the same number */
        for (j = b0; j < b; j++) ic[j].nob = 0;
        if ((a - a0) * (b - b0) <= 4096) {
            cd = (ICand *)grow_(cd, &capcd, (a - a0) * (b - b0) + 1, sizeof *cd);
            for (i = a0; i < a; i++) for (j = b0; j < b; j++) {
                float dx = ic[j].x - ip[i].x, dy = ic[j].y - ip[i].y, sw = ic[j].w + ip[i].w;
                float d = sqrtf(dx * dx + dy * dy) + (sw > 0.f ? maxd * fabsf(ic[j].w - ip[i].w) / sw : 0.f);
                if (d < maxd) { cd[nn].d = d - (ic[j].ob == ip[i].ob ? 0.5f : 0.f); cd[nn].i = i; cd[nn].j = j; nn++; }
            }
            qsort(cd, (size_t)nn, sizeof *cd, icand_cmp);
            for (k = 0; k < nn; k++) if (!usedp[cd[k].i] && !ic[cd[k].j].nob) { usedp[cd[k].i] = 1; ic[cd[k].j].nob = ip[cd[k].i].ob; }
        } else for (j = b0; j < b; j++) ic[j].nob = ic[j].ob;   /* (too many to match: keep the draw order numbers) */
        for (j = b0; j < b; j++) if (!ic[j].nob) {   /* no partner: a number no previous instance of this model has, nor a newest one already holds */
            uint32_t cand = (m << 11) | 1u; int t, clash = 1;
            for (t = 1023; t >= 0 && clash; t--) {
                cand = (m << 11) | ((uint32_t)t << 1) | 1u; clash = 0;
                for (i = a0; i < a && !clash; i++) if (ip[i].ob == cand) clash = 1;
                for (i = b0; i < b && !clash; i++) if (ic[i].nob == cand) clash = 1;
            }
            ic[j].nob = clash ? 0 : cand;
        }
        for (j = b0; j < b; j++) if (ic[j].nob != ic[j].ob) {
            g_nremap++;
            for (i = a0; i < a; i++) if (ip[i].ob == ic[j].ob) { g_nswap++; break; }   /* its draw-order number belongs to another previous instance: the old pairing was wrong */
        }
    }
    if (!g_nremap) return;
    {   /* rewrite the newest tick's instance numbers and identities (hash: old number -> new) */
        static uint32_t *hk, *hv; static int caphk, caphv;
        int size = 64; uint32_t h;
        while (size < 2 * nc + 2) size <<= 1;
        hk = (uint32_t *)grow_(hk, &caphk, size, sizeof *hk); hv = (uint32_t *)grow_(hv, &caphv, size, sizeof *hv);
        memset(hk, 0, (size_t)size * sizeof *hk);
        for (k = 0; k < nc; k++) if (ic[k].nob != ic[k].ob) {
            for (h = (ic[k].ob * 2654435761u) & (uint32_t)(size - 1); hk[h]; h = (h + 1) & (uint32_t)(size - 1)) ;
            hk[h] = ic[k].ob; hv[h] = ic[k].nob;
        }
        for (k = 0; k < c->nord; k++) {
            int q = c->ord[k]; uint32_t ob = c->obj[q];
            if (!ob) continue;
            for (h = (ob * 2654435761u) & (uint32_t)(size - 1); hk[h] && hk[h] != ob; h = (h + 1) & (uint32_t)(size - 1)) ;
            if (!hk[h]) continue;
            c->obj[q] = hv[h];
            c->id[q] = hv[h] && c->id[q] ? c->id[q] ^ ob ^ hv[h] : 0;
        }
    }
    if (g_dbg & 32) { extern uint32_t plat_frame_count(void); fprintf(stderr, "interp: flip %u: %d instances renumbered, %d swapped\n", plat_frame_count(), g_nremap, g_nswap); }
}

void interp_report(void);
void interp_push(const RFrame *f, double dt_ms)
{
    Slot *c, *p;
    double t0 = now_ms();
    static int reg;
    if (!reg) { reg = 1; if (getenv("VC2_INTERP_STATS") || getenv("VC2_PORT_PROF")) { atexit(interp_report); reg = 2; } }
    int nq = f->nquads;
    g_cur ^= 1;
    c = &g_s[g_cur]; p = &g_s[g_cur ^ 1];
    c->v = (RVertex *)grow_(c->v, &c->capv, nq * 4 + 4, sizeof *c->v);
    c->b = (RBatch *)grow_(c->b, &c->capb, f->nbatches + 1, sizeof *c->b);
    c->src = (int *)grow_(c->src, &c->capq, nq + 1, sizeof *c->src);
    { int cq = c->capq; c->sig = (uint32_t *)realloc(c->sig, (size_t)(cq ? cq : 1) * sizeof *c->sig); }
    c->tag = (uint8_t *)grow_(c->tag, &c->capt, nq + 1, sizeof *c->tag);
    if (nq) { memcpy(c->v, f->verts, (size_t)nq * 4 * sizeof *c->v); memcpy(c->src, f->qsrc, (size_t)nq * sizeof *c->src); memcpy(c->sig, f->qsig, (size_t)nq * sizeof *c->sig); }
    if (nq) { if (f->qtag) memcpy(c->tag, f->qtag, (size_t)nq); else memset(c->tag, 0, (size_t)nq); }
    c->id = (uint32_t *)grow_(c->id, &c->capid, nq + 1, sizeof *c->id);
    if (nq) { if (f->qid && !(g_dbg > 0 && (g_dbg & 8))) memcpy(c->id, f->qid, (size_t)nq * sizeof *c->id); else memset(c->id, 0, (size_t)nq * sizeof *c->id); }
    c->obj = (uint32_t *)grow_(c->obj, &c->capobj, nq + 1, sizeof *c->obj);
    if (nq) { if (f->qobj && !(g_dbg > 0 && (g_dbg & 8))) memcpy(c->obj, f->qobj, (size_t)nq * sizeof *c->obj); else memset(c->obj, 0, (size_t)nq * sizeof *c->obj); }
    if (g_dbg < 0) { const char *e = getenv("VC2_INTERP_DBG"); g_dbg = e && *e ? atoi(e) : 0; }
    if (!(g_dbg & 1)) {   /* signature += the quad's texture coordinates: tiles sharing a texture (walls, road) differ in UVs, so a shifted sequence no longer pairs neighbours */
        int i, a;
        for (i = 0; i < nq; i++) {
            uint32_t h = c->sig[i];
            if (c->src[i] < 0 || c->src[i] >= SRC_OV) continue;
            for (a = 0; a < 4; a++) {
                h = (h ^ (uint32_t)(int32_t)lrintf(c->v[i * 4 + a].u * 4096.f)) * 16777619u;
                h = (h ^ (uint32_t)(int32_t)lrintf(c->v[i * 4 + a].v * 4096.f)) * 16777619u;
            }
            c->sig[i] = h;
        }
    }
    if (f->nbatches) memcpy(c->b, f->batches, (size_t)f->nbatches * sizeof *c->b);
    c->f = *f; c->f.verts = c->v; c->f.batches = c->b; c->f.qsrc = c->src; c->f.qsig = c->sig; c->f.qtag = c->tag; c->f.qid = c->id; c->f.qobj = c->obj;
    order_quads(c, nq);
    g_out = (RVertex *)grow_(g_out, &g_capout, nq * 4 + 4, sizeof *g_out);
    if (nq) memcpy(g_out, c->v, (size_t)nq * 4 * sizeof *g_out);
    g_of = c->f; g_of.verts = g_out;
    g_nhid = 0;
    g_have++;
    g_npair = 0; g_st_match = g_st_rej = 0; g_st_total = c->nord;
    g_lerp_ok = g_have >= 2 && dt_ms > 5.0 && dt_ms < 75.0 && g_on != 3;
    if (g_lerp_ok) {
        float maxd = 120.0f * (f->view_w ? f->view_w / 640.0f : 1.0f);
        if (!(g_dbg & 64)) match_instances(p, c, maxd);
        pair_quads(p, c, maxd);
        if (c->nord >= 16 && g_n3d * 4 < c->nord) g_npair = g_n3d = 0;     /* barely any overlap with the last tick: a cut, show the new scene whole */
        if (g_npair) estimate(p, c, nq);
        if (g_npair == 0 && g_st_total >= 16) g_tot[5]++;
        g_st_match = g_n3d;
        g_tot[1]++; g_tot[3] += g_n3d; g_tot[4] += g_st_rej; g_tot[6] += g_npair - g_n3d;   /* (a cut tick zeroes g_npair, not g_n3d) */
    }
    g_tot[0]++; g_tot[2] += g_st_total; g_tot[7] += now_ms() - t0; g_tot[8] += g_st_shape; g_st_shape = 0; if (g_lerp_ok) g_tot[9] += g_nid;
    if (reg == 2 && g_tot[0] >= 2000) interp_report();   /* stats runs: a line every 2000 ticks (replay exits with _exit, no atexit) */
}

void interp_report(void)
{
    if (g_tot[0] > 0)
        fprintf(stderr, "port-prof: interp %.0f ticks (%.0f blendable): 3D quads/tick %.0f, paired %.1f%%, delta-rejected %.2f/tick, cut ticks %.0f, HUD pairs/tick %.1f, push (copy+pair) %.3f ms/tick, shape-rejected %.1f/tick, identity pairs %.1f/tick\n",
                g_tot[0], g_tot[1], g_tot[2] / g_tot[0], g_tot[2] ? 100.0 * g_tot[3] / g_tot[2] : 0.0, g_tot[1] ? g_tot[4] / g_tot[1] : 0.0, g_tot[5], g_tot[1] ? g_tot[6] / g_tot[1] : 0.0, g_tot[7] / g_tot[0], g_tot[1] ? g_tot[8] / g_tot[1] : 0.0, g_tot[1] ? g_tot[9] / g_tot[1] : 0.0);
    memset(g_tot, 0, sizeof g_tot);
}

/* Web Modern HUD: note what the tagged classic HUD quads show in this picture (presence per side, heart count, lock-on ring circles in
 * view units with their progress), then move them off screen (they come back from the newest tick at the next call). g_hud layout:
 * [0] sequence, [1] view_w, [2] view_h; per side (0 = left / player 1, 1 = right) at 4 + 8 * side: drum, hearts, RELOAD, PRESS START,
 * hit-score popup, JUSTICE text, continue screen SCORE (shown, not hidden); [20] credits shown; [24] ring count, ring i at 25 + 5 * i: record, centre x * 16, centre y * 16,
 * diameter * 16, progress * 1000. */
static void hud_collect(const Slot *c)
{
    float bb[4][4]; int have[4] = { 0, 0, 0, 0 };
    int k, a, i, n = c->f.nquads;
    float half = (float)(c->f.view_w ? c->f.view_w : 640) * 0.5f;
    memset(g_hud + 4, 0, sizeof g_hud - 4 * sizeof *g_hud);
    g_hud[0]++; g_hud[1] = c->f.view_w ? c->f.view_w : 640; g_hud[2] = c->f.view_h ? c->f.view_h : 480;
    for (k = 0; k < n; k++) {
        int t = c->tag[k];
        const RVertex *o = &g_out[k * 4];
        if (t == 14) { g_hud[4 + 8 * ((o[0].x + o[2].x) * 0.5f >= half) + 6] = 1; continue; }   /* noted only */
        if (!t || !(g_hide_mask >> t & 1)) continue;
        if (t >= 3 && t <= 6) {
            int r = t - 3;
            for (a = 0; a < 4; a++) {
                float x = o[a].x, y = o[a].y;
                if (!(x > -8192.f && x < 8192.f && y > -8192.f && y < 8192.f)) continue;
                if (!have[r]) { bb[r][0] = bb[r][2] = x; bb[r][1] = bb[r][3] = y; have[r] = 1; }
                if (x < bb[r][0]) bb[r][0] = x;
                if (x > bb[r][2]) bb[r][2] = x;
                if (y < bb[r][1]) bb[r][1] = y;
                if (y > bb[r][3]) bb[r][3] = y;
            }
        } else if (t >= 7 && t <= 13) {
            int side = (o[0].x + o[2].x) * 0.5f >= half;
            int32_t *h = g_hud + 4 + 8 * side;
            switch (t) {
            case 7: h[0] = 1; break;
            case 8: h[1]++; break;
            case 9: h[2] = 1; break;
            case 10: g_hud[20] = 1; break;
            case 11: h[3] = 1; break;
            case 12: h[4] = 1; break;
            case 13: h[5] = 1; break;
            }
        }
        g_hid = (int *)grow_(g_hid, &g_caphid, g_nhid + 1, sizeof *g_hid);
        g_hid[g_nhid++] = k;
        for (a = 0; a < 4; a++) { g_out[k * 4 + a].x = -100000.f; g_out[k * 4 + a].y = -100000.f; }
    }
    for (i = 0; i < 4; i++) {
        int32_t *r;
        if (!have[i] || g_hud[24] >= 4) continue;
        r = g_hud + 25 + 5 * g_hud[24]++;
        r[0] = i; r[1] = (int32_t)lrintf((bb[i][0] + bb[i][2]) * 8.f); r[2] = (int32_t)lrintf((bb[i][1] + bb[i][3]) * 8.f);
        { float w = bb[i][2] - bb[i][0], hh = bb[i][3] - bb[i][1]; r[3] = (int32_t)lrintf((w > hh ? w : hh) * 16.f); }
        { float t = r_ring_t[i]; if (!(t >= 0.f)) t = 0.f; if (t > 1.f) t = 1.f; r[4] = (int32_t)lrintf(t * 1000.f); }
    }
}
void interp_set_hud(int modern) { g_hide_mask = modern ? 0x3ff8u : 0u; }   /* tags 3..13 */
const int32_t *interp_hud(void) { return g_hide_mask ? g_hud : NULL; }

const RFrame *interp_blend(float alpha)
{
    const Slot *c = &g_s[g_cur], *p = &g_s[g_cur ^ 1];
    int k, a;
    if (!g_have) return NULL;
    for (k = 0; k < g_nhid; k++) memcpy(&g_out[g_hid[k] * 4], &c->v[g_hid[k] * 4], 4 * sizeof *g_out);   /* un-hide: positions are rebuilt below */
    g_nhid = 0;
    if (alpha < 0.f) alpha = 0.f;
    if (alpha > 1.f) alpha = 1.f;
    if (g_npair) {   /* unpaired 3D quads with an estimate: newest position minus the rest of their object's motion */
        float r = 1.f - alpha;
        for (k = 0; k < c->nord; k++) {
            int q = c->ord[k];
            if (g_est[3 * q + 2] != 2.f) continue;
            for (a = 0; a < 4; a++) { g_out[q * 4 + a].x = c->v[q * 4 + a].x - r * g_est[3 * q]; g_out[q * 4 + a].y = c->v[q * 4 + a].y - r * g_est[3 * q + 1]; }
        }
    }
    for (k = 0; k < g_npair; k++) {
        const RVertex *cv = &c->v[g_pair[2 * k] * 4], *pv = &p->v[g_pair[2 * k + 1] * 4];
        RVertex *o = &g_out[g_pair[2 * k] * 4];
        for (a = 0; a < 4; a++) {
            o[a].x = pv[a].x + (cv[a].x - pv[a].x) * alpha;
            o[a].y = pv[a].y + (cv[a].y - pv[a].y) * alpha;
            o[a].w = pv[a].w + (cv[a].w - pv[a].w) * alpha;
        }
    }
    for (k = 0; k < c->f.nquads; k++) {   /* the player-1 gun sight: newest position + live pointer offset, never blended (g_hide_sight: moved off screen, the page shows a hardware crosshair cursor instead) */
        if (c->tag[k] != 1) continue;
        if (g_hide_sight) { for (a = 0; a < 4; a++) { g_out[k * 4 + a].x = -100000.f; g_out[k * 4 + a].y = -100000.f; } continue; }
        {   /* g_cdx/g_cdy are Saturn units (352x240 across the view, r3d_sprite.c sat_x/sat_y) */
            float sx = (float)(c->f.view_w ? c->f.view_w : 640) * (1.0f / 352.0f), sy = (float)(c->f.view_h ? c->f.view_h : 480) * (1.0f / 240.0f);
            for (a = 0; a < 4; a++) { g_out[k * 4 + a].x = c->v[k * 4 + a].x + g_cdx * sx; g_out[k * 4 + a].y = c->v[k * 4 + a].y + g_cdy * sy; g_out[k * 4 + a].w = c->v[k * 4 + a].w; }
        }
    }
    if (g_hide_mask) hud_collect(c);
    return &g_of;
}

/* Debug (VC2_DUMP_NOHUD): a copy of f without the HUD: overlay sprites (qsrc >= 0x100000), the gun sight (tags 1, 2) and the lock-on rings (tag 3) moved off screen. */
const RFrame *interp_strip_hud(const RFrame *f)
{
    static RFrame o; static RVertex *v; static int cap;
    int k, a;
    if (!f || !f->qsrc) return f;
    v = (RVertex *)grow_(v, &cap, f->nquads * 4 + 4, sizeof *v);
    memcpy(v, f->verts, (size_t)f->nquads * 4 * sizeof *v);
    for (k = 0; k < f->nquads; k++)
        if (f->qsrc[k] >= 0x100000 || (f->qtag && f->qtag[k])) for (a = 0; a < 4; a++) { v[k * 4 + a].x = -100000.f; v[k * 4 + a].y = -100000.f; }
    o = *f; o.verts = v;
    return &o;
}

void interp_set_cursor_offset(float dx, float dy) { g_cdx = dx; g_cdy = dy; }
void interp_hide_sight(int on) { g_hide_sight = on; }

void interp_stats(int *matched, int *total3d, int *rejected)
{
    if (matched) *matched = g_st_match;
    if (total3d) *total3d = g_st_total;
    if (rejected) *rejected = g_st_rej;
}
