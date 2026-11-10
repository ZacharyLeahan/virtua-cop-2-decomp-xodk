"""web-opt: shared C-prototype parsing for tools/gen_port_calls.py and tools/port/check_call_abi.py.
Parses the non-static `re_X(...)` definitions of src/game/*.c into (ret, [params]) and classifies types by their wasm32 ABI class."""
import glob, re

NARROW = {"s8", "u8", "s16", "u16", "bool"}
_T = {
    "int8_t": "s8", "signed char": "s8", "char": "s8", "uint8_t": "u8", "unsigned char": "u8", "BYTE": "u8", "UCHAR": "u8",
    "int16_t": "s16", "short": "s16", "signed short": "s16", "uint16_t": "u16", "unsigned short": "u16", "WORD": "u16", "USHORT": "u16",
    "bool": "bool", "_Bool": "bool",
    "int": "i32", "int32_t": "i32", "uint32_t": "i32", "unsigned": "i32", "unsigned int": "i32", "long": "i32", "unsigned long": "i32",
    "DWORD": "i32", "HWND": "i32", "WPARAM": "i32", "LPARAM": "i32", "LPCSTR": "i32", "HMODULE": "i32", "HANDLE": "i32", "HDC": "i32", "HINSTANCE": "i32", "LRESULT": "i32", "ATOM": "u16", "BOOL": "i32", "UINT": "i32", "LONG": "i32", "size_t": "i32", "uintptr_t": "i32", "intptr_t": "i32",
    "int64_t": "i64", "uint64_t": "i64", "long long": "i64", "unsigned long long": "i64",
    "float": "f32", "double": "f64", "long double": "f128", "void": "void",
}
_QUAL = re.compile(r"\b(LEAF|const|volatile|register|extern|inline|static|__cdecl|__stdcall|__fastcall|__attribute__\(\([^)]*\)\)|struct|union|enum)\b")

def classify(t):
    t = t.strip()
    if "*" in t or "(" in t or "[" in t:
        return "ptr"
    t = " ".join(_QUAL.sub(" ", t).split())
    if t in _T: return _T[t]
    if t.startswith("unsigned ") and t[9:] in _T: return _T[t]  # fallthrough guard
    if re.fullmatch(r"[A-Za-z_]\w*", t): return "?" + t           # typedef'd/unknown name (struct by value or enum)
    return "?" + t

def split_param(p):
    """'const uint8_t *port' -> type text (drops the trailing identifier)"""
    p = p.strip()
    if p in ("", "void"): return None
    if "(" in p: return p   # function pointer
    m = re.match(r"^(.*?[\s*])(\w+)(\s*\[[^\]]*\])?$", p)
    if m and m.group(1).strip():
        ty = m.group(1) + (m.group(3) or "")
        # a lone typedef without name ("int") would match with group(1) empty; guard above
        if m.group(2) in _T or m.group(2) in ("unsigned", "long", "short", "char", "int", "float", "double"):
            return p
        return ty
    return p

def split_args(s):
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "(": depth += 1
        if ch == ")": depth -= 1
        if ch == "," and depth == 0: out.append(cur); cur = ""
        else: cur += ch
    out.append(cur)
    return out

_DEF = re.compile(r"^(?!static)([A-Za-z_][^;{}()#=\n]*?)\b(re_\w+)\s*\(((?:[^()]|\([^()]*\))*)\)\s*\n?\s*\{", re.M)

def parse_defs(repo):
    """{re_name: dict(ret=class, params=[(type_text,class)], retty=text, file=...)}  (non-static, plain C definitions only)"""
    defs = {}
    for f in sorted(glob.glob(repo + "/src/game/*.c")):
        t = open(f, errors="replace").read()
        t = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), t, flags=re.S)
        t = re.sub(r"//[^\n]*", "", t)
        for m in _DEF.finditer(t):
            retty = m.group(1).strip()
            if "naked" in retty: pass
            ps = []
            ok = True
            for a in split_args(m.group(3)):
                ty = split_param(a)
                if ty is None: continue
                if a.strip() == "...": ps.append(("...", "va")); continue
                ps.append((ty, classify(ty)))
            defs.setdefault(m.group(2), dict(ret=classify(retty), retty=retty, params=ps, file=f.split("/")[-1],
                                              naked=("naked" in retty)))
    return defs

def narrow_params(d):
    return any(c in NARROW for _, c in d["params"])
