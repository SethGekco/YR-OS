#!/usr/bin/env python3
"""Write one ready-to-read packet per function still at pseudocode.

  tools/packets.py [ADDRESS ...]     all open game functions, or the ones named
  tools/packets.py --converted       the converted ones no test pins yet, in
                                     re/packets-converted/ (wave 27b)

Everything here is found without a model, so it can run while no agent can:
an agent converting a function reads re/packets/0x<addr>.md instead of
grepping for it. Each packet holds the ledger row; the shape of the code (a
lone `ret`, a getter, a thunk, an exit routine, ...); who reaches it (direct
calls, pointers pushed or moved as immediates, words in .rdata/.data,
vtable slots with their RTTI class); the strings and globals it names; the
ledger functions on either side (MSVC lays out a class's members together);
the lines of src and YRpp that name its address; the gap runs that follow it
(ledger/gaps.tsv); the disassembly; and the pseudocode. re/packets/INDEX.tsv
lists them all with range, class guess and shape, for batching.

The disassembly of all of .text is cached in re/text.dis (objdump, once);
a function whose start that sweep missed (89 of them, after data or padding)
is disassembled from its own start instead.
Output goes to re/packets/ (ignored, like all of re/). Rerun after
tools/ledger.py: packets of functions converted since are removed.
"""
import bisect
import csv
import glob
import json
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
DIS = os.path.join(ROOT, 're', 'text.dis')
OUT = os.path.join(ROOT, 're', 'packets')
YRPP = os.path.expanduser('~/Claude/DossierExt/YRpp')
HEX = re.compile(r'0x(?:00)?([0-9a-fA-F]{6})\b')


def rng(a):
    if 0x610000 <= a < 0x620000 or 0x780000 <= a < 0x7A0000:
        return 'wol'
    return 'lower' if a < 0x500000 else 'middle' if a < 0x600000 else 'upper'


def tsv(name):
    with open(os.path.join(ROOT, 'ledger', name)) as f:
        return list(csv.DictReader(f, delimiter='\t'))


def sections(data):
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    opt = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 52)[0]
    out = {}
    for i in range(count):
        o = pe + 24 + opt + 40 * i
        name = data[o:o + 8].rstrip(b'\0').decode()
        vsize, va, rsize, raw = struct.unpack_from('<IIII', data, o + 8)
        out[name] = (base + va, vsize, rsize, raw)
    return out


def scan_hex(paths):
    """address -> [(path:line, text)] for every 6-hex-digit address named."""
    hits = {}
    for p in paths:
        try:
            lines = open(p, errors='replace').read().split('\n')
        except OSError:
            continue
        for i, line in enumerate(lines, 1):
            for m in HEX.finditer(line):
                hits.setdefault(int(m.group(1), 16), []).append(('%s:%d' % (p, i), line.strip()[:160]))
    return hits


