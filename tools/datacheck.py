#!/usr/bin/env python3
"""Compares the starting values of the converted statics with the
executable's data.

Every namespace-scope definition in src/ whose comment names its address
(`int Game::Switch16 = true;  // 0x8175B0`) and whose type is a plain
scalar (or an array of one) with a literal initializer is checked against
the bytes at that address in re/gamemd-spawn.exe: the initialized data
(.data, .rdata) as it is, the rest (.bss) as zeros. A value the start-up
initializers (.CRT$XCU) write is the generated src/game/initialvalues.*'s
business and is reported apart, as are statics the C++ initializes and
the executable leaves to code.

    tools/datacheck.py [--all]

Prints one line a mismatch: file:line, the address, the type, the C++
value and the executable's. --all also lists the definitions it could not
read (an expression, a class type).
"""
import glob
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vtables import Image  # noqa: E402

EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')

# type -> (size, struct code)
SCALARS = {
    'bool': (1, '<B'), 'char': (1, '<b'), 'signed char': (1, '<b'), 'unsigned char': (1, '<B'),
    'std::uint8_t': (1, '<B'), 'std::int8_t': (1, '<b'), 'uint8_t': (1, '<B'), 'int8_t': (1, '<b'),
    'short': (2, '<h'), 'unsigned short': (2, '<H'), 'std::int16_t': (2, '<h'), 'std::uint16_t': (2, '<H'),
    'WideChar': (2, '<H'), 'wchar_t': (2, '<H'), 'char16_t': (2, '<H'),
    'int': (4, '<i'), 'unsigned': (4, '<I'), 'unsigned int': (4, '<I'), 'long': (4, '<i'),
    'unsigned long': (4, '<I'), 'std::int32_t': (4, '<i'), 'std::uint32_t': (4, '<I'),
    'int32_t': (4, '<i'), 'uint32_t': (4, '<I'),
    'float': (4, '<f'), 'double': (8, '<d'), 'long long': (8, '<q'), 'unsigned long long': (8, '<Q'),
}

# Definitions whose storage is the executable's only in part, with why.
KNOWN = {
    0x87BF90: 'FatalText: the executable formats into 0x87BF90 unbounded, over '
              'the C runtime data from 0x87BF9C; here a buffer of its own',
}

# Plain structures of scalars: their fields in order (no padding in these).
STRUCTS = {
    'CellStruct': ['short', 'short'],
    'Point2D': ['int', 'int'],
    'CoordStruct': ['int', 'int', 'int'],
    'ColorStruct': ['unsigned char'] * 3,
    'RectangleStruct': ['int'] * 4,
    'LTRBStruct': ['int'] * 4,
}

DEFINITION = re.compile(
    r'^(?P<type>(?:const\s+|constinit\s+|static\s+|inline\s+)*[A-Za-z_][\w:]*(?:\s+(?:int|char|short|long))*(?:\s*\*+)?)'
    r'\s+(?P<name>[A-Za-z_][\w:]*)\s*(?P<dims>(?:\[[^\]]*\])*)\s*'
    r'(?:=\s*(?P<init>[^;]*?)|(?P<brace>\{[^;]*\}))?\s*;\s*//\s*(?:gamemd\s+)?0x(?P<addr>[0-9A-Fa-f]{6,8})\b')


def literal(text):
    """The value of a C++ literal, or None."""
    t = text.strip()
    if t in ('true', 'false'):
        return 1 if t == 'true' else 0
    if t in ('nullptr', 'NULL'):
        return 0
    m = re.fullmatch(r'\(?\s*(-?)\s*(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\s*\)?', t)
    if m:
        return int(m.group(2), 0) * (-1 if m.group(1) else 1)
    m = re.fullmatch(r'(-?)\s*(\d+\.\d*(?:[eE][-+]?\d+)?|\d*\.\d+(?:[eE][-+]?\d+)?|\d+[eE][-+]?\d+)[fFlL]?', t)
    if m:
        return float(m.group(2)) * (-1 if m.group(1) else 1)
    m = re.fullmatch(r"u?'(.)'", t)
    if m:
        return ord(m.group(1))
    m = re.fullmatch(r'static_cast<[\w:\s]+>\((.*)\)', t)
    if m:
        return literal(m.group(1))
    return None


