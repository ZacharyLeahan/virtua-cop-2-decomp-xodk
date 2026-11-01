#!/usr/bin/env python3
"""Decomp progress ledger.

Reads the PPJ2DD.EXE function list plus the hook lists and writes re/progress.csv
(address, size, name, status, file). It can also print a summary or the next unclaimed batch.

Status meanings:
  done        HOOK enabled in a hooks*.inc file (verified by replay on the arcade recordings)
  unverified  HOOK written but disabled (#if 0 block or commented out), because no recording runs it
  claimed     reserved by a batch agent (re/claims.txt: "0xADDR agent-label")
  todo        still original code

Usage:
  tools/progress.py                     regenerate re/progress.csv and print a summary
  tools/progress.py next N [LO HI]      list N todo functions (leaf-first: fewest callees),
                                        optionally only within the address range [LO, HI)
"""
import csv, re, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
FUNCS = ROOT / "re/symbols/ppj2dd_functions.csv"
HOOKS = sorted((ROOT / "src/game").glob("hooks*.inc"))
CLAIMS = ROOT / "re/claims.txt"
OUT = ROOT / "re/progress.csv"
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


def main():
    hs, cl = hook_status(), claims()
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
                             callees=int(r["callees"] or 0), status=st, file=where))
    known = {int(r["address"], 16) for r in rows}
    for a, (st, where, name) in sorted(hs.items()):
        if a not in known:  # function found by a decomp lane that Ghidra had not defined
            rows.append(dict(address=f"0x{a:08x}", size=0, name=name, callees=0, status=st, file=where))
    rows.sort(key=lambda r: int(r["address"], 16))
    with OUT.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["address", "size", "name", "callees", "status", "file"])
        w.writeheader(); w.writerows(rows)

    if len(sys.argv) > 1 and sys.argv[1] == "next":
        n = int(sys.argv[2]) if len(sys.argv) > 2 else 15
        lo = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0
        hi = int(sys.argv[4], 16) if len(sys.argv) > 4 else 1 << 32
        todo = [r for r in rows if r["status"] == "todo" and lo <= int(r["address"], 16) < hi]
        todo.sort(key=lambda r: (r["callees"], r["size"]))
        for r in todo[:n]:
            print(f'{r["address"]} {r["size"]:6d} {r["callees"]:3d} {r["name"]}')
        return

    tot = len(rows); by = {}
    for r in rows:
        by.setdefault(r["status"], [0, 0]); by[r["status"]][0] += 1; by[r["status"]][1] += r["size"]
    size = sum(r["size"] for r in rows)
    for k in ("done", "unverified", "claimed", "todo"):
        n, b = by.get(k, [0, 0])
        print(f"{k:10s} {n:5d} fns ({100*n/tot:5.1f}%)  {b:7d} bytes ({100*b/size:5.1f}%)")


if __name__ == "__main__":
    main()
