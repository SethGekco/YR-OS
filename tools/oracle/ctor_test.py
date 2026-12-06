#!/usr/bin/env python3
"""Turn ctor_oracle.exe's dump into tests/w27b_ctors_oracle_test.cpp.

  tools/oracle/ctor_test.py re/oracle/ctor.tsv [--exe re/gamemd-spawn.exe]

The dump lists every byte of the executable's writable sections each
constructor or empty static initializer changed. Each constructor must have
changed only its own global and the atexit table's ends (0xB78BBC-0xB78BC3),
the function it registered being the destructor ledger/initializers.tsv
names; each empty one nothing. The global's bytes
after the run (the executable's initial bytes there, the changed ones laid
over them) are split into the members of its C++ class by the `// +0xNN`
comments of the class's headers; the test checks each member of the C++
global against them (a pointer only against null; the vtable is the C++
compiler's and is not compared). Anything else is a generation error.
"""
import argparse, csv, re, struct, sys

ONEXIT = (0xB78BBC, 0xB78BC4)  # __onexitend, __onexitbegin
HEADERS = {
    'DynamicVectorClass': ['src/runtime/vectorclass.h'],
    'ShapeButtonClass': ['src/runtime/linkclass.h', 'src/ui/gadgetclass.h', 'src/ui/controlclass.h',
                         'src/ui/toggleclass.h', 'src/ui/shapebuttonclass.h'],
    'Wstring': ['src/runtime/wstring.h'],
    'WideWstring': ['src/runtime/wstring.h'],
}
SIZES = {'DynamicVectorClass': 0x18, 'ShapeButtonClass': 0x60, 'Wstring': 4, 'WideWstring': 4}
SCALAR = {'int': 4, 'unsigned': 4, 'bool': 1, 'short': 2, 'char': 1}

ap = argparse.ArgumentParser()
ap.add_argument('dump')
ap.add_argument('--exe', default='re/gamemd-spawn.exe')
ap.add_argument('--out', default='tests/w27b_ctors_oracle_test.cpp')
a = ap.parse_args()

exe = open(a.exe, 'rb').read()
lf = struct.unpack_from('<I', exe, 0x3C)[0]
ns = struct.unpack_from('<H', exe, lf + 6)[0]
op = struct.unpack_from('<H', exe, lf + 20)[0]
secs = []
for i in range(ns):
    o = lf + 24 + op + 40 * i
    vs, va, rs, ro = struct.unpack_from('<IIII', exe, o + 8)
    secs.append((0x400000 + va, rs, ro))
def initial(addr):
    for va, rs, ro in secs:
        if va <= addr < va + rs:
            return exe[ro + addr - va]
    return 0


def members(kind):
    """(offset, size, C++ expression, is_pointer) from the headers' comments."""
    out = []
    for h in HEADERS[kind]:
        text = open(h).read()
        if kind == 'Wstring':  # the first class of the file is Wstring
            text = text[:text.index('class WideWstring\n')]
        if kind == 'WideWstring':
            text = text[text.index('class WideWstring\n'):]
        if kind == 'DynamicVectorClass':  # VectorClass and DynamicVectorClass only
            text = text[:text.index('class CounterClass')]
        for m in re.finditer(r'^\t([A-Za-z_][\w:<>]*(?:\s*\*)?)\s+(\w+)(?:\s*=[^;]*)?;\s*//\s*\+0x([0-9A-Fa-f]+)', text, re.M):
            typ, name, off = m.group(1).strip(), m.group(2), int(m.group(3), 16)
            if typ.endswith('*') or typ == 'WideChar *':
                out.append((off, 4, name, True))
            elif typ == 'Point2D':
                out += [(off, 4, name + '.X', False), (off + 4, 4, name + '.Y', False)]
            elif typ in SCALAR:
                out.append((off, SCALAR[typ], name, 'u' if typ == 'unsigned' else False))
            else:
                sys.exit('%s: member %s of type %s not handled' % (h, name, typ))
    if not out:
        sys.exit('%s: no members with offset comments' % kind)
    seen = sorted(out)
    for x, y in zip(seen, seen[1:]):
        if x[0] + x[1] > y[0]:
            sys.exit('%s: members %s and %s overlap' % (kind, x[2], y[2]))
    return seen


inits = {}
for r in csv.DictReader(open('ledger/initializers.tsv'), delimiter='\t'):
    inits[int(r['initializer'], 16)] = r

jobs, writes, faults, atexits = [], {}, [], {}
for line in open(a.dump):
    f = line.rstrip('\n').split('\t')
    if f[0] == 'START':
        continue
    addr = int(f[0], 16)
    if f[1] == 'WROTE':
        writes.setdefault(addr, []).append((int(f[2], 16), bytes.fromhex(f[3])))
    elif f[1] == 'ATEXIT':
        atexits[addr] = int(f[2], 16)
    elif f[1] == 'DONE':
        jobs.append(addr)
    elif f[1] == 'FAULT':
        faults.append(addr)
if faults:
    sys.exit('faulted: ' + ' '.join(hex(x) for x in faults))

