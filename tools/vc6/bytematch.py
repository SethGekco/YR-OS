#!/usr/bin/env python3
"""Byte matching: functions compiled by Visual C++ 6.0 SP3 against gamemd's.

  tools/vc6/bytematch.py run [PATH ...] [--jobs N] [--out build-vc6]
  tools/vc6/bytematch.py compare OBJ [--only TEXT] [--show]
  tools/vc6/bytematch.py show ADDRESS [--out build-vc6]
  tools/vc6/bytematch.py recompare [PATH ...] [--out build-vc6]

`run` translates src/ for VC6 (translate.py), compiles the sources under
the PATHs (files or folders of src/; all of them without one) with
gamemd's options, /O2 /Gr /GR /GX (and /Gy: a section per function), and
compares every function they define. A unit VC6 rejects is noted in
OUT/drops.tsv and left out (a header's inline function becomes a
declaration), and the source is compiled again, up to eight rounds.
OUT/report.tsv then holds a line per function: address, verdict, size,
name, the first difference; OUT/errors.log every round's messages.
`show` prints both listings of one; `recompare` compares the objects
already compiled again (after an index changed). The summary counts a
function the executable has once, at its best verdict (a template's or
an inline function's copies compile in several files).

A function's address comes from src's markers (`// gamemd 0xADDR Name`,
and for a marker without a name the definition after it). A relocation is
no difference when it names in the executable what the symbol names
here: the function of that name (a call or jump; operator new and delete
are the game's allocator), a global at its `// 0xADDR`, a class's vtable
(from the RTTI: both sides decorate class names alike), an import's
address slot, a string or floating constant with the same bytes, or a
label of the same function at the same distance (a switch's jump table).
A function with identical copies matches when one of them does. The
verdicts: match; DIFFER (a byte or a relocation; the first is given);
unresolved (the bytes agree, but a symbol is in no index); no address
(no marker names the function: a helper the executable inlines, a
template member it never had); initializer (a global's dynamic
initialization, which src/game's generated values stand for).
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cxxscan  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
VC6 = os.path.join(ROOT, 'tools', 'vc6', 'run.sh')
TRANSLATE = os.path.join(ROOT, 'tools', 'vc6', 'translate.py')
# gamemd's code generation (the --options default); /Gy and the rest are the
# matcher's own. No /GX: of gamemd's functions only 15 set up an exception
# frame (fs:[0]), a cluster at 0x6BB000-0x6BE000 and the C runtime's, where
# /GX gives one to every function with a local that has a destructor; and
# without it VC6 inlines a derived class's destructor into its deleting
# destructor, as gamemd's vectors show (0x42DB60).
CODEGEN = '/O2 /Gr /GR'
OPTIONS = ['/nologo', '/c', '/Gy', '/I.', '/FIvc6prelude.h'] + CODEGEN.split()

REL32, DIR32 = 0x14, 0x06


class Exe:
    def __init__(self, path=EXE):
        self.data = d = open(path, 'rb').read()
        pe = struct.unpack_from('<I', d, 0x3C)[0]
        count = struct.unpack_from('<H', d, pe + 6)[0]
        optional = struct.unpack_from('<H', d, pe + 20)[0]
        self.base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
        self.sections = []
        for i in range(count):
            _, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', d, pe + 24 + optional + i * 40)
            self.sections.append((self.base + va, max(vsize, rsize), raw, rsize))
        # each imported name's address slot
        self.imports = {}
        at = struct.unpack_from('<I', d, pe + 24 + 104)[0]
        while True:
            lookup, _, _, name_rva, thunk = struct.unpack_from('<IIIII', d, self.offset(self.base + at))
            if not name_rva:
                break
            i = 0
            while True:
                entry = struct.unpack_from('<I', d, self.offset(self.base + (lookup or thunk) + 4 * i))[0]
                if not entry:
                    break
                if not entry & 0x80000000:
                    hint = self.offset(self.base + entry)
                    self.imports[d[hint + 2:d.index(b'\0', hint + 2)].decode()] = self.base + thunk + 4 * i
                i += 1
            at += 20

    def offset(self, address):
        for start, size, raw, rsize in self.sections:
            if start <= address < start + size:
                rel = address - start
                return raw + rel if rel < rsize else None
        return None

    def read(self, address, count):
        at = self.offset(address)
        return None if at is None else self.data[at:at + count]


class Obj:
    """A COFF object: its sections and symbols."""

    def __init__(self, path):
        d = open(path, 'rb').read()
        _, nsec, _, symptr, nsym, optsize, _ = struct.unpack_from('<HHIIIHH', d, 0)
        strtab = symptr + nsym * 18
        self.sections = []
        for i in range(nsec):
            raw = struct.unpack_from('<8sIIIIIIHHI', d, 20 + optsize + i * 40)
            name = raw[0].rstrip(b'\0').decode()
            size, dataptr, relptr, nrel = raw[3], raw[4], raw[5], raw[7]
            relocs = [struct.unpack_from('<IIH', d, relptr + 10 * r) for r in range(nrel)]
            self.sections.append({'name': name, 'size': size, 'data': d[dataptr:dataptr + size] if dataptr else b'',
                                  'relocs': relocs})
        self.symbols = {}
        i = 0
        while i < nsym:
            raw_name, value, secnum, typ, klass, naux = struct.unpack_from('<8sIhHBB', d, symptr + 18 * i)
            if raw_name[:4] == b'\0\0\0\0':
                off = strtab + struct.unpack_from('<I', raw_name, 4)[0]
                name = d[off:d.index(b'\0', off)].decode()
            else:
                name = raw_name.rstrip(b'\0').decode()
            self.symbols[i] = {'name': name, 'value': value, 'section': secnum, 'type': typ}
            i += 1 + naux

    def functions(self):
        """(symbol, section number, start, end) for each function defined."""
        by_section = {}
        for index, s in self.symbols.items():
            if s['section'] > 0 and s['type'] == 0x20:
                by_section.setdefault(s['section'], []).append((s['value'], index))
        out = []
        for secnum, items in by_section.items():
            items.sort()
            size = self.sections[secnum - 1]['size']
            for k, (value, index) in enumerate(items):
                out.append((index, secnum, value, items[k + 1][0] if k + 1 < len(items) else size))
        return out


def demangled_names(obj_path):
    """Decorated name -> undecorated, from dumpbin /symbols."""
    folder, name = os.path.split(os.path.abspath(obj_path))
    out = subprocess.run([VC6, 'dumpbin', '/symbols', name], cwd=folder, capture_output=True, text=True,
                         encoding='cp1252', errors='replace').stdout
    names = {}
    for line in out.splitlines():
        m = re.search(r'\| (\S+) \((.*)\)$', line)
        if m:
            names[m.group(1)] = m.group(2)
    return names


# --- names ------------------------------------------------------------------

def function_name(text):
    """'unsigned A::B(int x) const' -> ('A::B', 'int x', is const), or
    None. Takes declarations, definition heads (a constructor's
    initializer list after them) and undecorated names."""
    m = cxxscan.mask(text)
    op = re.search(r'\boperator\b\s*(\(\s*\)|\[\s*\]|new\s*\[\s*\]|delete\s*\[\s*\]|new|delete|[^\w\s(]+|[\w\s*&]+?)\s*\(', m)
    if op:
        open_at = op.end() - 1
        name_end = op.start()
        symbol = re.sub(r'\s+', ' ', text[op.start() + 8:open_at].strip())
        symbol = symbol if re.match(r'^[\w]', symbol) is None else ' ' + symbol
    else:
        depth = 0
        open_at = None
        for i, ch in enumerate(m):
            if ch == '<':
                depth += 1
            elif ch == '>':
                depth -= 1
            elif ch == '(' and depth == 0:
                before = m[:i].rstrip()
                word = re.search(r'(\w+)$', before)
                if word and word.group(1) in ('__declspec', 'alignas', 'decltype', '__attribute__', 'throw'):
                    continue
                open_at = i
                break
        if open_at is None:
            return None
        name_end = open_at
        symbol = None
    # back over the qualified name, template arguments included
    i = name_end - 1
    while i >= 0 and m[i] == ' ':
        i -= 1
    depth = 0
    while i >= 0:
        ch = m[i]
        if ch == '>':
            depth += 1
        elif ch == '<':
            depth -= 1
        elif depth == 0 and not (ch.isalnum() or ch in '_:~'):
            break
        i -= 1
    name = text[i + 1:name_end].strip()
    if symbol is not None:
        name = name + 'operator' + symbol
    try:
        close = cxxscan.match_close(m, open_at)
    except ValueError:
        return None
    return name, text[open_at + 1:close], bool(re.match(r'\s*const\b', m[close + 1:]))


INT_SPELLING = [('unsignedint', 'unsigned'), ('signedint', 'int'), ('shortint', 'short'), ('longint', 'long'),
                ('__int64', 'longlong'), ('wchar_t', 'unsignedshort'), ('char16_t', 'unsignedshort')]


# src's YRpp type names as the executable's RTTI spells the original's
# (decorated fragments): CellStruct is the class Cell, Point2D the class
# Point2D, CoordStruct TPoint3D<int>, RectangleStruct TRect<int>,
# ColorStruct RGBClass, MPGameModeClass MultiplayerGameMode (its kinds
# too: MPBattleClass is MultiplayerBattle, ...), ConnectionData
# the system's tagCONNECTDATA; the manager's control records and the
# house's starting units are nested in their classes, and the kamikaze
# record is global.
EXE_TYPE_NAMES = [('U?$Vector2D@F@@', 'VCell@@'), ('U?$Vector2D@H@@', 'VPoint2D@@'),
                  ('U?$Vector3D@H@@', 'V?$TPoint3D@H@@'), ('URectangleStruct@@', 'V?$TRect@H@@'),
                  ('UColorStruct@@', 'VRGBClass@@'), ('MPGameModeClass@@', 'MultiplayerGameMode@@'),
                  ('MPBattleClass@@', 'MultiplayerBattle@@'), ('MPManBattleClass@@', 'MultiplayerManBattle@@'),
                  ('MPFreeForAllClass@@', 'FreeForAll@@'), ('MPMegawealthClass@@', 'Megawealth@@'),
                  ('MPUnholyAllianceClass@@', 'UnholyAlliance@@'), ('MPSiegeClass@@', 'MultiplayerSiege@@'),
                  ('MPCooperativeClass@@', 'MPCooperative@@'),
                  ('MPSiegeDefenderTeam@@', 'MultiplayerSiegeDefenderTeam@@'),
                  ('MPSiegeAttackerTeam@@', 'MultiplayerSiegeAttackerTeam@@'),
                  ('UConnectionData@@', 'UtagCONNECTDATA@@'),
                  ('USpawnControl@@', 'USpawnControl@SpawnManagerClass@@'),
                  ('USlaveControl@@', 'USlaveControl@SlaveManagerClass@@'),
                  ('UStartingTechnoStruct@@', 'UStartingTechnoStruct@HouseClass@@'),
                  ('UKamikazeControl@Kamikaze@@', 'UKamikazeControl@@')]


def loose_class(decorated):
    """A decorated class name with src's type names as the executable's
    and every class key (U struct, V class) after a pointer, a reference
    or a template's start made one."""
    for ours, theirs in EXE_TYPE_NAMES:
        decorated = decorated.replace(ours, theirs)
    return re.sub(r'(?<=[AB@$])[UV](?=[A-Za-z_?])', '*', decorated)


