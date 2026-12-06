"""Sampling profiler for a running hoi4.exe (Windows, the standard library only).

    python tools/sample_profile.py <listing.txt> [seconds] [out.txt] [raw.txt]

<listing.txt>: tools/decompiler/DumpListing.java output (address, function, bytes, text per instruction):
its function column maps an address in hoi4.exe to the function it lies in. Every 10 ms each thread that
used CPU in the last second and ran since its last sample (its cycle counter moved) is suspended for a
moment, its registers read and its stack unwound with the modules' x64 unwind tables (.pdata), then it is
resumed. Reports per busy thread the functions where the time is spent (self), the first hoi4.exe function
on the stack when the time is spent in a system module (who calls it), and the functions on the stack
(inclusive, each once per sample). hoi4.exe addresses are given as in the listing (image base
0x140000000); other modules as module!nearest export; code in no module (the loader's placed code) as
"<placed code>".
[raw.txt]: every sample as a line "round<TAB>tid<TAB>R or I<TAB>frames innermost first" (I: the thread did not
run since its last sample; no frames). A round samples every busy thread once (about 10 ms apart), so the
lines of one round show what each thread did at about the same moment.
"""
import bisect, collections, ctypes, ctypes.wintypes as wt, struct, sys, time

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
IMAGE = 0x140000000


class PE32(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ProcessID", wt.DWORD),
                ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", wt.DWORD), ("cntThreads", wt.DWORD),
                ("th32ParentProcessID", wt.DWORD), ("pcPriClassBase", ctypes.c_long), ("dwFlags", wt.DWORD),
                ("szExeFile", wt.WCHAR * 260)]


class ME32(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("th32ModuleID", wt.DWORD), ("th32ProcessID", wt.DWORD),
                ("GlblcntUsage", wt.DWORD), ("ProccntUsage", wt.DWORD), ("modBaseAddr", ctypes.c_void_p),
                ("modBaseSize", wt.DWORD), ("hModule", wt.HMODULE), ("szModule", wt.WCHAR * 256),
                ("szExePath", wt.WCHAR * 260)]


class TE32(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ThreadID", wt.DWORD),
                ("th32OwnerProcessID", wt.DWORD), ("tpBasePri", ctypes.c_long), ("tpDeltaPri", ctypes.c_long),
                ("dwFlags", wt.DWORD)]


k32.CreateToolhelp32Snapshot.restype = wt.HANDLE
k32.OpenProcess.restype = wt.HANDLE
k32.OpenThread.restype = wt.HANDLE
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                  ctypes.POINTER(ctypes.c_size_t)]
k32.GetThreadContext.argtypes = [wt.HANDLE, ctypes.c_void_p]
k32.SuspendThread.argtypes = [wt.HANDLE]
k32.ResumeThread.argtypes = [wt.HANDLE]
k32.CloseHandle.argtypes = [wt.HANDLE]
k32.GetThreadTimes.argtypes = [wt.HANDLE] + [ctypes.POINTER(ctypes.c_ulonglong)] * 4
k32.QueryThreadCycleTime.argtypes = [wt.HANDLE, ctypes.POINTER(ctypes.c_ulonglong)]


def snapshot(kind, pid, struct_type, first, nxt):
    h = k32.CreateToolhelp32Snapshot(kind, pid)
    e = struct_type()
    e.dwSize = ctypes.sizeof(struct_type)
    out = []
    ok = getattr(k32, first)(h, ctypes.byref(e))
    while ok:
        out.append(struct_type.from_buffer_copy(e))
        ok = getattr(k32, nxt)(h, ctypes.byref(e))
    k32.CloseHandle(h)
    return out


def cpu_time(th):
    a, b, c, d = (ctypes.c_ulonglong() for _ in range(4))
    k32.GetThreadTimes(th, ctypes.byref(a), ctypes.byref(b), ctypes.byref(c), ctypes.byref(d))
    return (c.value + d.value) / 1e7


