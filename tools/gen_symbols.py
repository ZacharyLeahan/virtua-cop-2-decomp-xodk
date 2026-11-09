#!/usr/bin/env python3
"""Generate src/generated/symbols.h: typed access to PPJ2DD.EXE functions and globals by address.

Inputs (all tracked in git, so the header can be regenerated anywhere):
  re/symbols/names.csv            our names for functions and globals (address,kind,name,comment,module)
  re/symbols/ppj2dd_functions.csv every function Ghidra knows (address,size,name,...)
  re/symbols/ppj2dd_signatures.txt  curated C prototypes / global types (override everything)
Optional (gitignored, used when present):
  extract/ghidra/decomp/ppj2dd.c  Ghidra prototypes, used for functions without a curated signature

Output macros, for every function NAME at address A:
  VA_NAME                  the address (unsigned)
  NAME(...)                calls whatever currently lives at A (the original, or our replacement if
                           A is hooked), through a typed function pointer. Only emitted when a
                           prototype is known; the line comment says where it came from:
                           [S] curated signature, [G] Ghidra guess (check the disassembly before
                           trusting arg counts of non-cdecl functions).
For every global label NAME:
  VA_NAME                  the address
  NAME                     an lvalue of the curated type (only when a type is in ppj2dd_signatures.txt)
Plus the generic helpers MEM(T, addr) and CALL(T_ret, cc, addr, (types)).

Usage: tools/gen_symbols.py [--repo DIR] [--out FILE]
"""
import argparse
import csv
import os
import re
import sys

GHIDRA_TYPES = {
    "undefined": "uint8_t", "undefined1": "uint8_t", "undefined2": "uint16_t",
    "undefined3": "uint32_t", "undefined4": "uint32_t", "undefined8": "uint64_t",
    "byte": "uint8_t", "uchar": "uint8_t", "ushort": "uint16_t", "uint": "uint32_t",
    "ulong": "uint32_t", "dword": "uint32_t", "word": "uint16_t", "bool": "uint8_t",
    "float10": "long double", "longlong": "int64_t", "ulonglong": "uint64_t",
    "sbyte": "int8_t", "code": "void", "char": "char", "short": "short", "int": "int",
    "long": "int32_t", "float": "float", "double": "double", "void": "void",
}
WIN_TYPES = {  # Win32 types that windows.h provides; keep as-is
    "HWND", "HANDLE", "HINSTANCE", "HMODULE", "LPSTR", "LPCSTR", "DWORD", "BOOL", "UINT",
    "LPARAM", "WPARAM", "LRESULT", "HDC", "HMENU", "LPVOID", "WORD", "BYTE", "LONG", "HGLOBAL",
    "LPDWORD", "HKEY", "MMRESULT", "MCIERROR", "LPJOYINFOEX", "HRESULT",
}
CALLCONVS = ("__cdecl", "__stdcall", "__fastcall", "__thiscall")


def c_ident(name):
    n = re.sub(r"[^A-Za-z0-9_]", "_", name)
    return n if not n[0].isdigit() else "_" + n


def map_type(t):
    """Map a Ghidra type string (possibly with pointers) to C. Unknown structs become void."""
    t = t.strip()
    stars = t.count("*")
    base = t.replace("*", "").strip()
    base = re.sub(r"\bconst\b", "", base).strip()
    if base in GHIDRA_TYPES:
        b = GHIDRA_TYPES[base]
    elif base in WIN_TYPES:
        b = base
    elif base.startswith("undefined"):
        b = "uint8_t"
    else:
        b = "void" if stars else "uint32_t"  # unknown struct by value: should not happen in practice
    if b == "void" and stars == 0 and base != "void":
        b = "uint32_t"
    return b + (" " + "*" * stars if stars else "")


def parse_ghidra_protos(path):
    """address -> (ret, cc, [param types]) from the DecompileAll dump."""
    protos = {}
    if not os.path.exists(path):
        return protos
    hdr = re.compile(r"^/\* ==== (\S+) @ (0x[0-9a-fA-F]+) size \d+ ==== \*/")
    lines = open(path, encoding="latin-1").read().split("\n")
    i = 0
    while i < len(lines):
        m = hdr.match(lines[i])
        if not m:
            i += 1
            continue
        addr = int(m.group(2), 16)
        # the prototype is the first line after the header that ends with ')' and is not a comment;
        # Ghidra sometimes wraps after the calling convention
        j = i + 1
        buf = ""
        while j < len(lines) and j < i + 40:
            s = lines[j].strip()
            if lines[j].startswith("/* ===="):
                break
            if s.startswith("/*") or s.startswith("*") or s == "" or s.startswith("//"):
                if buf == "":
                    j += 1
                    continue
            buf += " " + s
            if buf.rstrip().endswith(")"):
                break
            if s == "{":
                buf = ""
                break
            j += 1
        i = j
        pm = re.match(r"^\s*(.*?)\s*\b(\w+)\s*\((.*)\)\s*$", buf)
        if not pm:
            continue
        pre, _name, params = pm.groups()
        cc = "__cdecl"
        for c in CALLCONVS:
            if c in pre:
                cc = c
                pre = pre.replace(c, "").strip()
        ret = map_type(pre)
        ptypes = []
        params = params.strip()
        if params and params != "void":
            if "..." in params:
                ptypes = None  # varargs: skip typed macro
            else:
                for p in params.split(","):
                    p = p.strip()
                    pm2 = re.match(r"^(.*?)(\w+)$", p)
                    ptypes.append(map_type(pm2.group(1) if pm2 and pm2.group(1).strip() else p))
        if ptypes is None:
            continue
        protos[addr] = (ret, cc, ptypes)
    return protos