def normal_type(text):
    text = re.sub(r'\b(struct|class|enum|union)\s+', '', text)
    text = re.sub(r'\bstd::', '', text)
    text = re.sub(r'\s+', '', text)
    for a, b in INT_SPELLING:
        text = text.replace(a, b)
    return text


def normal_name(name):
    name = normal_type(name)
    return re.sub(r'(::~?\w+)<.*>$', r'\1', name)  # X<T>::~X<T> -> X<T>::~X


def split_params(text):
    out, depth, cur = [], 0, ''
    for ch in text:
        if ch in '<([':
            depth += 1
        elif ch in '>)]':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur)
    return out


def crt_functions():
    """ledger/library.tsv's C runtime rows: name -> addresses."""
    found = {}
    for line in open(os.path.join(ROOT, 'ledger', 'library.tsv')):
        cols = line.rstrip('\n').split('\t')
        # the name alone or with a note in parentheses ("sprintf (see ...)")
        m = re.fullmatch(r'(\w+)(?:\s*\(.*\))?', cols[3]) if len(cols) > 3 and cols[2] == 'crt' else None
        if m:
            found.setdefault(m.group(1), set()).add(int(cols[0], 16))
    return found


class Index:
    """Executable addresses of functions by name: from src's named markers
    and from the translator's index of marked definitions."""

    MARKER = re.compile(r'//\s*gamemd (0x[0-9A-Fa-f]+) (.+?)\s*$')

    # the executable's allocator for VC6's operator new and delete
    SPECIAL = {'operator new(unsigned int)': 0x7C8E17, 'operator delete(void *)': 0x7C8B3D}
    # The C runtime functions the ledger names (kind crt), by name: a call to
    # one from a C symbol (_strncpy, _wcslen) compares as a call to it.
    CRT = crt_functions()

    def __init__(self, translated=None, globals_=None):
        self.by_name = {}
        self.aliases = {}
        self.globals = {}
        if globals_ and os.path.exists(globals_):
            for line in open(globals_):
                address, name, _ = line.rstrip('\n').split('\t')
                self.globals.setdefault(name, set()).add(int(address, 16))
        self.vtables = {}
        self.base_vtables = {}  # (class, base) -> the class's vtable for that base
        sys.path.insert(0, os.path.join(ROOT, 'tools', 'oracle', 'match'))
        import rtti
        image = rtti.Image(EXE)
        at_offset = {}
        for decorated, offset, vtable, _ in rtti.vtables(image, raw=True):
            name = decorated[4:] if decorated.startswith(('.?AV', '.?AU')) else decorated
            if offset == 0:
                self.vtables[name] = vtable
            at_offset[(name, offset)] = vtable
        # A class with more than one vtable names each by a base
        # (`??_7C@@6BB@@@`, C's `vftable'{for `B'}), the first one too: the
        # one at B's offset in C, which C's class hierarchy descriptor gives
        # (the first base of that name).
        for name, vtable in self.vtables.items():
            try:
                hierarchy = image.word(image.word(vtable - 4) + 16)
                count, bases = image.word(hierarchy + 8), image.word(hierarchy + 12)
                for i in range(1, count):
                    descriptor = image.word(bases + 4 * i)
                    base = image.cstr(image.word(descriptor) + 8)[4:]
                    displacement = image.word(descriptor + 8)
                    if (name, displacement) in at_offset:
                        self.base_vtables.setdefault((name, base), at_offset[(name, displacement)])
            except (TypeError, ValueError):
                continue
        # The same names compared loosely: struct and class as one (the
        # keyword is no part of the code; `PAU`/`PAV`, `U`/`V` before a
        # name), the original's names for src's YRpp types (EXE_TYPE_NAMES).
        # A loose name two of the executable's classes share is left out.
        self.loose_vtables, self.loose_base_vtables = {}, {}
        for table, loose in ((self.vtables, self.loose_vtables), (self.base_vtables, self.loose_base_vtables)):
            seen = {}
            for key, vtable in table.items():
                k = tuple(loose_class(x) for x in key) if isinstance(key, tuple) else loose_class(key)
                seen.setdefault(k, set()).add(vtable)
            loose.update({k: v.pop() for k, v in seen.items() if len(v) == 1})
        for folder, _, files in os.walk(os.path.join(ROOT, 'src')):
            for f in files:
                if not f.endswith(('.cpp', '.h')):
                    continue
                for line in open(os.path.join(folder, f), errors='replace'):
                    a = re.match(r'^\s*using\s+(\w+)\s*=\s*([\w:<>\s*]+?)\s*;', line)
                    if a and '<' not in a.group(1):
                        self.aliases[a.group(1)] = a.group(2)
        self.alias_re = re.compile(r'\b(%s)\b' % '|'.join(map(re.escape, sorted(self.aliases, key=len, reverse=True))))
        for folder, _, files in os.walk(os.path.join(ROOT, 'src')):
            for f in files:
                if f.endswith(('.cpp', '.h')):
                    for line in open(os.path.join(folder, f), errors='replace'):
                        m = self.MARKER.search(line)
                        if m:
                            self.add_label(int(m.group(1), 16), m.group(2))
        if translated and os.path.exists(translated):
            for line in open(translated):
                address, scope, head, label, _ = line.rstrip('\n').split('\t')
                parsed = function_name(re.sub(r'^\s*template\s+', '', head))
                if parsed:
                    name = parsed[0]
                    if scope and not name.startswith(scope + '::'):
                        name = scope + '::' + name
                    self.put(int(address, 16), name, parsed[1], parsed[2], '(deleting)' in label)

    def add_label(self, address, text):
        deleting = '(deleting)' in text
        text = re.sub(r'(\s*\((?:\?|deleting|[a-z][a-z ,;-]*)\))+\s*$', '', text.strip())
        parsed = function_name(text)
        if parsed:
            self.put(address, parsed[0], parsed[1], parsed[2], deleting)

    def put(self, address, name, params, const, deleting=False):
        name = normal_name(self.expand(name))
        if deleting:
            name = re.sub(r'::~\w+$', "::`scalar deleting destructor'", name)
        self.by_name.setdefault(name, set()).add((address, self.params(params), const))

    def expand(self, text):
        for _ in range(3):
            new = self.alias_re.sub(lambda m: self.aliases[m.group(1)], text) if self.aliases else text
            if new == text:
                break
            text = new
        return text

    def params(self, text):
        parts = []
        for p in split_params(text):
            p = p.split('=')[0].strip()
            # a parameter's name goes, its type stays
            p = re.sub(r'(?<=[\w*&>\]])\s+[A-Za-z_]\w*\s*((?:\[[^\]]*\])*)$', r'\1', p) \
                if not re.fullmatch(r'(unsigned|signed|const|volatile|short|long|int|char|\s)+', p) else p
            parts.append(normal_type(self.expand(p)))
        return ','.join(x for x in parts if x not in ('void', '', '...'))

    def data(self, decorated, undecorated):
        """A global's or vtable's address."""
        v = re.match(r'^\?\?_7(.+@)6B@$', decorated)
        if v:
            return self.vtables.get(v.group(1)) or self.loose_vtables.get(loose_class(v.group(1)))
        v = re.match(r'^\?\?_7(.+?@)6B(.+?@@)@$', decorated)
        if v:
            # src's own COM interfaces are in a namespace (abstract/
            # abstractclass.h); the executable's are global.
            klass, base = v.group(1), v.group(2)
            for b in (base, base.replace('@COM@@', '@@')):
                found = self.base_vtables.get((klass, b)) or \
                    self.loose_base_vtables.get((loose_class(klass), loose_class(b)))
                if found:
                    return found
            return None
        if decorated.startswith('?') and undecorated == decorated:
            return None
        if not decorated.startswith('_') or undecorated != decorated:
            # the declarator's name: `T (* A::B)[30]` names A::B
            declarator = re.sub(r'(\)?\s*(\[[^\]]*\]\s*)+)$', '', undecorated)
            name = declarator.split()[-1].lstrip('(*&')
        else:
            name = decorated[1:]
        found = self.globals.get(name)
        return min(found) if found and len(found) == 1 else None

    def function(self, undecorated):
        found = self.functions(undecorated)
        return min(found) if found else None

    def functions(self, undecorated):
        """Every address the function may be at (identical copies)."""
        for text, address in self.SPECIAL.items():
            if undecorated.endswith(text):
                return {address}
        plain = re.fullmatch(r'_?(\w+)', undecorated)
        if plain and plain.group(1) in self.CRT:
            return set(self.CRT[plain.group(1)])
        m = re.search(r'__(?:thiscall|fastcall|cdecl|stdcall) (.+)$', undecorated)
        if not m:
            return None
        text = m.group(1)
        if "`scalar deleting destructor'" in text:
            found = self.by_name.get(normal_name(self.expand(text.split("::`scalar")[0])) + "::`scalar deleting destructor'")
            return {a for a, _, _ in found} if found else None
        parsed = function_name(text)
        if not parsed:
            return None
        name, params, const = parsed
        found = self.by_name.get(normal_name(self.expand(name)))
        if not found:
            return None
        want = self.params(params)
        for test in (lambda p, c: len(split_params(p)) == len(split_params(want)), lambda p, c: p == want and c == const,
                     lambda p, c: p == want,
                     lambda p, c: len(split_params(p)) == len(split_params(want)) and c == const):
            hits = {a for a, p, c in found if test(p, c)}
            # one signature (its copies included) is the answer, or one
            # address (the index spells a signature as the source and as
            # the marker writes it, `const char *` and `char const *`)
            if hits and (len(hits) == 1 or len({(p, c) for a, p, c in found if a in hits}) == 1):
                return hits
        return None


