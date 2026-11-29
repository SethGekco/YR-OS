#!/usr/bin/env python3
"""Seed the code between the ledger's functions that no analysis made a function of.

  tools/gapseeds.py [--list | --report]
      appends the new seeds to re/seeds.tsv (README: "Code between the
      functions"); --list prints "address<TAB>reason<TAB>gap start<TAB>gap
      bytes" instead; --report writes ledger/gaps.tsv and ledger/GAPS.md, the
      runs that still hold more than padding once no seeds are left

A gap is a run of .text bytes inside no range of a function of
re/decomp/decompile-index.json (a function's ranges, not its address and
size: a function's chunks sit elsewhere, often after the next function). MSVC
pads between functions with 0x90 or 0xCC and starts each function on a 16-byte
boundary, so a gap that holds more than padding holds code the first passes
missed (dialog procedures reached only through a pointer pushed as an
immediate, dead code, functions reached only from such code) or data in
.text (switch tables after their function). A candidate start is a 16-byte
aligned address inside a gap whose byte is not padding and that is either
  ref      the target of a pointer: the immediate of a `push imm32` (68) or
           `mov reg, imm32` (B8 to BF) in .text, or an aligned word in
           .rdata/.data equal to the address (words in .text are not read:
           switch tables there point into the middle of functions), or
  start    the first byte of the gap after its padding (the next function
           right after the previous one), or
  ret      the first byte after a `ret` (C3, or C2 and two bytes) and at
           least one byte of padding, when no jump in .text targets it (a
           loop head after a return block is a jump target),
and whose first four bytes are not an address in .text: MSVC puts a
function's switch tables after its code, and Ghidra disassembles a seeded
table as a function of garbage.
Padding alone inside a gap is not used: MSVC pads loop heads inside a
function with 0x90 too, and a seed there would split the function. Ghidra
follows calls from each seeded function, so the functions they reach are
found as well; rerun this tool after the ledger has the new functions to seed
the next starts of a gap. Data in .text right after a function is mostly
unaligned and unreferenced, so it is rarely seeded; the agents still judge
each new function (code, or a table to declare as data). The seed file stays
cumulative: existing lines are kept.

What no rule seeds is mostly code of a known function that Ghidra did not
put in its ranges: the cases of a switch whose jump table it did not follow
(they follow the function, as after CellClass::CollectCrate 0x481A00), a
block laid out after the function's last `ret`. The report lists each run
with the function that ends where it starts, so its converter can check
that the conversion has the code.
"""
import csv
import datetime
import json
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
SEEDS = os.path.join(ROOT, 're', 'seeds.tsv')
FILLER = (0x90, 0xCC)


def sections(data):
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    opt = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    out = {}
    for i in range(count):
        o = pe + 24 + opt + 40 * i
        name = data[o:o + 8].rstrip(b'\0').decode()
        vsize, va, rsize, raw = struct.unpack_from('<IIII', data, o + 8)
        out[name] = (base + va, min(vsize, rsize), raw)
    return out


def report(gaps, at, covered):
    """ledger/gaps.tsv: every run that holds more than padding, with the
    function whose range ends where it starts; ledger/GAPS.md: the counts."""
    names = {}
    with open(os.path.join(ROOT, 'ledger', 'functions.tsv')) as f:
        for r in csv.DictReader(f, delimiter='\t'):
            names[int(r['address'], 16)] = (r['name'], r['status'])
    ends = {}
    with open(os.path.join(ROOT, 're', 'decomp', 'decompile-index.json')) as f:
        for e in json.load(f)['functions']:
            if ':' in e['address'] or not e.get('body'):
                continue
            for r in e['body'].get('ranges', []):
                ends.setdefault(int(r['end'], 16) + 1, int(e['address'], 16))
    rows = []
    for g0, g1 in gaps:
        n = sum(1 for x in range(g0, g1) if at(x) not in FILLER)
        if not n:
            continue
        owner = ends.get(g0)
        name, status = names.get(owner, ('', '')) if owner is not None else ('', '')
        rows.append((g0, g1, n, owner, name, status))
    with open(os.path.join(ROOT, 'ledger', 'gaps.tsv'), 'w') as f:
        f.write('start\tend\tbytes\tafter\tname\tstatus\n')
        for g0, g1, n, owner, name, status in rows:
            f.write('0x%x\t0x%x\t%d\t%s\t%s\t%s\n' % (g0, g1, n, '0x%x' % owner if owner is not None
                                                     else '', name, status))
    total = sum(r[2] for r in rows)
    after_done = sum(r[2] for r in rows if r[5] in ('converted', 'verified'))
    with open(os.path.join(ROOT, 'ledger', 'GAPS.md'), 'w') as f:
        f.write('# Code between the functions\n\nGenerated by `tools/gapseeds.py --report`; do not edit.\n\n'
                'Runs of `.text` inside no function\'s ranges that hold more than padding, once '
                '`tools/gapseeds.py` seeds nothing more: %d runs, %d bytes; %d bytes of them follow a '
                'converted or verified function. Most are switch cases and blocks of the function that '
                'ends where the run starts (`ledger/gaps.tsv`, column `after`), which its conversion '
                'must contain; the rest is data in `.text`.\n\n| Run | Bytes | After |\n|---|---:|---|\n'
                % (len(rows), total, after_done))
        for g0, g1, n, owner, name, status in sorted(rows, key=lambda r: -r[2])[:40]:
            f.write('| 0x%x to 0x%x | %d | %s |\n' % (g0, g1 - 1, n, '0x%X %s (%s)' % (owner, name, status)
                                                    if owner is not None else ''))
    print('%d runs, %d bytes (%d after converted functions): ledger/gaps.tsv, ledger/GAPS.md'
          % (len(rows), total, after_done))


