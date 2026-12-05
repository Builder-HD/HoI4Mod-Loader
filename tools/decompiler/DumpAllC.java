// Decompile every function in parallel into one text file, each function headed by
// "//@@ <entry> <name> <size>". Grep the dump instead of re-decompiling.
// Usage (headless, -process -noanalysis): -postScript DumpAllC.java <out file> [timeout s]
// @category hoi4
import ghidra.app.decompiler.*;
import ghidra.app.decompiler.parallel.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.util.task.TaskMonitor;
import java.io.*;
import java.util.concurrent.atomic.AtomicInteger;

public class DumpAllC extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        final int timeout = args.length > 1 ? Integer.parseInt(args[1]) : 120;
        final PrintWriter out = new PrintWriter(new BufferedWriter(new FileWriter(args[0]), 1 << 20));
        final AtomicInteger ok = new AtomicInteger(), bad = new AtomicInteger();
        DecompileConfigurer conf = di -> {
            DecompileOptions o = new DecompileOptions();
            o.grabFromProgram(currentProgram);
            di.setOptions(o);
            di.toggleCCode(true);
            di.toggleSyntaxTree(false);
            di.setSimplificationStyle("decompile");
        };
        DecompilerCallback<String> cb = new DecompilerCallback<String>(currentProgram, conf) {
            @Override
            public String process(DecompileResults r, TaskMonitor m) {
                Function f = r.getFunction();
                String head = "//@@ " + f.getEntryPoint() + " " + f.getName() + " " + f.getBody().getNumAddresses() + "\n";
                if (r.decompileCompleted() && r.getDecompiledFunction() != null) {
                    ok.incrementAndGet();
                    return head + r.getDecompiledFunction().getC();
                }
                bad.incrementAndGet();
                return head + "// decompile failed: " + r.getErrorMessage() + "\n";
            }
        };
        cb.setTimeout(timeout);
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
        ParallelDecompiler.decompileFunctions(cb, currentProgram, it, s -> {
            synchronized (out) { out.print(s); }
        }, monitor);
        cb.dispose();
        out.close();
        println("DumpAllC: " + ok.get() + " decompiled, " + bad.get() + " failed");
    }
}
