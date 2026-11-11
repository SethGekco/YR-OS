#!/usr/bin/env python3
"""List the vector-template functions that repeat a converted template body.

  tools/vectors.py            rewrites ledger/vectors.tsv (no arguments)

The executable holds VectorClass<T>, DynamicVectorClass<T> and TypeList<T>
once per element type: about 410 vtables of seven slots, some 2,400 small
functions. src/runtime/vectorclass.h converts each member once, as a
template; another instantiation is converted as soon as it is shown to be
the same code, and is then claimed with a marker and an explicit
instantiation in the element type's .cpp:

    // gamemd 0x71FC40 VectorClass<TEventClass *>::SetCapacity(int, TEventClass * *)
    template bool VectorClass<TEventClass *>::SetCapacity(int, TEventClass * *);

This tool does the showing. It reads

  ledger/vtables.tsv     every vtable whose RTTI class is VectorClass<T>,
                         DynamicVectorClass<T>, TypeList<T> or CounterClass
  ledger/functions.tsv   the status and size of each slot's target
  ledger/library.tsv     the runtime functions (operator new and delete keep
                         their names in the comparison)
  re/decomp/functions    the pseudocode
  src/                   the markers that already claim a vector member (the
                         references) and the headers that declare types

and compares every slot target still at `pseudocode` with the references of
the same member.

Which member a slot is:

  slot  VectorClass vtable   DynamicVectorClass / TypeList vtable
  0     ~VectorClass         ~DynamicVectorClass / ~TypeList (same body)
  1     operator==           VectorClass's
  2     SetCapacity          DynamicVectorClass::SetCapacity
  3     Clear                DynamicVectorClass::Clear
  4     FindItemIndex        DynamicVectorClass::FindItemIndex
  5     GetItemIndex         VectorClass's
  6     GetItem              VectorClass's

A function that sits in several vtables is listed once, under the least
derived one (VectorClass, then DynamicVectorClass, then TypeList); the others
are in the `also` column. A derived vtable that holds a copy of its own of a
base member (the compiler emitted VectorClass<T>::GetItemIndex twice, say)
gets a row of its own with `copy` set: it is one more address of the same
C++ member, claimed by a second marker above the same instantiation.

References are the functions that carry a marker naming a vector member:
`// gamemd 0xADDRESS VectorClass<...>::Member(...)` on a template definition
in runtime/vectorclass.h or on an explicit instantiation anywhere in src/.
The markers are read here, not taken from the ledger's status, so a marker
ledger.py cannot parse (one with an apostrophe in its note) still counts.
All destructors (VectorClass, DynamicVectorClass, TypeList, CounterClass)
are one pool: the derived ones have VectorClass's inlined and nothing of
their own.

Normalization of a pseudocode file before two are compared:

  - the `//` header lines go;
  - the function's own name becomes SELF;
  - every other name that ends in an address (FUN_, DAT_, PTR_FUN_, LAB_ and
    the like) becomes its prefix and a number in order of first appearance;
    the functions of ledger/library.tsv keep their names, so a call of
    operator delete only equals a call of operator delete;
  - in the members whose template body depends on sizeof(T) (SetCapacity,
    GetItemIndex, GetItem and, for named non-vtable members, the
    constructors, operator=, AddItem, RemoveItem, Remove) the element size N
    becomes SIZE where it stands as a size: `* N`, `+ -N`, a
    `(undefinedN *)` element access, and GetItemIndex's `>> log2 N` or
    `/ N`. Clear, the destructors, operator== and FindItemIndex are compared
    without it: nothing in their bodies is a size.

N comes from the element type's own GetItemIndex (`item - Items` divides by
sizeof(T)); it is dropped, and nothing is replaced, when the allocation in
the same type's SetCapacity multiplies by another number.

One check beyond the text: a destructor must store the vtable of
VectorClass<T> for its own T (the stored address is otherwise normalized
away). A destructor that stores anything else is `differs`.

Equal normal forms are a match; the reference named is the first of: a
marker in runtime/vectorclass.h, a function the ledger has as converted or
verified, the lowest address. A function equal to no reference is `differs`
and must not be claimed: its element type has constructors, an operator==
of its own, or a size the compiler copied differently, so the code is not
the template body the references were converted from.

Whether the element type is declared: T (without `*` and `const`) is

  - a built-in type (owner: src/runtime/vectorclass.cpp);
  - a class, struct, union or enum defined in a header under src/, or a
    `using` alias at namespace scope, or a class forward-declared inside a
    defined class (HouseClass::BuildChoiceClass);
  - a vector of one of these (DynamicVectorClass<char*>);
  - known under another spelling: the tree's spelling is taken from an
    existing marker for a function of the same RTTI class
    (`MultiplayerTeam*` is `MPTeam *`), or an RTTI name `Outer::Inner` is
    the tree's `Inner` defined in the header that defines `Outer`
    (`SlaveManagerClass::SlaveControl`), or an unqualified RTTI name is the
    tree's only `Outer::Name` (`KamikazeControl`).

A forward declaration at namespace scope (`class ConvertClass;`) is not a
declaration here: the class has no header yet. The owner is the .cpp next to
the declaring header; `-` when there is none.

Named non-vtable members (constructors, AddItem, RemoveItem, Remove ...) are
listed too, but only when the name in ledger/functions.tsv already says
which instantiation the function is (`DynamicVectorClass<Foo*>::AddItem`)
and the same comparison finds a reference; they have `-` for vtable and
slot. A function Ghidra left as FUN_ is never guessed at.

ledger/vectors.tsv, one row per vtable-slot function still at `pseudocode`
in the ledger (and per matching named member), sorted by address:

  address        the function
  size           its size in bytes
  vtable, slot   the vtable it is listed under and its slot
  instantiation  that vtable's RTTI class
  element        the RTTI element type
  reference      the reference it equals, or `differs`
  declared       yes / no: is the element type declared in the tree
  header         the declaring header (`builtin` for a built-in type)
  member         the C++ member (`VectorClass::SetCapacity`)
  copy           `copy` when the vtable is a derived class's and the member
                 a base's (the base's own vtable has another address for
                 it), else `-`
  type           the element type as the tree spells it, or `-`
  elementsize    N, or `?`
  owner          the .cpp the instantiation belongs in, or `-`
  also           other vtable:slot pairs holding the same function, or `-`
  claimed        the file whose marker already claims the address (the
                 ledger has not been rebuilt since), or `-`

A row with a reference, `declared` yes, an owner and no `claimed` can be
claimed; the summary printed at the end counts them. The claim is a block at
the end of `owner`, one block per element type, one explicit instantiation
per C++ member (a second one of the same member is an error) under one
marker per address:

    // gamemd 0x71FE60 VectorClass<TEventClass *>::~VectorClass() (deleting)
    // gamemd 0x71FEB0 DynamicVectorClass<TEventClass *>::~DynamicVectorClass() (deleting)
    template VectorClass<TEventClass *>::~VectorClass();
    // gamemd 0x71FD60 VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const
    // gamemd 0x71FBD0 VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const (the DynamicVectorClass vtable copy)
    template int VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const;

The destructors of the derived vtables (DynamicVectorClass, TypeList) are
markers above VectorClass's instantiation (theirs are implicit); a `copy`
row is a second marker above its member's instantiation. A marker's note
takes no apostrophe: tools/ledger.py's name pattern has none and would skip
the whole marker.
"""
import csv
import os
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEDGER = os.path.join(ROOT, 'ledger')
SRC = os.path.join(ROOT, 'src')
FUNCTIONS = os.path.join(ROOT, 're', 'decomp', 'functions')
OUT = os.path.join(LEDGER, 'vectors.tsv')
TEMPLATE_HEADER = 'src/runtime/vectorclass.h'
BUILTIN_OWNER = 'src/runtime/vectorclass.cpp'

