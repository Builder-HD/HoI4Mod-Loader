"""Signatures and the site table of province_limit (NOTES.md V6) from a Ghidra analysis of hoi4.exe.

Usage:  python tools/province_limit_sites.py <listing.txt> <reads.txt> <hoi4.exe copy> <out dir> [extra site ...]

<listing.txt>: tools/decompiler/DumpListing.java output (address, function, bytes, text per instruction).
<reads.txt>:   tools/decompiler/IndexMapAccess.java output; every READ line is a site.
extra sites:   reads the scan cannot follow (through a pointer to the data field kept on the stack, the
               FIELD lines with `add r, 0x18`), as hex addresses; on 1.20.1: 140ab2bda 141bb6e42 141bb6fb5.

Each site's pattern starts at its load and grows over the following instructions until it matches once in
.text (then over the preceding ones, with the load's offset noted); call / jump targets and RIP-relative
addresses are wildcards. Writes to <out dir>: sites_sig.h (the SIG lines for src/signatures.h),
sites.inc (the rows of src/province_limit_sites.inc) and review.txt (each site in context).
Run on COPIES of the executable.
"""
import bisect
import re
import struct
import sys

HEXADDR = re.compile(r'0x(14[0-9a-f]{7})')


def main():
    if len(sys.argv) < 5:
        print(__doc__)
        return 2
    listing_path, reads_path, exe_path, out = sys.argv[1:5]

    ins = {}
    for line in open(listing_path, encoding='utf-8', errors='replace'):
        p = line.rstrip('\n').split('\t')
        if len(p) >= 4:
            ins[int(p[0], 16)] = (bytes.fromhex(p[2]), p[3], p[1])
    addrs = sorted(ins)

    data = open(exe_path, 'rb').read()
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    nsec = struct.unpack_from('<H', data, pe + 6)[0]
    optsz = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<Q', data, pe + 24 + 24)[0]
    for i in range(nsec):
        o = pe + 24 + optsz + i * 40
        vs, va, rs, ra = struct.unpack_from('<IIII', data, o + 8)
        if data[o:o + 8].rstrip(b'\0') == b'.text':
            text_va, text = base + va, data[ra:ra + rs]

    funcs = {}
    for line in open(reads_path, encoding='utf-8', errors='replace'):
        p = line.rstrip('\n').split('\t')
        if p[0] == 'READ' and p[3] == '2':
            funcs.setdefault(int(p[1], 16), set()).add(int(p[2], 16))
    for x in sys.argv[5:]:
        a = int(x, 16)
        funcs.setdefault(a, set()).add(int(ins[a][2], 16))
    sites = sorted(funcs)

    def mask_of(a):
        b, t, _ = ins[a]
        n, m, k = len(b), [True] * len(b), 0
        while k < n and (b[k] in (0x66, 0xF2, 0xF3, 0x2E, 0x3E) or 0x40 <= b[k] <= 0x4F):
            k += 1
        if b[k] in (0xE8, 0xE9) or (b[k] == 0x0F and 0x80 <= b[k + 1] <= 0x8F):
            m[n - 4:] = [False] * 4
        elif b[k] in (0xEB, 0xE3) or 0x70 <= b[k] <= 0x7F:
            m[n - 1] = False
        else:
            for h in HEXADDR.findall(t.lower()):
                for j in range(n - 3):
                    if a + n + struct.unpack_from('<i', b, j)[0] == int(h, 16):
                        m[j:j + 4] = [False] * 4
        return m

    def pattern(seq):
        return ['%02X' % x if keep else '??' for a in seq for x, keep in zip(ins[a][0], mask_of(a))]

    def compile_toks(toks):
        return re.compile(b''.join(b'.' if t == '??' else re.escape(bytes([int(t, 16)])) for t in toks), re.S)

    def matches(toks, limit=2):
        rx, found, pos = compile_toks(toks), [], 0
        while len(found) < limit:
            m = rx.search(text, pos)
            if not m:
                break
            found.append(m.start())
            pos = m.start() + 1
        return found

    def nxt(a):
        return a + len(ins[a][0]) if a + len(ins[a][0]) in ins else None

    def prv(a):
        i = bisect.bisect_left(addrs, a)
        p = addrs[i - 1] if i else None
        return p if p is not None and p + len(ins[p][0]) == a else None

    sig_lines, table, review, bad = [], [], [], 0
    for s in sites:
        seq = [s]
        toks = pattern(seq)
        while len(toks) < 12 or len(matches(toks)) != 1:
            n = nxt(seq[-1])
            if n is None or len(toks) > 400:
                break
            seq.append(n)
            toks = pattern(seq)
        pre = 0
        while len(matches(toks)) != 1:
            p = prv(seq[0])
            if p is None or len(toks) > 800:
                break
            seq.insert(0, p)
            pre += len(ins[p][0])
            toks = pattern(seq)
        hits = matches(toks)
        ok = len(hits) == 1 and text_va + hits[0] + pre == s
        bad += not ok
        b = ins[s][0]
        k = 1 if 0x40 <= b[0] <= 0x4F else 0
        kind = 'RowLoad' if b[k + 3] >> 6 == 0 else 'Load'
        after = ins.get(s + len(b))
        if after and after[0][:2] == bytes([0x66, 0x85]):
            kind = 'LoadTest'
        where = ' / '.join('FUN_%x' % f for f in sorted(funcs[s]))
        sig_lines.append('SIG(kSigProvinceIndexRead_%x, "%s")  // in %s' % (s, ' '.join(toks), where))
        table.append('    {"province_index_read_%x", kSigProvinceIndexRead_%x, %d, Kind::%s},' % (s, s, pre, kind))
        review.append('== %x in %s unique=%s offset=%d kind=%s' % (s, where, ok, pre, kind))
        ctx, a = [], s
        for _ in range(8):
            a = prv(a)
            if a is None:
                break
            ctx.insert(0, a)
        ctx.append(s)
        a = s
        for _ in range(10):
            a = nxt(a)
            if a is None:
                break
            ctx.append(a)
        review += ['  %s %x  %-24s %s' % ('>>' if a == s else '  ', a, ins[a][0].hex(), ins[a][1]) for a in ctx]

    open(out + '/sites_sig.h', 'w', newline='\n').write('\n'.join(sig_lines) + '\n')
    open(out + '/sites.inc', 'w', newline='\n').write('\n'.join(table) + '\n')
    open(out + '/review.txt', 'w', newline='\n').write('\n'.join(review) + '\n')
    print('%d sites in %d functions; %d not unique' % (len(sites), len(set().union(*funcs.values())), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
