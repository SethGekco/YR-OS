#!/usr/bin/env python3
"""Find the vtables and function-pointer tables of the executable and list their targets.

  tools/vtables.py [EXE]      writes ledger/vtables.tsv and ledger/VTABLES.md
  tools/vtables.py --list     prints one line per table instead of writing

Code reached only through a vtable (virtuals, getters, destructors) has no
call instruction pointing at it, so Ghidra's auto-analysis makes no function
there. This tool finds the tables from the PE itself: it scans the
initialized bytes of `.rdata` and `.data` for runs of 4-aligned little-endian
dwords that point into `.text`; a run of two or more is a table candidate.
Things that are not code pointers but land in `.text`'s address range are
excluded: the import thunk arrays (IAT/INT hold RVAs of the import names,
0x40xxxx-0x41xxxx here), text (three or more dwords of two UTF-16 characters
each, L"(null)" reads 0x6e0028 0x6c0075 0x29006c; and the NUL-padded tail of
an ASCII string) unless the dword's target has code evidence (a ledger
function start, or int3/nop padding, a ret or a jmp before it: the three
16-aligned initializers 0x430050 0x430060 0x430070 read as six printable
UTF-16 code units),
and, for a table without RTTI, a lack of such evidence for half its targets
(all of them for a run of two or three).
The last rule drops a sorted list of 6,908 addresses in `.data` that spans
the whole image and falls mid-instruction (some sampling or profiling table),
and the odd pair of numbers; the lists are reported in VTABLES.md.

MSVC puts a pointer to the RTTI complete object locator in the dword before
a vtable; the locator's TypeDescriptor holds the class name mangled as
`.?AVName@Outer@@`, demangled here to `Outer::Name`. A table without that
pointer (a vtable built without RTTI, a CRT initializer list, a jump table of
function pointers) is listed with class `?`. A vtable of a secondary base
subobject (locator offset not 0) is `Name+0x<offset>`. For seeding a target
is a target, whatever its table.

ledger/vtables.tsv: vtable, class, slots, slot, target   (one row per slot)
ledger/VTABLES.md:  counts, and the targets ledger/functions.tsv does not
                    know as a function start, broken down by class

Function starts come from ledger/functions.tsv; a function's ranges come from
re/decomp/decompile-index.json when present (a function may be
non-contiguous), else from the ledger's size.
"""
import bisect
import csv
import json
import os
import struct
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEDGER = os.path.join(ROOT, 'ledger')
DEFAULT_EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
INDEX = os.path.join(ROOT, 're', 'decomp', 'decompile-index.json')
TSV = os.path.join(LEDGER, 'vtables.tsv')
MD = os.path.join(LEDGER, 'VTABLES.md')

IMAGE_SCN_CNT_CODE = 0x20
IMAGE_SCN_CNT_INITIALIZED_DATA = 0x40


