#!/bin/bash
# Rebuild the PPJ2DD.EXE part of the vc2 Ghidra project from scratch and regenerate all exports.
# Run on the DO droplet from a checkout of re/ (see docs/re-notes.md section 1).
# usage: run_pipeline.sh <repo-re-dir> <outdir>   e.g. run_pipeline.sh /work/ghidra/repo /work/ghidra
set -e
export JAVA_HOME=/usr/lib/jvm/java-25-openjdk-amd64 GHIDRA_HEADLESS_MAXMEM=8G
RE=${1:-/work/ghidra/repo}; OUT=${2:-/work/ghidra}
H="nice -n 10 /opt/ghidra/support/analyzeHeadless"
S="-scriptPath $RE/ghidra_scripts"
# 1. (first time only) import + default analysis:
#    $H /work/ghidra/vc2 vc2 -import /work/game/VCOP2/PROJECT/*.EXE /work/game/VCOP2/PROJECT/*.DLL -max-cpu 4
# NB: LabelCrt gets the explicit CRT start 0x4487a0; autodetect is fooled by the sweep-found '__break' fn @0x41786f.
# 2. fixes, sweep, tables, names, register-arg check, exports (EXE only; analysis already done)
$H /work/ghidra/vc2 vc2 -process PPJ2DD.EXE -noanalysis -max-cpu 4 $S \
  -postScript LabelCrt.java 0x4487a0 \
  -postScript FixChkstk.java \
  -postScript SweepFunctions.java $OUT/sweep_report.txt data=0x4476e0-0x448786 \
  -postScript FindPointerTables.java $OUT/pointer_tables.csv label \
  -postScript ApplyNames.java $RE/symbols/names.csv \
  -postScript RegArgs.java $OUT/regargs.csv fix \
  -postScript ExportFunctions.java $OUT/out -postScript ExportImports.java $OUT/out \
  -postScript ExportStrings.java $OUT/out -postScript ExportCallGraph.java $OUT/out \
  -postScript DecompileAll.java $OUT/decomp
# DLLs (unchanged by the sweep): run LabelCrt/ApplyNames/Export*/DecompileAll per module as in section 1.