def main():
    data = open(EXE, 'rb').read()
    sec = sections(data)
    tva, tvs, trs, traw = sec['.text']
    text = data[traw:traw + min(tvs, trs)]
    tend = tva + len(text)

    def in_sec(a, name):
        va, vs, _, _ = sec[name]
        return va <= a < va + vs

    def cstring(a):
        for name in ('.rdata', '.data'):
            va, vs, rs, raw = sec[name]
            if va <= a < va + min(vs, rs):
                o = raw + a - va
                s = data[o:o + 120].split(b'\0')[0]
                if len(s) >= 3 and all(32 <= c < 127 or c in (9, 10, 13) for c in s):
                    return s.decode('latin-1')
        return None

    funcs = {int(r['address'], 16): r for r in tsv('functions.tsv')}
    lib = {int(r['address'], 16) for r in tsv('library.tsv')}
    names = {int(r['address'], 16): r['name'] for r in tsv('names.tsv')}
    vt = {}
    for r in tsv('vtables.tsv'):
        vt.setdefault(int(r['target'], 16), []).append((r['class'], r['slot'], r['vtable']))
    gaps = {}
    for r in tsv('gaps.tsv'):
        if r['after']:
            gaps.setdefault(int(r['after'], 16), []).append(r)
    parts, kids = {}, {}
    pp = os.path.join(ROOT, 're', 'parts.tsv')   # kind-(d) verdicts of the wave reports
    if os.path.exists(pp):
        with open(pp) as f:
            for r in csv.DictReader(f, delimiter='\t'):
                parts[int(r['part'], 16)] = int(r['parent'], 16)
                kids.setdefault(int(r['parent'], 16), []).append(int(r['part'], 16))
    ranges = []
    with open(os.path.join(ROOT, 're', 'decomp', 'decompile-index.json')) as f:
        for e in json.load(f)['functions']:
            if ':' in e['address'] or not e.get('body'):
                continue
            for r in e['body'].get('ranges', []):
                ranges.append((int(r['start'], 16), int(r['end'], 16), int(e['address'], 16)))
    ranges.sort()
    starts = [r[0] for r in ranges]

    def owner(a):
        i = bisect.bisect_right(starts, a) - 1
        while i >= 0 and i >= bisect.bisect_right(starts, a) - 40:
            s, e, f = ranges[i]
            if s <= a <= e:
                return f
            i -= 1
        return None

    global OUT
    status = 'pseudocode'
    if sys.argv[1:2] == ['--converted']:
        del sys.argv[1]
        status, OUT = 'converted', OUT + '-converted'
    want = [int(a, 16) for a in sys.argv[1:]] or sorted(
        a for a, r in funcs.items() if r['status'] == status and a not in lib)
    wanted = set(want)

    # who reaches each wanted address
    calls, imms, datas = {}, {}, {}
    for i in range(len(text) - 5):
        b = text[i]
        if b in (0xE8, 0xE9):
            t = tva + i + 5 + struct.unpack_from('<i', text, i + 1)[0]
            if t in wanted:
                calls.setdefault(t, []).append((tva + i, 'call' if b == 0xE8 else 'jmp'))
        if b == 0x68 or 0xB8 <= b <= 0xBF:
            t = struct.unpack_from('<I', text, i + 1)[0]
            if t in wanted:
                imms.setdefault(t, []).append(tva + i)
    for name in ('.rdata', '.data'):
        va, vs, rs, raw = sec[name]
        for o in range(0, min(vs, rs) - 3, 4):
            t = struct.unpack_from('<I', data, raw + o)[0]
            if t in wanted:
                datas.setdefault(t, []).append(va + o)

    src_hits = scan_hex(glob.glob(os.path.join(ROOT, 'src', '**', '*.*'), recursive=True))
    yrpp_hits = scan_hex(glob.glob(os.path.join(YRPP, '**', '*.h'), recursive=True))

    if not os.path.exists(DIS):
        with open(DIS, 'w') as f:
            subprocess.run(['i686-w64-mingw32-objdump', '-d', '--no-show-raw-insn', '-M', 'intel',
                            '--start-address=0x%x' % tva, '--stop-address=0x%x' % tend, EXE],
                           stdout=f, check=True)
    dis = {}
    for line in open(DIS):
        m = re.match(r'\s+([0-9a-f]+):\t(.*)$', line)
        if m:
            dis[int(m.group(1), 16)] = m.group(2).strip()
    dis_addrs = sorted(dis)

    def disasm(s, e):
        if s not in dis:
            # objdump's sweep of all of .text lost step before s (data or
            # padding in front): disassemble the function from its own start
            text_ = subprocess.run(['i686-w64-mingw32-objdump', '-d', '--no-show-raw-insn', '-M', 'intel',
                                    '--start-address=0x%x' % s, '--stop-address=0x%x' % (e + 1), EXE],
                                   capture_output=True, text=True, check=True).stdout
            return [(int(m.group(1), 16), m.group(2).strip())
                    for m in re.finditer(r'^\s+([0-9a-f]+):\t(.*)$', text_, re.M)]
        i = bisect.bisect_left(dis_addrs, s)
        out = []
        while i < len(dis_addrs) and dis_addrs[i] <= e:
            out.append((dis_addrs[i], dis[dis_addrs[i]]))
            i += 1
        return out

    def fname(a):
        f = owner(a)
        if f is None:
            return 'no function'
        r = funcs.get(f)
        return '0x%X %s (%s)' % (f, r['name'] if r else names.get(f, '?'), r['status'] if r else '?')

    def shape(ins):
        ops = [t for _, t in ins]
        if not ops:
            return 'empty'
        j = ' ; '.join(ops[:4])
        if ops[0].startswith('ret'):
            return 'lone ret' if ops[0] == 'ret' else 'lone ' + ops[0]
        if ops[0].startswith('jmp') and len(ops) <= 2:
            return 'jump thunk'
        if re.match(r'(add|sub|lea) +ecx', ops[0]) and len(ops) > 1 and ops[1].startswith('jmp'):
            return 'adjustor thunk'
        if re.match(r'mov +ecx,0x[0-9a-f]+$', ops[0]) and len(ops) > 1 and ops[1].split()[0] in ('jmp', 'call'):
            return 'exit routine or static call'
        if len(ops) == 2 and ops[1].startswith('ret') and re.match(r'mov +(eax|al|ax),.*\[ecx', ops[0]):
            return 'getter'
        if len(ops) == 2 and ops[1].startswith('ret') and re.match(r'mov +\w+ ptr \[ecx', ops[0]):
            return 'setter'
        if len(ops) <= 3 and ops[-1].startswith('ret'):
            return 'tiny: ' + j
        return 'code'

    os.makedirs(OUT, exist_ok=True)
    for p in glob.glob(os.path.join(OUT, '0x*.md')):
        if int(os.path.basename(p)[:-3], 16) not in wanted:
            os.remove(p)
    order = sorted(funcs)
    index = []
    for a in want:
        r = funcs[a]
        rs = [(s, e) for s, e, f in ranges if f == a] or [(a, a + int(r['size']) - 1)]
        ins = []
        for s, e in sorted(rs):
            ins += disasm(s, e)
        sh = shape(ins)
        k = order.index(a)
        prev = [order[j] for j in range(max(0, k - 3), k)]
        nxt = [order[j] for j in range(k + 1, min(len(order), k + 4))]
        cls = sorted({c for c, _, _ in vt.get(a, [])})
        guess = cls[0] if cls else ''
        if not guess:
            for n in prev[::-1] + nxt:
                nm = funcs[n]['name']
                if '::' in nm and not nm.startswith(('FUN_', 'switch')):
                    guess = nm.split('::')[0].split('<')[0] + ' (neighbour)'
                    break
        strs, globs = [], []
        for _, t in ins:
            for m in re.finditer(r'0x([0-9a-f]{6,8})', t):
                v = int(m.group(1), 16)
                if in_sec(v, '.rdata') or in_sec(v, '.data'):
                    s = cstring(v)
                    if s is not None:
                        strs.append('0x%X "%s"' % (v, s.replace('\n', '\\n')[:100]))
                    else:
                        where = src_hits.get(v, [])
                        globs.append('0x%X %s' % (v, where[0][1][:100] if where else ''))
        L = ['# 0x%X %s' % (a, r['name']), '',
             '- size %s bytes, %s range, shape: %s' % (r['size'], rng(a), sh),
             '- class guess: %s' % (guess or 'none'),
             '- callees: %s' % (r['callees'] or 'none')]
        L.append('- called from: ' + (', '.join('%s 0x%X in %s' % (k2, s2, fname(s2)) for s2, k2 in calls.get(a, [])[:12]) or 'no direct call'))
        if imms.get(a):
            L.append('- pointer pushed or moved at: ' + ', '.join('0x%X in %s' % (s2, fname(s2)) for s2 in imms[a][:12]))
        dv = [d for d in datas.get(a, [])]
        if dv:
            L.append('- named by data words at: ' + ', '.join('0x%X' % d for d in dv[:12]))
        if a in parts:
            L.append('- KIND D: part of 0x%X %s, not a function of its own: when 0x%X is converted, put `// gamemd 0x%X <its name> (no function starts there: part of 0x%X)` after its marker and a VERIFIES line in its test' % (parts[a], funcs.get(parts[a], {}).get('name', '?'), parts[a], a, parts[a]))
        if kids.get(a):
            L.append('- has parts the ledger lists as functions (kind d; mark them with this one): ' + ', '.join('0x%X' % k for k in kids[a]))
        if vt.get(a):
            L.append('- vtable slots: ' + ', '.join('%s slot %s (vtable %s)' % x for x in vt[a][:8]))
        if strs:
            L.append('- strings: ' + '; '.join(sorted(set(strs))[:12]))
        if globs:
            L.append('- globals: ' + '; '.join(sorted(set(globs))[:16]))
        L.append('- before: ' + '; '.join('0x%X %s [%s %s]' % (n, funcs[n]['name'], funcs[n]['status'], funcs[n]['file']) for n in prev))
        L.append('- after: ' + '; '.join('0x%X %s [%s %s]' % (n, funcs[n]['name'], funcs[n]['status'], funcs[n]['file']) for n in nxt))
        for label, hits in (('src', src_hits.get(a, [])), ('YRpp', yrpp_hits.get(a, []))):
            if hits:
                L.append('- %s names it: ' % label)
                L += ['  - %s: %s' % (os.path.relpath(w, ROOT) if w.startswith(ROOT) else w.replace(YRPP + '/', 'YRpp/'), t)
                      for w, t in hits[:8]]
        for g in gaps.get(a, []):
            L.append('- followed by a gap run %s to %s (%s bytes not padding): switch cases or blocks of this function, or data' % (g['start'], g['end'], g['bytes']))
        L += ['', '## Disassembly', '', '```']
        L += ['%06x  %s' % (x, t) for x, t in ins[:600]]
        if len(ins) > 600:
            L.append('... %d more instructions' % (len(ins) - 600))
        L += ['```', '', '## Pseudocode', '', '```c']
        pc = os.path.join(ROOT, 're', 'decomp', 'functions', '0x%06x.c' % a)
        if os.path.exists(pc):
            body = open(pc, errors='replace').read().split('\n')
            L += [l for l in body if not l.startswith('// ')][:800]
        L.append('```')
        open(os.path.join(OUT, '0x%06x.md' % a), 'w').write('\n'.join(L) + '\n')
        index.append((a, r['size'], rng(a), guess, sh, len(calls.get(a, [])) + len(imms.get(a, [])) + len(dv), r['name']))
    with open(os.path.join(OUT, 'INDEX.tsv'), 'w') as f:
        f.write('address\tsize\trange\tclass_guess\tshape\trefs\tname\n')
        for row in index:
            f.write('0x%06x\t%s\t%s\t%s\t%s\t%d\t%s\n' % row)
    print('%d packets in re/packets (INDEX.tsv)' % len(index))


if __name__ == '__main__':
    main()
