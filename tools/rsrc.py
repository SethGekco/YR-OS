#!/usr/bin/env python3
"""The executable's resources, for the Windows build (wave 28b). Not a
conversion; Python's standard library only.

  rsrc.py extract <gamemd.exe> <out.res>
      Copies the whole resource tree of the executable (every type, name
      and language, the data byte for byte) into a .res file, which the
      resource compiler (windres -J res -O coff) turns into the object
      app/CMakeLists.txt links into openyr.exe. The executable is the
      owner's copy (re/gamemd-spawn.exe); neither it nor the .res is ever
      committed.

  rsrc.py object <in.res> <out.obj>
      Turns the .res into the COFF object (a .rsrc section) the linker
      puts into openyr.exe, the bytes as they are. windres is not used:
      it decodes the resources it knows and stops at the executable's
      version resource ("unexpected version string length").

  rsrc.py compare <gamemd.exe> <openyr.exe>
      Checks that the two executables' resource directories hold the same
      types, names and languages with the same bytes. Prints what differs
      and exits 1, or prints the count and exits 0.

  rsrc.py list <exe>
      Prints the tree: type, name, language, size, code page.
"""

import struct
import sys


class PE:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        if d[:2] != b'MZ':
            raise SystemExit('%s: not an executable' % path)
        pe = struct.unpack_from('<I', d, 0x3C)[0]
        if d[pe:pe + 4] != b'PE\0\0':
            raise SystemExit('%s: no PE header' % path)
        sections = struct.unpack_from('<H', d, pe + 6)[0]
        optional_size = struct.unpack_from('<H', d, pe + 20)[0]
        optional = pe + 24
        magic = struct.unpack_from('<H', d, optional)[0]
        directories = optional + (96 if magic == 0x10B else 112)
        self.rsrc_rva, self.rsrc_size = struct.unpack_from('<II', d, directories + 2 * 8)
        self.sections = []
        table = optional + optional_size
        for i in range(sections):
            _name, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', d, table + 40 * i)
            self.sections.append((va, max(vsize, rsize), raw, rsize))

    def offset(self, rva):
        for va, size, raw, rsize in self.sections:
            if va <= rva < va + size:
                if rva - va >= rsize:
                    raise SystemExit('rva 0x%X is past the section\'s file data' % rva)
                return raw + rva - va
        raise SystemExit('rva 0x%X is in no section' % rva)

    def resources(self):
        """[(type, name, language, data, code page)] in directory order; a
        type or name is an int (an id) or a str."""
        out = []
        if self.rsrc_rva == 0:
            return out
        base = self.offset(self.rsrc_rva)
        d = self.data

        def name_of(entry):
            if entry & 0x80000000:
                at = base + (entry & 0x7FFFFFFF)
                length = struct.unpack_from('<H', d, at)[0]
                return d[at + 2:at + 2 + 2 * length].decode('utf-16-le')
            return entry & 0xFFFF

        def entries(at):
            named, ids = struct.unpack_from('<HH', d, base + at + 12)
            for i in range(named + ids):
                yield struct.unpack_from('<II', d, base + at + 16 + 8 * i)

        for type_entry, type_at in entries(0):
            if not type_at & 0x80000000:
                raise SystemExit('a type that is not a directory')
            for name_entry, name_at in entries(type_at & 0x7FFFFFFF):
                if not name_at & 0x80000000:
                    raise SystemExit('a name that is not a directory')
                for lang_entry, data_at in entries(name_at & 0x7FFFFFFF):
                    if data_at & 0x80000000:
                        raise SystemExit('a language that is a directory')
                    rva, size, codepage, _ = struct.unpack_from('<IIII', d, base + data_at)
                    at = self.offset(rva)
                    out.append((name_of(type_entry), name_of(name_entry), lang_entry & 0xFFFF,
                                d[at:at + size], codepage))
        return out


def res_id(value):
    if isinstance(value, int):
        return struct.pack('<HH', 0xFFFF, value)
    return value.encode('utf-16-le') + b'\0\0'