KINDS = ('VectorClass', 'DynamicVectorClass', 'TypeList', 'CounterClass')
RANK = {kind: rank for rank, kind in enumerate(KINDS)}
BASE_MEMBERS = {1: 'operator==', 5: 'GetItemIndex', 6: 'GetItem'}
OWN_MEMBERS = {2: 'SetCapacity', 3: 'Clear', 4: 'FindItemIndex'}
# Members whose template body depends on sizeof(T) in a way the pseudocode
# shows as a constant.
SIZED = {'constructor', 'copy constructor', 'operator=', 'SetCapacity', 'GetItemIndex',
         'GetItem', 'AddItem', 'RemoveItem', 'Remove'}
BUILTINS = {'bool', 'char', 'signed char', 'unsigned char', 'short', 'unsigned short', 'int',
            'unsigned int', 'long', 'unsigned long', 'float', 'double', 'wchar_t', 'void'}

VECTOR_CLASS = re.compile(r'(VectorClass|DynamicVectorClass|TypeList)<(.*)>$')
MARK = re.compile(r'//\s*gamemd\s+(0x[0-9a-fA-F]{6,8})(?:[ \t]+(\S[^\n]*?))?[ \t]*$', re.M)
ADDRESSED = re.compile(r'\b([A-Za-z_][A-Za-z_0-9]*?)_([0-9a-fA-F]{8})\b')
STORED_VTABLE = re.compile(r'&PTR_[A-Za-z]+_([0-9a-fA-F]{8})\b')
SHIFT = re.compile(r'return \(uint\)\((.*)\) >> (\d+);')
DIVIDE = re.compile(r'return \(uint\)\((.*)\) / (0x[0-9a-fA-F]+|\d+);')
ALLOCATION = re.compile(r'operator_new\(\w+ (\*|<<) (0x[0-9a-fA-F]+|\d+)( \+ 4)?\)')
ALLOCATION_OF_ONE = re.compile(r'operator_new\(\w+\)')

