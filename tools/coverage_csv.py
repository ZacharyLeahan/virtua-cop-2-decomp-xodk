#!/usr/bin/env python3
"""Build re/coverage.csv from per-recording harness coverage.txt files.

A COVERAGE replay (vc2re.ini COVERAGE=<listfile>) int3-traces every listed function entry
once and writes "<out>/coverage.txt" with lines "0xADDR tick mode". This joins those files
into one table: address, name, then one column per recording holding the first tick that
recording executed the function (empty if it never did).

Usage:
  tools/coverage_csv.py RUNS_DIR RECORDING[:RUNNAME] ...   # RUNS_DIR/<RUNNAME>/coverage.txt

The address list is generated from re/progress.csv (every status != done). Two functions read
uninitialised stack (0x41c070 reads stale dwords at its entry esp-8/esp-0xc; 0x41aae0 writes only
one byte of a local then reads the whole dword); their breakpoints are placed 3 bytes in, past the
frame reservation, so the exception dispatcher cannot clobber the stale slots. SHIFT maps those
probe addresses back to the function.
"""
import csv, pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SHIFT = {0x0041C073: 0x0041C070,          # probe address -> canonical function address
         0x0041AAE3: 0x0041AAE0}


def load_progress():
    rows = {}
    with (ROOT / "re/progress.csv").open() as f:
        for r in csv.DictReader(f):
            if r["status"] == "done":
                continue
            rows[int(r["address"], 16)] = r["name"]
    return rows


def load_coverage(path):
    hits = {}
    if not path.exists():
        return hits
    for line in path.read_text().splitlines():
        p = line.split()
        if len(p) >= 2:
            a = int(p[0], 16)
            a = SHIFT.get(a, a)
            if a not in hits:
                hits[a] = int(p[1])
    return hits


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "--list":
        names = load_progress()
        for a in sorted(names):
            probe = a
            for p, c in SHIFT.items():
                if c == a:
                    probe = p
            print(f"0x{probe:08x}")
        return 0
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    runs = pathlib.Path(sys.argv[1])
    cols = []
    for spec in sys.argv[2:]:
        rec, _, run = spec.partition(":")
        cols.append((rec, load_coverage(runs / (run or rec) / "coverage.txt")))
    names = load_progress()
    out = ROOT / "re/coverage.csv"
    # merge: keep existing recording columns that are not being regenerated now (new specs replace same-named ones)
    old_cols, old_hits = [], {}
    if out.exists():
        with out.open() as f:
            rd = csv.DictReader(f)
            old_cols = [c for c in (rd.fieldnames or [])[2:] if c not in {c2 for c2, _ in cols}]
            for r in rd:
                a = int(r["address"], 16)
                names.setdefault(a, r["name"])          # keep rows of functions that are done by now
                for c in old_cols:
                    if r.get(c):
                        old_hits.setdefault(c, {})[a] = int(r[c])
    allcols = [(c, old_hits.get(c, {})) for c in old_cols] + cols
    with out.open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["address", "name"] + [c for c, _ in allcols])
        for a in sorted(names):
            w.writerow([f"0x{a:08x}", names[a]] + [h.get(a, "") for _, h in allcols])
    cols = allcols
    print(f"wrote {out}: {len(names)} functions, {len(cols)} recordings")


if __name__ == "__main__":
    sys.exit(main())
