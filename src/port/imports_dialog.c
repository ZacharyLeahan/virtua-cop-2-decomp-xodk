/* VC2_PORT (port-fix): a small model of Win32 modal dialog boxes, enough to run the exe's own dialog procs (settings, device select, key/pad config,
 * statistics, high scores) so that replay can follow a Wine run that drives them from wmcmd.txt (docs/port.md "Port replay").
 *
 * Nothing is drawn. DialogBoxParamA parses the dialog template from the exe's resources (the image is mapped at its original VAs; .rsrc at 0x808000),
 * creates the controls (class, style, id; text, check state, combo/list items, tab items, enabled/visible), calls the dialog proc with WM_INITDIALOG and then
 * "pumps" it: the wmcmd actions for the command in flight are executed one per pump exactly like src/harness/wmcmd.c does (BM_CLICK, CB_SETCURSEL +
 * WM_COMMAND, TCM_SETCURSEL + WM_NOTIFY, WM_SETTEXT, WM_COMMAND(n), WM_CLOSE), and once the list is used up Cancel, OK, WM_CLOSE are tried in turn until the
 * proc calls EndDialog. Without a wmcmd command in flight (normal runs) the dialog is cancelled at once (WM_COMMAND IDCANCEL), as before.
 * Control windows are fake handles (0x40000000 | depth << 16 | id). Timers do not fire. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define PSTD __attribute__((stdcall))
extern void plat_log(const char *fmt, ...);
typedef intptr_t (PSTD *DLGPROCT)(void *, unsigned, uintptr_t, intptr_t);

enum { C_BUTTON = 1, C_EDIT, C_STATIC, C_LIST, C_COMBO, C_TAB, C_SCROLL, C_OTHER, C_TRACK };   /* C_TRACK: trackbar, pos in cursel, range in nticks..nitems */
#define MAXCTL 160
#define MAXITEM 64
typedef struct {
    int id, cls, style, check, cursel, nitems, nticks, enabled, visible, group;
    char text[96];
    char items[MAXITEM][48];
    uint32_t idata[MAXITEM];
} Ctl;
typedef struct { Ctl c[MAXCTL]; int n; int ended; intptr_t result; DLGPROCT proc; int depth; } Dlg;
static Dlg *g_dlgs[4]; static int g_depth;

/* ---- wmcmd action script (set by core_replay.c for the command in flight) */
typedef struct { char kind; int a1, a2, a3; char str[64]; } DlgAct;
static DlgAct *g_acts; static int g_nacts, g_actIdx, g_phase;
void port_dlg_script(DlgAct *acts, int n) { g_acts = acts; g_nacts = n; g_actIdx = 0; g_phase = 0; }
int port_dlg_script_active(void) { return g_acts != NULL; }
void port_dlg_script_end(void) { g_acts = NULL; g_nacts = 0; }

#define HWND_CTL(depth, id) ((void *)(uintptr_t)(0x40000000u | ((unsigned)(depth) << 16) | ((unsigned)(id) & 0xffff)))
static Ctl *ctl_of(void *h)
{
    uintptr_t v = (uintptr_t)h;
    if ((v & 0xff000000u) != 0x40000000u) return NULL;
    unsigned d = (v >> 16) & 0xff, id = v & 0xffff;
    if (d >= 4 || !g_dlgs[d]) return NULL;
    for (int i = 0; i < g_dlgs[d]->n; i++) if (g_dlgs[d]->c[i].id == (int)id) return &g_dlgs[d]->c[i];
    return NULL;
}
static Dlg *dlg_of(void *h) { uintptr_t v = (uintptr_t)h; unsigned d = (v >> 16) & 0xff; return (v & 0xff000000u) == 0x40000000u && d < 4 ? g_dlgs[d] : NULL; }

