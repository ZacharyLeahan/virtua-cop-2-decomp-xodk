// Make the MSVC stack probe (__chkstk, 0x448860 in PPJ2DD.EXE) invisible to callers.
//
// __chkstk takes the frame size in EAX, touches the guard pages and then does ESP -= EAX
// (it pops its own return address and jumps back). Ghidra otherwise models the call as a plain
// call, so the decompiler cannot see the stack move and shows `in_stack_XXXX` junk for every
// local in big-frame functions. The x86win.cspec already ships the call-fixup "alloca_probe"
// (pcode `ESP = ESP + 4 - EAX;`) for targets named __chkstk/__alloca_probe*; we set it
// explicitly on every function with such a name (or at the optional address argument),
// give the function a `void __chkstk(void)` register-only signature and mark it as in-line
// style (no params, no stack purge).
//
// Usage: -postScript FixChkstk.java [0xADDR ...]
//@category VC2

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

public class FixChkstk extends GhidraScript {
	@Override
	protected void run() throws Exception {
		int n = 0;
		java.util.List<Function> targets = new java.util.ArrayList<>();
		for (String s : getScriptArgs()) {
			Function f = getFunctionAt(toAddr(Long.decode(s)));
			if (f != null) targets.add(f);
		}
		FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
		while (it.hasNext()) {
			Function f = it.next();
			String nm = f.getName();
			if (nm.equals("__chkstk") || nm.startsWith("__alloca_probe") || nm.equals("_chkstk")) {
				targets.add(f);
			}
		}
		for (Function f : targets) {
			f.setCallFixup("alloca_probe");
			f.setCustomVariableStorage(false);
			f.setNoReturn(false);
			println(String.format("CHK call-fixup alloca_probe set on %s @ %s", f.getName(), f.getEntryPoint()));
			n++;
		}
		if (n == 0) println("CHK no __chkstk found");
	}
}