# Comments and literals, removed from a header before its scopes are read.
STRIP = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
HEADER_TOKEN = re.compile(
    r'\{|\}'
    r'|\bnamespace\s*(?P<ns>[A-Za-z_][\w:]*)?\s*\{'
    r'|\b(?:class|struct|union|enum)\b(?:\s+(?:class|struct))?(?:\s+alignas\s*\([^)]*\))?'
    r'(?:\s*\[\[[^\]]*\]\])*\s+(?P<defined>[A-Za-z_]\w*)\s*(?:final\b\s*)?(?::[^{;]*)?\{'
    r'|\busing\s+(?P<alias>[A-Za-z_]\w*)\s*='
    r'|(?P<friend>\bfriend\s+)?\b(?:class|struct)\s+(?P<forward>[A-Za-z_]\w*)\s*;')


def norm(address):
    return '0x%06x' % int(address, 16)


def read_tsv(name):
    with open(os.path.join(LEDGER, name), newline='') as f:
        return list(csv.DictReader(f, delimiter='\t'))


def split_template(text, start):
    """The index just past the `>` that closes the `<` before `start`."""
    depth, i = 1, start
    while i < len(text) and depth:
        if text[i] == '<':
            depth += 1
        elif text[i] == '>':
            depth -= 1
        i += 1
    return i if depth == 0 else -1


def parse_member(text):
    """(kind, element, member) of a marker or ledger name that names a vector
    member, else None. `VectorClass<Foo *>::SetCapacity(int, Foo * *)` gives
    ('VectorClass', 'Foo *', 'SetCapacity')."""
    m = re.match(r'(VectorClass|DynamicVectorClass|TypeList)<', text)
    if m:
        end = split_template(text, m.end())
        if end < 0:
            return None
        kind, element, rest = m.group(1), text[m.end():end - 1].strip(), text[end:]
    elif text.startswith('CounterClass::'):
        kind, element, rest = 'CounterClass', 'int', text[len('CounterClass'):]
    else:
        return None
    m = re.match(r'::\s*(~?\w+|operator\s*==|operator\s*=)\s*\((.*)$', rest)
    if not m:
        return None
    name, arguments = m.group(1).replace(' ', ''), m.group(2).strip()
    if name.startswith('~'):
        return kind, element, 'destructor'
    if name == kind:
        return kind, element, 'constructor' if arguments.startswith('int') else 'copy constructor'
    return kind, element, name


def pool_of(kind, member):
    """The references a member is compared with: every destructor is one
    pool; everything else is its class and name."""
    return 'destructor' if member == 'destructor' else '%s::%s' % (kind, member)


