#!/usr/bin/env python3
"""Generate the object bridge of tools/oracle/match: for every class or
struct whose header gives its fields' places in the executable (a field
line ending in `// +0xNN`), a visitor function that names each field with
its executable offset, and the executable's vtables for it (rtti.py).

  tools/oracle/match/bridge.py OUT.h [--exe re/gamemd-spawn.exe] [--compile 'g++ ... -fsyntax-only']

The generated file (never committed; run.sh writes it into build-win32/)
holds, in namespace Match::Fields,

  template<class V> void Visit(V & v, Class & o, unsigned base);
  template<> struct Exe_Vtables<Class> { Known, List[] };
  Exe_Rtti[]: every vtable the RTTI names, by the class's C++ name;
  template<class V> void Visit_Globals(V & v);

Visit calls Visit on the class's first base (at the same base), then
`v(base + 0xNN, "Class::Field", o.Field)` for each of its own fields; the
visitors of bridge.h copy, randomize and compare through it. A field line
the parser cannot take (several names, a bit-field, a reference, a
function pointer) is left out and listed in a comment of the output.
Visit_Globals takes every `static T Name; // 0xADDR` (in a class) and
`extern T Name; // 0xADDR` (in a namespace) as a field of the
executable's image at that address, through Bounded (an array visited
only up to the next placed global), and every reference so placed
(`static T & Name; // 0xADDR`) after the objects, unless one is at its
address: a reference is often another global or a part of one
(ArrayItems, the map object seen as each of its bases): Reference (in
bridge_visit.h) visits one only where it is no part of an object global
at the same distance, an alias. With --compile, globals the compiler rejects
are left out, up to twelve rounds.
"""
import argparse, os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(__file__))
import rtti  # noqa: E402

FIELD_NOTE = re.compile(r'^\s*\+0x([0-9A-Fa-f]+)\b')
GLOBAL_NOTE = re.compile(r'^\s*0x([0-9A-Fa-f]{6})\b')
CLASS_HEAD = re.compile(r'^\s*(?:template\s*<(?P<tparams>.*)>\s*)?(?P<kind>class|struct|union)\s+(?:alignas\([^)]*\)\s*)?'
                        r'(?P<name>\w+)\s*(?:final\s*)?(?::\s*(?P<bases>[^{;]*))?(?P<open>\{)?\s*$')
TEMPLATE_LINE = re.compile(r'^\s*template\s*<(?P<tparams>.*)>\s*$')
NAMESPACE = re.compile(r'^\s*namespace\s+(\w+(?:::\w+)*)\s*\{')
SKIP_WORDS = ('static', 'using', 'typedef', 'friend', 'virtual', 'enum', 'operator', 'return', 'constexpr', 'mutable')


def split_comment(line):
    # The code before `//` (not inside a string), and the comment after it.
    in_str = None
    i = 0
    while i < len(line):
        ch = line[i]
        if in_str:
            if ch == '\\':
                i += 2
                continue
            if ch == in_str:
                in_str = None
        elif ch in '"\'':
            in_str = ch
        elif line.startswith('//', i):
            return line[:i], line[i + 2:]
        elif line.startswith('/*', i):
            end = line.find('*/', i + 2)
            if end < 0:
                return line[:i], ''
            line = line[:i] + ' ' + line[end + 2:]
            continue
        i += 1
    return line, ''


def strip_init(decl):
    # `Type Name = value` / `Type Name{...}` / `Type Name[4] = {...}` -> `Type Name[4]`
    depth = 0
    for i, ch in enumerate(decl):
        if ch in '<([':
            depth += 1
        elif ch in '>)]':
            depth -= 1
        elif depth == 0 and ch == '=':
            return decl[:i].strip()
    m = re.match(r'^(.*?\w(?:\s*\[[^\]]*\])*)\s*\{.*\}\s*$', decl)
    if m:
        return m.group(1).strip()
    return decl.strip()


def top_level_comma(text):
    depth = 0
    for ch in text:
        if ch in '<([{':
            depth += 1
        elif ch in '>)]}':
            depth -= 1
        elif ch == ',' and depth == 0:
            return True
    return False


def template_args(tparams):
    # 'class T, int N = 3' -> ('class T, int N', 'T, N')
    params, args = [], []
    depth, cur = 0, ''
    for ch in tparams + ',':
        if ch == '<':
            depth += 1
        elif ch == '>':
            depth -= 1
        if ch == ',' and depth == 0:
            p = cur.split('=')[0].strip()
            if p:
                params.append(p)
                args.append(re.findall(r'(\w+)\s*$', p)[0])
            cur = ''
        else:
            cur += ch
    return ', '.join(params), ', '.join(args)


