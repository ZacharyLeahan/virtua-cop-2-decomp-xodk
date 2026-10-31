// Diagnostic: list address ranges of the game .text range that are not inside any function body.
// Usage: -postScript GapReport.java <outfile> [0xSTART 0xEND]
//@category VC2

import java.io.PrintWriter;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Listing;

public class GapReport extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String[] a = getScriptArgs();
		long s = a.length > 2 ? Long.decode(a[1]) : 0x401000L;
		long e = a.length > 2 ? Long.decode(a[2]) : 0x448787L;
		Listing l = currentProgram.getListing();
		AddressSet all = new AddressSet();
		var it = currentProgram.getFunctionManager().getFunctions(true);
		while (it.hasNext()) all.add(it.next().getBody());
		AddressSet gaps = new AddressSet(toAddr(s), toAddr(e - 1)).subtract(all);
		long pad = 0, other = 0;
		try (PrintWriter w = new PrintWriter(a[0])) {
			for (var r : gaps) {
				long cur = r.getMinAddress().getOffset();
				int n = (int) r.getLength();
				byte[] b = new byte[n];
				currentProgram.getMemory().getBytes(r.getMinAddress(), b);
				boolean allPad = true;
				for (byte x : b) {
					if (x != (byte) 0xCC && x != (byte) 0x90 && x != 0) allPad = false;
				}
				if (allPad) pad += n; else other += n;
				StringBuilder sb = new StringBuilder();
				for (int i = 0; i < Math.min(n, 24); i++) sb.append(String.format("%02x ", b[i]));
				var cu = l.getCodeUnitAt(r.getMinAddress());
				w.printf("0x%08x-0x%08x %6d %s %s | %s%n", cur, cur + n - 1, n, allPad ? "PAD" : "GAP",
					cu == null ? "undef" : cu.getMnemonicString() + (cu instanceof ghidra.program.model.listing.Data ? "[data]" : ""), sb);
			}
		}
		println(String.format("GAPS in-function=%d pad=%d other=%d (range %d)", all.intersect(new AddressSet(toAddr(s), toAddr(e - 1))).getNumAddresses(), pad, other, e - s));
	}
}
