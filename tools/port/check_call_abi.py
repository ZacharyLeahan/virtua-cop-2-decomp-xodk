#!/usr/bin/env python3
"""web-opt: ABI check of exe-address calls against the replacement's prototype (WASM -O1/-O2 hazard, docs/port.md "web-opt").

For every CALL(R, CC, 0xVA | VA_FUN_xxx, (types)) use in src/ (also through the #define wrappers CALLFN/CALL0/PUSHCALL*/... that fix R and the
types), where VA resolves (src/generated/port_table.c / port_calls.h) to a re_ function defined in src/game, compare the call's parameter and
return types with the callee's. wasm32 clang lets an optimised callee trust that int8/int16/bool arguments arrive sign/zero-extended and a
caller trust a narrow return, so every difference involving a narrow type is a hazard unless the VA goes through a generated wrapper
(tools/gen_port_calls.py: pw_<va> in port_table.c, which takes int32_t and narrows). Also lists re_X prototypes declared outside the definition
that disagree (direct cross-TU calls).
usage: tools/port/check_call_abi.py [--repo DIR] [-v]     exit 1 when an unwrapped narrow mismatch exists
"""
import argparse, glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import abi_lib
from abi_lib import NARROW, classify, split_args, split_param

ap = argparse.ArgumentParser()
ap.add_argument("--repo", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ap.add_argument("-v", action="store_true", help="also list non-narrow (i32/ptr/float...) mismatches")
a = ap.parse_args()
R = os.path.abspath(a.repo)

defs = abi_lib.parse_defs(R)
va2sym, wrapped = {}, set()
for m in re.finditer(r'PORT_SYM\(([0-9a-f]+), "(re_\w+)"\)', open(R + "/src/generated/port_calls.h").read()):
    va2sym[int(m.group(1), 16)] = m.group(2)
for m in re.finditer(r"pw_([0-9a-f]+)\(", open(R + "/src/generated/port_table.c").read()):
    wrapped.add(int(m.group(1), 16))
va_macro = {}   # FUN_xxxxxxxx / VA_FUN_xxxxxxxx -> va
for m in re.finditer(r"#define (VA_\w+) 0x([0-9a-fA-F]+)u", open(R + "/src/generated/symbols.h").read()):
    va_macro[m.group(1)] = int(m.group(2), 16)

def strip(t):
    t = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), t, flags=re.S)
    return re.sub(r"//[^\n]*", "", t)

def parse_types(s):
    out = []
    for p in split_args(s):
        p = p.strip()
        if p in ("", "void"): continue
        out.append(classify(p))   # CALL prototypes have no names; classify() handles pointers
    return out

def norm(c):   # unknown typedef names (struct pointers are 'ptr' already) -> 32-bit
    return "i32" if c.startswith("?") else c

# 1. macros that wrap CALL with fixed R and types: #define NAME(p1, p2...) ... CALL(R, CC, <pi>, (types))
macros = {}
for f in glob.glob(R + "/src/**/*.[ch]", recursive=True):
    for m in re.finditer(r"#define\s+(\w+)\(([^)]*)\)[^\n]*?\bCALL\(\s*([^,]+),\s*\w+,\s*(\w+)\s*,\s*\(([^)]*)\)\)", strip(open(f, errors="replace").read())):
        name, params, ret, addr, types = m.groups()
        ps = [x.strip() for x in params.split(",")]
        if addr in ps:
            macros[name] = (ps.index(addr), ret.strip(), parse_types(types))

calls = []   # (file, line, va, retclass, [argclasses], text)
for f in sorted(glob.glob(R + "/src/**/*.[ch]", recursive=True)):
    if f.endswith("symbols.h") or "/third_party/" in f: continue
    raw = open(f, errors="replace").read(); t = strip(raw)
    rel = os.path.relpath(f, R)
    def line(pos): return t.count("\n", 0, pos) + 1
    for m in re.finditer(r"\bCALL\(\s*([^,()]+(?:\s\*)?)\s*,\s*\w+\s*,\s*([^,]+?)\s*,\s*\(([^()]*)\)\)", t):
        ad = m.group(2).strip()
        va = int(ad, 16) if re.fullmatch(r"0x[0-9a-fA-F]+", ad) else va_macro.get(ad)
        if va is None: continue
        calls.append((rel, line(m.start()), va, classify(m.group(1)), parse_types(m.group(3)), m.group(0)[:80]))
    for name, (idx, ret, types) in macros.items():
        for m in re.finditer(r"\b" + name + r"\(\s*((?:[^(),]|\([^()]*\))+(?:,(?:[^(),]|\([^()]*\))+)*)\)", t):
            args = split_args(m.group(1))
            if idx >= len(args): continue
            ad = args[idx].strip()
            va = int(ad, 16) if re.fullmatch(r"0x[0-9a-fA-F]+", ad) else va_macro.get(ad)
            if va is None: continue
            calls.append((rel, line(m.start()), va, classify(ret), types, name + "(" + ad + ")"))
    # FUN_xxxxxxxx macros from symbols.h are CALL(...) with their own types: handled below
