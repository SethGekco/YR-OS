#!/usr/bin/env python3
"""List the executable's vtables from its RTTI: for each class, the vtable
the object holds at each offset (one per base with a vtable of its own).

  tools/oracle/match/rtti.py [--exe re/gamemd-spawn.exe] [CLASS...]

Prints `CLASS<TAB>OFFSET<TAB>VTABLE<TAB>SLOTS` (hex), the whole list when
no class is named. MSVC's /GR data: the word before each vtable points to
its Complete Object Locator {signature, offset of this vtable in the
object, constructor displacement, TypeDescriptor *, hierarchy *}; the
TypeDescriptor holds the decorated name `.?AVName@@`. SLOTS counts the
words up to the next vtable's locator that point into code.
"""
import argparse, struct, sys


def load(path):
    data = open(path, 'rb').read()
    lfanew = struct.unpack_from('<I', data, 0x3C)[0]
    nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
    opt = struct.unpack_from('<H', data, lfanew + 20)[0]
    base = struct.unpack_from('<I', data, lfanew + 24 + 28)[0]
    secs = []
    for i in range(nsec):
        o = lfanew + 24 + opt + 40 * i
        name = data[o:o + 8].rstrip(b'\0').decode('latin-1')
        vsize, va, rsize, roff, = struct.unpack_from('<IIII', data, o + 8)
        chars = struct.unpack_from('<I', data, o + 36)[0]
        secs.append((name, base + va, vsize, roff, rsize, chars))
    return data, secs


class Image:
    def __init__(self, path):
        self.data, self.secs = load(path)

    def section(self, addr):
        for s in self.secs:
            if s[1] <= addr < s[1] + max(s[2], s[4]):
                return s
        return None

    def word(self, addr):
        s = self.section(addr)
        if not s or addr - s[1] + 4 > s[4]:
            return None
        return struct.unpack_from('<I', self.data, s[3] + addr - s[1])[0]

    def cstr(self, addr):
        s = self.section(addr)
        o = s[3] + addr - s[1]
        end = self.data.index(b'\0', o)
        return self.data[o:end].decode('latin-1')

    def is_code(self, addr):
        s = self.section(addr)
        return bool(s) and bool(s[5] & 0x20000000)  # IMAGE_SCN_MEM_EXECUTE


def demangle(name):
    # .?AVHouseClass@@ -> HouseClass; .?AV?$DynamicVectorClass@PAVX@@@@ kept as is
    if name.startswith('.?AV') or name.startswith('.?AU'):
        inner = name[4:]
        if inner.endswith('@@') and '@' not in inner[:-2]:
            return inner[:-2]
    return name


# MSVC's codes for the built-in types, spelled as GCC prints them.
BUILTIN = {'C': 'signed char', 'D': 'char', 'E': 'unsigned char', 'F': 'short int', 'G': 'short unsigned int',
           'H': 'int', 'I': 'unsigned int', 'J': 'long int', 'K': 'long unsigned int', 'M': 'float', 'N': 'double',
           'O': 'long double', 'X': 'void', '_N': 'bool', '_W': 'wchar_t', '_J': 'long long int',
           '_K': 'long long unsigned int'}


def cpp_name(tname):
    """A TypeDescriptor name in C++ as GCC's __PRETTY_FUNCTION__ prints it:
    .?AV?$DynamicVectorClass@PAUBuildChoiceClass@HouseClass@@@@ ->
    DynamicVectorClass<HouseClass::BuildChoiceClass*>. None for what this
    does not read (back references)."""
    def number(i):
        neg = s[i] == '?'
        i += neg
        if s[i].isdigit():
            return (-1 if neg else 1) * (int(s[i]) + 1), i + 1
        v = 0
        while s[i] != '@':
            v = v * 16 + ord(s[i]) - ord('A')
            i += 1
        return (-v if neg else v), i + 1

    def name(i):
        parts = []
        while s[i] != '@':
            if s.startswith('?$', i):
                j = s.index('@', i)
                base = s[i + 2:j]
                i = j + 1
                args = []
                while s[i] != '@':
                    if s.startswith('$0', i):
                        v, i = number(i + 2)
                        args.append(str(v))
                    else:
                        t, i = typ(i)
                        args.append(t)
                i += 1
                parts.append('%s<%s>' % (base, ', '.join(args)))
            elif s[i].isdigit():
                raise ValueError('back reference')
            else:
                j = s.index('@', i)
                parts.append(s[i:j])
                i = j + 1
        return '::'.join(reversed(parts)), i + 1

    def typ(i):
        if s[i] in 'PQ' and s[i + 1] in 'AB':
            const = s[i + 1] == 'B'
            t, i = typ(i + 2)
            return ('const ' if const else '') + t + '*', i
        if s[i] in 'VUT':
            return name(i + 1)
        if s.startswith('W4', i):
            return name(i + 2)
        for code in (s[i:i + 2], s[i]):
            if code in BUILTIN:
                return BUILTIN[code], i + len(code)
        raise ValueError('type code ' + s[i:i + 4])

    s = tname
    if not s.startswith('.?A') or s[3] not in 'VU':
        return None
    try:
        out, i = name(4)
    except (ValueError, IndexError):
        return None
    return out if i == len(s) else None


def vtables(img, raw=False):
    out = []
    for name, va, vsize, roff, rsize, chars in img.secs:
        if chars & 0x20000000 or not (chars & 0x40000000):  # data sections only
            continue
        for off in range(0, rsize - 8, 4):
            col = struct.unpack_from('<I', img.data, roff + off)[0]
            first = struct.unpack_from('<I', img.data, roff + off + 4)[0]
            if not img.is_code(first):
                continue
            s = img.section(col)
            if not s or s[5] & 0x20000000:
                continue
            sig, offset, cd, td = (img.word(col), img.word(col + 4), img.word(col + 8), img.word(col + 12))
            if sig != 0 or td is None or img.section(td) is None:
                continue
            try:
                tname = img.cstr(td + 8)
            except (ValueError, TypeError):
                continue
            if not tname.startswith('.?A'):
                continue
            vt = va + off + 4
            slots = 0
            while True:
                w = img.word(vt + 4 * slots)
                if w is None or not img.is_code(w):
                    break
                slots += 1
                nxt = img.word(vt + 4 * slots)
                # stop at the next vtable's locator
                if nxt is not None and img.section(nxt) and not img.is_code(nxt) and img.word(nxt) == 0:
                    break
            out.append((tname if raw else demangle(tname), offset, vt, slots))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', default='re/gamemd-spawn.exe')
    ap.add_argument('classes', nargs='*')
    a = ap.parse_args()
    rows = vtables(Image(a.exe))
    want = set(a.classes)
    for cls, offset, vt, slots in sorted(rows):
        if not want or cls in want:
            print('%s\t0x%X\t0x%X\t%d' % (cls, offset, vt, slots))


if __name__ == '__main__':
    main()
