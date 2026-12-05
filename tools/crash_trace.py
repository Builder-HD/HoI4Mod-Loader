"""Minimal debugger for map crashes (NOTES.md V4.2): starts hoi4.exe, reports access violations,
divides by zero and fast fails with the registers and a stack scan for return addresses inside hoi4.exe
(as offsets from the image base), then lets the game die. Windows only, the standard library only.

    python tools/crash_trace.py [game arguments...]
"""
import ctypes, ctypes.wintypes as wt, struct, sys, time

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
GAME = r"C:\Program Files (x86)\Steam\steamapps\common\Hearts of Iron IV"
DEBUG_ONLY_THIS_PROCESS = 2
DBG_CONTINUE, DBG_NOT_HANDLED = 0x00010002, 0x80010001


class SI(ctypes.Structure):
    _fields_ = [("cb", wt.DWORD), ("r", wt.LPWSTR), ("d", wt.LPWSTR), ("t", wt.LPWSTR), ("x", wt.DWORD * 8),
                ("f", wt.WORD), ("s", wt.WORD), ("r2", ctypes.c_void_p), ("h", wt.HANDLE * 3)]


class PI(ctypes.Structure):
    _fields_ = [("hp", wt.HANDLE), ("ht", wt.HANDLE), ("pid", wt.DWORD), ("tid", wt.DWORD)]


k32.CreateProcessW.argtypes = [wt.LPCWSTR, wt.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, wt.BOOL, wt.DWORD,
                               ctypes.c_void_p, wt.LPCWSTR, ctypes.POINTER(SI), ctypes.POINTER(PI)]
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
k32.OpenThread.restype = wt.HANDLE
k32.GetThreadContext.argtypes = [wt.HANDLE, ctypes.c_void_p]
k32.WaitForDebugEvent.argtypes = [ctypes.c_void_p, wt.DWORD]
k32.ContinueDebugEvent.argtypes = [wt.DWORD, wt.DWORD, wt.DWORD]
k32.CloseHandle.argtypes = [wt.HANDLE]


def read(hp, addr, n):
    buf = ctypes.create_string_buffer(n)
    got = ctypes.c_size_t()
    if not k32.ReadProcessMemory(hp, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)):
        return b""
    return buf.raw[:got.value]


si, pi = SI(), PI()
si.cb = ctypes.sizeof(SI)
exe = GAME + r"\hoi4.exe"
cmd = ctypes.create_unicode_buffer('"%s" %s' % (exe, " ".join(sys.argv[1:])))
if not k32.CreateProcessW(exe, cmd, None, None, False, DEBUG_ONLY_THIS_PROCESS, None, GAME, ctypes.byref(si), ctypes.byref(pi)):
    sys.exit("CreateProcess failed %d" % ctypes.get_last_error())
ev = ctypes.create_string_buffer(256)
base = size = None
hp = pi.hp
seen_av = 0
t0 = time.time()
while True:
    if not k32.WaitForDebugEvent(ev, 600000):
        print("timeout")
        break
    code, pid, tid = struct.unpack_from("<III", ev.raw, 0)
    cont = DBG_CONTINUE
    if code == 3:  # CREATE_PROCESS
        hfile, _, _, base = struct.unpack_from("<QQQQ", ev.raw, 16)
        k32.CloseHandle(hfile)
        pe = read(hp, base + struct.unpack_from("<I", read(hp, base + 0x3c, 4))[0], 0x60)
        size = struct.unpack_from("<I", pe, 0x50)[0]
        print("hoi4.exe at %x size %x" % (base, size), flush=True)
    elif code == 6:  # LOAD_DLL
        k32.CloseHandle(struct.unpack_from("<Q", ev.raw, 16)[0])
    elif code == 5:  # EXIT_PROCESS
        print("exit code %x after %.0fs" % (struct.unpack_from("<I", ev.raw, 16)[0], time.time() - t0))
        break
    elif code == 1:  # EXCEPTION
        exc, flags = struct.unpack_from("<II", ev.raw, 16)
        addr = struct.unpack_from("<Q", ev.raw, 32)[0]
        nparams = struct.unpack_from("<I", ev.raw, 40)[0]
        params = struct.unpack_from("<4Q", ev.raw, 48)
        first = struct.unpack_from("<I", ev.raw, 168)[0]
        if exc in (0x80000003, 0x4000001F):
            cont = DBG_CONTINUE
        else:
            cont = DBG_NOT_HANDLED
            if exc in (0xC0000094, 0xC0000005, 0xC0000409, 0xC00000FD, 0xC0000374) or (exc == 0xE06D7363 and not first):
                seen_av += 1
                th = k32.OpenThread(0x001F03FF, False, tid)
                ctx = (ctypes.c_byte * (1232 + 16))()
                p = (ctypes.addressof(ctx) + 15) & ~15
                struct.pack_into("<I", (ctypes.c_byte * 1232).from_address(p), 0x30, 0x10000B)
                k32.GetThreadContext(th, ctypes.c_void_p(p))
                raw = bytes((ctypes.c_byte * 1232).from_address(p))
                rsp, rip = struct.unpack_from("<Q", raw, 0x98)[0], struct.unpack_from("<Q", raw, 0xF8)[0]
                regs = struct.unpack_from("<16Q", raw, 0x78)
                print("EXC %x first=%d at +%x (rip +%x) params %s tid %d" % (exc, first, addr - base, rip - base,
                      [hex(x) for x in params[:nparams]], tid), flush=True)
                print("  rax..r15", " ".join("%x" % r for r in regs))
                stk = b"".join(read(hp, rsp + i, 0x200) for i in range(0, 0x3000, 0x200))
                rets = []
                for i in range(0, len(stk) - 7, 8):
                    q = struct.unpack_from("<Q", stk, i)[0]
                    if base <= q < base + size:
                        b = read(hp, q - 6, 6)
                        if len(b) == 6 and (b[1] == 0xE8 or b[0:2] == b"\xff\x15" or b[4] == 0xFF and b[5] in range(0xD0, 0xD8) or b[3] == 0xFF and (b[4] & 0x38) == 0x10):
                            rets.append("+%x" % (q - base))
                print("  returns:", " ".join(rets[:60]), flush=True)
                k32.CloseHandle(th)
                if seen_av > 6:
                    k32.TerminateProcess(hp, 1)
    k32.ContinueDebugEvent(pid, tid, cont)