# --- comparing --------------------------------------------------------------

def listing(code, address):
    with tempfile.NamedTemporaryFile(suffix='.bin') as f:
        f.write(code)
        f.flush()
        out = subprocess.run(['objdump', '-D', '-b', 'binary', '-m', 'i386', '-M', 'intel',
                              '--adjust-vma=0x%x' % address, f.name], capture_output=True, text=True).stdout
    return [l for l in out.splitlines() if re.match(r'\s+[0-9a-f]+:', l)]


class Matcher:
    def __init__(self, exe, index):
        self.exe, self.index = exe, index

    def target(self, obj, names, symbol, secnum):
        """What a relocation's symbol names: ('label', offset in the
        section), ('address', exe address), ('bytes', constant), or None."""
        s = obj.symbols[symbol]
        name = s['name']
        if s['section'] == secnum:
            return ('label', s['value'])
        if name.startswith('__imp_'):
            api = re.sub(r'@\d+$', '', re.sub(r'^__imp__?', '', name))
            slot = self.exe.imports.get(api)
            return ('address', slot) if slot else None
        if s['section'] > 0:
            sec = obj.sections[s['section'] - 1]
            data = sec['data'][s['value']:]
            if name.startswith('??_C@'):
                return ('string', data[:data.index(b'\0') + 1] if b'\0' in data else data)
            if name.startswith('__real@'):
                return ('bytes', data[:8 if 'real@8' in name else 4])
        undecorated = names.get(name, name)
        if s['type'] != 0x20:
            address = self.index.data(name, undecorated)
            if address is not None:
                return ('address', address)
        found = self.index.functions(undecorated)
        return ('address', min(found)) if found and len(found) == 1 else \
            (('one of', found) if found else None)

    def compare(self, obj, names, symbol, secnum, start, end):
        s = obj.symbols[symbol]
        name = names.get(s['name'], s['name'])
        if s['name'].startswith('_$E'):
            return {'name': name, 'address': None, 'size': end - start, 'first': None, 'unresolved': [],
                    'verdict': 'initializer'}
        found = sorted(self.index.functions(name) or [])
        if not found:
            return {'name': name, 'address': None, 'size': end - start, 'first': None, 'unresolved': [],
                    'verdict': 'no address'}
        best = None
        for address in found:
            r = self.compare_at(obj, names, symbol, secnum, start, end, address)
            if best is None or (r['verdict'] != 'DIFFER' and best['verdict'] == 'DIFFER') or \
                    (r['verdict'] == best['verdict'] == 'DIFFER' and r['first'] > best['first']):
                best = r
        return best

    def compare_at(self, obj, names, symbol, secnum, start, end, address):
        s = obj.symbols[symbol]
        name = names.get(s['name'], s['name'])
        result = {'name': name, 'address': address, 'size': end - start, 'first': None, 'unresolved': []}
        sec = obj.sections[secnum - 1]
        ours = sec['data'][start:end]
        theirs = self.exe.read(address, len(ours)) or b''
        result['ours'], result['theirs'] = ours, theirs
        covered = set()
        differences = []
        for offset, sym, typ in sorted(r for r in sec['relocs'] if start <= r[0] < end):
            at = offset - start
            covered.update(range(at, at + 4))
            if at + 4 > len(theirs):
                differences.append((at, 'past the executable function'))
                continue
            want = self.target(obj, names, sym, secnum)
            exe_word = struct.unpack_from('<I', theirs, at)[0]
            if typ == REL32:
                exe_target = (address + at + 4 + exe_word) & 0xFFFFFFFF
                addend = struct.unpack_from('<i', ours, at)[0]
            elif typ == DIR32:
                exe_target = exe_word
                addend = struct.unpack_from('<I', ours, at)[0]
            else:
                continue
            label = names.get(obj.symbols[sym]['name'], obj.symbols[sym]['name'])
            if want is None:
                result['unresolved'].append(label)
                continue
            kind, value = want
            if kind == 'label':
                ok = exe_target == address + (value - start) + (addend if typ == DIR32 else 0)
            elif kind == 'address':
                ok = exe_target == (value + addend if typ == DIR32 else value)
            elif kind == 'one of':
                ok = exe_target in value
            elif kind == 'string':
                ok = self.exe.read(exe_target, len(value)) == value
            else:
                ok = self.exe.read(exe_target, len(value)) == value
            if not ok:
                differences.append((at, 'relocation to ' + label))
        for i in range(len(ours)):
            if i not in covered and (i >= len(theirs) or ours[i] != theirs[i]):
                differences.append((i, 'byte'))
                break
        if differences:
            result['verdict'] = 'DIFFER'
            result['first'] = min(differences)
        else:
            result['verdict'] = 'unresolved' if result['unresolved'] else 'match'
        return result