/* ---- resource lookup: RT_DIALOG (5) by integer id or by name */
static const uint8_t *rva(uint32_t r) { return (const uint8_t *)(uintptr_t)(0x400000u + r); }
static const uint8_t *res_dir_entry(const uint8_t *dir, const uint8_t *rsrc, int byId, uint32_t id, const char *name)
{
    uint16_t nn = *(const uint16_t *)(dir + 12), ni = *(const uint16_t *)(dir + 14);
    const uint8_t *e = dir + 16;
    if (byId) {
        e += 8 * nn;
        for (int i = 0; i < ni; i++, e += 8) if (*(const uint32_t *)e == id) return rsrc + (*(const uint32_t *)(e + 4) & 0x7fffffffu);
    } else {
        for (int i = 0; i < nn; i++, e += 8) {
            const uint16_t *s = (const uint16_t *)(rsrc + (*(const uint32_t *)e & 0x7fffffffu));
            int len = s[0], k = 0;
            for (; k < len && name[k]; k++) if ((s[1 + k] | 0x20) != (name[k] | 0x20) && s[1 + k] != (uint16_t)name[k]) break;
            if (k == len && !name[k]) return rsrc + (*(const uint32_t *)(e + 4) & 0x7fffffffu);
        }
    }
    return NULL;
}
static const uint8_t *find_dialog(const char *tmpl)
{
    const uint8_t *rsrc = rva(0x808000 - 0x400000);
    const uint8_t *t = res_dir_entry(rsrc, rsrc, 1, 5, NULL);                    /* type RT_DIALOG */
    if (!t) return NULL;
    int byId = ((uintptr_t)tmpl >> 16) == 0;
    const uint8_t *n = res_dir_entry(t, rsrc, byId, (uint32_t)(uintptr_t)tmpl, tmpl);
    if (!n) return NULL;
    uint16_t nn = *(const uint16_t *)(n + 12), ni = *(const uint16_t *)(n + 14);
    if (nn + ni == 0) return NULL;
    const uint8_t *lang = rsrc + (*(const uint32_t *)(n + 16 + 4) & 0x7fffffffu);   /* first language */
    return rva(*(const uint32_t *)lang);
}
static const uint8_t *skip_sz_or_ord(const uint8_t *p)
{
    uint16_t w = *(const uint16_t *)p;
    if (w == 0) return p + 2;
    if (w == 0xffff) return p + 4;
    while (*(const uint16_t *)p) p += 2;
    return p + 2;
}
static void wide_to_char(const uint8_t *p, char *out, size_t n)
{
    size_t i = 0;
    if (*(const uint16_t *)p == 0xffff) { out[0] = 0; return; }
    for (; i + 1 < n && ((const uint16_t *)p)[i]; i++) out[i] = (char)((const uint16_t *)p)[i];
    out[i] = 0;
}
static int cls_of(const uint8_t *p, uint32_t style)
{
    uint16_t w = *(const uint16_t *)p;
    if (w == 0xffff) {
        switch (*(const uint16_t *)(p + 2)) {
        case 0x80: return C_BUTTON; case 0x81: return C_EDIT; case 0x82: return C_STATIC; case 0x83: return C_LIST; case 0x84: return C_SCROLL; case 0x85: return C_COMBO;
        default: return C_OTHER;
        }
    }
    char nm[40]; wide_to_char(p, nm, sizeof nm); (void)style;
    if (!strcasecmp(nm, "Button")) return C_BUTTON;
    if (!strcasecmp(nm, "Edit")) return C_EDIT;
    if (!strcasecmp(nm, "Static")) return C_STATIC;
    if (!strcasecmp(nm, "ListBox")) return C_LIST;
    if (!strcasecmp(nm, "ComboBox")) return C_COMBO;
    if (!strcasecmp(nm, "SysTabControl32")) return C_TAB;
    if (!strcasecmp(nm, "msctls_trackbar32")) return C_TRACK;
    return C_OTHER;
}
static void build_controls(Dlg *d, const uint8_t *t)
{
    uint32_t style = *(const uint32_t *)t;
    uint16_t cdit = *(const uint16_t *)(t + 8);
    const uint8_t *p = t + 18;
    p = skip_sz_or_ord(p);                              /* menu */
    p = skip_sz_or_ord(p);                              /* class */
    p = skip_sz_or_ord(p);                              /* title */
    if (style & 0x40) { p += 2; p = skip_sz_or_ord(p); }   /* DS_SETFONT: point size + face */
    for (int i = 0; i < cdit && d->n < MAXCTL; i++) {
        p = (const uint8_t *)(((uintptr_t)p + 3) & ~3u);
        Ctl *c = &d->c[d->n++];
        memset(c, 0, sizeof *c);
        c->style = (int)*(const uint32_t *)p;
        c->id = *(const uint16_t *)(p + 16);
        p += 18;
        c->cls = cls_of(p, (uint32_t)c->style);
        p = skip_sz_or_ord(p);
        wide_to_char(p, c->text, sizeof c->text);
        p = skip_sz_or_ord(p);
        p += 2 + *(const uint16_t *)p;                  /* creation data */
        c->enabled = !(c->style & 0x08000000); c->visible = !!(c->style & 0x10000000); c->group = !!(c->style & 0x20000);
        if (c->cls == C_COMBO || c->cls == C_LIST || c->cls == C_TAB) c->cursel = -1;
        if (c->cls == C_TRACK) c->nitems = 100;
    }
}

