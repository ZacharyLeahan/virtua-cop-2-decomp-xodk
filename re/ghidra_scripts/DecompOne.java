//@category VC2
import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
public class DecompOne extends GhidraScript {
	protected void run() throws Exception {
		DecompInterface di = new DecompInterface();
		di.openProgram(currentProgram);
		String[] a = getScriptArgs();
		for (String s : a) {
			Function f = getFunctionAt(toAddr(Long.decode(s)));
			if (f == null) { println("SWEEP none " + s); continue; }
			DecompileResults r = di.decompileFunction(f, 60, monitor);
			println("=====" + f.getName() + "\n" + (r.getDecompiledFunction()==null? "FAIL": r.getDecompiledFunction().getC()));
		}
	}
}
