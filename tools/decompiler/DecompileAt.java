// Decompile the functions at the given addresses (hex, with or without 0x) into an output file.
// Usage (headless): -postScript DecompileAt.java <out file> <addr> [<addr> ...]
// Creates a function where none exists (for projects without auto-analysis).
// @category hoi4
import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;

public class DecompileAt extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        PrintWriter out = new PrintWriter(new FileWriter(args[0], true));
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        for (int i = 1; i < args.length; i++) {
            Address a = toAddr(args[i].replace("0x", ""));
            Function f = getFunctionContaining(a);
            if (f == null) {
                disassemble(a);
                f = createFunction(a, null);
            }
            if (f == null) { out.println("// no function at " + a); continue; }
            out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + " size " + f.getBody().getNumAddresses());
            Reference[] refs = getReferencesTo(f.getEntryPoint());
            StringBuilder sb = new StringBuilder("// callers:");
            int n = 0;
            for (Reference r : refs) {
                if (n++ > 40) { sb.append(" ..."); break; }
                Function c = getFunctionContaining(r.getFromAddress());
                sb.append(" ").append(r.getFromAddress()).append(c == null ? "" : "(" + c.getName() + ")");
            }
            out.println(sb);
            DecompileResults res = di.decompileFunction(f, 300, monitor);
            if (res.decompileCompleted()) out.println(res.getDecompiledFunction().getC());
            else out.println("// decompile failed: " + res.getErrorMessage());
            out.flush();
        }
        out.close();
    }
}
