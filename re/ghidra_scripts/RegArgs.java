// Spot-check for register-passed arguments. For every non-CRT function whose decompilation
// reads EAX/ECX/EDX before writing it (decompiler names in_EAX/in_ECX/in_EDX) or whose
// calling convention is __fastcall/__thiscall, look at the direct call sites and count how many
// callers actually load that register just before the call (same block, <= 12 instructions).
//   - register loaded by >= 75% of callers  => real register argument (kept; reported)
//   - register loaded by < 25% of callers   => decompiler artefact: read of an uninitialised
//     register. With the "fix" argument, __fastcall/__thiscall functions in this class are
//     reset to __cdecl so the junk register parameters disappear from the signature.
// Output: CSV address,name,conv,regs,callers,eax_set,ecx_set,edx_set,verdict
// Usage: -postScript RegArgs.java <outfile> [fix]
//@category VC2

import java.io.PrintWriter;
import java.util.HashSet;
import java.util.Set;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.pcode.HighFunction;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.SourceType;

public class RegArgs extends GhidraScript {
	Register EAX, ECX, EDX;

	boolean writes(Instruction in, Register r) {
		for (Object o : in.getResultObjects()) {
			if (o instanceof Register) {
				Register x = (Register) o;
				if (x.getBaseRegister().equals(r.getBaseRegister())) return true;
			}
		}
		return false;
	}

	@Override
	protected void run() throws Exception {
		String[] a = getScriptArgs();
		boolean fix = a.length > 1 && a[1].equals("fix");
		EAX = currentProgram.getRegister("EAX");
		ECX = currentProgram.getRegister("ECX");
		EDX = currentProgram.getRegister("EDX");
		Listing l = currentProgram.getListing();
		DecompInterface di = new DecompInterface();
		di.openProgram(currentProgram);
		int flagged = 0, reset = 0, real = 0;
		try (PrintWriter w = new PrintWriter(a[0])) {
			w.println("address,name,conv,regs,callers,eax_set,ecx_set,edx_set,verdict");
			var it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext()) {
				Function f = it.next();
				if (VcUtil.isCrt(f) || f.isThunk()) continue;
				String conv = f.getCallingConventionName();
				boolean regConv = "__fastcall".equals(conv) || "__thiscall".equals(conv);
				DecompileResults r = di.decompileFunction(f, 30, monitor);
				if (r.getDecompiledFunction() == null) continue;
				String c = r.getDecompiledFunction().getC();
				boolean ea = c.contains("in_EAX"), ec = c.contains("in_ECX"), ed = c.contains("in_EDX");
				if (!regConv && !ea && !ec && !ed) continue;
				flagged++;
				int callers = 0, sa = 0, sc = 0, sd = 0;
				Set<Address> seen = new HashSet<>();
				ReferenceIterator ri = currentProgram.getReferenceManager().getReferencesTo(f.getEntryPoint());
				while (ri.hasNext()) {
					Reference ref = ri.next();
					if (!ref.getReferenceType().isCall()) continue;
					if (!seen.add(ref.getFromAddress())) continue;
					Instruction ci = l.getInstructionAt(ref.getFromAddress());
					if (ci == null) continue;
					callers++;
					boolean wa = false, wc = false, wd = false;
					Instruction p = ci.getPrevious();
					for (int i = 0; i < 12 && p != null; i++, p = p.getPrevious()) {
						if (p.getFlowType().isTerminal() || p.getFlowType().isCall() || p.getFlowType().isJump()) break;
						wa |= writes(p, EAX);
						wc |= writes(p, ECX);
						wd |= writes(p, EDX);
					}
					if (wa) sa++;
					if (wc) sc++;
					if (wd) sd++;
				}
				StringBuilder regs = new StringBuilder();
				if (ea) regs.append("EAX ");
				if (ec) regs.append("ECX ");
				if (ed) regs.append("EDX ");
				String verdict;
				boolean genuine = false, junk = true;
				if (callers == 0) verdict = "no-callers";
				else {
					if (ea && sa * 4 >= callers * 3) genuine = true;
					if (ec && sc * 4 >= callers * 3) genuine = true;
					if (ed && sd * 4 >= callers * 3) genuine = true;
					if (regConv && ((sc * 4 >= callers * 3) || (sd * 4 >= callers * 3))) genuine = true;
					verdict = genuine ? "register-arg" : "uninit-read";
				}
				if (genuine) real++;
				if (fix && regConv && !genuine && callers > 0) {
					f.setCallingConvention("__cdecl");
					reset++;
					verdict += "(reset-to-cdecl)";
				}
				w.printf("0x%08x,%s,%s,%s,%d,%d,%d,%d,%s%n", f.getEntryPoint().getOffset(),
					VcUtil.csv(f.getName()), conv, regs.toString().trim(), callers, sa, sc, sd, verdict);
			}
		}
		println(String.format("REGARGS flagged=%d genuine-register-args=%d reset=%d", flagged, real, reset));
	}
}
