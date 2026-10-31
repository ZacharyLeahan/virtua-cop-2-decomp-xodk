#!/usr/bin/env python3
"""Compare two vc2re runs: per-tick state hashes, and optionally full state dumps.

  replay_diff.py RUN_A RUN_B                 compare RUN_A/hashes.bin with RUN_B/hashes.bin
  replay_diff.py RUN_A RUN_B --dumps N       also byte-diff RUN_A/dump_N.bin vs RUN_B/dump_N.bin
                                             (produce them by re-running with VC2RE_DUMPTICK=N)

Reports the first divergent tick (and game mode / g_tickCounter there), the divergent 4 KB pages
of that tick and the tick at which every page first diverged; with dumps, the exact divergent byte
ranges mapped to symbols (names.csv labels, curated globals in ppj2dd_signatures.txt, and every
DAT_/PTR_ address the Ghidra decompile dump references, with the functions that reference it).
Exit status: 0 identical, 1 divergent, 2 error. The last line is machine readable:
  RESULT identical ticks=N   |   RESULT divergent first_tick=T ticks=N
"""
import argparse
import bisect
import csv
import os
import re
import struct
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read_hashes(path):
    """-> list of (tick, mode, tickCounter, total, {base: [page hashes]})"""
    data = open(path, "rb").read()
    if data[:4] != b"VC2H":
        raise SystemExit("%s: not a vc2re hash log" % path)
    _, ver, page = struct.unpack_from("<4sII", data, 0)
    off, ticks = 12, []
    while off + 32 <= len(data):
        magic, tick, mode, tc, total, nreg, _ = struct.unpack_from("<IIiiQII", data, off)
        if magic != 0x4B434954:
            raise SystemExit("%s: corrupt at offset %d" % (path, off))
        o = off + 32
        regs = {}
        ok = True
        for _ in range(nreg):
            if o + 8 > len(data):
                ok = False
                break
            base, np_ = struct.unpack_from("<II", data, o)
            if o + 8 + 8 * np_ > len(data):
                ok = False
                break
            regs[base] = struct.unpack_from("<%dQ" % np_, data, o + 8)
            o += 8 + 8 * np_
        if not ok:
            break  # truncated last record (run was killed mid-write)
        ticks.append((tick, mode, tc, total, regs))
        off = o
    return page, ticks


def read_dump(path):
    data = open(path, "rb").read()
    magic, nreg = struct.unpack_from("<II", data, 0)
    if magic != 0x44324356:
        raise SystemExit("%s: not a vc2re dump" % path)
    off, regs = 8, {}
    for _ in range(nreg):
        base, size = struct.unpack_from("<II", data, off)
        regs[base] = data[off + 8: off + 8 + size]
        off += 8 + size
    return regs


def load_exclusions(path):
    ex = []
    if path and os.path.exists(path):
        for line in open(path):
            line = line.split("#")[0].strip()
            if not line:
                continue
            parts = line.split(None, 1)
            if "-" in parts[0]:
                lo, hi = parts[0].split("-")
                ex.append((int(lo, 0), int(hi, 0)))
            else:
                lo = int(parts[0], 0)
                ex.append((lo, lo + int(parts[1].split()[0], 0)))
    return ex