/* ---- messages to control windows */
static void click_effect(Dlg *d, Ctl *c)
{
    if (c->cls != C_BUTTON) return;
    switch (c->style & 0xf) {
    case 3: case 6: c->check = c->check ? 0 : 1; break;                 /* BS_AUTOCHECKBOX / AUTO3STATE toggle (plain BS_CHECKBOX does not) */
    case 9: {                                                           /* BS_AUTORADIOBUTTON: check it, uncheck the rest of its group */
        int idx = (int)(c - d->c), lo = idx, hi = idx;
        while (lo > 0 && !d->c[lo].group) lo--;
        while (hi + 1 < d->n && !d->c[hi + 1].group) hi++;
        for (int k = lo; k <= hi; k++) if (d->c[k].cls == C_BUTTON && (d->c[k].style & 0xf) == 9) d->c[k].check = 0;
        c->check = 1; break; }
    default: break;
    }
}
static void notify_cmd(Dlg *d, int id, int code, void *hctl) { d->proc((void *)(uintptr_t)(0x40000000u | ((unsigned)d->depth << 16)), 0x111, ((unsigned)code << 16) | (unsigned)(id & 0xffff), (intptr_t)hctl); }

static intptr_t ctl_message(void *h, unsigned msg, uintptr_t w, intptr_t l)
{
    Ctl *c = ctl_of(h); Dlg *d = dlg_of(h);
    if (!c || !d) return 0;
    if (c->cls == C_TRACK) {   /* trackbar: TBM_GETPOS 0x400, SETPOS 0x405, SETRANGE 0x406, SETRANGEMIN 0x407, SETRANGEMAX 0x408, GETRANGEMIN/MAX 0x401/0x402 */
        int *pos = &c->cursel, *lo = &c->nticks, *hi = &c->nitems;
        switch (msg) {
        case 0x400: return *pos;
        case 0x401: return *lo;
        case 0x402: return *hi;
        case 0x405: *pos = (int)l < *lo ? *lo : (int)l > *hi ? *hi : (int)l; return 0;
        case 0x406: *lo = (int16_t)(l & 0xffff); *hi = (int16_t)((l >> 16) & 0xffff); if (*pos < *lo) *pos = *lo; if (*pos > *hi) *pos = *hi; return 0;
        case 0x407: *lo = (int)l; if (*pos < *lo) *pos = *lo; return 0;
        case 0x408: *hi = (int)l; if (*pos > *hi) *pos = *hi; return 0;
        default: break;
        }
    }
    switch (msg) {
    case 0x0c: strncpy(c->text, (const char *)l, sizeof c->text - 1); c->text[sizeof c->text - 1] = 0; return 1;                 /* WM_SETTEXT */
    case 0x0d: { size_t n = strlen(c->text); if (w) { strncpy((char *)l, c->text, w); if (n >= w) ((char *)l)[w - 1] = 0; } return (intptr_t)(n < w ? n : w - 1); }
    case 0x0e: return (intptr_t)strlen(c->text);
    case 0xf0: return c->check;                                                                                                      /* BM_GETCHECK */
    case 0xf1: c->check = (int)w; return 0;                                                                                          /* BM_SETCHECK */
    case 0xf5: if (!c->enabled) return 0; click_effect(d, c); notify_cmd(d, c->id, 0, h); return 0;                                  /* BM_CLICK */
    case 0x143: case 0x180: case 0x14a: case 0x181:                                                                                  /* CB/LB_ADDSTRING, INSERTSTRING */
        if (c->nitems >= MAXITEM) return -1;
        { int at = (msg == 0x14a || msg == 0x181) && (int)w >= 0 && (int)w <= c->nitems ? (int)w : c->nitems;
          for (int k = c->nitems; k > at; k--) { memcpy(c->items[k], c->items[k - 1], 48); c->idata[k] = c->idata[k - 1]; }
          strncpy(c->items[at], (const char *)l, 47); c->items[at][47] = 0; c->idata[at] = 0; c->nitems++; return at; }
    case 0x14b: case 0x184: c->nitems = 0; c->cursel = -1; return 0;                                                                 /* RESETCONTENT */
    case 0x146: case 0x18b: return c->nitems;                                                                                        /* GETCOUNT */
    case 0x147: case 0x188: return c->cursel;                                                                                        /* GETCURSEL */
    case 0x14e: case 0x186: c->cursel = (int)w < c->nitems ? (int)w : -1; return c->cursel < 0 && (int)w >= 0 ? -1 : (intptr_t)(int)w;  /* SETCURSEL */
    case 0x148: case 0x189: if ((int)w < 0 || (int)w >= c->nitems) return -1; strcpy((char *)l, c->items[w]); return (intptr_t)strlen(c->items[w]);   /* GETLBTEXT */
    case 0x150: case 0x199: return (int)w >= 0 && (int)w < c->nitems ? (intptr_t)c->idata[w] : -1;                                    /* GETITEMDATA */
    case 0x151: case 0x19a: if ((int)w >= 0 && (int)w < c->nitems) { c->idata[w] = (uint32_t)l; return 0; } return -1;               /* SETITEMDATA */
    case 0x144: case 0x182: if ((int)w >= 0 && (int)w < c->nitems) { for (int k = (int)w; k + 1 < c->nitems; k++) { memcpy(c->items[k], c->items[k + 1], 48); c->idata[k] = c->idata[k + 1]; } c->nitems--; if (c->cursel >= c->nitems) c->cursel = -1; } return c->nitems;
    case 0x1307: if (c->nticks < MAXITEM) { c->nticks++; if (c->cursel < 0) c->cursel = 0; return c->nticks - 1; } return -1;       /* TCM_INSERTITEM */
    case 0x1309: c->nticks = 0; c->cursel = -1; return 1;                                                                            /* TCM_DELETEALLITEMS */
    case 0x130b: return c->cursel;                                                                                                   /* TCM_GETCURSEL */
    case 0x130c: { int old = c->cursel; if ((int)w >= 0 && (int)w < c->nticks) c->cursel = (int)w; return old; }                     /* TCM_SETCURSEL */
    default: plat_log("dialog: control %d (class %d) message %#x ignored", c->id, c->cls, msg); return 0;
    }
}

