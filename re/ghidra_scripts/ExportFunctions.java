// Export the function list of the current program to <outdir>/<module>_functions.csv
// Columns: address,size,name,module,is_crt,source,thunk,callers,callees,namespace
// Usage (headless): -postScript ExportFunctions.java <outdir>
//@category VC2

import java.io.File;
import java.io.PrintWriter;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

public class ExportFunctions extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String mod = VcUtil.moduleName(currentProgram);
		File out = new File(VcUtil.outDir(getScriptArgs()), mod + "_functions.csv");
		int n = 0, crt = 0;
		try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
			w.println("address,size,name,module,is_crt,source,thunk,callers,callees,namespace");
			FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext() && !monitor.isCancelled()) {
				Function f = it.next();
				boolean isCrt = VcUtil.isCrt(f);
				int callers = f.getCallingFunctions(monitor).size();
				int callees = f.getCalledFunctions(monitor).size();
				String ns = f.getParentNamespace().isGlobal() ? "" : f.getParentNamespace().getName(true);
				w.println(String.join(",",
					String.format("0x%08x", f.getEntryPoint().getOffset()),
					Long.toString(f.getBody().getNumAddresses()),
					VcUtil.csv(f.getName()),
					mod,
					isCrt ? "1" : "0",
					f.getSymbol().getSource().toString(),
					f.isThunk() ? "1" : "0",
					Integer.toString(callers),
					Integer.toString(callees),
					VcUtil.csv(ns)));
				n++;
				if (isCrt) {
					crt++;
				}
			}
		}
		println(String.format("ExportFunctions %s: %d functions (%d CRT, %d other) -> %s", mod, n,
			crt, n - crt, out));
	}
}
