// Decompile every function of the current program into <outdir>/<module>.c
// CRT-tagged functions go to <module>_crt.c so the game dump stays readable.
// Output contains decompiled game code: keep it in the gitignored extract/ dir.
// Usage (headless): -postScript DecompileAll.java <outdir>
//@category VC2

import java.io.File;
import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

public class DecompileAll extends GhidraScript {
	@Override
	protected void run() throws Exception {
		String mod = VcUtil.moduleName(currentProgram);
		File dir = VcUtil.outDir(getScriptArgs());
		File outGame = new File(dir, mod + ".c");
		File outCrt = new File(dir, mod + "_crt.c");

		DecompInterface di = new DecompInterface();
		DecompileOptions opts = new DecompileOptions();
		opts.grabFromProgram(currentProgram);
		di.setOptions(opts);
		di.toggleCCode(true);
		di.toggleSyntaxTree(false);
		di.setSimplificationStyle("decompile");
		if (!di.openProgram(currentProgram)) {
			printerr("decompiler failed to open program: " + di.getLastMessage());
			return;
		}
		int ok = 0, fail = 0;
		try (PrintWriter g = new PrintWriter(outGame, "UTF-8");
				PrintWriter c = new PrintWriter(outCrt, "UTF-8")) {
			String hdr = "/* Ghidra decompile dump of " + currentProgram.getName() +
				" - generated, do not commit. */\n";
			g.println(hdr);
			c.println(hdr);
			FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext() && !monitor.isCancelled()) {
				Function f = it.next();
				if (f.isThunk() || f.isExternal()) {
					continue;
				}
				PrintWriter w = VcUtil.isCrt(f) ? c : g;
				w.printf("/* ==== %s @ 0x%08x size %d ==== */%n", f.getName(),
					f.getEntryPoint().getOffset(), f.getBody().getNumAddresses());
				DecompileResults r = di.decompileFunction(f, 60, monitor);
				if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null) {
					w.println(r.getDecompiledFunction().getC());
					ok++;
				}
				else {
					w.println("/* decompile failed: " + (r == null ? "null" : r.getErrorMessage()) +
						" */\n");
					fail++;
				}
			}
		}
		di.dispose();
		println(String.format("DecompileAll %s: %d ok, %d failed -> %s", mod, ok, fail, dir));
	}
}