class Symbols:
    """Address -> name for globals (and functions, for heap/stack pointers that might show up)."""

    def __init__(self):
        self.syms = {}   # addr -> (name, size or None, source)
        self.refs = {}   # addr -> set(function names) from the decompile dump
        p = os.path.join(REPO, "re/symbols/names.csv")
        if os.path.exists(p):
            rows = [l for l in open(p) if not l.startswith("#")]
            for r in csv.DictReader(rows):
                if r["module"] == "ppj2dd" and r["kind"] == "label":
                    self.syms[int(r["address"], 16)] = (r["name"], None, "names.csv")
        p = os.path.join(REPO, "re/symbols/ppj2dd_signatures.txt")
        if os.path.exists(p):
            for line in open(p):
                line = line.split("//")[0].strip().rstrip(";")
                if not line or line.startswith("#") or "(" in line:
                    continue
                a, decl = line.split(None, 1)
                m = re.match(r"^(.*?)\b(\w+)\s*(?:\[([^\]]*)\])?\s*$", decl)
                if not m:
                    continue
                typ, name, arr = m.groups()
                esz = {"uint8_t": 1, "int8_t": 1, "char": 1, "uint16_t": 2, "int16_t": 2, "short": 2,
                       "double": 8}.get(typ.strip(), 4)
                if "*" in typ:
                    esz = 4
                size = esz * (int(arr, 0) if arr else 1)
                self.syms[int(a, 16)] = (name, size, "signatures")
        p = os.path.join(REPO, "extract/ghidra/decomp/ppj2dd.c")
        if os.path.exists(p):
            cur = None
            hdr = re.compile(r"^/\* ==== (\S+) @ ")
            ref = re.compile(r"\b(?:DAT|PTR_DAT|PTR|s_\w*?|u_\w*?|_DAT)_([0-9a-fA-F]{8})\b")
            for line in open(p, encoding="latin-1"):
                m = hdr.match(line)
                if m:
                    cur = m.group(1)
                    continue
                for h in ref.findall(line):
                    a = int(h, 16)
                    if 0x44F000 <= a < 0x807000:
                        self.refs.setdefault(a, set()).add(cur)
                        if a not in self.syms:
                            self.syms[a] = ("DAT_%08x" % a, None, "ghidra")
        self.addrs = sorted(self.syms)

    def describe(self, lo, hi):
        """Symbol(s) covering [lo, hi)."""
        i = bisect.bisect_right(self.addrs, lo) - 1
        out = []
        if i >= 0:
            a = self.addrs[i]
            name, size, _ = self.syms[a]
            nxt = self.addrs[i + 1] if i + 1 < len(self.addrs) else None
            if size is None or lo < a + size or (nxt and lo < nxt and lo - a < 0x1000):
                out.append("%s+0x%x" % (name, lo - a) if lo != a else name)
        j = bisect.bisect_left(self.addrs, lo + 1)
        while j < len(self.addrs) and self.addrs[j] < hi and len(out) < 6:
            out.append(self.syms[self.addrs[j]][0])
            j += 1
        return ", ".join(out) if out else "?"

    def users(self, lo, hi):
        i = bisect.bisect_right(self.addrs, lo) - 1
        fs = set()
        for k in range(max(i, 0), len(self.addrs)):
            a = self.addrs[k]
            if a >= hi:
                break
            fs |= self.refs.get(a, set())
        return sorted(fs)


def region_name(base):
    if base == 0x44F000:
        return ".data"
    if 0x20000000 <= base < 0x70000000:
        return "heap(state)"
    return "region@%08x" % base


