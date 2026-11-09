/* KERNEL32 imports for the portable build: files, memory, ini, modules, drives. libc/POSIX only.
 * Functions carry their real Win32 names + stdcall so imports_table.c can put them in the IAT and src/game C files
 * that call Win32 by name can link against them. Paths: see plat_resolve_path (docs/port-platform.md). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <errno.h>
#include <ctype.h>
#include <dirent.h>
#include <fnmatch.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <unistd.h>
#include "plat.h"

/* ------------------------------------------------------------------ errors + handle table */
static DWORD g_err;
void plat_set_last_error(uint32_t e) { g_err = e; }
DWORD PSTD GetLastError(void) { return g_err; }

enum { HK_FREE = 0, HK_FILE, HK_FIND, HK_MAP };
typedef struct {
    int   kind;
    FILE *f;
    /* find */
    char **names; int nnames, cur;
    /* map: whole-file copy */
    void *view; DWORD size;
} Hnd;
#define NH 512
static Hnd g_h[NH];
#define H2I(h) ((int)(((uintptr_t)(h) - 0x1000) >> 2))
#define I2H(i) ((HANDLE)(uintptr_t)(0x1000 + ((i) << 2)))

static int h_alloc(int kind)
{
    int i;
    for (i = 0; i < NH; i++)
        if (g_h[i].kind == HK_FREE) { memset(&g_h[i], 0, sizeof g_h[i]); g_h[i].kind = kind; return i; }
    return -1;
}
static Hnd *h_get(HANDLE h, int kind)
{
    uintptr_t v = (uintptr_t)h;
    int i;
    if (v < 0x1000 || (v & 3) || (i = H2I(h)) >= NH || g_h[i].kind != kind) { g_err = ERROR_INVALID_HANDLE; return NULL; }
    return &g_h[i];
}

/* ------------------------------------------------------------------ path mapping */
static char g_proj[1024], g_root[1024];     /* PROJECT dir ("cwd" of the original), VCOP2 dir (its parent) */

void plat_set_game_dir(const char *d)
{
    size_t n;
    char tmp[1000];
    if (!d || !*d) return;
    snprintf(tmp, sizeof tmp, "%s", d);
    n = strlen(tmp);
    while (n > 1 && tmp[n - 1] == '/') tmp[--n] = 0;
    /* accept either VCOP2 (has PROJECT/) or PROJECT itself */
    {
        char p[1100];
        snprintf(p, sizeof p, "%s/PROJECT", tmp);
        struct stat st;
        if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) { snprintf(g_proj, sizeof g_proj, "%s", p); snprintf(g_root, sizeof g_root, "%s", tmp); }
        else {
            char *s;
            snprintf(g_proj, sizeof g_proj, "%s", tmp);
            snprintf(g_root, sizeof g_root, "%s", tmp);
            s = strrchr(g_root, '/');
            if (s && s != g_root) *s = 0; else strcpy(g_root, ".");
        }
    }
}
const char *plat_game_dir(void)
{
    if (!g_proj[0]) {
        const char *e = getenv("VC2_GAME_DIR");
        char cwd[1000];
        if (e && *e) plat_set_game_dir(e);
        else if (getcwd(cwd, sizeof cwd)) plat_set_game_dir(cwd);      /* the port chdirs to PROJECT (the original's cwd) */
        else plat_set_game_dir(".");
    }
    return g_proj;
}

/* Find an existing entry of directory `dir` equal to `name` ignoring case; writes the real name to out. */
static int ci_lookup(const char *dir, const char *name, char *out, size_t n)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int found = 0;
    if (!d) return 0;
    while ((e = readdir(d)) != NULL)
        if (strcasecmp(e->d_name, name) == 0) { snprintf(out, n, "%s", e->d_name); found = 1; if (strcmp(e->d_name, name) == 0) break; }
    closedir(d);
    return found;
}

/* Win32 path -> host path. "X:\VCOP2\PROJECT\f" and "X:\..." are mapped into the install (VCOP2 = root); relative paths are
 * relative to PROJECT; ".." works. Components are matched case-insensitively against the real directory. Never fails: a missing
 * tail is appended verbatim (so create works). Returns 1 if the result exists. */