fun = {}
for m in re.finditer(r"#define FUN_([0-9a-f]{8}) CALL\(\s*([^,]+),\s*\w+,\s*\w+,\s*\(([^()]*)\)\)", open(R + "/src/generated/symbols.h").read()):
    fun[int(m.group(1), 16)] = (classify(m.group(2)), parse_types(m.group(3)))
for f in sorted(glob.glob(R + "/src/**/*.[ch]", recursive=True)):
    if f.endswith("symbols.h"): continue
    t = strip(open(f, errors="replace").read()); rel = os.path.relpath(f, R)
    for m in re.finditer(r"\bFUN_([0-9a-f]{8})\b", t):
        va = int(m.group(1), 16)
        if va in fun: calls.append((rel, t.count("\n", 0, m.start()) + 1, va, fun[va][0], fun[va][1], m.group(0)))

hazard, other, nofn, nproto = [], [], 0, 0
for rel, ln, va, cret, cargs, txt in calls:
    sym = va2sym.get(va)
    d = defs.get(sym) if sym else None
    if not d: nofn += 1; continue
    nproto += 1
    cargs = [norm(c) for c in cargs]; dpar = [norm(c) for _, c in d["params"] if c != "va"]
    probs = []
    for i in range(max(len(cargs), len(dpar))):
        x = cargs[i] if i < len(cargs) else None; y = dpar[i] if i < len(dpar) else None
        if x == y: continue
        if x is None: probs.append("arg%d missing (callee %s)" % (i, y))
        elif y is None: probs.append("arg%d extra (call %s)" % (i, x))
        elif x in ("i32", "ptr") and y in ("i32", "ptr"): continue
        else: probs.append("arg%d call %s / callee %s" % (i, x, y))
    cr, dr = norm(cret), norm(d["ret"])
    if cr != dr and not (cr in ("i32", "ptr") and dr in ("i32", "ptr")) and not (cr == "void" and dr != "void" and dr not in NARROW | {"f128"} and False):
        probs.append("ret call %s / callee %s" % (cr, dr))
    if not probs: continue
    # argument hazard: the callee has a narrow parameter; fine when a generated wrapper (pw_<va>) narrows it explicitly.
    narrow_arg = any(re.search(r"callee (%s)\b" % "|".join(NARROW), p) for p in probs if p.startswith("arg"))
    # return hazard: the CALLER's type is narrow and the callee returns something else (a wider/other value): the optimised caller trusts the
    # extension it expects. (callee narrow + caller wider/void is fine: the callee extends its return value.)
    narrow_ret = cr in NARROW and cr != dr and dr != "void"
    rec = (rel, ln, va, sym, "; ".join(probs), "wrapped" if va in wrapped else "UNWRAPPED")
    if (narrow_arg and va not in wrapped) or narrow_ret: hazard.append(rec)
    elif narrow_arg or any(x in NARROW for x in cargs + [cr]) or a.v: other.append(rec)

# 2. prototypes of re_ functions declared outside their definition that disagree with it (direct calls)
dproto = []
for f in sorted(glob.glob(R + "/src/**/*.[ch]", recursive=True)):
    t = strip(open(f, errors="replace").read()); rel = os.path.relpath(f, R)
    for m in re.finditer(r"^(?:extern\s+)?([A-Za-z_][\w\s\*]*?)\b(re_\w+)\s*\(((?:[^()]|\([^()]*\))*)\)\s*;", t, re.M):
        d = defs.get(m.group(2))
        if not d: continue
        pc = [norm(classify(split_param(x) or "void")) for x in split_args(m.group(3)) if split_param(x)]
        dc = [norm(c) for _, c in d["params"]]
        rc = norm(classify(m.group(1)))
        if pc != dc and any(x in NARROW for x in pc + dc) or (rc != norm(d["ret"]) and (rc in NARROW or d["ret"] in NARROW)):
            dproto.append((rel, t.count("\n", 0, m.start()) + 1, m.group(2), pc, dc, rc, d["ret"]))

print("calls checked: %d resolved to parsed re_ prototypes (%d CALL uses had no re_ definition: stubs, naked, exe-only)" % (nproto, nofn))
print("wrapped addresses (generated pw_ wrappers narrow explicitly): %d" % len(wrapped))
print("\nHAZARDS (narrow parameter/return mismatch not covered by a wrapper): %d" % len(hazard))
for r in hazard: print("  %s:%d %#x %s: %s [%s]" % r)
print("\nnarrow mismatches fixed by wrappers / other mismatches: %d" % len(other))
for r in (other if a.v else [x for x in other][:0]): print("  %s:%d %#x %s: %s [%s]" % r)
print("\nre_ prototypes outside the definition disagreeing on narrow types: %d" % len(dproto))
for r in dproto: print("  %s:%d %s decl%s ret=%s vs def%s ret=%s" % r)
sys.exit(1 if hazard or dproto else 0)