def ranges(addrs, page, gap=0):
    out = []
    for a in sorted(addrs):
        if out and a <= out[-1][1] + gap:
            out[-1][1] = max(out[-1][1], a + page)
        else:
            out.append([a, a + page])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--dumps", type=int, help="also byte-diff dump_N.bin of both runs")
    ap.add_argument("--exclude", default=os.path.join(REPO, "tools/m1/vc2re_exclude.txt"))
    ap.add_argument("--max-ranges", type=int, default=40)
    ap.add_argument("--allow-length-mismatch", action="store_true",
                    help="treat a shorter run without a crash as a prefix (e.g. record vs replay)")
    a = ap.parse_args()

    sym = Symbols()
    page, ta = read_hashes(os.path.join(a.a, "hashes.bin"))
    _, tb = read_hashes(os.path.join(a.b, "hashes.bin"))
    n = min(len(ta), len(tb))
    print("A: %s  %d ticks" % (a.a, len(ta)))
    print("B: %s  %d ticks" % (a.b, len(tb)))
    if n == 0:
        print("RESULT error ticks=0")
        return 2
    first = None
    for i in range(n):
        if ta[i][3] != tb[i][3]:
            first = i
            break
    modes = []
    for t in ta[:n]:
        if not modes or modes[-1][1] != t[1]:
            modes.append((t[0], t[1]))
    print("game modes (tick:mode) in A: " + " ".join("%d:%x" % m for m in modes[:40]))

    def tail(run):
        p = os.path.join(run, "vc2re.log")
        return open(p, errors="replace").read().strip().split("\n")[-3:] if os.path.exists(p) else []

    def crashed(run):
        return any("CRASH" in l or "FATAL" in l for l in tail(run))

    early = None  # identical prefix, but one run stopped early because it crashed or failed
    if first is None and len(ta) != len(tb):
        short = a.a if len(ta) < len(tb) else a.b
        if crashed(short) or not a.allow_length_mismatch:
            early = short
    if first is None and early is None:
        print("identical over %d ticks (last g_tickCounter %d)" % (n, ta[n - 1][2]))
        if len(ta) != len(tb):
            print("note: runs have different lengths (%d vs %d); compared the common prefix" % (len(ta), len(tb)))
        rc = 0
    elif first is None:
        tick = (ta if len(ta) < len(tb) else tb)[n - 1][0] + 1
        print("\nidentical for %d ticks, then %s STOPPED EARLY; first missing tick %d. Its log ends:" % (n, early, tick))
        for l in tail(early):
            print("  " + l)
        print("\nFIRST_DIVERGENT_TICK=%d" % tick)
        first = n
        rc = 1
    else:
        tick, mode, tc, _, ra = ta[first]
        rb = tb[first][4]
        print("\nFIRST DIVERGENT TICK: %d  (index %d; g_gameMode=0x%x, g_tickCounter=%d in A; B: mode 0x%x tc %d)"
              % (tick, first, mode, tc, tb[first][1], tb[first][2]))
        ndiv = sum(1 for i in range(first, n) if ta[i][3] != tb[i][3])
        print("divergent ticks from there: %d of %d" % (ndiv, n - first))
        # pages divergent at the first tick, and first-divergence tick of every page
        firstpage = {}
        for i in range(first, n):
            for base, ha in ta[i][4].items():
                hb = tb[i][4].get(base, ())
                for p in range(max(len(ha), len(hb))):
                    x = ha[p] if p < len(ha) else None
                    y = hb[p] if p < len(hb) else None
                    if x != y:
                        key = base + p * page
                        if key not in firstpage:
                            firstpage[key] = ta[i][0]
        print("\npages divergent at tick %d:" % tick)
        for base in sorted(set(ra) | set(rb)):
            ha, hb = ra.get(base, ()), rb.get(base, ())
            bad = [base + p * page for p in range(max(len(ha), len(hb)))
                   if (ha[p] if p < len(ha) else None) != (hb[p] if p < len(hb) else None)]
            for lo, hi in ranges(bad, page):
                print("  %-11s %08x-%08x  %s" % (region_name(base), lo, hi, sym.describe(lo, hi)))
        later = sorted((t, p) for p, t in firstpage.items() if t != tick)
        if later:
            print("\npages that diverge later (first tick each), up to %d:" % a.max_ranges)
            for t, p in later[:a.max_ranges]:
                print("  tick %6d  %08x  %s" % (t, p, sym.describe(p, p + page)))
        print("\nFIRST_DIVERGENT_TICK=%d" % tick)
        rc = 1

    if a.dumps is not None:
        ex = load_exclusions(a.exclude)
        da = read_dump(os.path.join(a.a, "dump_%d.bin" % a.dumps))
        db = read_dump(os.path.join(a.b, "dump_%d.bin" % a.dumps))
        print("\nbyte diff of state dumps at tick %d (exclusions applied):" % a.dumps)
        shown = 0
        for base in sorted(set(da) | set(db)):
            x, y = da.get(base, b""), db.get(base, b"")
            m = max(len(x), len(y))
            diff = []
            k = 0
            while k < m:
                if (x[k] if k < len(x) else None) != (y[k] if k < len(y) else None):
                    addr = base + k
                    if not any(lo <= addr < hi for lo, hi in ex):
                        if diff and addr <= diff[-1][1] + 4:
                            diff[-1][1] = addr + 1
                        else:
                            diff.append([addr, addr + 1])
                k += 1
            if len(x) != len(y):
                print("  %s: size %d vs %d" % (region_name(base), len(x), len(y)))
            print("  %s: %d divergent ranges, %d bytes" % (region_name(base), len(diff), sum(h - l for l, h in diff)))
            for lo, hi in diff:
                if shown >= a.max_ranges:
                    break
                shown += 1
                ax = x[lo - base:hi - base] if lo - base < len(x) else b""
                bx = y[lo - base:hi - base] if lo - base < len(y) else b""
                us = sym.users(lo, hi)
                print("    %08x-%08x (%3d B)  %-40s A=%s B=%s%s" % (
                    lo, hi, hi - lo, sym.describe(lo, hi), ax[:16].hex(), bx[:16].hex(),
                    ("  used by " + ", ".join(us[:5]) + (" ..." if len(us) > 5 else "")) if us else ""))
    if rc == 0:
        print("RESULT identical ticks=%d" % n)
    elif first >= n:
        print("RESULT divergent first_tick=%d ticks=%d (run stopped early)" % (tick, n))
    else:
        print("RESULT divergent first_tick=%d ticks=%d" % (ta[first][0], n))
    return rc


if __name__ == "__main__":
    sys.exit(main())
