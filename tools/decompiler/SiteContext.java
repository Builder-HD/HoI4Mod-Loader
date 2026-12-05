// For each site address, disassemble its function (if needed) and print the site's instruction with
// the N instructions after it (falls through and follows short jumps' fall-through only).
// Usage: -postScript SiteContext.java <out file> <N> <addr> [<addr> ...]
// @category hoi4
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.io.*;

public class SiteContext extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        PrintWriter out = new PrintWriter(new FileWriter(args[0]));
        int n = Integer.parseInt(args[1]);
        Listing l = currentProgram.getListing();
        for (int i = 2; i < args.length; i++) {
            Address a = toAddr(args[i].replace("0x", ""));
            Function f = getFunctionContaining(a);
            if (l.getInstructionAt(a) == null) {
                if (f != null) disassemble(f.getEntryPoint());
                if (l.getInstructionAt(a) == null) disassemble(a);
            }
            out.println("=== " + a + " in " + (f == null ? "?" : f.getEntryPoint().toString()));
            Instruction ins = l.getInstructionAt(a);
            // a few before, for the address computation
            Instruction p = ins;
            for (int k = 0; k < 6 && p != null; k++) p = p.getPrevious();
            if (p == null) p = ins;
            for (Instruction q = p; q != null && q != ins; q = q.getNext()) out.println("    " + q.getAddress() + "  " + q);
            for (int k = 0; k <= n && ins != null; k++) {
                out.println((k == 0 ? " >> " : "    ") + ins.getAddress() + "  " + ins);
                ins = ins.getNext();
            }
        }
        out.close();
    }
}
