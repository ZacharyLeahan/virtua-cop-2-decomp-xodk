/* Deterministic window-message injection for replays (optional side file <recording dir>\wmcmd.txt).
 *
 * input.vc2i only holds DInput state, so a replay can never reach the code behind MainWndProc's menu commands
 * (WM_COMMAND 0x9c41.. : settings, device, help dialogs). wmcmd.txt lists messages to send to the main window at
 * exact tick boundaries, and what to do inside the modal dialog that may open. No file = nothing is installed.
 *
 * File format, one command per line ('#' starts a comment, numbers are decimal or 0x hex):
 *   TICK CMD id [action ...]               send WM_COMMAND(id, 0) to the main window
 *   TICK MSG msg wparam lparam [action ...] send any message
 * TICK is the number of completed ticks (g_reTick) when the message is sent: after tick TICK's state hash, before tick
 * TICK+1 runs. Lines must be in ascending tick order. The message is sent with SendMessage from the main thread inside
 * the end-of-tick callback, so MainWndProc runs synchronously. A dialog opened by it runs its own modal loop; the game
 * tick counter, the virtual clock and the state hash do not advance meanwhile, so the dialog is "between ticks".
 *
 * Driving the dialog: while SendMessage is pending a thread timer (50 ms, dispatched by the dialog's own message loop)
 * runs the actions in order, one per pump, against the thread's active window:
 *   <number>       WM_COMMAND(number, 0)    (a button press by id; IDOK = 1, IDCANCEL = 2)
 *   ok | cancel    WM_COMMAND(1 | 2)
 *   close          WM_CLOSE
 *   click:ID       BM_CLICK on the control ID
 *   sel:ID:N[:CODE] CB_SETCURSEL (or LB_SETCURSEL) N on control ID, then WM_COMMAND(ID, notification CODE, default
 *                  1 = CBN_SELCHANGE; 8 = CBN_CLOSEUP) to the dialog
 *   text:ID:str    WM_SETTEXT on control ID
 *   tab:ID:N       TCM_SETCURSEL N on the tab control ID, then WM_NOTIFY(TCN_SELCHANGE) to the dialog
 * In MSG lines the wparam token "hmenu" means GetMenu(main window) and the lparam token "wndpos" means a WINDOWPOS
 * (cx=cy=2000) for WM_WINDOWPOSCHANGING.
 *   wait           do nothing this pump
 * When the list is empty or used up the driver presses Cancel, then OK, then WM_CLOSE on whatever is active until the
 * SendMessage returns (a pump limit aborts with a fatal log). A command that destroys the main window (0x9c44, Exit) ends
 * the replay: its post-shutdown state is hashed as one extra tick, then the harness exits normally. Wall-clock timing therefore only decides how long
 * the dialog stays open, never what the game state is. Every new dialog is logged ("WMCMD dialog ...": title,
 * class and the id/class/text of each control) to vc2re.log, which is how scripts get authored.
 */
#include "vc2re.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXCMD 256
#define MAXACT 16

typedef struct { char kind; int arg1, arg2, arg3; char str[64]; } Act;   /* kind: c cmd, k close, i click, s sel, t text, w wait */
typedef struct {
    uint32_t tick; UINT msg; WPARAM wp; LPARAM lp; int special; int nact; Act act[MAXACT];
} Cmd;   /* special: bit 0 = wparam is the main window's HMENU, bit 1 = lparam is a WINDOWPOS (WM_WINDOWPOSCHANGING) */

static Cmd g_cmds[MAXCMD];
static int g_ncmd, g_next;
static HWND g_main;
static int g_cur;            /* index of the command in flight */
static int g_actIdx, g_pumps, g_phase;
static HWND g_lastDlg;
static UINT_PTR g_timer;

static BOOL CALLBACK find_main(HWND h, LPARAM lp)
{
    if (!GetParent(h) && GetMenu(h) && IsWindowVisible(h)) { *(HWND *)lp = h; return FALSE; }
    return TRUE;
}

static BOOL CALLBACK log_child(HWND h, LPARAM lp)
{
    char cls[40] = "", txt[60] = "";
    GetClassNameA(h, cls, sizeof cls);
    GetWindowTextA(h, txt, sizeof txt);
    re_log("WMCMD   control id=%d class=%s text='%s'%s", GetDlgCtrlID(h), cls, txt, IsWindowEnabled(h) ? "" : " (disabled)");
    (void)lp;
    return TRUE;
}