layouts = {k: members(k) for k in HEADERS}
empty, ctors, errors = [], [], []
for addr in jobs:
    r = inits[addr]
    w = writes.get(addr, [])
    if r['kind'] == 'empty':
        if w or addr in atexits:
            errors.append('0x%x is empty but wrote %d runs' % (addr, len(w)))
        empty.append(addr)
        continue
    g = int(r['global'], 16)
    decl = r['name']
    m = re.match(r'(\w+)(?:<.*>)?\s+(\w+)$', decl)
    kind, cname = m.group(1), m.group(2)
    size = SIZES[kind]
    obj = bytearray(initial(g + i) for i in range(size))
    for start, data in w:
        if ONEXIT[0] <= start and start + len(data) <= ONEXIT[1]:
            continue
        if not (g <= start and start + len(data) <= g + size):
            errors.append('0x%x wrote 0x%x (%d bytes) outside its global 0x%x' % (addr, start, len(data), g))
            continue
        obj[start - g:start - g + len(data)] = data
    dtor = re.search(r'atexit destructor (0x[0-9a-f]+)', r['notes'])
    if not dtor or atexits.get(addr) != int(dtor.group(1), 16):
        errors.append('0x%x registered %s, the ledger says %s' % (addr, hex(atexits.get(addr, 0)), dtor and dtor.group(1)))
    virtual = kind in ('DynamicVectorClass', 'ShapeButtonClass')
    checks, covered = [], set(range(4) if virtual else ())
    vtable = struct.unpack_from('<I', obj, 0)[0] if virtual else None
    for off, sz, name, ptr in layouts[kind]:
        v = int.from_bytes(obj[off:off + sz], 'little')
        covered |= set(range(off, off + sz))
        if ptr is True:
            if v:
                errors.append('0x%x: pointer %s = 0x%x' % (addr, name, v))
            checks.append((name, 'nullptr', None))
        else:
            checks.append((name, (str(v) + (ptr or '')) if sz > 1 else ('true' if v else 'false'), v))
    for i in range(size):
        if i not in covered and obj[i]:
            errors.append('0x%x: byte +0x%x = 0x%x is in no member' % (addr, i, obj[i]))
    ctors.append((addr, g, kind, cname, vtable, checks))
if errors:
    sys.exit('\n'.join(errors))

o = []
o.append("// Generated by tools/oracle/ctor_test.py from tools/oracle/ctor_oracle.c's dump; do not edit.")
o.append('//')
o.append("// The executable's constructor and empty static initializers whose C++")
o.append('// definitions are plain `Type name;` lines of src/game/initialvalues.cpp')
o.append('// (and the empty ones, which have none) were run under Wine after the')
o.append("// executable's own _heap_init, _mtinit and .CRT$XI initializers, and every")
o.append('// byte of its writable sections each changed was read. Each constructor')
o.append("// changed its own global and the atexit table's ends (0xB78BBC-0xB78BC3),")
o.append('// registering the destructor ledger/initializers.tsv names, nothing else;')
o.append("// each empty one changed nothing. The global's bytes after the run, split")
o.append("// into members by the headers' offset comments, are compared with the C++")
o.append("// global's members (a pointer against null; the vtable, the C++ compiler's,")
o.append('// is not compared).')
o.append('// %d constructors, %d empty initializers.' % (len(ctors), len(empty)))
o.append('')
for addr in sorted(empty + [c[0] for c in ctors]):
    o.append('// VERIFIES 0x%x' % addr)
o.append('')
o.append('#include "game/initialvalues.h"')
o.append('')
o.append('#include <cstdio>')
o.append('')
o.append('namespace {')
o.append('int Bad = 0;')
o.append('template <typename A, typename B>')
o.append('void Check(unsigned init, char const * what, A const & got, B const & want)')
o.append('{')
o.append('	if (!(got == want)) {')
o.append('		std::printf("0x%x: %s differs from the executable\'s\\n", init, what);')
o.append('		++Bad;')
o.append('	}')
o.append('}')
o.append('} // namespace')
o.append('')
o.append('// The empty initializers (a lone ret each) changed no byte:')
for i in range(0, len(empty), 6):
    o.append('// ' + ' '.join('0x%x' % x for x in empty[i:i + 6]))
o.append('')
o.append('int main()')
o.append('{')
o.append('	using namespace InitialValues;')
for addr, g, kind, cname, vtable, checks in ctors:
    o.append('	// 0x%x: %s %s at 0x%x%s' % (addr, kind, cname, g, ' (vtable 0x%x)' % vtable if vtable else ''))
    for name, want, v in checks:
        if want == 'nullptr':
            o.append('	Check(0x%x, "%s.%s", %s.%s == nullptr, true);' % (addr, cname, name, cname, name))
        else:
            o.append('	Check(0x%x, "%s.%s", %s.%s, %s);' % (addr, cname, name, cname, name, want))
o.append('	std::printf("%d constructors, %d empty initializers; %%d members differ\\n", Bad);' % (len(ctors), len(empty)))
o.append('	return Bad ? 1 : 0;')
o.append('}')
open(a.out, 'w').write('\n'.join(o) + '\n')
print('%d constructors, %d empty initializers -> %s' % (len(ctors), len(empty), a.out))