def main():
    data = open(EXE, 'rb').read()
    sec = sections(data)
    tva, tsize, traw = sec['.text']

    def at(a):
        return data[traw + a - tva]

    covered = []
    with open(os.path.join(ROOT, 're', 'decomp', 'decompile-index.json')) as f:
        for e in json.load(f)['functions']:
            if ':' in e['address'] or not e.get('body'):
                continue
            for r in e['body'].get('ranges', []):
                covered.append((int(r['start'], 16), int(r['end'], 16) + 1))
    covered.sort()
    gaps = []
    end = tva
    for a, b in covered:
        if a > end:
            gaps.append((end, a))
        end = max(end, b)
    if end < tva + tsize:
        gaps.append((end, tva + tsize))
    ingap = {}
    for g0, g1 in gaps:
        for a in range((g0 + 15) & ~15, g1, 16):
            ingap[a] = (g0, g1)

    refs = set()
    text = data[traw:traw + tsize]
    for i in range(1, len(text) - 3):
        if text[i - 1] == 0x68 or 0xB8 <= text[i - 1] <= 0xBF:
            v = struct.unpack_from('<I', text, i)[0]
            if v in ingap:
                refs.add(v)
    for name in ('.rdata', '.data'):
        if name in sec:
            va, size, raw = sec[name]
            for i in range(0, size - 3, 4):
                v = struct.unpack_from('<I', data, raw + i)[0]
                if v in ingap:
                    refs.add(v)

    targets = set()
    for i in range(len(text) - 5):
        b = text[i]
        if b == 0xE9:
            targets.add(tva + i + 5 + struct.unpack_from('<i', text, i + 1)[0])
        elif b == 0xEB or 0x70 <= b <= 0x7F:
            targets.add(tva + i + 2 + struct.unpack_from('<b', text, i + 1)[0])
        elif b == 0x0F and 0x80 <= text[i + 1] <= 0x8F:
            targets.add(tva + i + 6 + struct.unpack_from('<i', text, i + 2)[0])

    def after_ret(a, g0):
        x = a - 1
        while x >= g0 and at(x) in FILLER:
            x -= 1
        if x == a - 1 or a in targets:
            return False
        return at(x) == 0xC3 or (x - 2 >= tva and at(x - 2) == 0xC2)

    def table(a):
        return a + 4 <= tva + tsize and tva <= struct.unpack_from('<I', text, a - tva)[0] < tva + tsize

    seeds = {}
    for a, (g0, g1) in sorted(ingap.items()):
        if at(a) in FILLER or table(a):
            continue
        if a in refs:
            seeds[a] = 'ref'
        elif all(at(x) in FILLER for x in range(g0, a)):
            seeds[a] = 'start'
        elif after_ret(a, g0):
            seeds[a] = 'ret'

    if '--report' in sys.argv:
        report(gaps, at, covered)
        return

    existing = set()
    lines = []
    if os.path.exists(SEEDS):
        lines = open(SEEDS).read().splitlines()
        for line in lines:
            if line and not line.startswith('#'):
                existing.add(int(line.split('\t')[0], 16))
    new = {a: r for a, r in seeds.items() if a not in existing}
    if '--list' in sys.argv:
        for a, r in sorted(new.items()):
            g0, g1 = ingap[a]
            print('0x%x\t%s\t0x%x\t%d' % (a, r, g0, g1 - g0))
        return
    count = {k: sum(1 for r in new.values() if r == k) for k in ('ref', 'start', 'ret')}
    lines.append('# %s gaps: %d addresses from tools/gapseeds.py, 16-byte aligned starts inside no '
                 'function (%d referenced as pointers, %d first after the padding of a gap, %d after '
                 'a ret and padding)' % (datetime.date.today().isoformat(), len(new), count['ref'],
                                         count['start'], count['ret']))
    for a in sorted(new):
        lines.append('0x%x\tfunction' % a)
    with open(SEEDS, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print('%d gaps; %d new seeds (%d ref, %d start, %d ret); %d already seeded' %
          (len(gaps), len(new), count['ref'], count['start'], count['ret'], len(seeds) - len(new)))


if __name__ == '__main__':
    main()