static void describe(HWND dlg)
{
    char cls[40] = "", txt[80] = "";
    GetClassNameA(dlg, cls, sizeof cls);
    GetWindowTextA(dlg, txt, sizeof txt);
    re_log("WMCMD dialog %p class=%s title='%s'", (void *)dlg, cls, txt);
    EnumChildWindows(dlg, log_child, 0);
}

static void run_act(HWND dlg, const Act *a)
{
    switch (a->kind) {
    case 'c': SendMessageA(dlg, WM_COMMAND, (WPARAM)a->arg1, 0); break;
    case 'k': SendMessageA(dlg, WM_CLOSE, 0, 0); break;
    case 'i': { HWND c = GetDlgItem(dlg, a->arg1); if (c) SendMessageA(c, BM_CLICK, 0, 0); else re_log("WMCMD no control %d", a->arg1); break; }
    case 's': {
        HWND c = GetDlgItem(dlg, a->arg1);
        char cls[24] = "";
        if (!c) { re_log("WMCMD no control %d", a->arg1); break; }
        GetClassNameA(c, cls, sizeof cls);
        SendMessageA(c, _stricmp(cls, "ListBox") ? CB_SETCURSEL : LB_SETCURSEL, (WPARAM)a->arg2, 0);
        SendMessageA(dlg, WM_COMMAND, (WPARAM)((a->arg3 << 16) | a->arg1), (LPARAM)c);
        break;
    }
    case 'b': {
        HWND c = GetDlgItem(dlg, a->arg1);
        NMHDR nm;
        if (!c) { re_log("WMCMD no control %d", a->arg1); break; }
        SendMessageA(c, 0x130C /* TCM_SETCURSEL */, (WPARAM)a->arg2, 0);
        nm.hwndFrom = c; nm.idFrom = (UINT_PTR)a->arg1; nm.code = (UINT)-551 /* TCN_SELCHANGE */;
        SendMessageA(dlg, WM_NOTIFY, (WPARAM)a->arg1, (LPARAM)&nm);
        break;
    }
    case 't': { HWND c = GetDlgItem(dlg, a->arg1); if (c) SendMessageA(c, WM_SETTEXT, 0, (LPARAM)a->str); break; }
    default: break;
    }
}

static void CALLBACK pump(HWND h, UINT m, UINT_PTR id, DWORD t)
{
    (void)h; (void)m; (void)id; (void)t;
    HWND a = GetActiveWindow();
    g_pumps++;
    if (g_pumps > 400) re_fatal("WMCMD: command at tick %u (msg %#x wparam %#x) still open after %d pumps", g_cmds[g_cur].tick,
                                g_cmds[g_cur].msg, (unsigned)g_cmds[g_cur].wp, g_pumps);
    if (!a || a == g_main) return;             /* dialog not shown yet */
    if (a != g_lastDlg) { g_lastDlg = a; describe(a); return; }   /* first pump on a new dialog: log only */
    Cmd *c = &g_cmds[g_cur];
    if (g_actIdx < c->nact) { re_log("WMCMD act %d '%c' %d %d", g_actIdx, c->act[g_actIdx].kind, c->act[g_actIdx].arg1, c->act[g_actIdx].arg2);
                              run_act(a, &c->act[g_actIdx++]); return; }
    /* script used up: Cancel, OK, close */
    switch (g_phase++ % 3) {
    case 0: SendMessageA(a, WM_COMMAND, 2, 0); break;
    case 1: SendMessageA(a, WM_COMMAND, 1, 0); break;
    default: SendMessageA(a, WM_CLOSE, 0, 0); break;
    }
}

static unsigned long num(const char *s) { return strtoul(s, NULL, 0); }

