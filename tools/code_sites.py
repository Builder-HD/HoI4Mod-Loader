"""Signatures and a rewrite table for in-place code changes, from a Ghidra listing of hoi4.exe.

Usage:  python tools/code_sites.py <listing.txt> <hoi4.exe copy> <spec.txt> <out dir>

<listing.txt>: tools/decompiler/DumpListing.java output (address, function, bytes, text per instruction).
<spec.txt>:    the changes, one per line (`#` starts a comment, kept as the row's note):
                 prefix <SigPrefix> <name_prefix>      names: kSig<SigPrefix>_<addr>, "<name_prefix>_<addr>"
                 <addr> <hex bytes ...>                 the new bytes, from <addr> on; their count is the span,
                                                        which must start and end on instruction boundaries
                 <addr> cave <span>                     a span the loader replaces with a jump to its own code
               A new `prefix` line starts a new table.

Each site's pattern starts at its address and grows over the following instructions until it covers the
span and matches once in .text (then over the preceding ones, with the offset noted); call / jump targets
and RIP-relative addresses are wildcards. Writes to <out dir>: sites_sig.h (the SIG lines for
src/signatures.h), sites.inc (the rows: name, signature, offset, span, new bytes or "" for a cave) and
review.txt (each site in context, old and new bytes). Run on COPIES of the executable.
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
    listing_path, exe_path, spec_path, out = sys.argv[1:5]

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

    def matches(toks, limit=2):
        rx = re.compile(b''.join(b'.' if t == '??' else re.escape(bytes([int(t, 16)])) for t in toks), re.S)
        found, pos = [], 0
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
    sig_prefix = name_prefix = None
    for raw in open(spec_path, encoding='utf-8'):
        line, _, note = raw.partition('#')
        f = line.split()
        note = note.strip()
        if not f:
            continue
        if f[0] == 'prefix':
            sig_prefix, name_prefix = f[1], f[2]
            table.append('// %s' % name_prefix)
            continue
        s = int(f[0], 16)
        cave = f[1] == 'cave'
        new = b'' if cave else bytes(int(x, 16) for x in f[1:])
        span = int(f[2], 0) if cave else len(new)
        problems = []
        if s not in ins:
            problems.append('not an instruction start')
        else:
            a = s
            while a is not None and a < s + span:
                a = nxt(a)
            if a != s + span:
                problems.append('span does not end on an instruction')
        if problems:
            bad += 1
            review.append('== %x %s' % (s, '; '.join(problems)))
            continue
        seq = [s]
        while sum(len(ins[a][0]) for a in seq) < span:
            seq.append(nxt(seq[-1]))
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
        old = text[s - text_va:s - text_va + span]
        if any(t == '??' for t in toks[pre:pre + span]):
            ok = False
            problems.append('wildcard inside the span')
        bad += not ok
        fn = 'FUN_%s' % ins[s][2]
        sig = 'kSig%s_%x' % (sig_prefix, s)
        sig_lines.append('SIG(%s, "%s")  // in %s%s' % (sig, ' '.join(toks), fn, ': ' + note if note else ''))
        table.append('    {"%s_%x", %s, %d, %d, "%s"},' % (name_prefix, s, sig, pre, span,
                                                       ' '.join('%02X' % x for x in new)))
        review.append('== %x in %s unique=%s offset=%d span=%d %s%s' % (
            s, fn, ok, pre, span, 'cave' if cave else '', ' ' + '; '.join(problems) if problems else ''))
        review.append('   old %s   new %s   %s' % (old.hex(' '), new.hex(' ') if new else '(jump)', note))
        ctx, a = [], s
        for _ in range(4):
            a = prv(a)
            if a is None:
                break
            ctx.insert(0, a)
        a = s
        while a is not None and a < s + span + 12:
            ctx.append(a)
            a = nxt(a)
        review += ['  %s %x  %-24s %s' % ('>>' if s <= a < s + span else '  ', a, ins[a][0].hex(), ins[a][1])
                   for a in ctx]

    open(out + '/sites_sig.h', 'w', newline='\n').write('\n'.join(sig_lines) + '\n')
    open(out + '/sites.inc', 'w', newline='\n').write('\n'.join(table) + '\n')
    open(out + '/review.txt', 'w', newline='\n').write('\n'.join(review) + '\n')
    print('%d sites; %d with problems (see review.txt)' % (len(sig_lines), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