class Image:
    """The PE file: sections, virtual-address reads."""

    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        pe, = struct.unpack_from('<I', d, 0x3c)
        if d[pe:pe + 4] != b'PE\0\0':
            sys.exit('%s: not a PE file' % path)
        nsec, = struct.unpack_from('<H', d, pe + 6)
        optsz, = struct.unpack_from('<H', d, pe + 20)
        magic, = struct.unpack_from('<H', d, pe + 24)
        if magic != 0x10b:
            sys.exit('%s: not a PE32 image (magic 0x%x)' % (path, magic))
        self.base, = struct.unpack_from('<I', d, pe + 24 + 28)
        ndirs, = struct.unpack_from('<I', d, pe + 24 + 92)
        self.directories = [struct.unpack_from('<II', d, pe + 24 + 96 + 8 * i) for i in range(min(ndirs, 16))]
        self.sections = []
        table = pe + 24 + optsz
        for i in range(nsec):
            o = table + 40 * i
            name = d[o:o + 8].rstrip(b'\0').decode('latin1')
            vsize, va, rsize, rptr, _, _, _, _, flags = struct.unpack_from('<IIIIIIHHI', d, o + 8)
            self.sections.append({
                'name': name, 'va': self.base + va, 'vsize': vsize,
                'raw': rptr, 'rsize': rsize, 'flags': flags,
                'end': self.base + va + vsize,
                'init_end': self.base + va + min(vsize, rsize),   # file-backed bytes
            })

    def import_thunk_ranges(self):
        """[(lo, hi)] virtual ranges of the import name/address thunk arrays."""
        out = []
        if len(self.directories) > 12 and self.directories[12][1]:
            rva, size = self.directories[12]
            out.append((self.base + rva, self.base + rva + size))
        if len(self.directories) > 1 and self.directories[1][1]:
            desc = self.base + self.directories[1][0]
            while True:
                fields = [self.u32(desc + 4 * i) for i in range(5)]
                if None in fields or not any(fields):
                    break
                for rva in (fields[0], fields[4]):
                    if not rva:
                        continue
                    va = self.base + rva
                    end = va
                    while self.u32(end):
                        end += 4
                    out.append((va, end + 4))
                desc += 20
        return out

    def section(self, name):
        for s in self.sections:
            if s['name'] == name:
                return s
        return None

    def section_of(self, va):
        for s in self.sections:
            if s['va'] <= va < s['end']:
                return s
        return None

    def offset(self, va):
        """File offset of a virtual address, or None outside the file-backed bytes."""
        s = self.section_of(va)
        if s is None or va >= s['init_end']:
            return None
        return s['raw'] + (va - s['va'])

    def u32(self, va):
        o = self.offset(va)
        if o is None or o + 4 > len(self.data):
            return None
        return struct.unpack_from('<I', self.data, o)[0]

    def u8(self, va):
        o = self.offset(va)
        return None if o is None else self.data[o]

    def cstring(self, va, limit=512):
        o = self.offset(va)
        if o is None:
            return None
        end = self.data.find(b'\0', o, o + limit)
        if end < 0:
            return None
        return self.data[o:end]


def demangle(mangled):
    """`.?AVName@Outer@@` -> `Outer::Name`; templates rendered loosely."""
    s = mangled.decode('latin1') if isinstance(mangled, bytes) else mangled
    if not s.startswith('.?A'):
        return None
    s = s[3:]
    if s[:1] in 'VU':                   # class / struct
        s = s[1:]
    elif s[:2] == 'W4':                 # enum
        s = s[2:]
    else:
        return None
    if not s.endswith('@@'):
        return None
    parts, _ = _parse_scopes(s[:-2] + '@')
    return '::'.join(reversed(parts)) if parts else None


def _parse_scopes(s):
    """Parse `name@name@...@` (inner first). Returns (parts, rest)."""
    parts = []
    while s and not s.startswith('@'):
        if s.startswith('?$'):
            end = s.find('@', 2)
            if end < 0:
                return parts, ''
            name = s[2:end]
            args, s = _parse_template_args(s[end + 1:])
            parts.append('%s<%s>' % (name, ', '.join(args)))
        else:
            end = s.find('@')
            if end < 0:
                return parts, ''
            parts.append(s[:end])
            s = s[end + 1:]
    return parts, s[1:] if s.startswith('@') else s


_BUILTIN = {'D': 'char', 'E': 'unsigned char', 'F': 'short', 'G': 'unsigned short',
            'H': 'int', 'I': 'unsigned int', 'J': 'long', 'K': 'unsigned long',
            'M': 'float', 'N': 'double', '_N': 'bool', 'X': 'void', '_J': '__int64',
            '_K': 'unsigned __int64', '_W': 'wchar_t'}


def _parse_type(s):
    """One mangled type: (text, rest), or (None, s) when not understood."""
    if s[:1] in 'VU':                                   # class, struct
        parts, s = _parse_scopes(s[1:])
        return '::'.join(reversed(parts)), s
    if s[:2] == 'W4':                                   # enum
        parts, s = _parse_scopes(s[2:])
        return '::'.join(reversed(parts)), s
    if s[:1] in 'PA' and s[1:2] in ('A', 'B'):          # pointer / reference, const or not
        mod = '*' if s[0] == 'P' else '&'
        const = ' const' if s[1] == 'B' else ''
        inner, s = _parse_type(s[2:])
        return (inner or '?') + const + mod, s
    if s.startswith('$0'):                              # integer literal
        end = s.find('@', 2)
        if end < 0:
            return None, s
        return str(_mangled_int(s[2:end])), s[end + 1:]
    if s[:2] in _BUILTIN:
        return _BUILTIN[s[:2]], s[2:]
    if s[:1] in _BUILTIN:
        return _BUILTIN[s[:1]], s[1:]
    return None, s


