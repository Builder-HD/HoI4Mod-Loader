// Print the instructions of the given functions whose text matches a regex (case-insensitive),
// disassembling the functions first if needed.
// Usage: -postScript FuncGrep.java <out file> <regex> <function addr> [...]
// @category hoi4
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.io.*;
import java.util.regex.*;

public class FuncGrep extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        PrintWriter out = new PrintWriter(new FileWriter(args[0]));
        Pattern p = Pattern.compile(args[1], Pattern.CASE_INSENSITIVE);
        Listing l = currentProgram.getListing();
        for (int i = 2; i < args.length; i++) {
            Address a = toAddr(args[i].replace("0x", ""));
            Function f = getFunctionContaining(a);
            if (f == null) { out.println("=== no function at " + a); continue; }
            if (l.getInstructionAt(f.getEntryPoint()) == null) disassemble(f.getEntryPoint());
            out.println("=== " + f.getEntryPoint());
            // Without auto-analysis a function's body is its first byte: walk to the next function instead.
            Function next = getFunctionAfter(f.getEntryPoint());
            Address end = next == null ? f.getEntryPoint().add(0x10000) : next.getEntryPoint();
            InstructionIterator it = l.getInstructions(f.getEntryPoint(), true);
            while (it.hasNext()) {
                Instruction ins = it.next();
                if (ins.getAddress().compareTo(end) >= 0) break;
                if (p.matcher(ins.toString()).find()) out.println("    " + ins.getAddress() + "  " + ins);
            }
        }
        out.close();
    }
}
