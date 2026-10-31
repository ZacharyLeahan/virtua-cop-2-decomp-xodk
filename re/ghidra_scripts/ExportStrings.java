// Export defined strings with their xrefs to <outdir>/<module>_strings.csv
// Columns: address,length,string,xref_count,xref_functions,xref_addresses
// Usage (headless): -postScript ExportStrings.java <outdir>
//@category VC2

import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class ExportStrings extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String mod = VcUtil.moduleName(currentProgram);
		File out = new File(VcUtil.outDir(getScriptArgs()), mod + "_strings.csv");
		int n = 0;
		try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
			w.println("address,length,string,xref_count,xref_functions,xref_addresses");
			DataIterator it = currentProgram.getListing().getDefinedData(true);
			while (it.hasNext() && !monitor.isCancelled()) {
				Data d = it.next();
				if (!d.hasStringValue()) {
					continue;
				}
				Object v = d.getValue();
				String s = v == null ? "" : v.toString();
				s = s.replace("\\", "\\\\").replace("\r", "\\r").replace("\n", "\\n").replace(
					"\t", "\\t");
				LinkedHashSet<String> funcs = new LinkedHashSet<>();
				List<String> addrs = new ArrayList<>();
				Reference[] refs = getReferencesTo(d.getAddress());
				for (Reference r : refs) {
					addrs.add(String.format("0x%08x", r.getFromAddress().getOffset()));
					Function f = getFunctionContaining(r.getFromAddress());
					if (f != null) {
						funcs.add(f.getName());
					}
				}
				w.println(String.join(",", String.format("0x%08x", d.getAddress().getOffset()),
					Integer.toString(d.getLength()), VcUtil.csv(s), Integer.toString(refs.length),
					VcUtil.csv(String.join(" ", funcs)), VcUtil.csv(String.join(" ", addrs))));
				n++;
			}
		}
		println(String.format("ExportStrings %s: %d strings -> %s", mod, n, out));
	}
}