def side_by_side(r):
    a, b = listing(r['theirs'], r['address']), listing(r['ours'], r['address'])
    lines = ['  %-62s   %s' % ('gamemd', 'VC6 from src')]
    for k in range(max(len(a), len(b))):
        left = a[k].strip() if k < len(a) else ''
        right = b[k].strip() if k < len(b) else ''
        same = left.split('\t')[-1:] == right.split('\t')[-1:]
        lines.append('  %-62.62s %s %-62.62s' % (left, ' ' if same else '|', right))
    return '\n'.join(lines)


# --- the driver -------------------------------------------------------------

def sources(paths):
    out = []
    for folder, _, files in os.walk(os.path.join(ROOT, 'src')):
        for f in sorted(files):
            if f.endswith('.cpp'):
                rel = os.path.relpath(os.path.join(folder, f), os.path.join(ROOT, 'src'))
                if not paths or any(rel == p or rel.startswith(p.rstrip('/') + '/') for p in paths):
                    out.append(rel)
    return sorted(out)


def compile_one(out, rel):
    """Compiles OUT/src/rel into OUT/obj; returns (ok, [(file, line)] of
    errors, text)."""
    obj = os.path.join(out, 'obj', rel[:-4].replace('/', '__') + '.obj')
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    win = 'Z:' + os.path.abspath(obj).replace('/', '\\')
    r = subprocess.run([VC6, 'cl'] + OPTIONS + ['/Fo' + win, rel.replace('/', '\\')],
                       cwd=os.path.join(out, 'src'), capture_output=True, text=True,
                       encoding='cp1252', errors='replace')  # the compiler's code page
    with open(os.path.join(out, 'errors.log'), 'a') as log:
        log.write('== %s\n%s\n' % (rel, r.stdout))
    errors = []
    for line in r.stdout.splitlines():
        m = re.match(r'^(.+?)\((\d+)\) : (?:fatal )?error (C\d+)', line)
        if m:
            path = m.group(1).replace('\\', '/')
            path = re.sub(r'^(?:\./)+', '', path)
            if 'src/' in path and os.path.isabs(path.replace('Z:', '')):
                path = path.split('src/', 1)[1]
            errors.append([path, int(m.group(2)), line, False])
        elif errors and INSTANTIATION_NOTE.search(line):
            errors[-1][3] = True
    return r.returncode == 0 and os.path.exists(obj), errors, r.stdout