static void parse_acts(Cmd *c, char *tok)
{
    for (; tok && c->nact < MAXACT; tok = strtok(NULL, " \t\r\n")) {
        Act *a = &c->act[c->nact];
        memset(a, 0, sizeof *a);
        if (!_stricmp(tok, "ok")) { a->kind = 'c'; a->arg1 = 1; }
        else if (!_stricmp(tok, "cancel")) { a->kind = 'c'; a->arg1 = 2; }
        else if (!_stricmp(tok, "close")) a->kind = 'k';
        else if (!_stricmp(tok, "wait")) a->kind = 'w';
        else if (!_strnicmp(tok, "click:", 6)) { a->kind = 'i'; a->arg1 = (int)num(tok + 6); }
        else if (!_strnicmp(tok, "sel:", 4)) { a->kind = 's'; a->arg1 = (int)strtoul(tok + 4, &tok, 0); a->arg2 = 0; a->arg3 = 1;
                                       if (tok[0] == ':') a->arg2 = (int)strtoul(tok + 1, &tok, 0);
                                       if (tok[0] == ':') a->arg3 = (int)strtoul(tok + 1, &tok, 0); }
        else if (!_strnicmp(tok, "tab:", 4)) { a->kind = 'b'; a->arg1 = (int)strtoul(tok + 4, &tok, 0); a->arg2 = tok[0] == ':' ? (int)num(tok + 1) : 0; }
        else if (!_strnicmp(tok, "text:", 5)) { a->kind = 't'; a->arg1 = (int)strtoul(tok + 5, &tok, 0); if (tok[0] == ':') strncpy(a->str, tok + 1, 63); }
        else { a->kind = 'c'; a->arg1 = (int)num(tok); }
        c->nact++;
    }
}

void re_wmcmd_init(void)
{
    if (g_re.mode != MODE_REPLAY) return;
    char path[MAX_PATH];
    strncpy(path, g_re.input, sizeof path - 16);
    path[sizeof path - 16] = 0;
    char *sl = strrchr(path, '\\');
    strcpy(sl ? sl + 1 : path, "wmcmd.txt");
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f) && g_ncmd < MAXCMD) {
        char *hash = strchr(line, '#'); if (hash) *hash = 0;
        char *tok = strtok(line, " \t\r\n");
        if (!tok) continue;
        Cmd *c = &g_cmds[g_ncmd];
        memset(c, 0, sizeof *c);
        c->tick = (uint32_t)num(tok);
        tok = strtok(NULL, " \t\r\n");
        if (!tok) continue;
        if (!_stricmp(tok, "CMD")) {
            c->msg = WM_COMMAND; c->wp = (WPARAM)num(strtok(NULL, " \t\r\n") ?: "0");
        } else if (!_stricmp(tok, "MSG")) {
            c->msg = (UINT)num(strtok(NULL, " \t\r\n") ?: "0");
            const char *w = strtok(NULL, " \t\r\n") ?: "0", *l = strtok(NULL, " \t\r\n") ?: "0";
            if (!_stricmp(w, "hmenu")) c->special |= 1; else c->wp = (WPARAM)num(w);
            if (!_stricmp(l, "wndpos")) c->special |= 2; else c->lp = (LPARAM)num(l);
        } else continue;
        parse_acts(c, strtok(NULL, " \t\r\n"));
        g_ncmd++;
    }
    fclose(f);
    re_log("wmcmd: %d commands from %s", g_ncmd, path);
}

/* called at the end of re_on_tick_end, after the tick's hash */
void re_wmcmd_tick(void)
{
    while (g_next < g_ncmd && g_cmds[g_next].tick <= g_reTick) {
        Cmd *c = &g_cmds[g_next];
        g_cur = g_next++;
        if (!g_main) EnumThreadWindows(GetCurrentThreadId(), find_main, (LPARAM)&g_main);
        if (!g_main) { re_log("WMCMD: no main window found"); continue; }
        static WINDOWPOS wpos;
        WPARAM wp = c->wp; LPARAM lp = c->lp;
        if (c->special & 1) wp = (WPARAM)GetMenu(g_main);
        if (c->special & 2) { memset(&wpos, 0, sizeof wpos); wpos.cx = wpos.cy = 2000; lp = (LPARAM)&wpos; }
        re_log("WMCMD tick %u: msg %#x wparam %#x lparam %#x (%d actions)", g_reTick, c->msg, (unsigned)wp, (unsigned)lp, c->nact);
        g_actIdx = g_pumps = g_phase = 0; g_lastDlg = NULL;
        g_timer = SetTimer(NULL, 0, 50, pump);
        LRESULT r = SendMessageA(g_main, c->msg, wp, lp);
        KillTimer(NULL, g_timer);
        re_log("WMCMD done: result %ld after %d pumps (%d/%d actions)", (long)r, g_pumps, g_actIdx, c->nact);
        if (!IsWindow(g_main)) {
            /* the command destroyed the main window (File > Exit): the game would run on after its own teardown from
             * inside the loop and crash. Hash the post-shutdown state as one extra tick and end the replay cleanly. */
            g_reTick++;
            if (g_re.hash) re_hash_tick();
            if (g_re.draw_hash) re_draw_tick();
            re_log("WMCMD: main window destroyed, replay ends after tick %u", g_reTick);
            re_exit(0);
        }
    }
}
