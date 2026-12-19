#!/usr/bin/env python3
"""Virtual-table order: every vtable a bytematch run's objects define, slot
by slot against gamemd's (found by its RTTI), and where a class's slots
first leave the executable's.

  tools/vc6/vtables.py [--out build-vc6] [--all] [--dump NAME ...]

VC6 lays a class's new virtual functions out in their declaration order
(a name's overloads together, the last declared first), so a call
through a slot compiles to gamemd's bytes only when the header declares
the virtuals in gamemd's slot order. For each vtable this compares the
function in every slot with the executable's function there (by the
markers' addresses, as bytematch does; a slot whose function has no
marker is unknown and skipped) and prints the first slot that differs,
with the shift at which our function does sit in gamemd's table (+2: two
slots too early here). OUT/vtables.tsv holds a line per vtable: name,
object, slots, slots that agree, unknown slots, the first slot off, our
function and gamemd's there, the shift. --dump NAME lists every slot of
the vtables whose name contains NAME. Read-only: run it after
`bytematch.py run` on the same --out.
"""
import argparse
import collections
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bytematch as bm  # noqa: E402

ROOT = bm.ROOT
p = argparse.ArgumentParser(description=__doc__.split('\n')[1])
p.add_argument('--out', default=os.path.join(ROOT, 'build-vc6'))
p.add_argument('--all', action='store_true', help='every vtable that is off, not only the first 60')
p.add_argument('--dump', action='append', default=[], metavar='NAME')
args = p.parse_args()
out = os.path.abspath(args.out)
objdir = os.path.join(out, 'obj')


def dumpbin_names(names):
    """Decorated -> undecorated for the objects `names` (one dumpbin call)."""
    res = subprocess.run([bm.VC6, 'dumpbin', '/symbols'] + names, cwd=objdir, capture_output=True, text=True,
                         encoding='cp1252', errors='replace').stdout
    found = {}
    for line in res.splitlines():
        m = re.search(r'\| (\S+) \((.*)\)$', line)
        if m:
            found[m.group(1)] = m.group(2)
    return found


# The vtables each object defines (one copy of each).
tables = {}  # decorated vtable name -> (obj path, section, offset, [slot symbol names])
for f in sorted(os.listdir(objdir)):
    if not f.endswith('.obj'):
        continue
    obj = bm.Obj(os.path.join(objdir, f))
    starts = {(x['section'], x['value']) for x in obj.symbols.values() if x['name'].startswith('??_7')}
    for s in obj.symbols.values():
        name = s['name']
        if not name.startswith('??_7') or s['section'] <= 0 or name in tables:
            continue
        sec = obj.sections[s['section'] - 1]
        relocs = {va: sym for va, sym, typ in sec['relocs'] if typ == bm.DIR32}
        slots = []
        at = s['value']
        while at + 4 <= sec['size'] and at in relocs:
            slots.append(obj.symbols[relocs[at]]['name'])
            at += 4
            # the next vtable of the section starts with its locator
            if (s['section'], at) in starts:
                break
        tables[name] = (f, slots)

# Undecorated names: the vtables' and every slot's.
wanted = set(tables)
for _, slots in tables.values():
    wanted.update(slots)
by_obj = collections.defaultdict(list)
for name, (f, _) in tables.items():
    by_obj[f].append(name)
undecorated = {}
objs = sorted(by_obj)
for i in range(0, len(objs), 60):
    undecorated.update(dumpbin_names(objs[i:i + 60]))

index = bm.Index(os.path.join(out, 'index.tsv'), os.path.join(out, 'globals.tsv'))
exe = bm.Exe()
# the executable's function at each address, for the report
names_at = {}
for name, entries in index.by_name.items():
    for a, _, _ in entries:
        names_at.setdefault(a, name)

rows = []
shifts = collections.Counter()
for vt, (f, slots) in sorted(tables.items()):
    und = undecorated.get(vt, vt)
    theirs = index.data(vt, und)
    if theirs is None:
        continue
    matched = unknown = 0
    first = None
    for i, sym in enumerate(slots):
        word = exe.read(theirs + 4 * i, 4)
        if word is None:
            break
        their = struct.unpack('<I', word)[0]
        u = undecorated.get(sym, sym)
        ours = index.functions(u) if u != sym or not sym.startswith('?') else None
        if '_purecall' in sym:
            ours = None
        if not ours:
            unknown += 1
            continue
        if their in ours:
            matched += 1
            continue
        if first is None:
            # where our function sits in the executable's table
            shift = '-'
            for d in range(-6, 7):
                w = exe.read(theirs + 4 * (i + d), 4)
                if w and struct.unpack('<I', w)[0] in ours:
                    shift = '%+d' % (-d)
                    break
            first = (i, u, names_at.get(their, hex(their)), shift)
    if first:
        shifts[first[3]] += 1
    rows.append((und, f, len(slots), matched, unknown) + (first or ('', '', '', '')))
with open(os.path.join(out, 'vtables.tsv'), 'w') as w:
    for r in rows:
        w.write('\t'.join(map(str, r)) + '\n')
off = [r for r in rows if r[5] != '']
print('vtables compared: %d, all known slots agree: %d, off: %d' % (len(rows), len(rows) - len(off), len(off)))
print('shift at the first slot off:', dict(shifts.most_common()))
for r in sorted(off, key=lambda r: r[5])[:None if args.all else 60]:
    print('%-48s slot %3s (%s) ours %s | gamemd %s' % (r[0][:48], r[5], r[8], r[6][:60], r[7][:50]))

# --dump NAME: every slot of the vtables whose name contains NAME
for want in args.dump:
    for vt, (f, slots) in sorted(tables.items()):
        und = undecorated.get(vt, vt)
        if want not in und:
            continue
        theirs = index.data(vt, und)
        print('==', und, f, hex(theirs) if theirs else None)
        for i, sym in enumerate(slots + [None] * 3):
            their = struct.unpack('<I', exe.read(theirs + 4 * i, 4))[0] if theirs else 0
            u = undecorated.get(sym, sym) if sym else '-'
            ours = index.functions(u) if sym else None
            mark = '=' if ours and their in ours else ('?' if not ours else 'X')
            print('  %2d %s ours %-70s gamemd %s' % (i, mark, re.sub(r'^.*?__\w+ ', '', u)[:70], names_at.get(their, hex(their))))