# The note VC6 puts under an error it met while instantiating a template:
# the template's text is not at fault, the type it was given is (and the
# note's location is often nowhere near the use), so such an error drops
# nothing. Dropping a shared template's units for one file's argument
# would fail every file that uses the template.
INSTANTIATION_NOTE = re.compile(r'while compiling class-template member function|'
                                r'see reference to (?:class|function) template instantiation')


def load_lines(out):
    lines = {}
    path = os.path.join(out, 'lines.tsv')
    if os.path.exists(path):
        for row in open(path):
            rel, out_line, a, b = row.rstrip('\n').split('\t')
            lines.setdefault(rel, []).append((int(out_line), int(a), int(b)))
    for v in lines.values():
        v.sort()
    return lines


def unit_line(lines, rel, out_line):
    """The source line of the unit that holds an output line."""
    best = None
    for o, a, _ in lines.get(rel, []):
        if o <= out_line:
            best = a
        else:
            break
    return best


def run(args):
    global OPTIONS
    OPTIONS = [o for o in OPTIONS if o not in CODEGEN.split()] + args.options.split()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    drops_path = os.path.join(out, 'drops.tsv')
    open(drops_path, 'a').close()
    todo = sources(args.paths)
    print('%d sources' % len(todo))
    failed = {}
    done = []
    for round_ in range(1, args.rounds + 1):
        subprocess.run([sys.executable, TRANSLATE, '--out', out, '--drops', drops_path]
                       + [os.path.join('src', t) for t in todo], check=True, capture_output=True)
        lines = load_lines(out)
        with ThreadPoolExecutor(args.jobs) as pool:
            results = list(pool.map(lambda rel: (rel, compile_one(out, rel)), todo))
        new_drops = set()
        retry = []
        for rel, (ok, errors, text) in results:
            if ok:
                done.append(rel)
                failed.pop(rel, None)
                continue
            failed[rel] = text
            hit = False
            # Once VC6 has lost its way in one header, every header after
            # it reports errors of its own: only the file of the first
            # error and the source itself are at fault this round (the
            # next round reaches the next header if it is at fault too).
            first = next((e[0] for e in errors if not e[3]), None)
            for path, line, _, instantiating in errors:
                if instantiating or path not in (first, rel):
                    continue
                at = unit_line(lines, path, line)
                if at is not None:
                    new_drops.add((path, at))
                    hit = True
            if hit:
                retry.append(rel)
        known = {tuple(l.rstrip('\n').split('\t')[:2]) for l in open(drops_path)}
        fresh = [(p, a) for p, a in sorted(new_drops) if (p, str(a)) not in known]
        with open(drops_path, 'a') as f:
            for p, a in fresh:
                f.write('%s\t%d\n' % (p, a))
        print('round %d: %d compiled, %d failed, %d units dropped' % (round_, len(done), len(failed), len(fresh)))
        todo = retry if fresh else []
        if not todo:
            break
    with open(os.path.join(out, 'failed.txt'), 'w') as f:
        for rel, text in sorted(failed.items()):
            f.write('== %s\n%s\n' % (rel, text))
    compare_all(out, done)


