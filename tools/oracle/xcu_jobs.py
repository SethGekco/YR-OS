#!/usr/bin/env python3
"""Write the job list for xcu_oracle.exe: the constant and computed static
initializers of ledger/initializers.tsv, in the order of the executable's
.CRT$XCU list (0x812004), each with the globals it stores and their sizes.

  tools/oracle/xcu_jobs.py [--exe re/gamemd-spawn.exe] > re/oracle/xcu_jobs.tsv

With --ctors, the list for ctor_oracle.exe instead: the empty initializers
and the constructor ones whose global src/game/initialvalues.cpp defines as
a plain `Type name;` of a class tools/oracle/ctor_test.py can split into
members, one address per line.
"""
import argparse, csv, struct
SIZES = {'int': 4, 'double': 8, 'short': 2, 'unsigned char': 1, 'bool': 1, 'float': 4}
ap = argparse.ArgumentParser()
ap.add_argument('--exe', default='re/gamemd-spawn.exe')
ap.add_argument('--ctors', action='store_true')
CTOR_TYPES = ('DynamicVectorClass', 'ShapeButtonClass', 'Wstring', 'WideWstring')
a = ap.parse_args()
data = open(a.exe, 'rb').read()
lfanew = struct.unpack_from('<I', data, 0x3C)[0]
nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
opt = struct.unpack_from('<H', data, lfanew + 20)[0]
base = struct.unpack_from('<I', data, lfanew + 24 + 28)[0]
secs = []
for i in range(nsec):
    o = lfanew + 24 + opt + 40 * i
    vsize, va, rsize, roff = struct.unpack_from('<IIII', data, o + 8)
    secs.append((base + va, max(vsize, rsize), roff, rsize))
def read32(addr):
    for va, size, roff, rsize in secs:
        if va <= addr < va + rsize:
            return struct.unpack_from('<I', data, roff + addr - va)[0]
    raise ValueError(hex(addr))
order = []
p = 0x812004
while True:
    v = read32(p)
    if v == 0:
        break
    order.append(v)
    p += 4
rows = {}
kinds = {}
for r in csv.DictReader(open('ledger/initializers.tsv'), delimiter='\t'):
    a_ = int(r['initializer'], 16)
    kinds.setdefault(a_, set()).add(r['kind'])
    if (r['kind'] == 'constructor' and 'defined in initialvalues.cpp' in r['notes']
            and '(' not in r['name'] and r['name'].split('<')[0].split(' ')[0] in CTOR_TYPES):
        kinds[a_].add('ctor')
    if r['kind'] in ('constant', 'computed') and r['type'] in SIZES and r['global']:
        rows.setdefault(a_, []).append('%x:%d' % (int(r['global'], 16), SIZES[r['type']]))
n = 0
for a_ in order:
    k = kinds.get(a_, set())
    if a.ctors:
        if k == {'empty'} or k == {'constructor', 'ctor'}:
            print('0x%x' % a_)
            n += 1
    elif k and k <= {'constant', 'computed', 'empty'}:
        print('0x%x\t%s' % (a_, ','.join(rows.get(a_, []))))
        n += 1
import sys
print('%d entries in the list, %d jobs' % (len(order), n), file=sys.stderr)
