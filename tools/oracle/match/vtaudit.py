#!/usr/bin/env python3
"""Missing or extra overrides: each class's vtable in gamemd against ours.

  tools/oracle/match/vtaudit.py OURS BRIDGES [CLASS...]

OURS is a 32-bit build with symbols (build-win32/app/openyr.exe, or a
match.dll), BRIDGES a match build's bridges.gen.h (its executable vtables,
from the RTTI). For every class both have, each executable slot's function
is named by the ledger; the slot's method name is the one the first class
up the executable's own hierarchy (its RTTI base class array) that fills
the slot gives it. Our class's function of that method name (from our
vtable, any position: GCC's two destructor entries and our extra virtuals
move the slots) must belong to the class the ledger names for the
executable's slot. A slot whose owners differ is printed: an override the
executable has and we lack (12-09: CellClass slot 20, IsOnFloor, is
Tile_Is_NotWater there, and our cells answered AbstractClass's false), or
one we have that it lacks.

Not differences: a ledger name for a function the linker shared between
classes (LocomotionClass slots named AbstractClass::Size), a thunk the
ledger names for the derived class (IPXConnClass::Init), the vector
templates' spelling (VectorClass<T> against VectorClass<int>), and a
forwarding override of ours (AircraftClass::Limbo calls FootClass's).
`--unmapped` also lists the slots whose method name ours does not use
(abstract classes, names that differ from the ledger's).
"""
import argparse
import collections
import re
import struct
import subprocess


def reader(path):
    data = open(path, 'rb').read()
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    optional = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    sections = [struct.unpack_from('<8sIIII', data, pe + 24 + optional + i * 40) for i in range(count)]
    text = [(base + va, base + va + vsize) for name, vsize, va, size, raw in sections
            if name.rstrip(b'\0') == b'.text']

    def word(address):
        rva = address - base
        for name, vsize, va, size, raw in sections:
            if va <= rva < va + size:
                return struct.unpack_from('<I', data, raw + rva - va)[0]
        return None

    def text_at(address):
        rva = address - base
        for name, vsize, va, size, raw in sections:
            if va <= rva < va + size:
                start = raw + rva - va
                return data[start:data.index(b'\0', start)].decode('latin1')
        return None

    def is_code(value):
        return value is not None and any(low <= value < high for low, high in text)

    return word, is_code, text_at


def split(name):
    """(owner, method) of a qualified name, without its parameters."""
    name = re.sub(r'\s*\(\?\)\s*$', '', name)
    bare = re.sub(r'\(.*', '', name)
    if '::' not in bare:
        return None, bare
    owner, method = bare.rsplit('::', 1)
    return owner, method


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('ours')
    parser.add_argument('bridges')
    parser.add_argument('classes', nargs='*')
    parser.add_argument('--exe', default='re/gamemd-spawn.exe')
    parser.add_argument('--ledger', default='ledger/functions.tsv')
    parser.add_argument('--unmapped', action='store_true')
    args = parser.parse_args()

    exe_word, exe_code, exe_text = reader(args.exe)
    our_word, our_code, _ = reader(args.ours)
    names = {}
    for line in open(args.ledger):
        parts = line.split('\t')
        if parts[0].startswith('0x'):
            names[int(parts[0], 16)] = parts[2]
    vtables = {}
    for line in open(args.bridges):
        m = re.match(r'\s*\{"(\w+)", 0x0, (0x[0-9A-F]+)\},', line)
        if m:
            vtables[m.group(1)] = int(m.group(2), 16)
    symbols = collections.defaultdict(list)
    our_vtables = {}
    listing = subprocess.run(['i686-w64-mingw32-nm', '-C', args.ours], capture_output=True, text=True,
                             check=True).stdout
    for line in listing.splitlines():
        try:
            address = int(line[:8], 16)
        except ValueError:
            continue
        kind, name = line[9], line[11:]
        if name.startswith('vtable for '):
            our_vtables[name[11:]] = address
        elif kind in 'Tt' and not name.startswith('.'):
            symbols[address].append(name)

    def exe_slots(vtable):
        out = []
        while exe_code(exe_word(vtable)):
            out.append(exe_word(vtable))
            vtable += 4
        return out

    def hierarchy(cls):
        """The class and its bases with vtables, the class first."""
        locator = exe_word(vtables[cls] - 4)
        descriptor = exe_word(locator + 0x10)
        count, array = exe_word(descriptor + 8), exe_word(descriptor + 0xC)
        out = []
        for i in range(count):
            type_name = exe_text(exe_word(exe_word(array + 4 * i)) + 8) or ''
            m = re.match(r'\.\?AV(\w+)@@', type_name)
            if m and m.group(1) in vtables:
                out.append(m.group(1))
        return out

    def our_methods(cls):
        out = collections.defaultdict(set)
        entry = our_vtables[cls] + 8  # past offset-to-top and the type info
        while our_code(our_word(entry)):
            for name in symbols.get(our_word(entry), []):
                owner, method = split(name)
                if owner and not method.startswith('~'):
                    out[method].add(owner)
            entry += 4
        return out

    slots_of = {}
    compared = flagged = 0
    for cls in sorted(vtables):
        if (args.classes and cls not in args.classes) or cls not in our_vtables:
            continue
        compared += 1
        chain = hierarchy(cls)
        ours = our_methods(cls)
        lines = []
        for slot, function in enumerate(exe_slots(vtables[cls])):
            name = names.get(function)
            if not name:
                continue
            owner, method = split(name)
            if owner is None or method.startswith('~'):
                continue
            canonical = None
            for ancestor in reversed(chain):  # the root first
                theirs = slots_of.setdefault(ancestor, exe_slots(vtables[ancestor]))
                if slot < len(theirs) and names.get(theirs[slot]):
                    a_owner, a_method = split(names[theirs[slot]])
                    if a_method and not a_method.startswith('~') and 'purecall' not in names[theirs[slot]]:
                        canonical = a_method
                        break
            if canonical is None:
                continue
            if canonical not in ours and method not in ours:
                if args.unmapped:
                    lines.append(f'  slot {slot:3} {name[:70]}: no {canonical} of ours')
                continue
            owners = ours.get(canonical, set()) | ours.get(method, set())
            if owner not in owners:
                lines.append(f'  slot {slot:3} the executable {name[:70]}; ours {", ".join(sorted(owners))}')
        if lines:
            flagged += 1
            print(f'{cls} ({" < ".join(chain)})')
            print('\n'.join(lines))
    print(f'{compared} classes compared, {flagged} with slots to look at')


if __name__ == '__main__':
    main()