def pad4(blob):
    return blob + b'\0' * (-len(blob) % 4)


def extract(exe, out):
    resources = PE(exe).resources()
    blob = bytearray()
    # The empty entry a .res file starts with.
    blob += struct.pack('<II', 0, 0x20) + res_id(0) + res_id(0) + struct.pack('<IHHII', 0, 0, 0, 0, 0)
    for rtype, name, lang, data, _codepage in resources:
        names = pad4(res_id(rtype) + res_id(name))
        # DataVersion, MemoryFlags (MOVEABLE | PURE | DISCARDABLE, which
        # nothing reads), LanguageId, Version, Characteristics.
        tail = struct.pack('<IHHII', 0, 0x1030, lang, 0, 0)
        header = struct.pack('<II', len(data), 8 + len(names) + len(tail)) + names + tail
        blob += header + pad4(data)
    with open(out, 'wb') as f:
        f.write(blob)
    print('rsrc.py: %d resources of %s into %s' % (len(resources), exe, out))


def read_res(path):
    """[(type, name, language, data)] of a .res file, in its order."""
    with open(path, 'rb') as f:
        d = f.read()
    out = []
    at = 0

    def ident(at):
        if struct.unpack_from('<H', d, at)[0] == 0xFFFF:
            return struct.unpack_from('<H', d, at + 2)[0], at + 4
        end = at
        while struct.unpack_from('<H', d, end)[0] != 0:
            end += 2
        return d[at:end].decode('utf-16-le'), end + 2

    while at + 8 <= len(d):
        size, header = struct.unpack_from('<II', d, at)
        rtype, nxt = ident(at + 8)
        name, nxt = ident(nxt)
        nxt += -(nxt - at) % 4
        _version, _flags, lang = struct.unpack_from('<IHH', d, nxt)
        if not (size == 0 and rtype == 0 and name == 0):
            out.append((rtype, name, lang, d[at + header:at + header + size]))
        at += header + size + (-size % 4)
    return out


def section(resources):
    """The .rsrc section's bytes and the offsets of its RVA fields: the
    directory tables (root, types, names), the data entries, the strings,
    then the data, as the resource compiler lays them out."""
    tree = {}
    for rtype, name, lang, data in resources:
        tree.setdefault(rtype, {}).setdefault(name, []).append((lang, data))

    def ordered(keys):
        # Named entries first, then ids, each ascending (the order the
        # loader's search expects).
        named = sorted((k for k in keys if isinstance(k, str)), key=lambda k: k.upper())
        ids = sorted(k for k in keys if isinstance(k, int))
        return named + ids

    def directory_size(count):
        return 16 + 8 * count

    types = ordered(tree)
    offset = directory_size(len(types))
    type_at = {}
    for t in types:
        type_at[t] = offset
        offset += directory_size(len(tree[t]))
    name_at = {}
    for t in types:
        for n in ordered(tree[t]):
            name_at[(t, n)] = offset
            offset += directory_size(len(tree[t][n]))
    entry_at = {}
    for t in types:
        for n in ordered(tree[t]):
            for lang, _data in sorted(tree[t][n], key=lambda e: e[0]):
                entry_at[(t, n, lang)] = offset
                offset += 16
    string_at = {}
    strings = bytearray()
    for t in types:
        for k in [t] + ordered(tree[t]):
            if isinstance(k, str) and k not in string_at:
                string_at[k] = offset + len(strings)
                strings += struct.pack('<H', len(k)) + k.encode('utf-16-le')
    offset += len(strings)
    offset += -offset % 8
    data_at = {}
    blobs = bytearray()
    for t in types:
        for n in ordered(tree[t]):
            for lang, data in sorted(tree[t][n], key=lambda e: e[0]):
                data_at[(t, n, lang)] = offset + len(blobs)
                blobs += data + b'\0' * (-len(data) % 8)
    out = bytearray(offset)

    def directory(at, keys, target):
        named = sum(1 for k in keys if isinstance(k, str))
        struct.pack_into('<IIHHHH', out, at, 0, 0, 0, 0, named, len(keys) - named)
        for i, k in enumerate(keys):
            ident = (0x80000000 | string_at[k]) if isinstance(k, str) else k
            struct.pack_into('<II', out, at + 16 + 8 * i, ident, target(k))

    directory(0, types, lambda t: 0x80000000 | type_at[t])
    relocations = []
    for t in types:
        names = ordered(tree[t])
        directory(type_at[t], names, lambda n: 0x80000000 | name_at[(t, n)])
        for n in names:
            langs = sorted(lang for lang, _ in tree[t][n])
            directory(name_at[(t, n)], langs, lambda lang: entry_at[(t, n, lang)])
            for lang, data in tree[t][n]:
                at = entry_at[(t, n, lang)]
                struct.pack_into('<IIII', out, at, data_at[(t, n, lang)], len(data), 0, 0)
                relocations.append(at)
    first_string = min(string_at.values()) if string_at else offset
    out[first_string:first_string + len(strings)] = strings
    return bytes(out) + bytes(blobs), sorted(relocations)