def member_of_slot(kind, slot):
    """(class the member belongs to, member) of a vtable slot."""
    if slot == 0:
        return kind, 'destructor'
    if slot in BASE_MEMBERS:
        return 'VectorClass', BASE_MEMBERS[slot]
    if kind == 'VectorClass':
        return 'VectorClass', OWN_MEMBERS[slot]
    if kind == 'CounterClass':
        return ('CounterClass' if slot == 3 else 'VectorClass'), OWN_MEMBERS[slot]
    return 'DynamicVectorClass', OWN_MEMBERS[slot]


def member_label(kind, member):
    if member == 'destructor':
        return '%s::~%s' % (kind, kind)
    return '%s::%s' % (kind, member)


def number(text):
    return int(text, 16) if text.startswith('0x') else int(text)


def spell(n):
    """A constant the way Ghidra prints it."""
    return str(n) if n < 10 else hex(n)


class Pseudocode:
    """The pseudocode files, read once each."""

    def __init__(self, library):
        self.library = library
        self.cache = {}
        self.normals = {}

    def body(self, address):
        if address not in self.cache:
            path = os.path.join(FUNCTIONS, '%s.c' % address)
            try:
                with open(path, errors='replace') as f:
                    lines = [line.rstrip() for line in f if not line.startswith('//')]
            except OSError:
                lines = None
            self.cache[address] = '\n'.join(lines).strip() if lines is not None else None
        return self.cache[address]

    def normal(self, address, member, size):
        """The normal form of a function compared as `member` of an element
        type `size` bytes wide (None: unknown, nothing is replaced)."""
        key = (address, member in SIZED and size, member == 'GetItemIndex')
        if key not in self.normals:
            self.normals[key] = self.normalize(address, member, size)
        return self.normals[key]

    def normalize(self, address, member, size):
        text = self.body(address)
        if text is None:
            return None
        own = 'fun_%08x' % int(address, 16)
        names, counts = {}, Counter()

        def rename(m):
            token = m.group(0)
            if token.lower() == own:
                return 'SELF'
            prefix = m.group(1)
            if prefix in ('FUN', 'thunk_FUN') and norm('0x' + m.group(2)) in self.library:
                return token
            if token not in names:
                counts[prefix] += 1
                names[token] = '%s_%d' % (prefix, counts[prefix])
            return names[token]

        text = ADDRESSED.sub(rename, text)
        if member in SIZED and size:
            n = spell(size)
            text = re.sub(r'\* %s\b' % n, '* SIZE', text)
            text = re.sub(r'\+ -%s\b' % n, '+ -SIZE', text)
            if size in (1, 2, 4, 8):
                text = text.replace('(undefined%d *)' % size, '(undefinedT *)')
            if member == 'GetItemIndex':
                if size > 1 and size & (size - 1) == 0:
                    text = re.sub(r'\) >> %d;' % (size.bit_length() - 1), ') / SIZE;', text)
                else:
                    text = re.sub(r'\) / %s;' % n, ') / SIZE;', text)
        return text

    def divisor(self, address):
        """sizeof(T) as a GetItemIndex divides by it, or None."""
        text = self.body(address)
        if text is None:
            return None
        m = SHIFT.search(text)
        if m:
            return 1 << int(m.group(2))
        m = DIVIDE.search(text)
        if m:
            return number(m.group(2))
        if re.search(r'return param_1 - \*\(int \*\)\(in_ECX \+ 4\);', text):
            return 1
        return None

    def allocation(self, address):
        """sizeof(T) as a SetCapacity allocates by it, or None."""
        text = self.body(address)
        if text is None:
            return None
        m = ALLOCATION.search(text)
        if m:
            n = number(m.group(2))
            return 1 << n if m.group(1) == '<<' else n
        if ALLOCATION_OF_ONE.search(text):
            return 1
        return None

    def stored_vtables(self, address):
        """The vtable addresses a function stores, in order."""
        text = self.body(address) or ''
        return [norm('0x' + a) for a in STORED_VTABLE.findall(text)]


def scan_markers():
    """address -> [(file, marker text)], files in sorted order."""
    found = defaultdict(list)
    for dirpath, dirs, files in os.walk(SRC):
        dirs.sort()
        for name in sorted(files):
            if not name.endswith(('.cpp', '.h', '.hpp', '.cc', '.c')):
                continue
            path = os.path.join(dirpath, name)
            with open(path, errors='replace') as f:
                text = f.read()
            rel = os.path.relpath(path, ROOT)
            for m in MARK.finditer(text):
                found[norm(m.group(1))].append((rel, (m.group(2) or '').strip()))
    return found