int plat_resolve_path(const char *in, char *out, size_t n)
{
    char buf[1024], cur[1100];
    char *tok, *save = NULL;
    struct stat st;
    size_t i;
    plat_game_dir();
    snprintf(buf, sizeof buf, "%s", in);
    for (i = 0; buf[i]; i++) if (buf[i] == '\\') buf[i] = '/';
    {
        char *p = buf;
        if (isalpha((unsigned char)p[0]) && p[1] == ':') {          /* drive: absolute inside the install */
            p += 2;
            while (*p == '/') p++;
            if (strncasecmp(p, "VCOP2/", 6) == 0) p += 6; else if (strncasecmp(p, "VCOP2", 6) == 0) p += 5;
            snprintf(cur, sizeof cur, "%s", g_root);
        } else if (*p == '/') {
            while (*p == '/') p++;
            snprintf(cur, sizeof cur, "%s", g_root);
        } else snprintf(cur, sizeof cur, "%s", g_proj);
        memmove(buf, p, strlen(p) + 1);
    }
    for (tok = strtok_r(buf, "/", &save); tok; tok = strtok_r(NULL, "/", &save)) {
        char real[300];
        if (!strcmp(tok, ".")) continue;
        if (!strcmp(tok, "..")) {
            char *s = strrchr(cur, '/');
            if (s && s != cur) *s = 0; else if (!s) strcpy(cur, ".."); else strcpy(cur, "/");
            continue;
        }
        if (ci_lookup(cur, tok, real, sizeof real)) snprintf(cur + strlen(cur), sizeof cur - strlen(cur), "/%s", real);
        else snprintf(cur + strlen(cur), sizeof cur - strlen(cur), "/%s", tok);
    }
    snprintf(out, n, "%s", cur);
    return stat(out, &st) == 0;
}

/* ------------------------------------------------------------------ files */
HANDLE PSTD CreateFileA(LPCSTR name, DWORD acc, DWORD share, void *sa, DWORD disp, DWORD flags, HANDLE tmpl)
{
    char p[1100];
    const char *mode;
    FILE *f;
    int i;
    (void)share; (void)sa; (void)flags; (void)tmpl;
    if (!name || !strncmp(name, "\\\\.\\", 4)) { g_err = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE; }   /* devices (segajoy.vxd) */
    plat_resolve_path(name, p, sizeof p);
    if (acc & GENERIC_WRITE) mode = disp == CREATE_ALWAYS ? "w+b" : (disp == OPEN_ALWAYS ? ((access(p, F_OK) == 0) ? "r+b" : "w+b") : "r+b");
    else mode = "rb";
    f = fopen(p, mode);
    if (f) { struct stat st; if (fstat(fileno(f), &st) == 0 && S_ISDIR(st.st_mode)) { fclose(f); f = NULL; errno = EISDIR; } }
    if (!f) { g_err = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE; }
    i = h_alloc(HK_FILE);
    if (i < 0) { fclose(f); return INVALID_HANDLE_VALUE; }
    g_h[i].f = f;
    return I2H(i);
}

BOOL PSTD CloseHandle(HANDLE h)
{
    uintptr_t v = (uintptr_t)h;
    int i;
    Hnd *x;
    if (v < 0x1000 || (v & 3) || (i = H2I(h)) >= NH || g_h[i].kind == HK_FREE) { g_err = ERROR_INVALID_HANDLE; return FALSE; }
    x = &g_h[i];
    if (x->f) fclose(x->f);
    if (x->names) { int k; for (k = 0; k < x->nnames; k++) free(x->names[k]); free(x->names); }
    x->kind = HK_FREE; x->f = NULL; x->names = NULL;
    return TRUE;
}

BOOL PSTD ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, void *ov)
{
    Hnd *x = h_get(h, HK_FILE);
    size_t r;
    (void)ov;
    if (!x) return FALSE;
    r = fread(buf, 1, n, x->f);
    if (got) *got = (DWORD)r;
    return TRUE;                   /* like Win32: short read at EOF is success with *got < n */
}

BOOL PSTD WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD wrote, void *ov)
{
    Hnd *x = h_get(h, HK_FILE);
    size_t r;
    (void)ov;
    if (!x) return FALSE;
    r = fwrite(buf, 1, n, x->f);
    if (wrote) *wrote = (DWORD)r;
    return r == n;
}