def compare_all(out, done):
    exe, index = Exe(), Index(os.path.join(out, 'index.tsv'), os.path.join(out, 'globals.tsv'))
    m = Matcher(exe, index)
    counts = {}
    rows = []
    paths = [os.path.join(out, 'obj', rel[:-4].replace('/', '__') + '.obj') for rel in done]
    with ThreadPoolExecutor(4) as pool:
        all_names = list(pool.map(demangled_names, paths))
    for rel, obj_path, names in zip(done, paths, all_names):
        obj = Obj(obj_path)
        for symbol, secnum, start, end in obj.functions():
            r = m.compare(obj, names, symbol, secnum, start, end)
            counts[r['verdict']] = counts.get(r['verdict'], 0) + 1
            first = '+0x%X %s' % r['first'] if r['first'] else ''
            rows.append(('0x%X' % r['address'] if r['address'] is not None else '-', r['verdict'], str(r['size']),
                         r['name'], first, ', '.join(sorted(set(r['unresolved']))), rel))
    with open(os.path.join(out, 'report.tsv'), 'w') as f:
        for row in sorted(rows):
            f.write('\t'.join(row) + '\n')
    print('compiled functions: ' + ', '.join('%d %s' % (n, v) for v, n in sorted(counts.items(), key=lambda x: -x[1])))
    # a function compiled in several files (a template's, an inline one)
    # counts once, at its best verdict
    rank = {'match': 0, 'unresolved': 1, 'DIFFER': 2}
    best = {}
    for row in rows:
        if row[0] != '-' and row[1] in rank:
            best[row[0]] = min(best.get(row[0], 9), rank[row[1]])
    by = {}
    for v in best.values():
        by[v] = by.get(v, 0) + 1
    print('executable functions: %d match, %d unresolved, %d DIFFER' % tuple(by.get(i, 0) for i in range(3)))


