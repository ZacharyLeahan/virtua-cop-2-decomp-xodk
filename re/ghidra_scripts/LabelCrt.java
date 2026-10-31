// Tag the statically linked MSVC C runtime with the function tag "CRT".
//
// MSVC 4.x/5.0 links libc.lib objects after the game objects, so the CRT is a contiguous
// tail of .text. We locate it from Function ID (FID, vsOlder_x86.fidbf) matches: the CRT
// region starts at the lowest-addressed FID-named global function, and every non-thunk
// function from there to the end of its memory block is tagged CRT (this also catches the
// handful of CRT helpers FID left as FUN_xxxx). An explicit start address may be passed.
//
// Usage (headless): -postScript LabelCrt.java [0xSTART]
//@category VC2

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

public class LabelCrt extends GhidraScript {

	private static boolean looksFid(Function f) {
		if (f.isThunk() || f.isExternal()) {
			return false;
		}
		if (f.getSymbol().getSource() != SourceType.ANALYSIS) {
			return false;
		}
		if (!f.getParentNamespace().isGlobal()) {
			return false; // switch case fragments etc.
		}
		String n = f.getName();
		return !n.startsWith("caseD") && !n.startsWith("FUN_") && !n.startsWith("switch");
	}

	@Override
	protected void run() throws Exception {
		String[] args = getScriptArgs();
		Address start = null;
		if (args.length > 0) {
			start = toAddr(Long.decode(args[0]));
		}
		else {
			FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext()) {
				Function f = it.next();
				if (looksFid(f)) {
					start = f.getEntryPoint();
					break;
				}
			}
		}
		if (start == null) {
			println("LabelCrt: no FID matches, nothing tagged");
			return;
		}
		MemoryBlock blk = currentProgram.getMemory().getBlock(start);
		int tagged = 0;
		if (args.length > 0) { // explicit start: drop stale CRT tags below it (e.g. after the code sweep)
			for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
				if (f.getEntryPoint().compareTo(start) >= 0) break;
				if (VcUtil.isCrt(f)) f.removeTag(VcUtil.CRT_TAG);
			}
		}
		FunctionIterator it = currentProgram.getFunctionManager().getFunctions(start, true);
		while (it.hasNext()) {
			Function f = it.next();
			if (!blk.contains(f.getEntryPoint())) {
				break;
			}
			if (f.isThunk()) {
				continue;
			}
			f.addTag(VcUtil.CRT_TAG);
			tagged++;
		}
		println(String.format("LabelCrt %s: CRT region %s..%s, %d functions tagged",
			VcUtil.moduleName(currentProgram), start, blk.getEnd(), tagged));
	}
}
