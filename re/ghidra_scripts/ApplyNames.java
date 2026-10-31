// Apply our hand-assigned names from a CSV so the Ghidra project can be rebuilt from git.
// CSV columns: address,kind,name,comment
//   kind = func  : create a function at address if missing, rename it
//          crt   : same as func and tag the function CRT
//          label : primary label on data/code (globals)
// Lines starting with # are ignored. Only rows whose module column (if a 5th column
// "module" is present) matches the current program are applied.
// Usage (headless): -postScript ApplyNames.java <csvfile>
//@category VC2

import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.List;

import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;

public class ApplyNames extends GhidraScript {

	static List<String> parseCsv(String line) {
		List<String> out = new ArrayList<>();
		StringBuilder sb = new StringBuilder();
		boolean q = false;
		for (int i = 0; i < line.length(); i++) {
			char ch = line.charAt(i);
			if (q) {
				if (ch == '"') {
					if (i + 1 < line.length() && line.charAt(i + 1) == '"') {
						sb.append('"');
						i++;
					}
					else {
						q = false;
					}
				}
				else {
					sb.append(ch);
				}
			}
			else if (ch == '"') {
				q = true;
			}
			else if (ch == ',') {
				out.add(sb.toString());
				sb.setLength(0);
			}
			else {
				sb.append(ch);
			}
		}
		out.add(sb.toString());
		return out;
	}

	@Override
	protected void run() throws Exception {
		String[] args = getScriptArgs();
		if (args.length < 1) {
			printerr("usage: ApplyNames.java <csv>");
			return;
		}
		String mod = VcUtil.moduleName(currentProgram);
		int applied = 0, skipped = 0;
		try (BufferedReader r = new BufferedReader(new FileReader(args[0]))) {
			String line;
			while ((line = r.readLine()) != null) {
				line = line.trim();
				if (line.isEmpty() || line.startsWith("#") || line.startsWith("address,")) {
					continue;
				}
				List<String> c = parseCsv(line);
				if (c.size() < 3) {
					continue;
				}
				if (c.size() >= 5 && !c.get(4).isEmpty() && !c.get(4).equalsIgnoreCase(mod)) {
					skipped++;
					continue;
				}
				Address a = toAddr(Long.decode(c.get(0).trim()));
				String kind = c.get(1).trim();
				String name = c.get(2).trim();
				String comment = c.size() > 3 ? c.get(3).trim() : "";
				if (kind.equals("func") || kind.equals("crt")) {
					Function f = getFunctionAt(a);
					if (f == null) {
						CreateFunctionCmd cmd = new CreateFunctionCmd(a);
						cmd.applyTo(currentProgram, monitor);
						f = getFunctionAt(a);
					}
					if (f == null) {
						printerr("could not create function at " + a);
						continue;
					}
					f.setName(name, SourceType.USER_DEFINED);
					if (kind.equals("crt")) {
						f.addTag(VcUtil.CRT_TAG);
					}
					if (!comment.isEmpty()) {
						f.setComment(comment);
					}
				}
				else {
					Symbol s = getSymbolAt(a);
					if (s != null && s.getSource() != SourceType.DEFAULT) {
						s.setName(name, SourceType.USER_DEFINED);
					}
					else {
						createLabel(a, name, true, SourceType.USER_DEFINED);
					}
					if (!comment.isEmpty()) {
						currentProgram.getListing().setComment(a, CodeUnit.PLATE_COMMENT, comment);
					}
				}
				applied++;
			}
		}
		println(String.format("ApplyNames %s: %d applied, %d other-module rows", mod, applied,
			skipped));
	}
}