def _parse_template_args(s):
    """Template arguments up to the closing `@`. Best effort, never raises."""
    args = []
    while s and not s.startswith('@'):
        text, rest = _parse_type(s)
        if text is None:
            args.append('?')
            break
        args.append(text)
        s = rest
    return args, s[1:] if s.startswith('@') else s


def _mangled_int(lit):
    if lit[:1] == '?':
        return -_mangled_int(lit[1:])
    if len(lit) == 1 and lit in '0123456789':
        return int(lit) + 1
    value = 0
    for ch in lit:
        value = value * 16 + (ord(ch) - ord('A'))
    return value


def rtti_name(img, vtable, data_sections):
    """Class name from the complete object locator before a vtable, or None."""
    col = img.u32(vtable - 4)
    if col is None or not any(s['va'] <= col < s['init_end'] for s in data_sections):
        return None
    sig, offset, _cd, td, chd = (img.u32(col + 4 * i) for i in range(5))
    if sig != 0 or td is None or chd is None:
        return None
    if not any(s['va'] <= td < s['init_end'] for s in data_sections):
        return None
    if not any(s['va'] <= chd < s['init_end'] for s in data_sections):
        return None
    name = img.cstring(td + 8)
    if not name or not name.startswith(b'.?A'):
        return None
    plain = demangle(name)
    if plain is None:
        return None
    return plain if offset == 0 else '%s+0x%x' % (plain, offset)


def _printable(b):
    return 0x20 <= b <= 0x7e or b in (9, 10, 13)


def _wide_pair(w):
    """Is dword w two printable UTF-16 code units?"""
    return _printable(w & 0xffff) and _printable(w >> 16) and (w & 0xffff) < 0x80 and (w >> 16) < 0x80


def _wide_run(words, i, count):
    """Is words[i] part of three or more consecutive UTF-16 pair dwords?"""
    lo = i
    while lo > 0 and _wide_pair(words[lo - 1]):
        lo -= 1
    hi = i
    while hi + 1 < count and _wide_pair(words[hi + 1]):
        hi += 1
    return hi - lo + 1 >= 3


def _ascii_tail(raw, o):
    """Bytes [p p p 00] at raw offset o after a string body (4 printable bytes) or
    a short string's end ([p p 00 00], [p 00 00 00]): the NUL-padded tail of
    ASCII text. [p p p 00] before it is not enough: that is what a pointer
    with three printable low bytes looks like, and tables are full of them."""
    b = raw[o:o + 4]
    if len(b) < 4 or b[3] != 0 or not all(_printable(x) for x in b[:3]):
        return False
    prev = raw[o - 4:o]
    if len(prev) < 4 or not _printable(prev[0]):
        return False
    if all(_printable(x) for x in prev):
        return True
    return prev[2] == 0 and prev[3] == 0 and (_printable(prev[1]) or prev[1] == 0)


def find_tables(img, starts=frozenset()):
    """([(table_va, class_or_None, [targets])], stats) from .rdata and .data.

    starts: known function starts; they and boundary-preceded targets survive
    the text heuristics."""
    text = img.section('.text')
    if text is None:
        text = next(s for s in img.sections if s['flags'] & IMAGE_SCN_CNT_CODE)
    lo, hi = text['va'], text['init_end']
    data_sections = [s for s in img.sections
                     if s['flags'] & IMAGE_SCN_CNT_INITIALIZED_DATA
                     and not s['flags'] & IMAGE_SCN_CNT_CODE
                     and s['name'] != '.rsrc']
    thunks = img.import_thunk_ranges()
    stats = Counter()
    tables = []
    for s in data_sections:
        start = (s['va'] + 3) & ~3
        count = (s['init_end'] - start) // 4
        raw0 = s['raw'] + (start - s['va'])
        words = struct.unpack_from('<%dI' % count, img.data, raw0)
        run = []
        for i, w in enumerate(words):
            va = start + 4 * i
            ok = lo <= w < hi
            if ok and any(a <= va < b for a, b in thunks):
                stats['import thunks'] += 1
                ok = False
            elif ok and _wide_pair(w) and _wide_run(words, i, count) and not (
                    w in starts or boundary_before(img, w)):
                stats['UTF-16 text'] += 1
                ok = False
            elif ok and _ascii_tail(img.data, raw0 + 4 * i) and not (
                    w in starts or boundary_before(img, w)):
                stats['ASCII string tails'] += 1
                ok = False
            if ok:
                run.append(w)
                continue
            if len(run) >= 2:
                tables.append((va - 4 * len(run), run))
            elif run:
                stats['lone pointers'] += 1
            run = []
        if len(run) >= 2:
            tables.append((start + 4 * (count - len(run)), run))
        elif run:
            stats['lone pointers'] += 1
    return [(va, rtti_name(img, va, data_sections), targets) for va, targets in tables], stats


