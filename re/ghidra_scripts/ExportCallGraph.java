// Export direct call edges to <outdir>/<module>_calls.csv
// Columns: caller_addr,caller,callee_addr,callee,call_site
// Indirect calls through function-pointer globals (HGL slot table etc.) are not resolved.
// Usage (headless): -postScript ExportCallGraph.java <outdir>
//@category VC2

import java.io.File;
import java.io.PrintWriter;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.Reference;

public class ExportCallGraph extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String mod = VcUtil.moduleName(currentProgram);
		File out = new File(VcUtil.outDir(getScriptArgs()), mod + "_calls.csv");
		int n = 0;
		try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
			w.println("caller_addr,caller,callee_addr,callee,call_site");
			FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext() && !monitor.isCancelled()) {
				Function f = it.next();
				for (Reference r : getReferencesTo(f.getEntryPoint())) {
					if (!r.getReferenceType().isCall()) {
						continue;
					}
					Function caller = getFunctionContaining(r.getFromAddress());
					if (caller == null) {
						continue;
					}
					w.println(String.join(",",
						String.format("0x%08x", caller.getEntryPoint().getOffset()),
						VcUtil.csv(caller.getName()),
						String.format("0x%08x", f.getEntryPoint().getOffset()),
						VcUtil.csv(f.getName()),
						String.format("0x%08x", r.getFromAddress().getOffset())));
					n++;
				}
			}
		}
		println(String.format("ExportCallGraph %s: %d call edges -> %s", mod, n, out));
	}
}