def parse_signatures(path):
    """Curated: lines '0xADDR <C declaration>;' e.g.
         0x004050c0 long double __cdecl Math_SinLut(short angle);
         0x004cf1b4 int32_t g_gameMode;
       Functions are recognised by '('. Returns addr -> ('func', ret, cc, params_str) | ('var', type)."""
    sigs = {}
    if not os.path.exists(path):
        return sigs
    for line in open(path):
        line = line.split("//")[0].strip().rstrip(";")
        if not line or line.startswith("#"):
            continue
        addr_s, decl = line.split(None, 1)
        addr = int(addr_s, 16)
        if "(" in decl:
            m = re.match(r"^(.*?)\b(\w+)\s*\((.*)\)\s*$", decl)
            pre, name, params = m.groups()
            cc = "__cdecl"
            for c in CALLCONVS:
                if c in pre:
                    cc = c
                    pre = pre.replace(c, "").strip()
            ptypes = []
            if params.strip() not in ("", "void"):
                for p in params.split(","):
                    p = p.strip()
                    pm = re.match(r"^(.*?[\s\*])(\w+)$", p)
                    ptypes.append(pm.group(1).strip() if pm else p)
            sigs[addr] = ("func", pre.strip(), cc, ptypes, name)
        else:
            m = re.match(r"^(.*?)\b(\w+)\s*(\[[^\]]*\])?\s*$", decl)
            typ, name, arr = m.groups()
            sigs[addr] = ("var", typ.strip(), name, arr)
    return sigs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--out", default=None)
    a = ap.parse_args()
    repo = a.repo
    out = a.out or os.path.join(repo, "src/generated/symbols.h")

    funcs = {}  # addr -> name
    with open(os.path.join(repo, "re/symbols/ppj2dd_functions.csv")) as f:
        for row in csv.DictReader(f):
            if row["is_crt"] == "1" and not row["name"].startswith("FUN_"):
                pass
            funcs[int(row["address"], 16)] = row["name"]
    globs = {}
    with open(os.path.join(repo, "re/symbols/names.csv")) as f:
        rows = [l for l in f if not l.startswith("#")]
    for row in csv.DictReader(rows):
        if row["module"] != "ppj2dd":
            continue
        addr = int(row["address"], 16)
        if row["kind"] in ("func", "crt"):
            funcs[addr] = row["name"]
        else:
            globs[addr] = row["name"]
    sigs = parse_signatures(os.path.join(repo, "re/symbols/ppj2dd_signatures.txt"))
    for addr, s in sigs.items():  # curated names win
        if s[0] == "func":
            funcs[addr] = s[4]
        else:
            globs[addr] = s[2]
    protos = parse_ghidra_protos(os.path.join(repo, "extract/ghidra/decomp/ppj2dd.c"))

    o = []
    w = o.append
    w("/* GENERATED by tools/gen_symbols.py - do not edit. Regenerate after changing anything in re/symbols. */")
    w("#ifndef VC2_GENERATED_SYMBOLS_H")
    w("#define VC2_GENERATED_SYMBOLS_H")
    w("#include <stdint.h>")
    w("#include <windows.h>")
    w("")
    w("/* Lvalue of type T at a fixed address in PPJ2DD.EXE. */")
    w("#define MEM(T, addr) (*(T *)(uintptr_t)(addr))")
    w("/* Call whatever lives at addr: CALL(void, __cdecl, 0x441840, (void *))(ptr) */")
    w("#ifdef VC2_PORT")
    w("/* native port: exe addresses resolve to our re_ functions (generated/port_calls.h, tools/gen_port_calls.py) */")
    w('#include "port_calls.h"')
    w("#define CALL(R, CC, addr, ARGS) ((R (CC *) ARGS)port_fn((uint32_t)(addr)))")
    w("#else")
    w("#define CALL(R, CC, addr, ARGS) ((R (CC *) ARGS)(uintptr_t)(addr))")
    w("#endif")
    w("")
    w("/* ---- functions: %d ---- */" % len(funcs))
    nproto = 0
    seen = set()
    for addr in sorted(funcs):
        name = c_ident(funcs[addr])
        if name in seen:  # duplicate names (e.g. FID conflicts): suffix with address
            name = "%s_%08x" % (name, addr)
        seen.add(name)
        w("#define VA_%s 0x%08xu" % (name, addr))
        if name.startswith("FID_conflict") or name.startswith("_") or name in ("entry",):
            continue
        if addr in sigs and sigs[addr][0] == "func":
            _, ret, cc, ptypes, _n = sigs[addr]
            src = "S"
        elif addr in protos:
            ret, cc, ptypes = protos[addr]
            src = "G"
        else:
            continue
        nproto += 1
        args = ", ".join(ptypes) if ptypes else "void"
        w("#define %s CALL(%s, %s, VA_%s, (%s)) /* [%s] */" % (name, ret, cc, name, args, src))
    w("")
    w("/* ---- globals: %d ---- */" % len(globs))
    for addr in sorted(globs):
        name = c_ident(globs[addr])
        w("#define VA_%s 0x%08xu" % (name, addr))
        if addr in sigs and sigs[addr][0] == "var":
            _, typ, _n, arr = sigs[addr]
            if arr:
                w("#define %s (*(%s (*)%s)(uintptr_t)VA_%s) /* [S] */" % (name, typ, arr, name))
            else:
                w("#define %s MEM(%s, VA_%s) /* [S] */" % (name, typ, name))
    w("")
    w("#endif")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "w").write("\n".join(o) + "\n")
    print("wrote %s: %d functions (%d with prototypes), %d globals" % (out, len(funcs), nproto, len(globs)),
          file=sys.stderr)


if __name__ == "__main__":
    main()