def recompare(args):
    """The indexes made again, every object already compiled compared."""
    out = os.path.abspath(args.out)
    subprocess.run([sys.executable, TRANSLATE, '--out', out, '--drops', os.path.join(out, 'drops.tsv'), '--index-only'],
                   check=True, capture_output=True)
    done = [rel for rel in sources(args.paths)
            if os.path.exists(os.path.join(out, 'obj', rel[:-4].replace('/', '__') + '.obj'))]
    compare_all(out, done)


def show(args):
    out = os.path.abspath(args.out)
    want = int(args.address, 16)
    for row in open(os.path.join(out, 'report.tsv')):
        f = row.rstrip('\n').split('\t')
        if f[0] != '-' and int(f[0], 16) == want:
            obj_path = os.path.join(out, 'obj', f[6][:-4].replace('/', '__') + '.obj')
            obj = Obj(obj_path)
            names = demangled_names(obj_path)
            m = Matcher(Exe(), Index(os.path.join(out, 'index.tsv'), os.path.join(out, 'globals.tsv')))
            for symbol, secnum, start, end in obj.functions():
                if names.get(obj.symbols[symbol]['name'], obj.symbols[symbol]['name']) == f[3]:
                    r = m.compare(obj, names, symbol, secnum, start, end)
                    print('%s %s %s' % (f[0], r['verdict'], r['name']))
                    if r['first']:
                        print('first difference at +0x%X (%s)' % r['first'])
                    if r['unresolved']:
                        print('unresolved: ' + ', '.join(sorted(set(r['unresolved']))))
                    print(side_by_side(r))
            return