class Klass:
    def __init__(self, qual, name, header, tparams, bases, kind):
        self.qual, self.name, self.header, self.kind = qual, name, header, kind
        self.tparams = tparams
        self.bases = bases
        self.fields = []     # (offset, name, dims)
        self.skipped = []


GLOBALS = []  # (address, reference, qualified name, header): the executable's globals the headers place
DROPPED = set()  # globals the compiler rejected (--compile)
RAW_VTABLES = []  # rtti.vtables(raw=True): (decorated name, offset, vtable, slots)


def parse_header(path, rel):
    classes = []
    stack = []        # entries: ('ns', name, depth) or ('class', Klass, depth) or ('other', None, depth)
    depth = 0
    pending = None    # a class head waiting for its '{'
    template = None
    in_block_comment = False
    for raw in open(path, encoding='utf-8', errors='replace'):
        line = raw.rstrip('\n')
        if in_block_comment:
            end = line.find('*/')
            if end < 0:
                continue
            line = line[end + 2:]
            in_block_comment = False
        code, comment = split_comment(line)
        if '/*' in code:
            code = code[:code.index('/*')]
            in_block_comment = True
        if code.strip().startswith('#'):
            continue
        m = TEMPLATE_LINE.match(code)
        if m:
            template = m.group('tparams')
            continue
        head = CLASS_HEAD.match(code)
        ns = NAMESPACE.match(code)
        if not head and code.strip():
            template = None  # a template line belonged to a function
        inner = stack[-1] if stack else None
        if head and not code.rstrip().endswith(';'):
            tparams = head.group('tparams') or template
            outer = [e[1].qual if e[0] == 'class' else e[1] for e in stack if e[0] in ('ns', 'class')]
            qual = '::'.join(outer + [head.group('name')])
            bases = []
            if head.group('bases'):
                for b in re.split(r',(?![^<]*>)', head.group('bases')):
                    b = re.sub(r'\b(public|protected|private|virtual)\b', '', b).strip()
                    if b:
                        bases.append(b)
            k = Klass(qual, head.group('name'), rel, tparams, bases, head.group('kind'))
            if any(e[0] in ('other', 'union') for e in stack) or (tparams and any(e[0] == 'class' for e in stack)):
                k = None  # inside a function or union, or a member template: not taken
            pending = k if k else 'other'
            template = None
            if head.group('open'):
                depth += 1
                stack.append(('class', pending, depth) if pending != 'other' else ('other', None, depth))
                if pending != 'other':
                    classes.append(pending)
                pending = None
                code = code[code.index('{') + 1:]
            else:
                continue
        elif ns:
            depth += 1
            stack.append(('ns', ns.group(1), depth))
            code = code[code.index('{') + 1:]
            template = None
        # a global with the executable's address: `static T Name; // 0xADDR`
        # in a class, `extern T Name; // 0xADDR` in a namespace
        gnote = GLOBAL_NOTE.match(comment)
        if gnote and code.strip().endswith(';') and stack is not None:
            words = code.replace('*', ' * ').replace('&', ' & ').split()
            in_class = bool(stack) and stack[-1][0] == 'class' and stack[-1][2] == depth
            in_ns = all(e[0] == 'ns' for e in stack) and (not stack or stack[-1][2] == depth)
            # a reference (`static T & Name; // 0xADDR`) names an object
            # defined elsewhere, often another placed global or a part of
            # one (ArrayItems: Array.Items); taken too, after the objects
            reference = bool(re.search(r'[^&]&\s*\w+\s*;\s*$', code))
            ok = ((in_class and 'static' in words) or (in_ns and 'extern' in words)) \
                and ('&' not in words or reference) \
                and '(' not in code and 'const' not in words and 'constexpr' not in words \
                and 'inline' not in words and not top_level_comma(code)
            if ok:
                decl = strip_init(code.strip()[:-1].strip())
                gm = re.match(r'^.*?\b(\w+)\s*((?:\[[^\]]*\]\s*)*)$', decl)
                if gm and not gm.group(1)[0].isdigit():
                    outer = [e[1].qual if e[0] == 'class' else e[1] for e in stack if e[0] in ('ns', 'class')]
                    if not (in_class and stack[-1][1].tparams):
                        GLOBALS.append((int(gnote.group(1), 16), reference, '::'.join(outer + [gm.group(1)]), rel))
        # field lines of the innermost class
        note = FIELD_NOTE.match(comment)
        if note and stack and stack[-1][0] == 'class' and stack[-1][2] == depth and code.strip().endswith(';'):
            k = stack[-1][1]
            decl = strip_init(code.strip()[:-1].strip())
            words = decl.replace('*', ' * ').replace('&', ' & ').split()
            why = None
            if not decl or any(w in SKIP_WORDS for w in words):
                why = None if any(w in ('static', 'virtual', 'using', 'friend', 'typedef', 'enum') for w in words) else 'keyword'
                decl = None
            elif '(' in decl or ')' in decl:
                why = 'parenthesis'
            elif re.search(r':\s*\d+\s*$', decl):
                why = 'bit-field'
            elif top_level_comma(decl):
                why = 'several names'
            elif re.search(r'&\s*\w+(\s*\[[^\]]*\])*$', decl):
                why = 'reference'
            if decl and not why:
                fm = re.match(r'^(.*?[\w>*&\s])\s*\b(\w+)\s*((?:\[[^\]]*\]\s*)*)$', decl)
                if not fm or not fm.group(1).strip() or fm.group(2) in ('const',) or fm.group(2)[0].isdigit():
                    why = 'unparsed'
                else:
                    k.fields.append((int(note.group(1), 16), fm.group(2), fm.group(3).strip()))
            if why:
                k.skipped.append('%s: %s' % (why, code.strip()))
        # braces
        for ch in code:
            if ch == '{':
                depth += 1
                if pending is not None:
                    if pending != 'other':
                        stack.append(('class', pending, depth))
                        classes.append(pending)
                    else:
                        stack.append(('other', None, depth))
                    pending = None
                else:
                    stack.append(('other', None, depth))
            elif ch == '}':
                if stack and stack[-1][2] == depth:
                    stack.pop()
                depth -= 1
        if code.strip().endswith(';') and pending is not None and '{' not in code:
            pending = None
    return classes


