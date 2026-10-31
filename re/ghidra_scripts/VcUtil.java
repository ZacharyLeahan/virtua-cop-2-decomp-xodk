// Shared helpers for the vc2 headless export scripts. Not a script itself.
// (Ghidra compiles every .java in the script dir; this class has no run().)
//@category VC2

import java.io.File;

import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionTag;
import ghidra.program.model.listing.Program;

public class VcUtil {
	public static final String CRT_TAG = "CRT";

	/** Module name derived from the program name, lower case, without extension. */
	public static String moduleName(Program p) {
		String n = p.getName();
		int dot = n.lastIndexOf('.');
		if (dot > 0) {
			n = n.substring(0, dot);
		}
		return n.toLowerCase();
	}

	public static boolean isCrt(Function f) {
		for (FunctionTag t : f.getTags()) {
			if (t.getName().equals(CRT_TAG)) {
				return true;
			}
		}
		return false;
	}

	/** CSV-quote a field if needed. */
	public static String csv(String s) {
		if (s == null) {
			return "";
		}
		if (s.indexOf(',') >= 0 || s.indexOf('"') >= 0 || s.indexOf('\n') >= 0 ||
			s.indexOf('\r') >= 0) {
			return "\"" + s.replace("\"", "\"\"") + "\"";
		}
		return s;
	}

	/** Output directory: first script arg, else /work/ghidra/out. Created if missing. */
	public static File outDir(String[] args) {
		File d = new File(args != null && args.length > 0 ? args[0] : "/work/ghidra/out");
		d.mkdirs();
		return d;
	}
}