def compare_obj(args):
    exe, index = Exe(), Index(os.path.join(os.path.abspath(args.out), 'index.tsv'), os.path.join(os.path.abspath(args.out), 'globals.tsv'))
    obj = Obj(args.obj)
    names = demangled_names(args.obj)
    m = Matcher(exe, index)
    counts = {}
    for symbol, secnum, start, end in obj.functions():
        r = m.compare(obj, names, symbol, secnum, start, end)
        if args.only and args.only not in r['name']:
            continue
        counts[r['verdict']] = counts.get(r['verdict'], 0) + 1
        where = ' 0x%X' % r['address'] if r['address'] is not None else ''
        extra = '  first at +0x%X (%s)' % r['first'] if r['first'] else ''
        if r['unresolved']:
            extra += '  unresolved: ' + ', '.join(sorted(set(r['unresolved'])))
        print('%-10s%s %s (%d bytes)%s' % (r['verdict'], where, r['name'], r['size'], extra))
        if args.show and r['verdict'] == 'DIFFER':
            print(side_by_side(r))
    print(', '.join('%d %s' % (n, v) for v, n in sorted(counts.items())))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='command', required=True)
    r = sub.add_parser('run')
    r.add_argument('paths', nargs='*')
    r.add_argument('--jobs', type=int, default=4)
    r.add_argument('--options', default=CODEGEN, help='code generation options (default: %(default)s)')
    r.add_argument('--rounds', type=int, default=8)
    r.add_argument('--out', default=os.path.join(ROOT, 'build-vc6'))
    c = sub.add_parser('compare')
    c.add_argument('obj')
    c.add_argument('--only')
    c.add_argument('--show', action='store_true')
    c.add_argument('--out', default=os.path.join(ROOT, 'build-vc6'))
    rc = sub.add_parser('recompare')
    rc.add_argument('paths', nargs='*')
    rc.add_argument('--out', default=os.path.join(ROOT, 'build-vc6'))
    s = sub.add_parser('show')
    s.add_argument('address')
    s.add_argument('--out', default=os.path.join(ROOT, 'build-vc6'))
    args = ap.parse_args()
    {'run': run, 'compare': compare_obj, 'show': show, 'recompare': recompare}[args.command](args)


if __name__ == '__main__':
    main()
