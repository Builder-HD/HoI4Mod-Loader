// Write every instruction as "<addr>\t<function entry>\t<bytes>\t<text>" (one line each) into a file,
// for grepping operand shapes (e.g. "+ 0x830]", "word ptr") across the whole program.
// Usage (headless, -process -noanalysis): -postScript DumpListing.java <out file>
// @category hoi4
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import java.io.*;

public class DumpListing extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        PrintWriter out = new PrintWriter(new BufferedWriter(new FileWriter(args[0]), 1 << 20));
        Listing l = currentProgram.getListing();
        FunctionManager fm = currentProgram.getFunctionManager();
        InstructionIterator it = l.getInstructions(true);
        long n = 0;
        Function cur = null;
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (cur == null || !cur.getBody().contains(ins.getAddress())) cur = fm.getFunctionContaining(ins.getAddress());
            StringBuilder hex = new StringBuilder();
            for (byte b : ins.getBytes()) hex.append(String.format("%02x", b & 0xff));
            out.print(ins.getAddress());
            out.print('\t');
            out.print(cur == null ? "-" : cur.getEntryPoint().toString());
            out.print('\t');
            out.print(hex);
            out.print('\t');
            out.println(ins.toString());
            n++;
        }
        out.close();
        println("DumpListing: " + n + " instructions");
    }
}