def scan_headers():
    """Qualified name -> header for every class, struct, union or enum
    defined under src/, every `using` alias at namespace scope and every
    class forward-declared inside a class. The first header in path order
    wins (tools/decls.py keeps definitions unique)."""
    declared = {}
    for dirpath, dirs, files in os.walk(SRC):
        dirs.sort()
        for name in sorted(files):
            if not name.endswith(('.h', '.hpp', '.hh', '.hxx')):
                continue
            path = os.path.join(dirpath, name)
            with open(path, errors='replace') as f:
                text = f.read()
            rel = os.path.relpath(path, ROOT)
            text = STRIP.sub(lambda m: ' ' if m.group(0)[0] == '/' else '""', text)
            scopes = []                # ('ns' | 'class' | 'block', name)
            for m in HEADER_TOKEN.finditer(text):
                token = m.group(0)
                qualifier = [n for kind, n in scopes if n]
                if token == '{':
                    scopes.append(('block', None))
                elif token == '}':
                    if scopes:
                        scopes.pop()
                elif m.group('defined'):
                    declared.setdefault('::'.join(qualifier + [m.group('defined')]), rel)
                    scopes.append(('class', m.group('defined')))
                elif m.group('alias'):
                    if all(kind == 'ns' for kind, _ in scopes):
                        declared.setdefault('::'.join(qualifier + [m.group('alias')]), rel)
                elif m.group('forward'):
                    if scopes and scopes[-1][0] == 'class' and not m.group('friend'):
                        declared.setdefault('::'.join(qualifier + [m.group('forward')]), rel)
                else:
                    scopes.append(('ns', m.group('ns') or None))
    return declared


def split_element(element):
    """('Foo', ' const *') of 'Foo const*': the type and its pointer part,
    the latter spelled as the tree spells it."""
    base, suffix = element.strip(), ''
    while True:
        if base.endswith('*'):
            base, suffix = base[:-1].rstrip(), ' *' + suffix
        elif base.endswith(' const'):
            base, suffix = base[:-len(' const')].rstrip(), ' const' + suffix
        else:
            return base, suffix


def squeeze(text):
    return re.sub(r'\s+', '', text)


class Types:
    """Where an RTTI element type is declared in the tree."""

    def __init__(self, declared, learned):
        self.declared = declared
        self.learned = learned          # squeezed RTTI base -> tree base
        self.by_last = defaultdict(list)
        for qualified in declared:
            self.by_last[qualified.split('::')[-1]].append(qualified)

    def base(self, base):
        """(tree spelling, header) of a type without pointer or const, or
        (None, None)."""
        if base in BUILTINS:
            return base, 'builtin'
        m = re.match(r'(VectorClass|DynamicVectorClass)<(.*)>$', base)
        if m:
            inner, header = self.element(m.group(2))
            if inner is None:
                return None, None
            return '%s<%s>' % (m.group(1), inner), TEMPLATE_HEADER
        if '<' in base:
            return None, None
        if base in self.declared:
            return base, self.declared[base]
        tree = self.learned.get(squeeze(base))
        if tree in self.declared:
            return tree, self.declared[tree]
        parts = base.split('::')
        if len(parts) > 1:
            # Outer::Inner declared as Inner in Outer's own header.
            outer, inner = '::'.join(parts[:-1]), parts[-1]
            if outer in self.declared and self.declared.get(inner) == self.declared[outer]:
                return inner, self.declared[inner]
        else:
            # Name declared as exactly one Outer::Name.
            nested = [q for q in self.by_last[base] if q != base]
            if len(nested) == 1:
                return nested[0], self.declared[nested[0]]
        return None, None

    def element(self, element):
        """(tree spelling, header) of an RTTI element type, or (None, None)."""
        base, suffix = split_element(element)
        tree, header = self.base(base)
        if tree is None:
            return None, None
        return tree + suffix, header


def owner_of(header):
    if header == 'builtin' or header == TEMPLATE_HEADER:
        return BUILTIN_OWNER
    source = os.path.splitext(header)[0] + '.cpp'
    return source if os.path.exists(os.path.join(ROOT, source)) else '-'


