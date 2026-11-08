#!/usr/bin/env python3
"""Decomp progress ledger.

Reads the PPJ2DD.EXE function list plus the hook lists and writes re/progress.csv
(address, size, name, status, covered, file). It can also print a summary or the next
unclaimed batch.

Status meanings:
  done        HOOK enabled in a hooks*.inc file (verified by replay on the arcade recordings)
  unverified  HOOK written but disabled (#if 0 block or commented out), because no recording runs it
  claimed     reserved by a batch agent (re/claims.txt: "0xADDR agent-label")
  todo        still original code

re/trivial.csv (address,kind,parent_or_body,note) lists rows that cannot or need not be hooked:
  stub   1-3 byte function (`ret`, `xor eax,eax;ret`): always `done`, file trivial.csv (C in src/game/trivial.c)
  split  Ghidra split point inside a parent function: `done` when the parent is done
  case   jump-table case body of a parent function: `done` when the parent is done
A split/case takes its parent's status (done / unverified); while the parent is todo it stays todo (part of the parent's work).

The covered column is 1 when at least one recording in re/coverage.csv executes the function
(a COVERAGE replay, see docs/harness.md "Coverage mode"). `next` prefers covered functions:
they are the ones a recording can actually verify a replacement for.

Usage:
  tools/progress.py                     regenerate re/progress.csv and print a summary
  tools/progress.py next N [LO HI]      list N todo functions (leaf-first: fewest callees),
                                        optionally only within the address range [LO, HI)
  tools/progress.py next N [LO HI] --covered-only
                                        list only functions a recording executes
"""
import csv, re, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
FUNCS = ROOT / "re/symbols/ppj2dd_functions.csv"
HOOKS = sorted((ROOT / "src/game").glob("hooks*.inc"))
CLAIMS = ROOT / "re/claims.txt"
COVERAGE = ROOT / "re/coverage.csv"
OUT = ROOT / "re/progress.csv"
TRIVIAL = ROOT / "re/trivial.csv"
HOOK_RE = re.compile(r"HOOK\((0x[0-9a-fA-F]+),\s*(\w+),\s*([^)]*)\)")


def hook_status():
    st = {}
    for p in HOOKS:
        disabled = False
        for line in p.read_text().splitlines():
            s = line.strip()
            if s.startswith("#if 0"):
                disabled = True
            elif s.startswith("#endif"):
                disabled = False
            m = HOOK_RE.search(s)
            if not m or "HOOK_TEST" in m.group(3):
                continue
            addr = int(m.group(1), 16)
            off = disabled or s.startswith("//") or s.startswith("/*")
            if st.get(addr, ("",))[0] == "done":
                continue  # an enabled entry wins over a disabled one at the same address
            st[addr] = ("unverified" if off else "done", p.name, m.group(2))
    return st


def claims():
    c = {}
    if CLAIMS.exists():
        for line in CLAIMS.read_text().splitlines():
            parts = line.split()
            if parts and not parts[0].startswith("#"):
                c[int(parts[0], 16)] = parts[1] if len(parts) > 1 else "?"
    return c


def covered():
    """Addresses any recording in re/coverage.csv executes (a non-empty first-tick column)."""
    cov = set()
    if COVERAGE.exists():
        with COVERAGE.open() as f:
            rd = csv.DictReader(f)
            recs = [c for c in rd.fieldnames if c not in ("address", "name")]
            for r in rd:
                if any(r.get(c) for c in recs):
                    cov.add(int(r["address"], 16))
    return cov


def main():
    args = [a for a in sys.argv[1:] if a != "--covered-only"]
    covered_only = len(args) != len(sys.argv[1:])
    hs, cl, cov = hook_status(), claims(), covered()
    rows = []
    with FUNCS.open() as f:
        for r in csv.DictReader(f):
            if r["is_crt"] == "1" or r["thunk"] == "1":
                continue
            a = int(r["address"], 16)
            st, where = hs.get(a, ("todo", ""))[:2]
            if st == "todo" and a in cl:
                st, where = "claimed", cl[a]
            rows.append(dict(address=r["address"], size=int(r["size"]), name=r["name"],
                             callees=int(r["callees"] or 0), status=st, covered=1 if a in cov else 0,
                             file=where))
    known = {int(r["address"], 16) for r in rows}
    for a, (st, where, name) in sorted(hs.items()):
        if a not in known:  # function found by a decomp lane that Ghidra had not defined
            rows.append(dict(address=f"0x{a:08x}", size=0, name=name, callees=0, status=st,
                             covered=1 if a in cov else 0, file=where))
    rows.sort(key=lambda r: int(r["address"], 16))
    if TRIVIAL.exists():
        with TRIVIAL.open() as f:
            tv = {int(r["address"], 16): r for r in csv.DictReader(f)}
        byaddr = {int(r["address"], 16): r for r in rows}
        for a, t in tv.items():
            r = byaddr.get(a)
            if r is None or r["status"] != "todo":
                continue
            if t["kind"] == "stub":
                r["status"], r["file"] = "done", "trivial.csv"
            else:
                par = byaddr.get(int(t["parent_or_body"], 16))
                if par and par["status"] in ("done", "unverified"):   # follows the parent's status
                    r["status"], r["file"] = par["status"], "trivial.csv"
    with OUT.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["address", "size", "name", "callees", "status", "covered", "file"])
        w.writeheader(); w.writerows(rows)

    if args and args[0] == "next":
        n = int(args[1]) if len(args) > 1 else 15
        lo = int(args[2], 16) if len(args) > 2 else 0
        hi = int(args[3], 16) if len(args) > 3 else 1 << 32
        todo = [r for r in rows if r["status"] == "todo" and lo <= int(r["address"], 16) < hi]
        if covered_only:
            todo = [r for r in todo if r["covered"]]
        todo.sort(key=lambda r: (0 if r["covered"] else 1, r["callees"], r["size"]))
        for r in todo[:n]:
            print(f'{r["address"]} {r["size"]:6d} {r["callees"]:3d} {r["covered"]} {r["name"]}')
        return

    tot = len(rows); by = {}
    for r in rows:
        by.setdefault(r["status"], [0, 0]); by[r["status"]][0] += 1; by[r["status"]][1] += r["size"]
    size = sum(r["size"] for r in rows)
    for k in ("done", "unverified", "claimed", "todo"):
        n, b = by.get(k, [0, 0])
        print(f"{k:10s} {n:5d} fns ({100*n/tot:5.1f}%)  {b:7d} bytes ({100*b/size:5.1f}%)")
    nc = sum(1 for r in rows if r["covered"])
    print(f"covered    {nc:5d} fns ({100*nc/tot:5.1f}%)  by any recording")


if __name__ == "__main__":
    main()
