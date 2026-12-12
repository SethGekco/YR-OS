#!/usr/bin/env python3
"""Where the VC6 copy's class layouts leave the executable's.

Every data member declared with its executable offset in a `// +0xNNN`
comment (src's convention) is measured in the translated tree with VC6
(offsetof, read back from the compiler's error for an undefined
Show<N>), one probe per header. Listed: each member where the shift (VC6's
offset less the comment's) changes, with the member before it, since the
gap or the error is between the two (--all lists every member that is
off); and each class whose members are not declared in the executable's
order, which is not laid out like it at all.

  layout.py [--out DIR] [--jobs N] [--all] [header-or-folder ...]

DIR is a translated tree (bytematch.py run makes one; translate.py
--out DIR alone too). Members of nested classes, templates, bit fields
and statics are left out; a comment whose offset is not the member's
(an offset "from the interface", say) is read as written, so a listed
member is worth a look, not proof.
"""
import argparse
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
VC6 = os.path.join(ROOT, 'tools', 'vc6', 'run.sh')

CLASS_HEAD = re.compile(r'^(?:class|struct)\s+(?:OPENYR_NOVTABLE\s+)?(\w+)\b[^;]*$')
MEMBER = re.compile(r'^\s*(?!static\b|using\b|typedef\b|friend\b|return\b|enum\b)'
                    r'[\w:<>,\s\*&]+?[\s\*&](\w+)\s*(?:\[[^\]]*\]\s*)*(?:=[^;]*|\{[^;]*\})?;'
                    r'\s*//\s*\+0x([0-9A-Fa-f]+)\b')


def members(path):
    """[(class, member, offset)] of one header: the members of classes at
    namespace scope, in declaration order."""
    out = []
    stack = []  # one entry per open brace: ('class', name), ('ns', None) or ('block', None)
    pending = None
    template = False  # the line before was a template head
    for line in open(path, errors='replace'):
        code = line.split('//', 1)[0]
        text = code.strip()
        head = CLASS_HEAD.match(text)
        if head and '(' not in text:
            # A template's members cannot be measured by its name.
            pending = ('block', None) if template else ('class', head.group(1))
        elif re.match(r'^namespace\b', text):
            pending = ('ns', None)
        if stack and stack[-1][0] == 'class' and all(kind == 'ns' for kind, _ in stack[:-1]):
            m = MEMBER.match(line)
            # Not a function, not a bit field.
            if m and '(' not in code and not re.search(r'(?<!:):(?!:)', code):
                out.append((stack[-1][1], m.group(1), int(m.group(2), 16)))
        for ch in code:
            if ch == '{':
                stack.append(pending or ('block', None))
                pending = None
            elif ch == '}':
                if stack:
                    stack.pop()
            elif ch == ';':
                pending = None  # a declaration (`class X;`)
        if text:
            template = text.startswith('template') and not text.endswith(';')
    return out


def probe(out, header, found, start=0):
    """{(class, member): offset} measured for one header's members."""
    name = 'zz_layout_%s_%d.cpp' % (re.sub(r'\W', '_', header), start)
    lines = ['#define private public', '#define protected public', '#include "%s"' % header,
             '#include <stddef.h>', 'template<int N> struct Show;']
    for i, (klass, member, _) in enumerate(found):
        lines.append('Show<offsetof(%s, %s)> v%d;' % (klass, member, i))
    src = os.path.join(out, 'src', name)
    with open(src, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    try:
        r = subprocess.run([VC6, 'cl', '/nologo', '/c', '/I.', '/FIvc6prelude.h', '/O2', '/Gr', '/GR',
                            '/Fo' + 'NUL', name], cwd=os.path.join(out, 'src'), capture_output=True,
                           text=True, encoding='cp1252', errors='replace')
    finally:
        os.remove(src)
    measured = {}
    for m in re.finditer(r"'v(\d+)' uses undefined struct 'Show<(-?\d+)>'", r.stdout):
        klass, member, _ = found[int(m.group(1))]
        measured[(klass, member)] = int(m.group(2))
    return measured, r.stdout


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('paths', nargs='*')
    p.add_argument('--out', default=os.path.join(ROOT, 'build-vc6-all'))
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--all', action='store_true', help='every member that is off, not only where the shift changes')
    args = p.parse_args()
    out = os.path.abspath(args.out)
    src = os.path.join(ROOT, 'src')
    headers = []
    for folder, _, files in os.walk(src):
        for f in sorted(files):
            if f.endswith('.h'):
                rel = os.path.relpath(os.path.join(folder, f), src)
                if not args.paths or any(rel == q or rel.startswith(q.rstrip('/') + '/') for q in args.paths):
                    headers.append(rel)
    work = [(h, members(os.path.join(src, h))) for h in sorted(headers)]
    work = [(h, found) for h, found in work if found]

    def one(item):
        header, found = item
        # The compiler stops after 100 errors: 90 members a probe.
        measured, text = {}, ''
        for start in range(0, len(found), 90):
            m, t = probe(out, header, found[start:start + 90], start)
            measured.update(m)
            text += t
        return header, found, measured, text

    unmeasured = 0
    with ThreadPoolExecutor(args.jobs) as pool:
        for header, found, measured, text in pool.map(one, work):
            # A class whose members are not declared in the executable's
            # order is not laid out like it at all: said once.
            order = {}
            for klass, member, offset in found:
                order.setdefault(klass, []).append(offset)
            unordered = {k for k, offsets in order.items() if any(b < a for a, b in zip(offsets, offsets[1:]))}
            for klass in sorted(unordered):
                offsets = order[klass]
                print('%s\t%s\tnot in the executable\'s order (%d of %d members out of order)' % (
                    header, klass, sum(1 for a, b in zip(offsets, offsets[1:]) if b < a), len(offsets)))
            found = [f for f in found if f[0] not in unordered]
            shift = {}     # class -> the shift so far
            previous = {}  # class -> the member before
            for klass, member, offset in found:
                got = measured.get((klass, member))
                if got is None:
                    unmeasured += 1
                    continue
                delta = got - offset
                if args.all and delta:
                    print('%s\t%s::%s\t+0x%X\tVC6 +0x%X\t%+d' % (header, klass, member, offset, got, delta))
                elif delta != shift.get(klass, 0):
                    # Where the shift changes: the gap (or the error) is
                    # between the member before and this one.
                    print('%s\t%s::%s\t+0x%X\tVC6 +0x%X\t%+d (was %+d; after %s)' % (
                        header, klass, member, offset, got, delta, shift.get(klass, 0),
                        previous.get(klass, 'the start')))
                shift[klass] = delta
                previous[klass] = member
    print('%d members not measured (access, bit fields, a probe that did not compile)' % unmeasured,
          file=sys.stderr)


if __name__ == '__main__':
    main()