DWORD PSTD GetFileSize(HANDLE h, LPDWORD hi)
{
    Hnd *x = h_get(h, HK_FILE);
    struct stat st;
    if (hi) *hi = 0;
    if (!x || fstat(fileno(x->f), &st) != 0) return 0xffffffffu;
    return (DWORD)st.st_size;
}

/* _lopen / _lclose: the HFILE is the same handle value (0 = OF_READ) */
HFILE PSTD _lopen(LPCSTR name, int mode)
{
    HANDLE h = CreateFileA(name, (mode & 3) ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    return h == INVALID_HANDLE_VALUE ? HFILE_ERROR : (HFILE)(intptr_t)h;
}
HFILE PSTD _lclose(HFILE f) { return CloseHandle((HANDLE)(intptr_t)f) ? 0 : HFILE_ERROR; }

/* file mapping = whole-file private copy (File_MapWhole only reads) */
HANDLE PSTD CreateFileMappingA(HANDLE file, void *sa, DWORD prot, DWORD hi, DWORD lo, LPCSTR name)
{
    Hnd *x = h_get(file, HK_FILE);
    int i;
    struct stat st;
    (void)sa; (void)prot; (void)hi; (void)lo; (void)name;
    if (!x || fstat(fileno(x->f), &st) != 0) return NULL;
    i = h_alloc(HK_MAP);
    if (i < 0) return NULL;
    g_h[i].size = (DWORD)st.st_size;
    g_h[i].f = NULL;
    g_h[i].view = malloc(st.st_size ? st.st_size : 1);
    {
        long pos = ftell(x->f);
        fseek(x->f, 0, SEEK_SET);
        if (fread(g_h[i].view, 1, st.st_size, x->f) != (size_t)st.st_size) { free(g_h[i].view); g_h[i].kind = HK_FREE; return NULL; }
        fseek(x->f, pos, SEEK_SET);
    }
    return I2H(i);
}
LPVOID PSTD MapViewOfFile(HANDLE m, DWORD acc, DWORD hi, DWORD lo, DWORD n)
{
    Hnd *x = h_get(m, HK_MAP);
    (void)acc; (void)hi; (void)lo; (void)n;
    return x ? x->view : NULL;      /* the mapping owns the buffer; freed with the handle */
}
BOOL PSTD UnmapViewOfFile(LPCVOID p) { (void)p; return TRUE; }

BOOL PSTD DeviceIoControl(HANDLE h, DWORD code, LPVOID in, DWORD inn, LPVOID out, DWORD outn, LPDWORD ret, void *ov)
{
    (void)h; (void)code; (void)in; (void)inn; (void)out; (void)outn; (void)ov;
    if (ret) *ret = 0;
    g_err = ERROR_INVALID_HANDLE;
    return FALSE;                  /* segajoy.vxd is never present */
}

/* ------------------------------------------------------------------ directory search */
static int cmp_str(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }

static void fill_find(WIN32_FIND_DATAA *fd, const char *dir, const char *name)
{
    char p[1100];
    struct stat st;
    memset(fd, 0, sizeof *fd);
    snprintf(fd->cFileName, sizeof fd->cFileName, "%s", name);
    snprintf(p, sizeof p, "%s/%s", dir, name);
    fd->dwFileAttributes = 0x80;
    if (stat(p, &st) == 0) {
        fd->nFileSizeLow = (DWORD)st.st_size;
        if (S_ISDIR(st.st_mode)) fd->dwFileAttributes = 0x10;
    }
}

/* The built-in renderer: only "HGL_GL.DLL" is offered for "HGL_*" patterns (the original HGL_D3D/HGL_DD cannot run here). */
#define BUILTIN_HGL "HGL_GL.DLL"
static int is_hgl_name(const char *n) { return strncasecmp(n, "HGL_", 4) == 0; }

HANDLE PSTD FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *fd)
{
    char path[1100], dir[1100];
    const char *pat, *slash;
    DIR *d;
    struct dirent *e;
    int i, cap = 16;
    char **names;
    Hnd *x;
    plat_resolve_path(pattern, path, sizeof path);
    slash = strrchr(path, '/');
    if (slash) { snprintf(dir, sizeof dir, "%.*s", (int)(slash - path), path); pat = slash + 1; }
    else { strcpy(dir, "."); pat = path; }
    i = h_alloc(HK_FIND);
    if (i < 0) return INVALID_HANDLE_VALUE;
    x = &g_h[i];
    names = (char **)malloc(cap * sizeof *names);
    x->nnames = 0;
    d = opendir(dir);
    if (d) {
        while ((e = readdir(d)) != NULL) {
            if (fnmatch(pat, e->d_name, FNM_CASEFOLD) != 0) continue;
            if (is_hgl_name(e->d_name)) continue;
            if (x->nnames == cap) { cap *= 2; names = (char **)realloc(names, cap * sizeof *names); }
            names[x->nnames++] = strdup(e->d_name);
        }
        closedir(d);
    }
    if (fnmatch(pat, BUILTIN_HGL, FNM_CASEFOLD) == 0) {
        if (x->nnames == cap) { cap *= 2; names = (char **)realloc(names, cap * sizeof *names); }
        names[x->nnames++] = strdup(BUILTIN_HGL);
    }
    qsort(names, x->nnames, sizeof *names, cmp_str);
    x->names = names;
    if (x->nnames == 0) { CloseHandle(I2H(i)); g_err = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE; }
    x->cur = 1;
    fill_find(fd, dir, names[0]);
    /* remember the dir in the first slot of a side string: reuse f==NULL, store dir after the names */
    x->names = (char **)realloc(names, (x->nnames + 1) * sizeof *names);
    x->names[x->nnames] = strdup(dir);
    return I2H(i);
}
BOOL PSTD FindNextFileA(HANDLE h, WIN32_FIND_DATAA *fd)
{
    Hnd *x = h_get(h, HK_FIND);
    if (!x) return FALSE;
    if (x->cur >= x->nnames) { g_err = ERROR_NO_MORE_FILES; return FALSE; }
    fill_find(fd, x->names[x->nnames], x->names[x->cur++]);
    return TRUE;
}
BOOL PSTD FindClose(HANDLE h)
{
    Hnd *x = h_get(h, HK_FIND);
    int k;
    if (!x) return FALSE;
    for (k = 0; k <= x->nnames; k++) free(x->names[k]);    /* includes the dir string */
    free(x->names);
    x->names = NULL; x->nnames = 0; x->kind = HK_FREE;
    return TRUE;
}