def write_object(res, out):
    resources = read_res(res)
    data, relocations = section(resources)
    header = 20
    section_header = 40
    raw = header + section_header
    reloc_at = raw + len(data)
    symbols_at = reloc_at + 10 * len(relocations)
    if len(relocations) > 0xFFFF:
        raise SystemExit('too many resources for one section')
    blob = bytearray()
    # IMAGE_FILE_HEADER: i386, one section, one symbol, the
    # characteristics windres gives (LINE_NUMS_STRIPPED, 32BIT_MACHINE).
    blob += struct.pack('<HHIIIHH', 0x14C, 1, 0, symbols_at, 1, 0, 0x104)
    # .rsrc: initialized data, 4-byte aligned, read only.
    blob += struct.pack('<8sIIIIIIHHI', b'.rsrc', 0, 0, len(data), raw, reloc_at, 0, len(relocations), 0, 0x40300040)
    blob += data
    for at in relocations:
        # IMAGE_REL_I386_DIR32NB against the section's symbol: the
        # field's offset becomes the data's RVA.
        blob += struct.pack('<IIH', at, 0, 7)
    blob += struct.pack('<8sIhHBB', b'.rsrc', 0, 1, 0, 3, 0)
    blob += struct.pack('<I', 4)
    with open(out, 'wb') as f:
        f.write(blob)
    print('rsrc.py: %d resources of %s into %s' % (len(resources), res, out))


def key(entry):
    return (entry[0], entry[1], entry[2])


def show(k):
    return '/'.join(str(part) for part in k)


def compare(first, second):
    a = {key(e): e for e in PE(first).resources()}
    b = {key(e): e for e in PE(second).resources()}
    problems = 0
    for k in sorted(set(a) | set(b), key=lambda k: tuple(str(p) for p in k)):
        if k not in b:
            print('only in %s: %s' % (first, show(k)))
        elif k not in a:
            print('only in %s: %s' % (second, show(k)))
        elif a[k][3] != b[k][3]:
            print('bytes differ: %s (%d and %d bytes)' % (show(k), len(a[k][3]), len(b[k][3])))
        else:
            continue
        problems += 1
    if problems:
        print('rsrc.py: %d differences' % problems)
        return 1
    print('rsrc.py: the same %d resources (types, names, languages, bytes)' % len(a))
    return 0


def listing(exe):
    for rtype, name, lang, data, codepage in PE(exe).resources():
        print('%s\t%s\t0x%04X\t%d\t%d' % (rtype, name, lang, len(data), codepage))
    return 0


def main(argv):
    if len(argv) == 4 and argv[1] == 'extract':
        extract(argv[2], argv[3])
        return 0
    if len(argv) == 4 and argv[1] == 'object':
        write_object(argv[2], argv[3])
        return 0
    if len(argv) == 4 and argv[1] == 'compare':
        return compare(argv[2], argv[3])
    if len(argv) == 3 and argv[1] == 'list':
        return listing(argv[2])
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
