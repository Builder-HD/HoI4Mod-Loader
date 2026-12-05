"""Which strings each function references, from a Ghidra listing (NOTES.md V7.1): finds a subsystem's code.

Usage:  python tools/function_strings.py <listing.txt> <hoi4.exe copy> <out.txt>

<listing.txt>: tools/decompiler/DumpListing.java output (address, function, bytes, text per instruction).
Writes one line per reference: function, instruction address, string (printable ASCII of 4+ characters in
.rdata or .data at an address the instruction names). Run on COPIES of the executable.
"""
import re, struct, sys
if len(sys.argv) < 4:
    print(__doc__)
    sys.exit(2)
listing, exe, out = sys.argv[1:4]
data = open(exe, 'rb').read()
pe = struct.unpack_from('<I', data, 0x3c)[0]
nsec = struct.unpack_from('<H', data, pe + 6)[0]
optsz = struct.unpack_from('<H', data, pe + 20)[0]
base = struct.unpack_from('<Q', data, pe + 24 + 24)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + optsz + i * 40
    name = data[o:o + 8].rstrip(b'\0')
    vs, va, rs, ra = struct.unpack_from('<IIII', data, o + 8)
    secs.append((name, base + va, rs, ra))
def read_str(va):
    for name, sva, rs, ra in secs:
        if name in (b'.rdata', b'.data') and sva <= va < sva + rs:
            off = ra + va - sva
            end = data.find(b'\0', off, off + 300)
            if end < 0: return None
            s = data[off:end]
            if len(s) >= 4 and all(32 <= c < 127 for c in s):
                return s.decode()
    return None
rx = re.compile(r'0x(14[0-9a-f]{7})')
cache = {}
with open(out, 'w', encoding='utf-8') as fo:
    for line in open(listing, encoding='utf-8', errors='replace'):
        p = line.split('\t', 3)
        if len(p) < 4 or '0x14' not in p[3]: continue
        for h in rx.findall(p[3].lower()):
            a = int(h, 16)
            if a not in cache: cache[a] = read_str(a)
            s = cache[a]
            if s: fo.write('%s\t%s\t%s\n' % (p[1], p[0], s))
