#!/usr/bin/env python3
"""Classify the open functions whose whole body is one compiler stub.

  tools/trivial.py           print the rows it would add to ledger/library.tsv
  tools/trivial.py --apply   add them

A function of ledger/functions.tsv that is still `pseudocode`, is in no row
of ledger/library.tsv, carries no `// gamemd` marker in src, and whose bytes
are exactly one of these stubs is no game code to convert. It becomes a
`thunk` row, worded like the earlier ones:

  C3                 a 1-byte `ret`                 drop: no-op (empty function)
  8B C1 C3           `mov eax, ecx; ret`            drop: no-op constructor (returns this)
  C2 xx xx           a `ret imm16`                  drop: no-op (empty stdcall/thiscall function)
  E9 rel32           a jump thunk                   call the target directly: <target>
  EB FE              `jmp $`                        drop: dead stub (jmp $ infinite loop)
  FF 25 imm32        an import jump                 call the import directly: <IAT slot>
  83/81 C1|E9 n, E9  an adjustor thunk (this +- n)  adjust this by n, then call <target>

The evidence column counts who reaches it: direct calls (E8), jumps (E9),
pointers pushed or moved as immediates, aligned words in .rdata/.data, and
vtable slots (ledger/vtables.tsv, with their classes). A C++ class whose
virtual is empty gets an empty body without a marker, as the slot rule of
docs/PLAN.md says. Run it after tools/ledger.py; rerun tools/ledger.py,
tools/frontier.py and tools/packets.py after --apply.
"""
import csv
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
LIB = os.path.join(ROOT, 'ledger', 'library.tsv')
MARK = re.compile(r'//\s*gamemd\s+0x([0-9A-Fa-f]+)')


def tsv(path):
    with open(path) as f:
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
        out[name] = (base + va, min(vsize, rsize), raw)
    return out


def main():
    data = open(EXE, 'rb').read()
    sec = sections(data)
    tva, tsize, traw = sec['.text']
    text = data[traw:traw + tsize]
    funcs = {int(r['address'], 16): r for r in tsv(os.path.join(ROOT, 'ledger', 'functions.tsv'))}
    lib = {int(r['address'], 16) for r in tsv(LIB)}
    marked = set()
    for d, _, files in os.walk(os.path.join(ROOT, 'src')):
        for fn in files:
            for line in open(os.path.join(d, fn), errors='replace'):
                m = MARK.search(line)
                if m:
                    marked.add(int(m.group(1), 16))
    slots = {}
    for r in tsv(os.path.join(ROOT, 'ledger', 'vtables.tsv')):
        slots.setdefault(int(r['target'], 16), []).append(r['class'])

    def at(a, n):
        return text[a - tva:a - tva + n]

    def name(a):
        r = funcs.get(a)
        return r['name'] if r else 'FUN_%08x' % a

    cand = {}
    for a, r in funcs.items():
        if r['status'] != 'pseudocode' or a in lib or a in marked:
            continue
        size = int(r['size'])
        b = at(a, size)
        if b == b'\xC3':
            cand[a] = (1, 'drop: no-op (empty function)', '1-byte ret (C3)')
        elif b in (b'\x8B\xC1\xC3', b'\x89\xC8\xC3'):
            cand[a] = (3, 'drop: no-op constructor (returns this; an element constructor the array helpers call)',
                       '3-byte mov eax, ecx; ret (%s)' % b.hex(' ').upper())
        elif size == 3 and b[0] == 0xC2:
            cand[a] = (3, 'drop: no-op (empty stdcall/thiscall function)', '3-byte ret imm16 (C2 %02X %02X)' % (b[1], b[2]))
        elif size == 5 and b[0] == 0xE9:
            t = (a + 5 + struct.unpack_from('<i', b, 1)[0]) & 0xFFFFFFFF
            if tva <= t < tva + tsize:
                cand[a] = (5, 'call the target directly: %s' % name(t),
                           '5-byte jmp thunk (E9) to 0x%x; Ghidra name %s' % (t, r['name']))
            else:
                cand[a] = (5, 'drop: not code (a seed inside another instruction)',
                           'E9 to 0x%x, outside .text; Ghidra name %s' % (t, r['name']))
        elif b == b'\xEB\xFE':
            cand[a] = (2, 'drop: dead stub (jmp $ infinite loop)', '2-byte EB FE')
        elif size == 6 and b[:2] == b'\xFF\x25':
            cand[a] = (6, 'call the import directly: %s' % r['name'],
                       '6-byte jmp *[IAT 0x%x] (FF 25)' % struct.unpack_from('<I', b, 2)[0])
        else:
            m = None
            if size == 8 and b[0] == 0x83 and b[1] in (0xC1, 0xE9) and b[3] == 0xE9:
                n, j = struct.unpack_from('<b', b, 2)[0], 3
                m = n if b[1] == 0xC1 else -n
            elif size == 11 and b[0] == 0x81 and b[1] in (0xC1, 0xE9) and b[6] == 0xE9:
                n, j = struct.unpack_from('<i', b, 2)[0], 6
                m = n if b[1] == 0xC1 else -n
            if m is not None:
                t = a + j + 5 + struct.unpack_from('<i', b, j + 1)[0]
                cand[a] = (size, 'adjust this by %+d (0x%x), then call %s' % (m, m & 0xFFFFFFFF, name(t)),
                           'adjustor thunk (%s ecx, 0x%x; jmp 0x%x)' % ('add' if b[1] == 0xC1 else 'sub', abs(m), t))

    calls, imms, words = {}, {}, {}
    for i in range(len(text) - 5):
        c = text[i]
        if c in (0xE8, 0xE9):
            t = tva + i + 5 + struct.unpack_from('<i', text, i + 1)[0]
            if t in cand:
                calls[t] = calls.get(t, 0) + 1
        if c == 0x68 or 0xB8 <= c <= 0xBF:
            t = struct.unpack_from('<I', text, i + 1)[0]
            if t in cand:
                imms[t] = imms.get(t, 0) + 1
    for s in ('.rdata', '.data'):
        va, size, raw = sec[s]
        for o in range(0, size - 3, 4):
            t = struct.unpack_from('<I', data, raw + o)[0]
            if t in cand:
                words[t] = words.get(t, 0) + 1

    rows = []
    for a in sorted(cand):
        size, repl, ev = cand[a]
        ev += '; %d callers' % calls.get(a, 0)
        if imms.get(a):
            ev += ', %d immediates' % imms[a]
        if slots.get(a):
            cls = sorted(set(slots[a]))
            ev += ', %d vtable slots (%s%s)' % (len(slots[a]), ', '.join(cls[:4]), ', ...' if len(cls) > 4 else '')
        elif words.get(a):
            ev += ', %d data words' % words[a]
        ev += '; tools/trivial.py'
        rows.append('0x%x\t%d\tthunk\t%s\t%s' % (a, size, repl, ev))
    kinds = {}
    for a in cand:
        k = cand[a][1].split(':')[0].split(' (')[0].split(' by ')[0]
        kinds[k] = kinds.get(k, 0) + 1
    if '--apply' in sys.argv:
        body = open(LIB).read().rstrip('\n').split('\n')
        head, rest = body[0], body[1:] + rows
        rest.sort(key=lambda l: int(l.split('\t')[0], 16))
        with open(LIB, 'w') as f:
            f.write('\n'.join([head] + rest) + '\n')
        print('added %d rows to ledger/library.tsv: %s' % (len(rows), kinds))
    else:
        print('\n'.join(rows))
        print('%d rows: %s' % (len(rows), kinds), file=sys.stderr)


if __name__ == '__main__':
    main()
