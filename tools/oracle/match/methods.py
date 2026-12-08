#!/usr/bin/env python3
"""Generate method cases for tools/oracle/match: every converted member
function of the named classes (from ledger/functions.tsv), each run by
Match::Run_Method on a scene of bridged objects (bridge_visit.h).

  tools/oracle/match/methods.py OUT.cpp --class HouseClass[=Concrete[,Other...]] ...
      [--leaf] [--runs N] [--compile 'g++ ... -c'] [--skip FILE]

`--class X=C,O1,O2` runs X's methods on a copy of C's prototype (a C is an
X; default C = X), with O1, O2 ... in the scene for pointers to name.
Left out: constructors, destructors, operators, COM entries (they are
__stdcall with `this` on the stack), the executable's second copies of a
function ("(the IPublicHouse copy)"), and names the ledger marks with a
note, and the addresses --skip lists (`ADDRESS<TAB>why`: a method that
deletes its own object, which the scene's copies are no heap blocks for).
A --skip row `ADDRESS<TAB>+0xN<TAB>why` runs the method instead with the
executable's `this` N bytes into the object (a function of a part of the
object, which the conversion makes the whole object's method), and
`ADDRESS<TAB>args 131..16768 *<TAB>why` keeps its number arguments in
those ranges (`*`: free), for a method whose unchecked index would write
outside the object on both sides.
Each case calls our method by its qualified name (`o->Class::Name`), so
a virtual method runs as the executable's function at that address does
rather than as the concrete prototype's override.
With --compile, the file is compiled; a case line the compiler rejects
loses the qualified call (the member pointer then) and is dropped if it
still fails (a type the parameter list names but the headers do not, an
overloaded name it cannot pick), up to ten rounds; the dropped lines go
to stderr.
"""
import argparse, os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(__file__))
import abi  # noqa: E402

COM = {'QueryInterface', 'AddRef', 'Release', 'GetClassID', 'IsDirty', 'Load', 'Save', 'GetSizeMax',
       'FindConnectionPoint', 'EnumConnectionPoints', 'GetConnectionInterface', 'Advise', 'Unadvise',
       'EnumConnections', 'GetConnectionPointContainer', 'Size', 'Compute_CRC', 'WhatAmI', 'Detach'}
NAME = re.compile(r'^(?P<cls>\w+(?:::\w+)*)::(?P<meth>~?\w+)\((?P<params>[^()]*)\)\s*(?P<const>const)?\s*(?P<note>\(\?\))?\s*$')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--class', dest='classes', action='append', default=[])
    ap.add_argument('--leaf', action='store_true', help='only functions that call nothing')
    ap.add_argument('--runs', type=int, default=800)
    ap.add_argument('--compile')
    ap.add_argument('--ledger', default='ledger/functions.tsv')
    ap.add_argument('--skip')
    a = ap.parse_args()
    skip = {}
    adjust = {}  # address -> the offset of the executable's `this` in the object
    ranges = {}  # address -> the arguments' ranges ("131..16768 *")
    if a.skip:
        for row in open(a.skip):
            if row.startswith('0x'):
                address, _, why = row.rstrip('\n').partition('\t')
                if why.startswith('+0x'):
                    adjust[int(address, 16)] = int(why.split('\t')[0][1:], 16)
                elif why.startswith('args '):
                    ranges[int(address, 16)] = why.split('\t')[0][5:]
                else:
                    skip[int(address, 16)] = why
    wanted = {}
    for spec in a.classes:
        cls, _, rest = spec.partition('=')
        parts = rest.split(',') if rest else []
        wanted[cls] = (parts[0] if parts else cls, parts[1:])
    lines = []
    not_thiscall = []
    skipped = []
    for row in open(a.ledger):
        f = row.rstrip('\n').split('\t')
        if not f[0].startswith('0x') or f[3] != 'verified':
            continue
        m = NAME.match(f[2])
        if not m or m.group('cls') not in wanted:
            continue
        if a.leaf and f[5] != '0':
            continue
        meth, cls = m.group('meth'), m.group('cls')
        if meth.startswith('~') or meth == cls.split('::')[-1] or meth.startswith('operator') or meth in COM:
            continue
        params = m.group('params').strip()
        if params == 'void':
            params = ''
        if 'REFIID' in params or 'IStream' in params or '...' in params:
            continue
        concrete, others = wanted[cls]
        address = int(f[0], 16)
        if address in skip:
            skipped.append('%s: %s' % (f[2], skip[address]))
            continue
        # A method the executable calls with `this` in ECX reads ECX first;
        # one that does not (a COM entry: __stdcall, `this` on the stack) is
        # left out.
        _, seen, _, _, _ = abi.guess(address, int(f[1]))
        if seen.get('ecx') != 'read':
            not_thiscall.append(f[2])
            continue
        label = f[2].replace('\\', '\\\\').replace('"', '\\"')
        scene = ', '.join([concrete] + others)
        limits = '"%s"' % ranges[address] if address in ranges else 'nullptr'
        # the qualified call (a virtual method runs as the function at this
        # address, not as the concrete prototype's override); a line whose
        # qualified call does not compile falls back to the member pointer
        direct = ('[](auto * o, auto &&... a) -> decltype(auto) { return o->%s::%s(static_cast<decltype(a) &&>(a)...); }'
                  % (cls, meth))
        lines.append('MATCH(0x%X, "%s", %d) { Run_Method<%s>(c, 0x%X, Overload<%s>::Of(&%s::%s), %d, 0x%X, %s, %s); }'
                     % (address, label, a.runs, scene, address, params, cls, meth, a.runs, adjust.get(address, 0), limits,
                        direct))
    head = ['// Generated by tools/oracle/match/methods.py; do not edit, never commit.',
            '#include "prototypes.h"', '', 'using namespace Match;', '']
    first = len(head) + 1
    dropped = []
    for round_ in range(10):
        with open(a.out, 'w') as out:
            out.write('\n'.join(head + lines) + '\n')
        if not a.compile:
            break
        r = subprocess.run(a.compile + ' ' + a.out, shell=True, capture_output=True, text=True)
        if r.returncode == 0:
            break
        bad = set()
        for m in re.finditer(r'%s:(\d+):\d+:(?: error|   required from here)' % re.escape(a.out), r.stderr):
            n = int(m.group(1)) - first
            if 0 <= n < len(lines):
                bad.add(n)
        if not bad:
            sys.stderr.write(r.stderr[-4000:])
            sys.exit('methods.py: the file does not compile, and no case line is to blame')
        # first without the qualified call, then left out
        kept = []
        for i, l in enumerate(lines):
            if i not in bad:
                kept.append(l)
            elif ', [](auto * o' in l:
                kept.append(re.sub(r', \[\]\(auto \* o.*\); \}$', '); }', l))
            else:
                dropped.append(l)
        lines = kept
    for d in dropped:
        print('dropped: ' + d, file=sys.stderr)
    for n in not_thiscall:
        print('not thiscall (ECX not read): ' + n, file=sys.stderr)
    for n in skipped:
        print('skipped (--skip): ' + n, file=sys.stderr)
    print('%d method cases, %d dropped, %d not thiscall, %d skipped' % (len(lines), len(dropped), len(not_thiscall),
                                                                       len(skipped)), file=sys.stderr)


if __name__ == '__main__':
    main()