/* ---- Win32 entry points (replace the stubs of imports_user.c) */
void *PSTD GetDlgItem(void *dlg, int id)
{
    Dlg *d = dlg_of(dlg);
    if (!d) return NULL;
    for (int i = 0; i < d->n; i++) if (d->c[i].id == id) return HWND_CTL(d->depth, id);
    return NULL;
}
intptr_t PSTD port_dlg_SendMessage(void *h, unsigned msg, uintptr_t w, intptr_t l) { return ctl_message(h, msg, w, l); }
int PSTD port_dlg_is_ctl(void *h) { return ((uintptr_t)h & 0xff000000u) == 0x40000000u; }
int PSTD SetDlgItemTextA(void *dlg, int id, const char *s) { void *h = GetDlgItem(dlg, id); if (!h) return 0; return (int)ctl_message(h, 0x0c, 0, (intptr_t)s); }
int PSTD CheckRadioButton(void *dlg, int first, int last, int check)
{
    for (int id = first; id <= last; id++) { void *h = GetDlgItem(dlg, id); if (h) ctl_message(h, 0xf1, id == check, 0); }
    return 1;
}
int PSTD EnableWindow(void *h, int en) { Ctl *c = ctl_of(h); if (!c) return 1; int was = c->enabled; c->enabled = en != 0; return !was; }
int port_dlg_show(void *h, int cmd) { Ctl *c = ctl_of(h); if (!c) return 0; c->visible = cmd != 0; return 1; }
int PSTD EndDialog(void *dlg, intptr_t r)
{
    Dlg *d = dlg_of(dlg);
    if (!d) return 1;
    d->ended = 1; d->result = r;
    return 1;
}