def elements(init, brace):
    """The initializer's values as a list (an empty list for `{}`), or None."""
    text = brace if brace is not None else init
    if text is None:
        return []
    text = text.strip()
    if text.startswith('{'):
        inner = text[1:-1].replace('{', '').replace('}', '').strip() if text.endswith('}') else None
        if inner is None:
            return None
        if inner == '':
            return []
        out = []
        for part in inner.split(','):
            if part.strip() == '':
                continue
            v = literal(part)
            if v is None:
                return None
            out.append(v)
        return out
    v = literal(text)
    return None if v is None else [v]


def dimension(dims):
    count = 1
    for d in re.findall(r'\[([^\]]*)\]', dims):
        n = literal(d)
        if n is None or not isinstance(n, int):
            return None
        count *= n
    return count


def generated_addresses():
    """Addresses the generated initial values (the start-up code) set."""
    out = set()
    for path in glob.glob(os.path.join(ROOT, 'src', 'game', 'initialvalues*')):
        for line in open(path, errors='replace'):
            for m in re.finditer(r'(?:gamemd|//)\s+0x([0-9a-fA-F]{6})\b', line):
                out.add(int(m.group(1), 16))
    return out


def main():
    show_all = '--all' in sys.argv
    img = Image(EXE)
    generated = generated_addresses()
    checked = mismatched = 0
    skipped = []
    for path in sorted(glob.glob(os.path.join(ROOT, 'src', '**', '*.cpp'), recursive=True)):
        rel = os.path.relpath(path, ROOT)
        for number, line in enumerate(open(path, errors='replace'), 1):
            if line[:1].isspace() or line.startswith(('//', '#', 'return', 'case')):
                continue
            m = DEFINITION.match(line)
            if not m:
                continue
            addr = int(m.group('addr'), 16)
            if img.section_of(addr) is None or addr < 0x7E0000:
                continue
            if addr in KNOWN:
                if show_all:
                    skipped.append('%s:%d: 0x%X (known: %s)' % (rel, number, addr, KNOWN[addr]))
                continue
            kind = re.sub(r'\b(const|constinit|static|inline)\s+', '', m.group('type')).strip()
            if kind.endswith('*'):
                fields = [(4, '<I')]
            elif kind in SCALARS:
                fields = [SCALARS[kind]]
            elif kind in STRUCTS:
                fields = [SCALARS[f] for f in STRUCTS[kind]]
            else:
                if show_all:
                    skipped.append('%s:%d: 0x%X %s (type)' % (rel, number, addr, kind))
                continue
            count = dimension(m.group('dims'))
            values = elements(m.group('init'), m.group('brace'))
            if count is not None:
                count *= len(fields)
            if count is None or values is None or len(values) > count:
                if show_all:
                    skipped.append('%s:%d: 0x%X %s (initializer)' % (rel, number, addr, kind))
                continue
            values = values + [0] * (count - len(values))
            step = sum(size for size, _ in fields)
            for i, want in enumerate(values):
                size, code = fields[i % len(fields)]
                at = addr + (i // len(fields)) * step + sum(f[0] for f in fields[:i % len(fields)])
                o = img.offset(at)
                raw = img.data[o:o + size] if o is not None else bytes(size)
                if len(raw) < size:
                    raw = raw + bytes(size - len(raw))
                have, = struct.unpack(code, raw)
                if code in ('<f', '<d'):
                    same = have == float(want) or (have != have and want != want)
                elif isinstance(want, float):
                    same = False
                else:
                    same = (want - have) % (1 << (8 * size)) == 0
                checked += 1
                if not same:
                    mismatched += 1
                    where = 'start-up code' if addr in generated else ('.bss' if o is None else img.section_of(at)['name'])
                    print('%s:%d: 0x%X%s %s %s = %r, executable %r (%s)' % (
                        rel, number, at, '' if count == 1 else ' [%d]' % i, kind, m.group('name'), want, have, where))
                    break
    print('%d values checked, %d definitions differ' % (checked, mismatched), file=sys.stderr)
    for s in skipped:
        print('skipped ' + s)


if __name__ == '__main__':
    main()
