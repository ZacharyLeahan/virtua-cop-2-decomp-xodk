// Export imported (external) symbols to <outdir>/<module>_imports.csv
// Columns: library,name,ordinal_or_blank,iat_address,ref_count,referencing_functions
// Usage (headless): -postScript ExportImports.java <outdir>
//@category VC2

import java.io.File;
import java.io.PrintWriter;
import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.ExternalLocation;
import ghidra.program.model.symbol.ExternalLocationIterator;
import ghidra.program.model.symbol.ExternalManager;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;

public class ExportImports extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String mod = VcUtil.moduleName(currentProgram);
		File out = new File(VcUtil.outDir(getScriptArgs()), mod + "_imports.csv");
		ExternalManager em = currentProgram.getExternalManager();
		int n = 0;
		try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
			w.println("library,name,ordinal,iat_address,ref_count,referencing_functions");
			for (String lib : em.getExternalLibraryNames()) {
				ExternalLocationIterator it = em.getExternalLocations(lib);
				while (it.hasNext()) {
					ExternalLocation loc = it.next();
					Symbol sym = loc.getSymbol();
					String name = loc.getLabel();
					String ord = "";
					if (name != null && name.startsWith("Ordinal_")) {
						ord = name.substring(8);
					}
					// References to the external symbol come from the IAT pointer(s).
					TreeSet<String> funcs = new TreeSet<>();
					String iat = "";
					int refs = 0;
					for (Reference r : sym.getReferences()) {
						Address from = r.getFromAddress();
						if (iat.isEmpty()) {
							iat = String.format("0x%08x", from.getOffset());
						}
						// Follow refs to the IAT slot to find callers.
						for (Reference r2 : getReferencesTo(from)) {
							refs++;
							Function f = getFunctionContaining(r2.getFromAddress());
							if (f != null) {
								funcs.add(f.getName());
							}
						}
					}
					w.println(String.join(",", VcUtil.csv(lib), VcUtil.csv(name), ord, iat,
						Integer.toString(refs), VcUtil.csv(String.join(" ", funcs))));
					n++;
				}
			}
		}
		println(String.format("ExportImports %s: %d imports -> %s", mod, n, out));
	}
}