static void run_act(Dlg *d, const DlgAct *a)
{
    void *self = (void *)(uintptr_t)(0x40000000u | ((unsigned)d->depth << 16));
    switch (a->kind) {
    case 'c': d->proc(self, 0x111, (uintptr_t)a->a1, 0); break;
    case 'k': {   /* WM_CLOSE: the proc first; DefDlgProc turns it into IDCANCEL */
        if (!d->proc(self, 0x10, 0, 0)) d->proc(self, 0x111, 2, 0);
        break; }
    case 'i': { void *h = GetDlgItem(self, a->a1); if (h) ctl_message(h, 0xf5, 0, 0); break; }
    case 's': {
        void *h = GetDlgItem(self, a->a1); Ctl *c = ctl_of(h);
        if (!c) break;
        plat_log("dialog: sel on control %d class %d items %d", a->a1, c->cls, c->nitems);
        ctl_message(h, c->cls == C_LIST ? 0x186 : 0x14e, (uintptr_t)a->a2, 0);
        d->proc(self, 0x111, ((unsigned)a->a3 << 16) | (unsigned)(a->a1 & 0xffff), (intptr_t)h);
        break; }
    case 'b': {
        void *h = GetDlgItem(self, a->a1);
        if (!h) break;
        ctl_message(h, 0x130c, (uintptr_t)a->a2, 0);
        uint32_t nm[3] = { (uint32_t)(uintptr_t)h, (uint32_t)a->a1, (uint32_t)-551 };
        d->proc(self, 0x4e, (uintptr_t)a->a1, (intptr_t)nm);
        break; }
    case 't': { void *h = GetDlgItem(self, a->a1); if (h) ctl_message(h, 0x0c, 0, (intptr_t)a->str); break; }
    default: break;
    }
}

intptr_t PSTD DialogBoxParamA(void *inst, const char *tmpl, void *parent, DLGPROCT proc, intptr_t lparam)
{
    (void)inst; (void)parent;
    if (g_depth >= 4) return -1;
    Dlg *d = calloc(1, sizeof *d);
    d->proc = proc; d->depth = g_depth;
    g_dlgs[g_depth++] = d;
    const uint8_t *t = find_dialog(tmpl);
    if (t) build_controls(d, t);
    else plat_log("DialogBoxParamA: template %p not found", tmpl);
    plat_log("dialog %p depth %d: %d controls%s", (void *)tmpl, d->depth, d->n, g_acts ? " (scripted)" : "");
    void *self = (void *)(uintptr_t)(0x40000000u | ((unsigned)d->depth << 16));
    proc(self, 0x110, 0, lparam);                                    /* WM_INITDIALOG */
    if (!g_acts) {
        d->proc(self, 0x111, 2, 0);                                  /* not scripted: cancel at once */
    } else {
        for (int pumps = 0; !d->ended && pumps < 400; pumps++) {
            if (g_actIdx < g_nacts) { plat_log("dialog act %d '%c' %d %d", g_actIdx, g_acts[g_actIdx].kind, g_acts[g_actIdx].a1, g_acts[g_actIdx].a2); run_act(d, &g_acts[g_actIdx++]); continue; }
            switch (g_phase++ % 3) {                                 /* script used up: Cancel, OK, WM_CLOSE */
            case 0: d->proc(self, 0x111, 2, 0); break;
            case 1: d->proc(self, 0x111, 1, 0); break;
            default: run_act(d, &(DlgAct){ 'k' }); break;
            }
        }
    }
    intptr_t r = d->ended ? d->result : 0;
    plat_log("dialog %p ended=%d result=%ld", (void *)tmpl, d->ended, (long)r);
    g_dlgs[--g_depth] = NULL;
    free(d);
    return r;
}
