// Find code that auto-analysis missed in the game range of .text and create functions.
//
// Candidate entry points (iterated to a fixed point, with analyzeAll() between rounds so the
// switch-table / flow analysers can pick up the new code):
//   1. 4-aligned dwords in .data/.rdata that point into the text range at an address that is
//      not inside any function (function-pointer tables, actor/task callbacks);
//   2. in each remaining gap, the first non-padding byte after a run of 0xCC/0x90 padding
//      (functions are 16-byte-padded with INT3 by MSVC), and the start of the gap itself.
// Finally it marks what is left: runs of 0xCC/0x90/0x00 outside functions become byte arrays
// with an EOL comment "padding", and runs of >=2 text pointers become `tbl_CodePtrs_XXXXXXXX`
// pointer arrays (jump tables left over in gaps).
//
// Usage: -postScript SweepFunctions.java <reportfile> [0xTEXTSTART 0xTEXTEND]
//@category VC2

import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;
import java.util.TreeSet;

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.data.ArrayDataType;
import ghidra.program.model.data.ByteDataType;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

public class SweepFunctions extends GhidraScript {
	long ts = 0x401000L, te = 0x448787L;
	Listing l;
	Memory mem;
	PrintWriter rep;
	List<long[]> dataRanges = new ArrayList<>();
	java.util.HashSet<Long> tried = new java.util.HashSet<>();

	long coverage() {
		AddressSet all = new AddressSet();
		var it = currentProgram.getFunctionManager().getFunctions(true);
		while (it.hasNext()) all.add(it.next().getBody());
		AddressSet rng = new AddressSet(toAddr(ts), toAddr(te - 1));
		return all.intersect(rng).getNumAddresses();
	}

	/** Address ranges of [ts,te) not inside any function body (bodies can be non-contiguous). */
	AddressSet gaps() {
		AddressSet all = new AddressSet();
		var it = currentProgram.getFunctionManager().getFunctions(true);
		while (it.hasNext()) all.add(it.next().getBody());
		return new AddressSet(toAddr(ts), toAddr(te - 1)).subtract(all);
	}

	boolean inData(long v) {
		for (long[] r : dataRanges) if (v >= r[0] && v <= r[1]) return true;
		return false;
	}

	boolean inText(long v) { return v >= ts && v < te; }

	boolean isPad(int b) { return b == 0xCC || b == 0x90; }

	int u8(long a) throws Exception { return mem.getByte(toAddr(a)) & 0xff; }

	boolean makeFunction(long a) {
		if (!tried.add(a)) return false;
		try {
			Address t = toAddr(a);
			if (l.getFunctionContaining(t) != null) return false;
			DisassembleCommand dc = new DisassembleCommand(t, null, true);
			dc.setSeedContext(null);
			if (!dc.applyTo(currentProgram, monitor)) return false;
			CreateFunctionCmd cf = new CreateFunctionCmd(t);
			return cf.applyTo(currentProgram, monitor);
		}
		catch (Exception e) {
			return false;
		}
	}

	/** true when a run of >=2 text pointers starts at a (used to avoid disassembling tables). */
	boolean tableAt(long a) throws Exception {
		if (a + 8 > te) return false;
		long v0 = mem.getInt(toAddr(a)) & 0xffffffffL, v1 = mem.getInt(toAddr(a + 4)) & 0xffffffffL;
		return inText(v0) && inText(v1);
	}

	int roundData() throws Exception {
		int added = 0;
		TreeSet<Long> cands = new TreeSet<>();
		for (MemoryBlock b : mem.getBlocks()) {
			String n = b.getName();
			if (!b.isInitialized() || !(n.equals(".data") || n.equals(".rdata"))) continue;
			long s = b.getStart().getOffset(), e = b.getEnd().getOffset();
			for (long p = (s + 3) & ~3L; p + 4 <= e + 1; p += 4) {
				long v = mem.getInt(toAddr(p)) & 0xffffffffL;
				if (!inText(v)) continue;
				if (l.getFunctionContaining(toAddr(v)) != null) continue;
				if (l.getInstructionContaining(toAddr(v)) != null) continue;
				// plausible start: previous byte is padding / ret, or there is none defined before
				int pb = u8(v - 1);
				if (isPad(pb) || pb == 0xC3 || l.getFunctionContaining(toAddr(v - 1)) != null) cands.add(v);
			}
		}
		for (long v : cands) if (makeFunction(v)) { added++; rep.printf("data-ptr %08x%n", v); rep.flush(); }
		return added;
	}