/* ------------------------------------------------------------------ drives: no CD-ROM; the install is addressed through the base dir */
/* Cd_FindDrive looks for a type-5 drive holding VCOP2\PROJECT\PPJ2DD.EXE: report drive Z: as a CD-ROM; "Z:\VCOP2\..." maps to the install
 * (plat_resolve_path), so g_cdRoot = "Z:\vcop2\" works for the game's fallback BIN\/SE\ lookups and Cd_CheckDisc never shows its dialog. */
extern int port_replay_active(void) __attribute__((weak));   /* core_replay.c; absent in the plat_test isolation build */
/* port-fix: replay mode reports the CD as drive D: (what the Wine baselines have, g_cdRoot = "D:\vcop2\" is hashed state); otherwise Z: */
static int cd_letter(void) { return port_replay_active && port_replay_active() ? 'D' : 'Z'; }
DWORD PSTD GetLogicalDrives(void) { return 1u << (cd_letter() - 'A'); }
UINT  PSTD GetDriveTypeA(LPCSTR root) { return root && (root[0] == cd_letter() || root[0] == cd_letter() + 32) ? 5 : 1; }

DWORD PSTD GetModuleFileNameA(HMODULE m, LPSTR buf, DWORD n)
{
    static const char vp[] = "C:\\vcop2\\PROJECT\\PPJ2DD.EXE";   /* same case as the Wine baselines: the exe derives the ini path (hashed) from it */
    (void)m;
    if (n == 0) return 0;
    strncpy(buf, vp, n);
    if (n <= sizeof vp - 1) { buf[n - 1] = 0; return n; }
    return sizeof vp - 1;
}