def partition(img, tables, starts):
    """Split candidates into (tables, address_lists): a table without RTTI must
    have code evidence for at least half its targets (a ledger function start,
    or int3/nop padding, a ret or a jmp before it), for all of them when it has
    two or three; named vtables always count."""
    kept, lists = [], []
    for va, name, targets in tables:
        if name:
            kept.append((va, name, targets))
            continue
        evidence = sum(1 for t in targets if t in starts or boundary_before(img, t))
        needed = len(targets) if len(targets) <= 3 else (len(targets) + 1) // 2
        (kept if evidence >= needed else lists).append((va, name, targets))
    return kept, lists


def load_functions():
    """(starts set, sorted [(lo, hi)] ranges) from the ledger and the index."""
    starts = set()
    sizes = {}
    with open(os.path.join(LEDGER, 'functions.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            a = int(row['address'], 16)
            starts.add(a)
            sizes[a] = int(row['size'])
    ranges = []
    indexed = set()
    if os.path.exists(INDEX):
        with open(INDEX) as f:
            for e in json.load(f)['functions']:
                if ':' in e['address'] or e.get('status') != 'written':
                    continue
                a = int(e['address'], 16)
                if a not in starts:
                    continue         # the ledger decides what is a function
                indexed.add(a)
                for r in e['body']['ranges']:
                    ranges.append((int(r['start'], 16), int(r['end'], 16) + 1))
    for a, size in sizes.items():
        if a not in indexed:
            ranges.append((a, a + size))
    ranges.sort()
    return starts, ranges


def make_inside(ranges):
    lows = [r[0] for r in ranges]

    def inside(addr):
        i = bisect.bisect_right(lows, addr) - 1
        return i >= 0 and ranges[i][0] <= addr < ranges[i][1]
    return inside


def boundary_before(img, addr):
    """Does addr look like a function start: the byte before it ends a function
    (int3/nop padding, ret, jmp) and addr itself is not padding?"""
    at = img.u8(addr)
    if at in (0x90, 0xCC, None):
        return False
    b = img.u8(addr - 1)
    if b in (0xCC, 0x90, 0xC3, 0xCB):
        return True
    o = img.offset(addr)
    before = img.data[o - 5:o]
    return before[-3:-2] == b'\xc2' or before[-2:-1] == b'\xeb' or before[:1] == b'\xe9'


def base_class(name):
    return name.split('+0x')[0] if name else '?'


def main(argv):
    exe = DEFAULT_EXE
    listing = False
    for a in argv[1:]:
        if a == '--list':
            listing = True
        else:
            exe = a
    if not os.path.exists(exe):
        sys.exit('no %s: copy the executable there first (README)' % os.path.relpath(exe, ROOT))
    img = Image(exe)
    starts, ranges = load_functions()
    inside = make_inside(ranges)
    candidates, stats = find_tables(img, starts)
    tables, address_lists = partition(img, candidates, starts)

    if listing:
        for va, name, targets in tables:
            print('0x%x\t%s\t%d\t%s' % (va, name or '?', len(targets),
                                        ' '.join('0x%x' % t for t in targets)))
        return

    rows = []
    for va, name, targets in tables:
        for i, t in enumerate(targets):
            rows.append((va, name or '?', len(targets), i, t))
    with open(TSV, 'w') as f:
        f.write('vtable\tclass\tslots\tslot\ttarget\n')
        for va, name, n, i, t in rows:
            f.write('0x%x\t%s\t%d\t%d\t0x%x\n' % (va, name, n, i, t))

    # Classify every distinct target.
    def kind(t):
        if t in starts:
            return 'start'
        return 'inside' if inside(t) else 'none'

    distinct = sorted({t for _, _, targets in tables for t in targets})
    kinds = {t: kind(t) for t in distinct}
    named_tables = [t for t in tables if t[1]]
    named_targets = {t for _, name, targets in tables if name for t in targets}
    by_section = Counter(img.section_of(va)['name'] for va, _, _ in tables)
    missing = [t for t in distinct if kinds[t] != 'start']
    none = [t for t in missing if kinds[t] == 'none']
    inner = [t for t in missing if kinds[t] == 'inside']
    boundary = {t: boundary_before(img, t) for t in missing}

    # Per class: slots, distinct targets, targets by kind.
    per_class = defaultdict(lambda: Counter())
    class_targets = defaultdict(set)
    for va, name, targets in tables:
        c = base_class(name)
        per_class[c]['vtables'] += 1
        for t in targets:
            class_targets[c].add(t)
    for c, ts in class_targets.items():
        per_class[c]['targets'] = len(ts)
        for t in ts:
            per_class[c][kinds[t]] += 1
            if kinds[t] != 'start' and boundary[t]:
                per_class[c]['boundary'] += 1

    text = img.section('.text')
    with open(MD, 'w') as f:
        w = f.write
        w('# Vtables and function-pointer tables\n\n')
        w('Generated by `tools/vtables.py` from `%s`; do not edit. `ledger/vtables.tsv` '
          'has one row per slot. The start/none/inside counts are against `ledger/functions.tsv` '
          'as it was when this was written (%d functions); rerun after `tools/ledger.py` to see '
          'what is still missing.\n\n' % (os.path.relpath(exe, ROOT), len(starts)))
        w('A table is a run of two or more 4-aligned dwords in the file-backed bytes of '
          '`.rdata`/`.data` that point into `.text` (0x%x-0x%x). A vtable is recognised by '
          'the MSVC RTTI complete object locator in the dword before it; its class name comes '
          'from the TypeDescriptor. `?` is a table without RTTI (a vtable of an RTTI-less class, '
          'a CRT initializer list, an array of function pointers). `Name+0x<n>` is the vtable of '
          'a secondary base at that offset in the object.\n\n' % (text['va'], text['init_end'] - 1))
        w('## Counts\n\n| What | Count |\n|---|---:|\n')
        w('| Tables (runs of ≥ 2 pointers) | %d |\n' % len(tables))
        for sec, n in sorted(by_section.items()):
            w('| &nbsp;&nbsp;in `%s` | %d |\n' % (sec, n))
        w('| &nbsp;&nbsp;with an RTTI class name (vtables) | %d |\n' % len(named_tables))
        w('| &nbsp;&nbsp;distinct classes named | %d |\n' % len({base_class(n) for _, n, _ in named_tables}))
        w('| &nbsp;&nbsp;without a name (`?`) | %d |\n' % (len(tables) - len(named_tables)))
        w('| Slots in all tables | %d |\n' % len(rows))
        w('| Distinct targets | %d |\n' % len(distinct))
        w('| &nbsp;&nbsp;from named vtables | %d |\n' % len(named_targets))
        w('| Targets that are a function start in `ledger/functions.tsv` | %d |\n'
          % sum(1 for t in distinct if kinds[t] == 'start'))
        w('| Targets that are no function start and inside no function (**missing functions**) | %d |\n' % len(none))
        w('| &nbsp;&nbsp;of them from named vtables | %d |\n' % sum(1 for t in none if t in named_targets))
        w('| &nbsp;&nbsp;preceded by padding/ret/jmp (looks like a function start) | %d |\n'
          % sum(1 for t in none if boundary[t]))
        w('| Targets inside a function\'s range without starting it (**merged into a neighbour**) | %d |\n' % len(inner))
        w('| &nbsp;&nbsp;of them from named vtables | %d |\n' % sum(1 for t in inner if t in named_targets))
        w('| &nbsp;&nbsp;preceded by padding/ret/jmp | %d |\n' % sum(1 for t in inner if boundary[t]))
        w('| Lone pointers into `.text` (runs of 1, not tables, not listed) | %d |\n' % stats['lone pointers'])
        w('| Excluded: import thunk entries (IAT/INT) | %d |\n' % stats['import thunks'])
        w('| Excluded: UTF-16 text dwords | %d |\n' % stats['UTF-16 text'])
        w('| Excluded: ASCII string tails | %d |\n' % stats['ASCII string tails'])
        w('| Excluded: unnamed runs without code evidence (runs / entries) | %d / %d |\n' % (
            len(address_lists), sum(len(t) for _, _, t in address_lists)))
        w('| Functions in the ledger | %d |\n\n' % len(starts))
        w('Seeding: `tools/seeds.py` seeds every target of a named vtable that is not a function '
          'start, and every `?` target that is inside no function (see its docstring).\n\n')

        w('## Classes whose vtables point at code the ledger has no function for\n\n')
        w('Distinct targets per class (secondary-base vtables counted with the class); '
          '`start` = a ledger function, `none` = in no function, `inside` = inside another '
          'function\'s range, `boundary` = how many of the non-start targets follow '
          'int3/nop padding, a `ret` or a `jmp`.\n\n')
        w('| Class | Vtables | Targets | start | none | inside | boundary |\n|---|---:|---:|---:|---:|---:|---:|\n')
        order = sorted(per_class.items(), key=lambda kv: (-(kv[1]['none'] + kv[1]['inside']), kv[0]))
        for c, cnt in order:
            if cnt['none'] + cnt['inside'] == 0:
                continue
            w('| `%s` | %d | %d | %d | %d | %d | %d |\n' % (
                c, cnt['vtables'], cnt['targets'], cnt['start'], cnt['none'], cnt['inside'], cnt['boundary']))
        complete = sum(1 for c, cnt in per_class.items() if cnt['none'] + cnt['inside'] == 0 and c != '?')
        w('\n%d named classes have every target in the ledger already.\n\n' % complete)

        w('## Targets inside a function without starting it\n\n')
        w('Each is a slot target that the first analysis merged into the function before it '
          '(typically after a call it did not know never returns). Seeding splits them.\n\n')
        if inner:
            w('| Target | Class | Boundary before | Enclosing function |\n|---|---|---|---|\n')
            lows = [r[0] for r in ranges]
            for t in inner:
                i = bisect.bisect_right(lows, t) - 1
                classes = sorted({base_class(n) for _, n, ts in tables if t in ts})
                w('| `0x%x` | %s | %s | `0x%x` |\n' % (
                    t, ', '.join('`%s`' % c for c in classes), 'yes' if boundary[t] else 'no', ranges[i][0]))
        else:
            w('None.\n')
        w('\n## Runs dropped for lack of code evidence\n\n')
        w('Unnamed runs where fewer than half the targets are a ledger function or follow a '
          'function boundary: numbers, or lists of addresses that are not function starts. '
          'Not in the TSV, not seeded.\n\n')
        w('| Run | Section | Entries | Evidence | First target | Last target |\n|---|---|---:|---:|---|---|\n')
        for va, _, targets in address_lists:
            ev = sum(1 for t in targets if t in starts or boundary_before(img, t))
            w('| `0x%x` | `%s` | %d | %d | `0x%x` | `0x%x` |\n' % (
                va, img.section_of(va)['name'], len(targets), ev, targets[0], targets[-1]))
        w('\n## Unnamed tables\n\n')
        w('Runs without an RTTI locator, with how many targets are missing from the ledger. '
          'Those in `.rdata` next to named vtables are mostly vtables of RTTI-less classes '
          '(CRT, templates); those in `.data` are function-pointer arrays.\n\n')
        w('| Table | Section | Slots | Targets not a start | Preceded by |\n|---|---|---:|---:|---|\n')
        for va, name, targets in tables:
            if name:
                continue
            miss = [t for t in targets if kinds[t] != 'start']
            if not miss:
                continue
            prev = img.u32(va - 4)
            w('| `0x%x` | `%s` | %d | %d | `0x%x` |\n' % (
                va, img.section_of(va)['name'], len(targets), len(miss), prev if prev is not None else 0))
    print('%d tables (%d named, %d classes), %d slots, %d distinct targets; %d not a function start '
          '(%d in no function, %d inside one); %d runs without code evidence dropped -> %s, %s' % (
              len(tables), len(named_tables), len({base_class(n) for _, n, _ in named_tables}),
              len(rows), len(distinct), len(missing), len(none), len(inner), len(address_lists),
              os.path.relpath(TSV, ROOT), os.path.relpath(MD, ROOT)))


if __name__ == '__main__':
    main(sys.argv)
