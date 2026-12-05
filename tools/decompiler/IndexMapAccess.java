// Find every access to the province index map through the decompiler's data flow (p-code):
//   base  = LOAD8(any + 0x830)          the province bitmap object (map+0x830)
//   data  = LOAD8(base + 0x18)          its uint16 index array
//   value = LOAD2/STORE2(data + ...)    a pixel's province index
// Prints one line per access: kind, instruction address, function, size, and the instruction text.
// "DATA" lines are fetches of the data pointer whose 2-byte use was not followed (stored aside, passed on).
// Usage (headless, -process -noanalysis): -postScript IndexMapAccess.java <out file> [offset of the object, default 0x830]
// @category hoi4
import ghidra.app.decompiler.*;
import ghidra.app.decompiler.parallel.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.pcode.*;
import ghidra.util.task.TaskMonitor;
import java.io.*;
import java.util.*;

public class IndexMapAccess extends GhidraScript {
    static long OBJ = 0x830;

    // Is v (through copies, casts, phis) defined as LOAD8(x + off) with off == want (want < 0: any)?
    static PcodeOp loadAt(Varnode v, long want, int depth, Set<Varnode> seen) {
        if (v == null || depth > 12 || !seen.add(v)) return null;
        PcodeOp d = v.getDef();
        if (d == null) return null;
        switch (d.getOpcode()) {
            case PcodeOp.COPY: case PcodeOp.CAST: case PcodeOp.INT_ZEXT: case PcodeOp.INT_SEXT: case PcodeOp.INDIRECT:
                return loadAt(d.getInput(0), want, depth + 1, seen);
            case PcodeOp.MULTIEQUAL:
                for (Varnode in : d.getInputs()) { PcodeOp r = loadAt(in, want, depth + 1, seen); if (r != null) return r; }
                return null;
            case PcodeOp.LOAD: {
                if (d.getOutput().getSize() != 8) return null;
                Long off = offsetOf(d.getInput(1));
                if (off == null) return null;
                if (want >= 0 && off != want) return null;
                return d;
            }
        }
        return null;
    }

    // The constant added to a pointer: (x + c) via INT_ADD / PTRSUB / PTRADD; 0 for a plain pointer.
    static Long offsetOf(Varnode a) {
        PcodeOp d = a.getDef();
        if (d == null) return 0L;
        int op = d.getOpcode();
        if (op == PcodeOp.INT_ADD || op == PcodeOp.PTRSUB) {
            Varnode c = d.getInput(1);
            if (c.isConstant()) return c.getOffset();
            if (d.getInput(0).isConstant()) return d.getInput(0).getOffset();
        }
        if (op == PcodeOp.PTRADD && d.getInput(1).isConstant() && d.getInput(2).isConstant())
            return d.getInput(1).getOffset() * d.getInput(2).getOffset();
        if (op == PcodeOp.COPY || op == PcodeOp.CAST || op == PcodeOp.INDIRECT) return offsetOf(d.getInput(0));
        return 0L;
    }

    static Varnode baseOf(Varnode a) {
        PcodeOp d = a.getDef();
        if (d == null) return a;
        int op = d.getOpcode();
        if ((op == PcodeOp.INT_ADD || op == PcodeOp.PTRSUB) && (d.getInput(1).isConstant())) return d.getInput(0);
        if (op == PcodeOp.PTRADD && d.getInput(1).isConstant() && d.getInput(2).isConstant()) return d.getInput(0);
        if (op == PcodeOp.COPY || op == PcodeOp.CAST || op == PcodeOp.INDIRECT) return baseOf(d.getInput(0));
        return a;
    }

    // Is v the data pointer (LOAD8(obj + 0x18) with obj = LOAD8(any + OBJ))?
    static boolean isData(Varnode v) {
        PcodeOp l = loadAt(v, 0x18, 0, new HashSet<>());
        if (l == null) return false;
        Varnode obj = baseOf(l.getInput(1));
        return loadAt(obj, OBJ, 0, new HashSet<>()) != null;
    }