	int roundGaps() throws Exception {
		int added = 0;
		for (var rng : gaps()) {
			long cur = rng.getMinAddress().getOffset(), gend = rng.getMaxAddress().getOffset() + 1;
			long p = cur;
			boolean prevPad = true; // start of gap counts as a boundary
			while (p < gend) {
				int b = u8(p);
				if (isPad(b) || b == 0) { prevPad = prevPad || isPad(b); p++; continue; }
				if (!prevPad) { p++; continue; }
				if (tableAt(p) || tableAt(p + 1) || tableAt(p + 2) || tableAt(p + 3)) {
					while (p < gend && !tableAt(p)) p++; // skip the table; next boundary after it
					while (p < gend && inText(mem.getInt(toAddr(p)) & 0xffffffffL)) p += 4;
					// optional switch index-byte table (small values) before the next function
					while (p < gend && u8(p) < 0x20) p++;
					prevPad = true; // code may follow a table without any padding
					continue;
				}
				if (inData(p)) { p++; prevPad = false; continue; }
				if (l.getDefinedDataAt(toAddr(p)) != null) { p++; prevPad = false; continue; }
				if (makeFunction(p)) {
					added++;
					rep.printf("gap %08x%n", p); rep.flush();
					Function nf = l.getFunctionContaining(toAddr(p));
					var r = nf == null ? null : nf.getBody().getRangeContaining(toAddr(p));
					p = r == null ? p + 1 : r.getMaxAddress().getOffset() + 1;
					prevPad = false;
				}
				else {
					// not code: skip to the next padding run
					while (p < gend && !isPad(u8(p))) p++;
					prevPad = true;
				}
			}
		}
		return added;
	}

	void markLeftovers() throws Exception {
		int pads = 0, tbls = 0;
		for (var rng : gaps()) {
		long cur = rng.getMinAddress().getOffset(), rend = rng.getMaxAddress().getOffset() + 1;
		while (cur < rend) {
			Address ad = toAddr(cur);
			if (l.getInstructionAt(ad) != null) { cur += l.getInstructionAt(ad).getLength(); continue; }
			if (inData(cur)) {
				long e = cur;
				while (e < rend && inData(e)) e++;
				try {
					l.clearCodeUnits(toAddr(cur), toAddr(e - 1), false);
					l.createData(toAddr(cur), new ArrayDataType(ByteDataType.dataType, (int) (e - cur), 1));
					currentProgram.getSymbolTable().createLabel(toAddr(cur),
						String.format("tbl_Records_%08x", cur), SourceType.USER_DEFINED);
					l.setComment(toAddr(cur), ghidra.program.model.listing.CodeUnit.EOL_COMMENT, "data inside .text (not code)");
				}
				catch (Exception ex) { println("data fail " + cur + " " + ex.getMessage()); }
				cur = e;
				continue;
			}
			// pointer run?
			long q = cur;
			if (((q) & 3) != 0 && tableAt(q + (4 - (q & 3)))) q += 4 - (q & 3);
			int n = 0;
			while (q + 4 <= rend && inText(mem.getInt(toAddr(q)) & 0xffffffffL)) { n++; q += 4; }
			if (n >= 2) {
				long st = q - 4L * n;
				try {
					l.clearCodeUnits(toAddr(st), toAddr(q - 1), false);
					l.createData(toAddr(st), new ArrayDataType(PointerDataType.dataType, n, 4));
					currentProgram.getSymbolTable().createLabel(toAddr(st),
						String.format("tbl_CodePtrs_%08x", st), SourceType.USER_DEFINED);
					tbls++;
				}
				catch (Exception e) { println("tbl fail " + st + " " + e.getMessage()); }
				cur = q;
				continue;
			}
			int b = u8(cur);
			if (isPad(b) || b == 0) {
				long e = cur;
				while (e < rend && u8(e) == b) e++;
				// only unambiguous padding: INT3 runs, or >= 4 identical NOP / zero bytes
				if (!(b == 0xCC || e - cur >= 4)) { cur = e; continue; }
				try {
					l.clearCodeUnits(toAddr(cur), toAddr(e - 1), false);
					l.createData(toAddr(cur), new ArrayDataType(ByteDataType.dataType, (int) (e - cur), 1));
					l.setComment(toAddr(cur), ghidra.program.model.listing.CodeUnit.EOL_COMMENT, "padding");
					pads++;
				}
				catch (Exception ex) { println("pad fail " + cur + " " + ex.getMessage()); }
				cur = e;
				continue;
			}
			cur++;
		}
		}
		println(String.format("SWEEP marked %d padding runs, %d leftover pointer tables", pads, tbls));
	}

	@Override
	protected void run() throws Exception {
		String[] a = getScriptArgs();
		for (int i = 1; i < a.length; i++) {
			if (a[i].startsWith("data=")) { // data=0xSTART-0xEND : known non-code range inside .text
				String[] r = a[i].substring(5).split("-");
				dataRanges.add(new long[] { Long.decode(r[0]), Long.decode(r[1]) });
			}
			else if (i + 1 < a.length && !a[i + 1].startsWith("data=")) {
				ts = Long.decode(a[i]); te = Long.decode(a[i + 1]); i++;
			}
		}
		l = currentProgram.getListing();
		mem = currentProgram.getMemory();
		int f0 = currentProgram.getFunctionManager().getFunctionCount();
		long c0 = coverage();
		try (PrintWriter w = new PrintWriter(a[0])) {
			rep = w;
			for (int round = 1; round <= 8; round++) {
				int n = roundData();
				n += roundGaps();
				println(String.format("SWEEP round %d: +%d functions", round, n));
				if (n == 0) break;
				analyzeAll(currentProgram);
			}
			markLeftovers();
		}
		int f1 = currentProgram.getFunctionManager().getFunctionCount();
		long c1 = coverage();
		println(String.format("SWEEP functions %d -> %d (+%d); coverage %d -> %d bytes of %d (%.1f%% -> %.1f%%)",
			f0, f1, f1 - f0, c0, c1, te - ts, 100.0 * c0 / (te - ts), 100.0 * c1 / (te - ts)));
	}
}
