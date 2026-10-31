// Find function-pointer / dispatch tables in the data sections of the program.
// A table is a run of >= MINRUN 4-aligned dwords that all point into the game .text range
// (default 0x401000-0x448787). Scans .data and .rdata. For each run it writes one CSV row:
//   start,count,fn_entries,mid_fn,non_code,existing_label,xref_functions,targets
// With the 3rd argument "label", every run that is mostly function entries gets a pointer-array
// data type and the label `tbl_FnPtrs_XXXXXXXX` (only when it has no non-default label yet).
// Also writes <outfile>.singles.csv: single (run of 1) pointers to function entries, and the
// list of "caller-less" functions (no call refs) that no table/pointer reaches.
// Usage: -postScript FindPointerTables.java <outfile> [label] [minrun=N]
//@category VC2

import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.ArrayDataType;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;

public class FindPointerTables extends GhidraScript {
	long ts = 0x401000L, te = 0x448787L;

	@Override
	protected void run() throws Exception {
		String[] a = getScriptArgs();
		boolean label = false;
		int minRun = 2;
		for (int i = 1; i < a.length; i++) {
			if (a[i].equals("label")) label = true;
			if (a[i].startsWith("minrun=")) minRun = Integer.parseInt(a[i].substring(7));
		}
		Listing l = currentProgram.getListing();
		Set<Long> reached = new TreeSet<>();
		int runs = 0, labelled = 0;
		try (PrintWriter w = new PrintWriter(a[0]);
				PrintWriter sg = new PrintWriter(a[0] + ".singles.csv")) {
			w.println("start,count,fn_entries,mid_fn,non_code,existing_label,xref_functions,targets");
			sg.println("address,target,target_is_fn_entry,xref_functions");
			for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
				String bn = b.getName();
				if (!b.isInitialized() || !(bn.equals(".data") || bn.equals(".rdata"))) continue;
				long bs = (b.getStart().getOffset() + 3) & ~3L, be = b.getEnd().getOffset();
				for (long p = bs; p + 4 <= be + 1; ) {
					List<Long> tg = new ArrayList<>();
					long q = p;
					while (q + 4 <= be + 1) {
						long v = currentProgram.getMemory().getInt(toAddr(q)) & 0xffffffffL;
						if (v < ts || v >= te) break;
						tg.add(v);
						q += 4;
					}
					if (tg.isEmpty()) { p += 4; continue; }
					int fe = 0, mid = 0, non = 0;
					for (long v : tg) {
						Function f = l.getFunctionContaining(toAddr(v));
						if (f != null && f.getEntryPoint().getOffset() == v) { fe++; reached.add(v); }
						else if (f != null) mid++;
						else non++;
					}
					Set<String> xf = xrefFns(p, q - 1);
					if (tg.size() == 1) {
						if (fe == 1) {
							sg.printf("0x%08x,0x%08x,1,%s%n", p, tg.get(0), VcUtil.csv(String.join(" ", xf)));
						}
					}
					else if (tg.size() >= minRun && fe * 2 >= tg.size()) {
						Symbol s = currentProgram.getSymbolTable().getPrimarySymbol(toAddr(p));
						String ex = s != null && s.getSource() != SourceType.DEFAULT ? s.getName() : "";
						StringBuilder sb = new StringBuilder();
						for (long v : tg) sb.append(String.format("%x ", v));
						w.printf("0x%08x,%d,%d,%d,%d,%s,%s,%s%n", p, tg.size(), fe, mid, non, VcUtil.csv(ex),
							VcUtil.csv(String.join(" ", xf)), sb.toString().trim());
						runs++;
						if (label) {
							try {
								l.clearCodeUnits(toAddr(p), toAddr(q - 1), false);
								l.createData(toAddr(p), new ArrayDataType(PointerDataType.dataType, tg.size(), 4));
								if (ex.isEmpty()) {
									currentProgram.getSymbolTable().createLabel(toAddr(p),
										String.format("tbl_FnPtrs_%08x", p), SourceType.USER_DEFINED);
								}
								labelled++;
							}
							catch (Exception e) { println("label fail " + Long.toHexString(p) + " " + e.getMessage()); }
						}
					}
					p = q;
				}
			}
		}
		// caller-less functions not reached by any pointer in a table
		int noCaller = 0, viaTable = 0;
		var it = currentProgram.getFunctionManager().getFunctions(true);
		try (PrintWriter w2 = new PrintWriter(a[0] + ".orphans.csv")) {
			w2.println("address,name,size,reached_by_table,other_data_refs");
			while (it.hasNext()) {
				Function f = it.next();
				long ea = f.getEntryPoint().getOffset();
				if (VcUtil.isCrt(f) || ea < ts || ea >= te || f.isThunk()) continue;
				boolean hasCall = false;
				for (Reference r : currentProgram.getReferenceManager().getReferencesTo(f.getEntryPoint())) {
					if (r.getReferenceType().isCall() || r.getReferenceType().isJump()) { hasCall = true; break; }
				}
				if (hasCall) continue;
				noCaller++;
				boolean t = reached.contains(ea);
				if (t) viaTable++;
				int od = 0;
				for (Reference r : currentProgram.getReferenceManager().getReferencesTo(f.getEntryPoint())) od++;
				w2.printf("0x%08x,%s,%d,%s,%d%n", ea, VcUtil.csv(f.getName()), f.getBody().getNumAddresses(), t ? "1" : "0", od);
			}
		}
		println(String.format("FIND tables: %d runs (%d labelled); %d functions without call/jump refs, %d of them reached by a table",
			runs, labelled, noCaller, viaTable));
	}

	private Set<String> xrefFns(long from, long to) {
		Set<String> out = new LinkedHashSet<>();
		Listing l = currentProgram.getListing();
		for (long x = from; x <= to; x += 4) {
			for (Reference r : currentProgram.getReferenceManager().getReferencesTo(toAddr(x))) {
				Function f = l.getFunctionContaining(r.getFromAddress());
				if (f != null) out.add(f.getName() + "@" + Long.toHexString(f.getEntryPoint().getOffset()));
			}
			if (out.size() > 6) break;
		}
		return out;
	}
}