def cycles(th):
    c = ctypes.c_ulonglong()
    k32.QueryThreadCycleTime(th, ctypes.byref(c))
    return c.value


class Proc:
    def __init__(self, pid):
        self.hp = k32.OpenProcess(0x410, False, pid)
        mods = snapshot(0x18, pid, ME32, "Module32FirstW", "Module32NextW")
        self.mods = sorted((m.modBaseAddr, m.modBaseAddr + m.modBaseSize, m.szModule) for m in mods)
        self.mod_starts = [m[0] for m in self.mods]
        self.pdata, self.exports, self.unwind_cache = {}, {}, {}

    def read(self, addr, n):
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t()
        k32.ReadProcessMemory(self.hp, ctypes.c_void_p(addr), buf, n, ctypes.byref(got))
        return buf.raw[:got.value]

    def module(self, a):
        i = bisect.bisect_right(self.mod_starts, a) - 1
        return self.mods[i] if i >= 0 and a < self.mods[i][1] else None

    def _dirs(self, base):
        hdr = self.read(base, 0x400)
        pe = struct.unpack_from("<I", hdr, 0x3c)[0]
        opt = pe + 24
        return [struct.unpack_from("<II", hdr, opt + 112 + 8 * i) for i in range(16)]

    def functions(self, m):
        if m[0] not in self.pdata:
            rva, size = self._dirs(m[0])[3]
            raw = self.read(m[0] + rva, size) if size else b""
            rf = [struct.unpack_from("<III", raw, i) for i in range(0, len(raw) - 11, 12)]
            rf.sort()
            self.pdata[m[0]] = ([r[0] for r in rf], rf)
        return self.pdata[m[0]]

    def export_name(self, m, a):
        if m[0] not in self.exports:
            names = []
            rva, size = self._dirs(m[0])[0]
            if size:
                raw = self.read(m[0] + rva, size)
                n_funcs, n_names, a_funcs, a_names, a_ords = struct.unpack_from("<IIIII", raw, 20)
                funcs = self.read(m[0] + a_funcs, 4 * n_funcs)
                nm = self.read(m[0] + a_names, 4 * n_names)
                ords = self.read(m[0] + a_ords, 2 * n_names)
                for i in range(n_names):
                    s = self.read(m[0] + struct.unpack_from("<I", nm, 4 * i)[0], 64).split(b"\0")[0].decode()
                    o = struct.unpack_from("<H", ords, 2 * i)[0]
                    names.append((struct.unpack_from("<I", funcs, 4 * o)[0], s))
            names.sort()
            self.exports[m[0]] = ([n[0] for n in names], names)
        keys, names = self.exports[m[0]]
        i = bisect.bisect_right(keys, a - m[0]) - 1
        return "%s!%s" % (m[2], names[i][1] if i >= 0 else "?")

    def unwind_info(self, addr):
        if addr not in self.unwind_cache:
            self.unwind_cache[addr] = self.read(addr, 4 + 2 * 256 + 12)
        return self.unwind_cache[addr]

    def unwind(self, rip, regs, stack_read, depth=48):
        """The return addresses above rip: [(rip of each frame)], with regs (16 integer registers, rsp = 4)."""
        frames = [rip]
        regs = list(regs)
        for _ in range(depth):
            m = self.module(rip)
            if not m:
                break
            keys, rf = self.functions(m)
            off = rip - m[0]
            i = bisect.bisect_right(keys, off) - 1
            if i < 0 or off >= rf[i][1]:
                ret = stack_read(regs[4])  # a leaf function
                regs[4] += 8
            else:
                begin, _, info = rf[i]
                in_func = off - begin
                machframe = False
                while True:
                    u = self.unwind_info(m[0] + info)
                    flags, prolog, count, fr = u[0] >> 3, u[1], u[2], u[3]
                    freg, foff = fr & 15, fr >> 4
                    codes = [struct.unpack_from("<BB", u, 4 + 2 * k) for k in range(count)]
                    k = 0
                    while k < count:
                        at, opi = codes[k]
                        op, oi = opi & 15, opi >> 4
                        apply = in_func >= at or in_func > prolog
                        slots = {0: 1, 1: 2 if oi == 0 else 3, 2: 1, 3: 1, 4: 2, 5: 3, 6: 1, 7: 2, 8: 2, 9: 3, 10: 1}.get(op, 1)
                        if apply:
                            if op == 0:
                                regs[oi] = stack_read(regs[4])
                                regs[4] += 8
                            elif op == 1:
                                if oi == 0:
                                    regs[4] += codes[k + 1][0] * 8 + codes[k + 1][1] * 2048
                                else:
                                    lo = codes[k + 1][0] | codes[k + 1][1] << 8
                                    hi = codes[k + 2][0] | codes[k + 2][1] << 8
                                    regs[4] += lo | hi << 16
                            elif op == 2:
                                regs[4] += oi * 8 + 8
                            elif op == 3:
                                regs[4] = regs[freg] - foff * 16
                            elif op == 4:
                                regs[oi] = stack_read(regs[4] + (codes[k + 1][0] | codes[k + 1][1] << 8) * 8)
                            elif op == 5:
                                o = (codes[k + 1][0] | codes[k + 1][1] << 8) | (codes[k + 2][0] | codes[k + 2][1] << 8) << 16
                                regs[oi] = stack_read(regs[4] + o)
                            elif op == 10:
                                if oi:
                                    regs[4] += 8
                                ret = stack_read(regs[4])
                                regs[4] = stack_read(regs[4] + 24)
                                machframe = True
                                break
                        k += slots
                    if machframe or not flags & 4:
                        break
                    ch = 4 + 2 * (count + (count & 1))
                    begin, _, info = struct.unpack_from("<III", u, ch)
                    in_func = 1 << 30  # a chained entry's codes all apply
                if not machframe:
                    ret = stack_read(regs[4])
                    regs[4] += 8
            if not ret or ret < 0x10000:
                break
            rip = ret
            frames.append(rip)
        return frames


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 30
    out = open(sys.argv[3], "w") if len(sys.argv) > 3 else sys.stdout
    raw = open(sys.argv[4], "w") if len(sys.argv) > 4 else None
    rnd = 0
    procs = [p for p in snapshot(2, 0, PE32, "Process32FirstW", "Process32NextW") if p.szExeFile.lower() == "hoi4.exe"]
    if not procs:
        sys.exit("hoi4.exe is not running")
    pid = procs[0].th32ProcessID
    proc = Proc(pid)
    game = next(m for m in proc.mods if m[2].lower() == "hoi4.exe")
    base, end = game[0], game[1]
    print("hoi4.exe pid %d at %x; loading the listing ..." % (pid, base), file=sys.stderr)
    starts = set()
    with open(sys.argv[1], encoding="utf-8", errors="replace") as f:
        for line in f:
            t = line.find("\t")
            u = line.find("\t", t + 1)
            if t > 0 and u > t:
                starts.add(line[t + 1:u])
    starts = sorted(int(s, 16) for s in starts if s and all(c in "0123456789abcdef" for c in s))

    def name(a):
        if base <= a < end:
            i = bisect.bisect_right(starts, IMAGE + (a - base)) - 1
            return "%x" % starts[i] if i >= 0 else "hoi4+%x" % (a - base)
        m = proc.module(a)
        return proc.export_name(m, a) if m else "<placed code>"

    ctx = (ctypes.c_byte * (1232 + 16))()
    cp = (ctypes.addressof(ctx) + 15) & ~15
    cview = (ctypes.c_byte * 1232).from_address(cp)
    threads = {}
    total_cpu = collections.Counter()
    selfc = collections.defaultdict(collections.Counter)
    caller = collections.defaultdict(collections.Counter)
    incl = collections.defaultdict(collections.Counter)
    samples, idle = collections.Counter(), collections.Counter()
    t_end = time.time() + seconds
    busy, last_cpu, last_cyc, next_check = [], {}, {}, 0
    while time.time() < t_end:
        now = time.time()
        rnd += 1
        if now >= next_check:
            for t in snapshot(4, 0, TE32, "Thread32First", "Thread32Next"):
                if t.th32OwnerProcessID == pid and t.th32ThreadID not in threads:
                    h = k32.OpenThread(0x004A, False, t.th32ThreadID)
                    if h:
                        threads[t.th32ThreadID] = h
            busy = []
            for tid, h in threads.items():
                c = cpu_time(h)
                d = c - last_cpu.get(tid, c)
                if tid in last_cpu:
                    total_cpu[tid] += d
                last_cpu[tid] = c
                if d > 0.05:
                    busy.append((tid, h))
            next_check = now + 1
        for tid, h in busy:
            cyc = cycles(h)
            ran = cyc - last_cyc.get(tid, 0) > 4000000
            last_cyc[tid] = cyc
            if not ran:
                idle[tid] += 1
                if raw:
                    raw.write("%d\t%d\tI\t\n" % (rnd, tid))
                continue
            if k32.SuspendThread(h) == 0xFFFFFFFF:
                continue
            try:
                struct.pack_into("<I", cview, 0x30, 0x100003)
                if not k32.GetThreadContext(h, ctypes.c_void_p(cp)):
                    continue
                regs = list(struct.unpack_from("<16Q", cview, 0x78))
                rip = struct.unpack_from("<Q", cview, 0xF8)[0]
                rsp = regs[4]
                stk = proc.read(rsp, 0x8000)

                def sread(a, stk=stk, rsp=rsp):
                    o = a - rsp
                    if 0 <= o <= len(stk) - 8:
                        return struct.unpack_from("<Q", stk, o)[0]
                    b = proc.read(a, 8)
                    return struct.unpack_from("<Q", b)[0] if len(b) == 8 else 0
                try:
                    frames = proc.unwind(rip, regs, sread)
                except (struct.error, IndexError):
                    frames = [rip]
            finally:
                k32.ResumeThread(h)
            samples[tid] += 1
            names = [name(a) for a in frames]
            if raw:
                raw.write("%d\t%d\tR\t%s\n" % (rnd, tid, " ".join(names)))
            selfc[tid][names[0]] += 1
            if not base <= rip < end:
                first = next((n for a, n in zip(frames, names) if base <= a < end), "-")
                caller[tid]["%s <- %s" % (names[0].split("!")[0], first)] += 1
            for n in set(names):
                incl[tid][n] += 1
        time.sleep(0.01)
    tids = sorted(samples, key=lambda t: -total_cpu[t])
    print("%.0f s; threads by CPU seconds used in that time:" % seconds, file=out)
    for tid in tids[:12]:
        print("  tid %6d  cpu %6.1f s  samples running %d, idle %d" % (tid, total_cpu[tid], samples[tid], idle[tid]),
              file=out)
    allc = [collections.Counter() for _ in range(3)]
    for tid in tids:
        for c, src in zip(allc, (selfc, caller, incl)):
            c.update(src[tid])
    groups = [(tid, samples[tid], selfc[tid], caller[tid], incl[tid]) for tid in tids[:5]]
    groups.append(("all", sum(samples.values()), allc[0], allc[1], allc[2]))
    for tid, n, s, c, i in groups:
        if not n:
            continue
        print("\n== %s (%d samples)" % ("tid %d, cpu %.1f s" % (tid, total_cpu[tid]) if tid != "all" else "all busy threads", n), file=out)
        print("  self:      " + ", ".join("%s %.1f%%" % (k, 100.0 * v / n) for k, v in s.most_common(25)), file=out)
        print("  system code called from: " + ", ".join("%s %.1f%%" % (k, 100.0 * v / n) for k, v in c.most_common(15)), file=out)
        print("  inclusive: " + ", ".join("%s %.1f%%" % (k, 100.0 * v / n) for k, v in i.most_common(50)), file=out)
    for h in threads.values():
        k32.CloseHandle(h)
    if raw:
        raw.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