    // Does the address a contain the data pointer as a term (through adds, casts, phis)?
    static boolean fromData(Varnode a, int depth, Set<Varnode> seen) {
        if (a == null || depth > 10 || !seen.add(a)) return false;
        if (isData(a)) return true;
        PcodeOp d = a.getDef();
        if (d == null) return false;
        switch (d.getOpcode()) {
            case PcodeOp.INT_ADD: case PcodeOp.PTRADD: case PcodeOp.PTRSUB: case PcodeOp.INT_SUB:
            case PcodeOp.COPY: case PcodeOp.CAST: case PcodeOp.MULTIEQUAL: case PcodeOp.INDIRECT:
                for (Varnode in : d.getInputs()) if (fromData(in, depth + 1, seen)) return true;
        }
        return false;
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length > 1) OBJ = Long.decode(args[1]);
        final PrintWriter out = new PrintWriter(new FileWriter(args[0]));
        final Listing listing = currentProgram.getListing();
        DecompileConfigurer conf = di -> {
            DecompileOptions o = new DecompileOptions();
            o.grabFromProgram(currentProgram);
            di.setOptions(o);
            di.toggleCCode(false);
            di.toggleSyntaxTree(true);
            di.setSimplificationStyle("decompile");
        };
        DecompilerCallback<List<String>> cb = new DecompilerCallback<List<String>>(currentProgram, conf) {
            @Override
            public List<String> process(DecompileResults r, TaskMonitor m) {
                List<String> res = new ArrayList<>();
                HighFunction hf = r.getHighFunction();
                if (hf == null) return res;
                Function f = r.getFunction();
                Set<Address> dataFetches = new TreeSet<>();
                Set<Address> used = new TreeSet<>();
                Iterator<PcodeOpAST> it = hf.getPcodeOps();
                while (it.hasNext()) {
                    PcodeOpAST op = it.next();
                    int oc = op.getOpcode();
                    // obj + 0x18 kept as a pointer (not only loaded through at once): review by hand.
                    if ((oc == PcodeOp.INT_ADD || oc == PcodeOp.PTRSUB || oc == PcodeOp.PTRADD) && op.getOutput() != null) {
                        Long off = offsetOf(op.getOutput());
                        if (off != null && off == 0x18 && loadAt(baseOf(op.getOutput()), OBJ, 0, new HashSet<>()) != null) {
                            boolean onlyLoads = true;
                            Iterator<PcodeOp> ds = op.getOutput().getDescendants();
                            while (ds.hasNext()) { PcodeOp u = ds.next(); if (u.getOpcode() != PcodeOp.LOAD || u.getInput(1) != op.getOutput()) onlyLoads = false; }
                            if (!onlyLoads) {
                                Address at = op.getSeqnum().getTarget();
                                Instruction ins = listing.getInstructionAt(at);
                                res.add("FIELD\t" + at + "\t" + f.getEntryPoint() + "\t8\t" + (ins == null ? "?" : ins.toString()));
                            }
                        }
                    }
                    if (oc == PcodeOp.LOAD && op.getOutput().getSize() == 8) {
                        Long off = offsetOf(op.getInput(1));
                        if (off != null && off == 0x18 && loadAt(baseOf(op.getInput(1)), OBJ, 0, new HashSet<>()) != null)
                            dataFetches.add(op.getSeqnum().getTarget());
                    }
                    // The object or its data pointer leaving the function (call argument, stored value):
                    // the callee or the other holder may use the map in ways the reads above do not show.
                    if (oc == PcodeOp.CALL || oc == PcodeOp.CALLIND || oc == PcodeOp.STORE) {
                        int from = oc == PcodeOp.STORE ? 2 : 1;
                        for (int k = from; k < op.getNumInputs(); k++) {
                            Varnode v = op.getInput(k);
                            String what = null;
                            if (loadAt(v, OBJ, 0, new HashSet<>()) != null) what = "OBJ";
                            else if (isData(v)) what = "DATA";
                            if (what == null) continue;
                            Address at = op.getSeqnum().getTarget();
                            Instruction ins = listing.getInstructionAt(at);
                            String callee = "";
                            if (oc == PcodeOp.CALL) callee = op.getInput(0).getAddress().toString();
                            res.add((oc == PcodeOp.STORE ? "STORE_" : "PASS_") + what + "\t" + at + "\t" + f.getEntryPoint()
                                    + "\targ" + k + " " + callee + "\t" + (ins == null ? "?" : ins.toString()));
                        }
                    }
                    int size;
                    Varnode addr;
                    String kind;
                    if (oc == PcodeOp.LOAD) { size = op.getOutput().getSize(); addr = op.getInput(1); kind = "READ"; }
                    else if (oc == PcodeOp.STORE) { size = op.getInput(2).getSize(); addr = op.getInput(1); kind = "WRITE"; }
                    else continue;
                    if (size == 8 && isData(op.getOutput() == null ? op.getInput(2) : op.getOutput())) continue;
                    // every size: a wide (SIMD) or narrow access through the data pointer shows as its own size
                    if (!fromData(addr, 0, new HashSet<>())) continue;
                    Address at = op.getSeqnum().getTarget();
                    Instruction ins = listing.getInstructionAt(at);
                    used.add(at);
                    res.add(kind + "\t" + at + "\t" + f.getEntryPoint() + "\t" + size + "\t" + (ins == null ? "?" : ins.toString()));
                }
                for (Address a : dataFetches) {
                    Instruction ins = listing.getInstructionAt(a);
                    res.add("DATA\t" + a + "\t" + f.getEntryPoint() + "\t8\t" + (ins == null ? "?" : ins.toString()));
                }
                return res;
            }
        };
        cb.setTimeout(120);
        ParallelDecompiler.decompileFunctions(cb, currentProgram, currentProgram.getFunctionManager().getFunctions(true), lines -> {
            synchronized (out) { for (String s : lines) out.println(s); }
        }, monitor);
        cb.dispose();
        out.close();
    }
}