/* ------------------------------------------------------------------ memory */
typedef struct { uint32_t magic, size; uint32_t pad[2]; } GHdr;   /* 16 bytes keeps 16-byte alignment */
#define GMAGIC 0x474c4f42u
HGLOBAL PSTD GlobalAlloc(UINT flags, DWORD size)
{
    GHdr *h = (GHdr *)malloc(sizeof(GHdr) + size + 1);
    if (!h) { g_err = 8; return NULL; }
    h->magic = GMAGIC; h->size = size;
    if (flags & 0x40) memset(h + 1, 0, size);
    return (HGLOBAL)(h + 1);       /* movable and fixed both: handle == data pointer */
}
HGLOBAL PSTD GlobalFree(HGLOBAL p)
{
    GHdr *h;
    if (!p) return NULL;
    h = (GHdr *)p - 1;
    if (h->magic != GMAGIC) return p;
    h->magic = 0;
    free(h);
    return NULL;
}
LPVOID  PSTD GlobalLock(HGLOBAL p) { return p; }
BOOL    PSTD GlobalUnlock(HGLOBAL p) { (void)p; return FALSE; }
HGLOBAL PSTD GlobalHandle(LPCVOID p) { return (HGLOBAL)p; }

LPVOID PSTD VirtualAlloc(LPVOID addr, DWORD size, DWORD type, DWORD prot)
{
    void *p;
    (void)addr; (void)type; (void)prot;
    p = mmap(NULL, size ? size : 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}
BOOL PSTD VirtualFree(LPVOID p, DWORD size, DWORD type)
{
    (void)type;
    return size ? munmap(p, size) == 0 : FALSE;     /* MEM_RELEASE passes size 0 on Win32; callers here pass the size or leak (harmless) */
}

/* ------------------------------------------------------------------ strings */
char *PSTD lstrcpyA(char *d, const char *s) { return strcpy(d, s); }
char *PSTD lstrcatA(char *d, const char *s) { return strcat(d, s); }
int   PSTD lstrcmpA(const char *a, const char *b) { return strcmp(a, b); }
int   PSTD lstrcmpiA(const char *a, const char *b) { return strcasecmp(a, b); }
int   PSTD lstrlenA(const char *s) { return s ? (int)strlen(s) : 0; }

int PCDECL wsprintfA(char *buf, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(buf, 1024, fmt, ap);      /* Win32 wsprintf is limited to 1024 chars */
    va_end(ap);
    return n;
}

/* ------------------------------------------------------------------ ini files (GetPrivateProfile*, WritePrivateProfileString) */
typedef struct { char *text; size_t len; } IniBuf;

static int ini_read(const char *winpath, IniBuf *b)
{
    char p[1100];
    FILE *f;
    long n;
    plat_resolve_path(winpath, p, sizeof p);
    f = fopen(p, "rb");
    b->text = NULL; b->len = 0;
    if (!f) return 0;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b->text = (char *)malloc(n + 2);
    b->len = fread(b->text, 1, n, f);
    b->text[b->len] = 0;
    fclose(f);
    return 1;
}

/* Find the key in a section; on success returns the value start/len (trimmed) and the line span in ls/le. */
static int ini_find(const char *text, const char *section, const char *key, const char **v, size_t *vl, const char **ls, const char **le, const char **sec_end)
{
    const char *p = text;
    int in = 0;
    *sec_end = NULL;
    while (*p) {
        const char *e = strchr(p, '\n');
        const char *lend = e ? e : p + strlen(p);
        const char *q = p;
        const char *t = lend;
        while (q < lend && (*q == ' ' || *q == '\t')) q++;
        if (t > q && t[-1] == '\r') t--;
        if (q < t && *q == '[') {
            const char *r = memchr(q, ']', t - q);
            if (in) { *sec_end = p; in = 0; }
            if (r && (size_t)(r - q - 1) == strlen(section) && strncasecmp(q + 1, section, r - q - 1) == 0) in = 1;
        } else if (in && q < t && *q != ';') {
            const char *eq = memchr(q, '=', t - q);
            if (eq) {
                const char *ke = eq;
                while (ke > q && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
                if (key && (size_t)(ke - q) == strlen(key) && strncasecmp(q, key, ke - q) == 0) {
                    const char *vs = eq + 1, *ve = t;
                    while (vs < ve && (*vs == ' ' || *vs == '\t')) vs++;
                    while (ve > vs && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
                    *v = vs; *vl = (size_t)(ve - vs); *ls = p; *le = e ? e + 1 : lend;
                    return 1;
                }
            }
        }
        if (!e) break;
        p = e + 1;
    }
    if (in) *sec_end = p;
    return 0;
}

/* This port has one renderer: whatever vcop2.ini says, [GraphicDevice] selects the built-in OpenGL one (so a Windows ini works). */
static const char *ini_override(const char *sec, const char *key)
{
    if (sec && key && strcasecmp(sec, "GraphicDevice") == 0) {
        if (strcasecmp(key, "Dllname") == 0) return "OpenGL";
        if (strcasecmp(key, "Devicename") == 0) return "";
    }
    return NULL;
}

DWORD PSTD GetPrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR def, LPSTR out, DWORD n, LPCSTR file)
{
    IniBuf b;
    const char *v = NULL, *ls, *le, *se, *ov;
    size_t vl = 0;
    DWORD r;
    if (n == 0) return 0;
    ov = ini_override(sec, key);
    if (ov) { snprintf(out, n, "%s", ov); return (DWORD)strlen(out); }
    if (ini_read(file, &b) && sec && key && ini_find(b.text, sec, key, &v, &vl, &ls, &le, &se)) {
        if (vl >= n) vl = n - 1;
        memcpy(out, v, vl); out[vl] = 0; r = (DWORD)vl;
    } else {
        snprintf(out, n, "%s", def ? def : "");
        r = (DWORD)strlen(out);
    }
    free(b.text);
    return r;
}

DWORD PSTD GetPrivateProfileIntA(LPCSTR sec, LPCSTR key, int def, LPCSTR file)
{
    char s[64];
    const char *p;
    int neg = 0;
    uint32_t v = 0;
    IniBuf b;
    const char *vv, *ls, *le, *se;
    size_t vl;
    if (!(ini_read(file, &b) && ini_find(b.text, sec, key, &vv, &vl, &ls, &le, &se))) { free(b.text); return (DWORD)def; }
    if (vl >= sizeof s) vl = sizeof s - 1;
    memcpy(s, vv, vl); s[vl] = 0;
    free(b.text);
    p = s;
    if (*p == '-') { neg = 1; p++; }
    if (!isdigit((unsigned char)*p)) return 0;
    while (isdigit((unsigned char)*p)) v = v * 10 + (uint32_t)(*p++ - '0');
    return neg ? (DWORD)(-(int32_t)v) : v;
}

BOOL PSTD WritePrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR val, LPCSTR file)
{
    IniBuf b;
    char p[1100], *nt;
    const char *v, *ls, *le, *se;
    size_t vl, ofs, tail;
    FILE *f;
    if (!sec || !key) return FALSE;
    if (!ini_read(file, &b)) { b.text = (char *)calloc(1, 2); b.len = 0; }
    nt = (char *)malloc(b.len + strlen(sec) + strlen(key) + (val ? strlen(val) : 0) + 16);
    if (ini_find(b.text, sec, key, &v, &vl, &ls, &le, &se)) {
        ofs = (size_t)(ls - b.text); tail = b.len - (size_t)(le - b.text);
        memcpy(nt, b.text, ofs);
        if (val) ofs += (size_t)sprintf(nt + ofs, "%s=%s\r\n", key, val);
        memcpy(nt + ofs, le, tail); ofs += tail;
    } else if (se || strstr(b.text, "[")) {
        /* section may exist (se set) or not; append */
        if (se) {
            ofs = (size_t)(se - b.text); tail = b.len - ofs;
            memcpy(nt, b.text, ofs);
            if (val) ofs += (size_t)sprintf(nt + ofs, "%s=%s\r\n", key, val);
            memcpy(nt + ofs, se, tail); ofs += tail;
        } else {
            memcpy(nt, b.text, b.len); ofs = b.len;
            if (val) ofs += (size_t)sprintf(nt + ofs, "[%s]\r\n%s=%s\r\n", sec, key, val);
        }
    } else {
        memcpy(nt, b.text, b.len); ofs = b.len;
        if (val) ofs += (size_t)sprintf(nt + ofs, "[%s]\r\n%s=%s\r\n", sec, key, val);
    }
    plat_resolve_path(file, p, sizeof p);
    f = fopen(p, "wb");
    if (f) { fwrite(nt, 1, ofs, f); fclose(f); }
    free(nt); free(b.text);
    return f != NULL;
}

/* ------------------------------------------------------------------ modules: LoadLibrary / GetProcAddress / FreeLibrary */
enum { MK_HGL = 1, MK_STUB, MK_PE, MK_DP };
typedef struct { int kind; void *pe; } Mod;
static Mod g_mod[32];

/* port-fix, replay mode only: DPCTRL.DLL (DirectPlay lobby) stand-in. Under Wine the real DLL opens its own session dialog ("New Game / Connect / Cancel"); the recorded
 * scripts cancel it, InitialDirectPlay returns without a session. Every export returns DP_RC; stdcall arg counts for the four the exe calls in the lobby path (the others are
 * only reached in a running net game, which the port never has). */
#ifndef DP_RC
#define DP_RC 0
#endif
static int PSTD dp_1(void *a) { (void)a; return DP_RC; }
static int PSTD dp_2(void *a, void *b) { (void)a; (void)b; return DP_RC; }
static int dp_0(void) { return DP_RC; }
static FARPROC dp_export(const char *n)
{
    if (!strcmp(n, "InitialDirectPlay") || !strcmp(n, "DestroyDirectPlay")) return (FARPROC)dp_1;
    if (!strcmp(n, "SendDirectPlay") || !strcmp(n, "ReceiveDirectPlay")) return (FARPROC)dp_2;
    return (FARPROC)dp_0;
}

HMODULE PSTD LoadLibraryA(LPCSTR name)
{
    char hp[1100];
    const char *base = name ? name : "";
    const char *s;
    int i;
    for (s = base; *s; s++) if (*s == '\\' || *s == '/') base = s + 1;
    for (i = 0; i < 32; i++) if (!g_mod[i].kind) break;
    if (i == 32) return NULL;
    if (strcasecmp(base, BUILTIN_HGL) == 0) g_mod[i].kind = MK_HGL;
    else if (strcasecmp(base, "USER32.DLL") == 0 || strcasecmp(base, "KERNEL32.DLL") == 0) g_mod[i].kind = MK_STUB;
    else if (strcasecmp(base, "DPCTRL.DLL") == 0 && port_replay_active && port_replay_active()) g_mod[i].kind = MK_DP;   /* replay only: see dp_* below */
    else if (strncasecmp(base, "PG_STG", 6) == 0) {         /* playfield data DLLs: pure data + GetPGDLLInfo, mapped by our PE loader */
        void *m;
        plat_resolve_path(name, hp, sizeof hp);
        m = plat_pe_load(hp);
        if (!m) { g_err = ERROR_MOD_NOT_FOUND; return NULL; }
        g_mod[i].kind = MK_PE; g_mod[i].pe = m;
    } else { g_err = ERROR_MOD_NOT_FOUND; return NULL; }    /* HGL_D3D/HGL_DD/DDGL/DPCTRL/WINCPUID: not runnable here */
    return (HMODULE)(uintptr_t)(0x2000 + i * 4);
}

static Mod *mod_get(HMODULE h)
{
    uintptr_t v = (uintptr_t)h;
    int i;
    if (v < 0x2000 || (v & 3) || (i = (int)((v - 0x2000) >> 2)) >= 32 || !g_mod[i].kind) return NULL;
    return &g_mod[i];
}

FARPROC PSTD GetProcAddress(HMODULE h, LPCSTR name)
{
    Mod *m = mod_get(h);
    if (!m || !name || (uintptr_t)name < 0x10000) return NULL;
    if (m->kind == MK_HGL) {
        if (!strcmp(name, "hFunc")) return (FARPROC)plat_hFunc;
        if (!strcmp(name, "hGetDLLName")) return (FARPROC)plat_hGetDLLName;
        return NULL;
    }
    if (m->kind == MK_PE) return (FARPROC)plat_pe_export(m->pe, name);
    if (m->kind == MK_DP) return dp_export(name);
    return NULL;                   /* USER32!WINNLSEnableIME etc.: absent, the callers handle NULL */
}

BOOL PSTD FreeLibrary(HMODULE h)
{
    Mod *m = mod_get(h);
    if (!m) return FALSE;
    if (m->kind == MK_PE) plat_pe_free(m->pe);
    memset(m, 0, sizeof *m);
    return TRUE;
}