def main():
    functions = {norm(r['address']): r for r in read_tsv('functions.tsv')}
    library = {norm(r['address']) for r in read_tsv('library.tsv')}
    code = Pseudocode(library)

    # The vector vtables: address -> (kind, RTTI class, element), and the
    # slots of each function.
    vtables = {}
    slots = defaultdict(list)           # function -> [(vtable, slot)]
    for row in read_tsv('vtables.tsv'):
        m = VECTOR_CLASS.match(row['class'])
        if m:
            kind, element = m.group(1), m.group(2)
        elif row['class'] == 'CounterClass':
            kind, element = 'CounterClass', 'int'
        else:
            continue
        vtable = norm(row['vtable'])
        vtables[vtable] = (kind, row['class'], element)
        slots[norm(row['target'])].append((vtable, int(row['slot'])))
    base_vtables = defaultdict(set)     # element -> its VectorClass vtables
    for vtable, (kind, _, element) in vtables.items():
        if kind == 'VectorClass':
            base_vtables[element].add(vtable)

    # The element size of each type, from its GetItemIndex and SetCapacity.
    divisors, allocations = defaultdict(set), defaultdict(set)
    for address, places in slots.items():
        for vtable, slot in places:
            element = vtables[vtable][2]
            if slot == 5:
                divisors[element].add(code.divisor(address))
            elif slot == 2:
                allocations[element].add(code.allocation(address))
    sizes = {}
    for element, found in divisors.items():
        allocated = allocations[element] - {None}
        if len(found) == 1 and None not in found and allocated <= found:
            sizes[element] = next(iter(found))

    # The references: every marker that names a vector member.
    markers = scan_markers()
    references = defaultdict(list)      # pool -> [(address, file, member, element as written)]
    learned = {}                        # squeezed RTTI base -> tree base
    for address in sorted(markers):
        for rel, text in markers[address]:
            parsed = parse_member(text)
            if not parsed or code.body(address) is None:
                continue
            kind, element, member = parsed
            references[pool_of(kind, member)].append((address, rel, member, element))
            # How the tree spells the element type of this function's vtable.
            if element != 'T' and address in slots:
                rtti = split_element(vtables[slots[address][0][0]][2])[0]
                tree = split_element(element)[0]
                if squeeze(rtti) != squeeze(tree):
                    learned.setdefault(squeeze(rtti), tree)
            break

    def rank(reference):
        address, rel = reference[0], reference[1]
        status = functions.get(address, {}).get('status', 'pseudocode')
        return (rel != TEMPLATE_HEADER, status == 'pseudocode', address)

    def reference_size(reference):
        """The element size a reference is normalized with: its vtable's
        element type's; for a member outside the vtables, the size of the
        element type its marker names (a pointer or the template's own T,
        converted from 4-byte instantiations, is 4)."""
        address, element = reference[0], reference[3]
        if address in slots:
            return sizes.get(vtables[slots[address][0][0]][2])
        for rtti, size in sizes.items():
            if squeeze(rtti) == squeeze(element):
                return size
        return 4 if element == 'T' or element.endswith('*') else None

    # pool -> normal form -> the references that have it, best first.
    index = defaultdict(lambda: defaultdict(list))
    for pool, found in references.items():
        for reference in sorted(found, key=rank):
            text = code.normal(reference[0], reference[2], reference_size(reference))
            if text is not None:
                index[pool][text].append(reference[0])

    def compare(address, kind, member, element):
        """The reference `address` equals as `member`, or None."""
        mine = code.normal(address, member, sizes.get(element))
        for other in index[pool_of(kind, member)].get(mine, ()):
            if other != address:
                return other
        return None

    def stores_own_vtable(address, element):
        """A destructor's check: every vtable it stores belongs to its own
        element type and the last one (the innermost base's) is
        VectorClass<T>'s."""
        stored = code.stored_vtables(address)
        return bool(stored and stored[-1] in base_vtables[element]
                    and all(vtables.get(v, ('', '', None))[2] == element for v in stored))

    types = Types(scan_headers(), learned)
    rows = []

    for address in sorted(slots):
        function = functions.get(address)
        if function is None or function['status'] != 'pseudocode':
            continue
        places = sorted(slots[address], key=lambda p: (RANK[vtables[p[0]][0]], p[0], p[1]))
        vtable, slot = places[0]
        kind, rtti, element = vtables[vtable]
        member_kind, member = member_of_slot(kind, slot)
        # The same function under another slot number or element type would
        # be two different members: not a template body.
        consistent = all(s == slot and vtables[v][2] == element for v, s in places)
        reference = compare(address, member_kind, member, element) if consistent else None
        if reference and member == 'destructor' and not stores_own_vtable(address, element):
            reference = None
        # A copy: a base's member listed under a derived vtable only, so the
        # base's own vtable has another address for it.
        copy = 'copy' if member_kind != kind and member != 'destructor' else '-'
        tree, header = types.element(element)
        rows.append({
            'address': address,
            'size': function['size'],
            'vtable': vtable,
            'slot': str(slot),
            'instantiation': rtti,
            'element': element,
            'reference': reference or 'differs',
            'declared': 'yes' if tree else 'no',
            'header': header or '-',
            'member': member_label(member_kind, member),
            'copy': copy,
            'type': tree or '-',
            'elementsize': str(sizes[element]) if element in sizes else '?',
            'owner': owner_of(header) if tree else '-',
            'also': ' '.join('%s:%d' % p for p in places[1:]) or '-',
            'claimed': markers[address][0][0] if address in markers else '-',
        })

    # Non-vtable members whose ledger name says which instantiation they are
    # and which equal a reference. The name may spell the element type as
    # the RTTI does or as the tree does.
    by_spelling = {}                    # squeezed spelling -> RTTI element
    for _, _, element in vtables.values():
        by_spelling.setdefault(squeeze(element), element)
        base, suffix = split_element(element)
        if squeeze(base) in learned:
            by_spelling.setdefault(squeeze(learned[squeeze(base)] + suffix), element)
    for address in sorted(functions):
        function = functions[address]
        if function['status'] != 'pseudocode' or address in slots:
            continue
        parsed = parse_member(function['name'])
        if not parsed or parsed[0] == 'CounterClass':
            continue
        kind, written, member = parsed
        element = by_spelling.get(squeeze(written), written)
        if element not in sizes and element.endswith('*'):
            sizes[element] = 4          # a pointer the vtables do not know
        reference = compare(address, kind, member, element)
        if reference and member == 'destructor' and not stores_own_vtable(address, element):
            reference = None
        if not reference:
            continue
        tree, header = types.element(element)
        rows.append({
            'address': address,
            'size': function['size'],
            'vtable': '-',
            'slot': '-',
            'instantiation': '%s<%s>' % (kind, written),
            'element': element,
            'reference': reference,
            'declared': 'yes' if tree else 'no',
            'header': header or '-',
            'member': member_label(kind, member),
            'copy': '-',
            'type': tree or '-',
            'elementsize': str(sizes[element]) if element in sizes else '?',
            'owner': owner_of(header) if tree else '-',
            'also': '-',
            'claimed': markers[address][0][0] if address in markers else '-',
        })

    rows.sort(key=lambda r: r['address'])
    columns = ['address', 'size', 'vtable', 'slot', 'instantiation', 'element', 'reference',
               'declared', 'header', 'member', 'copy', 'type', 'elementsize', 'owner', 'also',
               'claimed']
    with open(OUT, 'w', newline='') as f:
        f.write('\t'.join(columns) + '\n')
        for row in rows:
            f.write('\t'.join(row[c] for c in columns) + '\n')

    matched = [r for r in rows if r['reference'] != 'differs']
    differs = len(rows) - len(matched)
    missing = [r for r in matched if r['declared'] == 'no']
    ownerless = [r for r in matched if r['declared'] == 'yes' and r['owner'] == '-']
    claimed = [r for r in matched if r['claimed'] != '-']
    open_ = [r for r in matched if r['declared'] == 'yes' and r['owner'] != '-' and r['claimed'] == '-']
    print('%d functions at pseudocode: %d match a reference, %d differ' % (len(rows), len(matched), differs))
    print('of the matches: %d element type not declared, %d declared without a .cpp, '
          '%d already claimed by a marker, %d to claim' % (len(missing), len(ownerless), len(claimed), len(open_)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