def emit(classes, vtables, out, headers_all=()):
    by_qual = {}
    for k in classes:
        if k.fields:
            by_qual.setdefault(k.qual, k)
    keep = list(by_qual.values())
    known = {k.qual for k in classes}
    headers = sorted({k.header for k in keep} | {g[3] for g in GLOBALS})
    headers_all = set(headers)
    w = out.write
    w('// Generated by tools/oracle/match/bridge.py from the headers\' `// +0xNN`\n')
    w('// field notes and the executable\'s RTTI; do not edit, never commit.\n')
    w('#pragma once\n#include "bridge.h"\n\n')
    for h in headers:
        w('#include "%s"\n' % h)
    w('\nnamespace Match::Fields {\n\n')

    def target(k):
        # The class as a parameter type: an elaborated name, since a member
        # may share a nested type's name (BuildingAnimFrame BuildingAnimFrame[6]).
        if k.tparams:
            params, args = template_args(k.tparams)
            return 'template<class MatchVisitor, %s>' % params, '::%s<%s>' % (k.qual, args)
        kind = 'union' if k.kind == 'union' else 'struct' if k.kind == 'struct' else 'class'
        return 'template<class MatchVisitor>', '%s ::%s' % (kind, k.qual)

    for k in keep:
        t, ty = target(k)
        w('%s void Visit(MatchVisitor & v, %s & o, unsigned base);\n' % (t, ty))
    w('\n')
    for k in keep:
        t, ty = target(k)
        w('%s\nvoid Visit(MatchVisitor & v, %s & o, unsigned base)\n{\n' % (t, ty))
        if k.bases and '::' not in k.qual:  # a nested class's base names its scope's types
            b = k.bases[0]
            if b.split('<')[0].strip().lstrip(':') in known:
                w('\tif constexpr (requires { Visit(v, static_cast<%s &>(o), base); })\n' % b)
                w('\t\tVisit(v, static_cast<%s &>(o), base);\n' % b)
        for off, name, dims in sorted(k.fields):
            w('\tv(base + 0x%X, "%s::%s", o.%s);\n' % (off, k.name, name, name))
        for s_ in k.skipped:
            w('\t// not bridged (%s)\n' % s_.replace('\n', ' '))
        w('\t(void)v;\n\t(void)o;\n\t(void)base;\n')
        w('}\n\n')
    # vtables of the executable's object, by unqualified class name
    w('// The executable\'s vtables (rtti.py): offset in the object, address.\n')
    names = {}
    for cls, offset, vt, slots in vtables:
        names.setdefault(cls, []).append((offset, vt))
    for k in keep:
        if k.tparams or k.name not in names or '::' in k.qual:
            continue
        rows = ', '.join('{0x%X, 0x%X}' % r for r in sorted(names[k.name]))
        w('template<> struct Exe_Vtables<::%s> { static constexpr bool Known = true; static constexpr Vtable List[] = {%s}; };\n' % (k.qual, rows))
    # each class's first base, for the scene's pools (bridge.h First_Base)
    w('\n// Each class\'s first base (Scene::Pair_Bases).\n')
    for k in keep:
        if k.tparams or '::' in k.qual or not k.bases:
            continue
        b = k.bases[0].strip().lstrip(':')
        if '<' in b or b not in known:
            continue
        w('template<> struct First_Base<::%s> { using type = ::%s; };\n' % (k.qual, b))
    # every vtable by the class's C++ name, for the objects a field holds
    # whose class the headers do not name alike (DynamicVectorClass<T>):
    # matched at run time against the name GCC gives the type
    w('\n// Every vtable the executable\'s RTTI names, by its C++ name without spaces.\n')
    w('inline constexpr Rtti_Row Exe_Rtti[] = {\n')
    for tname, offset, vt, slots in sorted(RAW_VTABLES):
        cpp = rtti.cpp_name(tname)
        if cpp:
            w('\t{"%s", 0x%X, 0x%X},\n' % (cpp.replace(' ', ''), offset, vt))
    w('};\n')
    # the globals: visited as fields of the executable's whole image (base 0)
    w('\n// The globals the headers place (`// 0xADDR`), as fields at their address:\n')
    w('// the objects, then the references that are no part of one (Reference).\n')
    w('template<class MatchVisitor>\nvoid Visit_Object_Globals(MatchVisitor & v);\n')
    w('template<class MatchVisitor>\nvoid Visit_Reference_Globals(MatchVisitor & v);\n')
    w('template<class MatchVisitor>\nvoid Visit_Globals(MatchVisitor & v)\n{\n')
    w('\tVisit_Object_Globals(v);\n\tVisit_Reference_Globals(v);\n}\n\n')
    seen = set()
    # the bounds: the objects only (a reference may name a part of the
    # object before it, which no array of it ends at); the layout case
    # tells such an alias from an overlap
    placed = sorted({g[0] for g in GLOBALS if not g[1]})
    rows = {False: [], True: []}
    for address, reference, name, header in sorted(GLOBALS):
        if address < 0x7E0000 or address >= 0xB93000 or address in seen or header not in headers_all \
                or address in DROPPED:
            continue
        seen.add(address)
        # bounded by the next global any header places (an array the
        # conversion makes roomier is visited for the executable's part)
        after = [a for a in placed if a > address]
        limit = after[0] if after else 0xB93000
        rows[reference].append('\t%s(v, 0x%X, 0x%X, "%s", ::%s); // global\n'
                               % ('Reference' if reference else 'Bounded', limit, address, name, name))
    for reference, fn in ((False, 'Visit_Object_Globals'), (True, 'Visit_Reference_Globals')):
        w('template<class MatchVisitor>\nvoid %s(MatchVisitor & v)\n{\n' % fn)
        for row in rows[reference]:
            w(row)
        w('\t(void)v;\n}\n\n')
    w('\n} // namespace Match::Fields\n\n#include "bridge_visit.h"\n')
    return keep


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--exe', default='re/gamemd-spawn.exe')
    ap.add_argument('--src', default='src')
    ap.add_argument('--compile', help="a compiler command (… -fsyntax-only) to check the output with")
    a = ap.parse_args()
    classes = []
    for root, dirs, files in os.walk(a.src):
        dirs.sort()
        for f in sorted(files):
            if f.endswith('.h'):
                path = os.path.join(root, f)
                classes += parse_header(path, os.path.relpath(path, a.src))
    image = rtti.Image(a.exe)
    vt = rtti.vtables(image)
    RAW_VTABLES.extend(rtti.vtables(image, raw=True))
    for round_ in range(12):
        with open(a.out, 'w') as out:
            keep = emit(classes, vt, out)
        if not a.compile:
            break
        stub = a.out + '.check.cpp'
        with open(stub, 'w') as f:
            f.write('#include "%s"\n' % os.path.basename(a.out))
        r = subprocess.run('%s -I%s %s' % (a.compile, os.path.dirname(os.path.abspath(a.out)), stub),
                           shell=True, capture_output=True, text=True)
        os.remove(stub)
        if r.returncode == 0:
            break
        text = open(a.out).read().split('\n')
        bad = set()
        for m in re.finditer(r'%s:(\d+):\d+:(?: error|   required from)' % re.escape(os.path.basename(a.out)), r.stderr):
            line = text[int(m.group(1)) - 1]
            g = re.match(r'\s*(?:Bounded|Reference)\(v, 0x[0-9A-F]+, 0x([0-9A-F]+), .*// global$', line)
            if g:
                bad.add(int(g.group(1), 16))
        if not bad:
            sys.stderr.write(r.stderr[-3000:])
            sys.exit('bridge.py: the bridge does not compile, and no global is to blame')
        DROPPED.update(bad)
    print('%d globals placed, %d left out (the compiler rejected their names)'
          % (len({g[0] for g in GLOBALS}) - len(DROPPED), len(DROPPED)), file=sys.stderr)
    nfields = sum(len(k.fields) for k in keep)
    nskip = sum(len(k.skipped) for k in keep)
    print('%d classes, %d fields bridged, %d field lines left out' % (len(keep), nfields, nskip), file=sys.stderr)


if __name__ == '__main__':
    main()
