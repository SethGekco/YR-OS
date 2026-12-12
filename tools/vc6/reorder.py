#!/usr/bin/env python3
"""Put a class's data members in the executable's order.

    tools/vc6/reorder.py HEADER CLASS [CLASS ...] [--check]

The executable's compiler lays a class out in declaration order, so the
members of a class here are declared in the order of their `// +0xNNN`
offset comments (layout.py reports the classes that are not). Each data
member line of the class (at the class's own brace level) moves with the
comment lines directly above it; a comment line indented past the
member's start continues the line above it and moves with that one. The
places the members held are refilled in offset order, so the functions,
access specifiers and blank lines stay where they were; with --gather
the members become one block where the last one was, after the other
lines. A member without an offset comment, or one written over several
lines, stops the tool. --check prints what would move and writes nothing."""

import argparse
import re
import sys

OFFSET = re.compile(r'//\s*\+0x([0-9A-Fa-f]+)\b')
HEAD = re.compile(r'^\s*(?:class|struct)\s+(?:OPENYR_NOVTABLE\s+)?(\w+)\b[^;]*$')


def code_of(line):
    return line.split('//', 1)[0]


def is_member(code):
    """A data member's declaration (a function pointer's too), not a
    function's, a type's or an access specifier."""
    text = code.strip()
    if not text.endswith(';') or re.match(r'^(?:using|typedef|friend|static_assert|enum|static|class|struct|union|template)\b', text):
        return False
    if re.search(r'\boperator\b', text):
        return False
    if '(' in text:
        fp = re.match(r'^[^(=]*\(\s*(?:__\w+\s+)?\*\s*\w+\s*\)\s*\(', text)
        before = text.split('=', 1)[0]
        if '(' in before and not fp:
            return False
    return True


def body_of(lines, klass):
    """(first, last) line indices of the class's body, inside its braces."""
    for i, line in enumerate(lines):
        m = HEAD.match(code_of(line))
        if not m or m.group(1) != klass:
            continue
        depth = 0
        start = None
        for j in range(i, len(lines)):
            for ch in code_of(lines[j]):
                if ch == '{':
                    depth += 1
                    if depth == 1 and start is None:
                        start = j + 1
                elif ch == '}':
                    depth -= 1
                    if depth == 0 and start is not None:
                        return start, j
        raise SystemExit('%s: no body' % klass)
    raise SystemExit('%s: not found' % klass)


def reorder(lines, klass, gather=False):
    start, end = body_of(lines, klass)
    depth = 0
    parens = 0
    chunks = []  # [first, last, offset]
    indent = None
    for j in range(start, end):
        line = lines[j]
        code = code_of(line)
        stripped = line.strip()
        if depth == 0 and parens == 0:
            if is_member(code) and code.strip():
                m = OFFSET.search(line)
                if not m:
                    raise SystemExit('%s:%d: a member without an offset' % (klass, j + 1))
                first = j
                indent = len(line) - len(line.lstrip())
                while first - 1 >= start and lines[first - 1].strip().startswith('//') \
                        and len(lines[first - 1]) - len(lines[first - 1].lstrip()) <= indent \
                        and not any(c[1] == first - 1 for c in chunks):
                    first -= 1
                chunks.append([first, j, int(m.group(1), 16)])
            elif stripped.startswith('//') and chunks and chunks[-1][1] == j - 1 and indent is not None \
                    and len(line) - len(line.lstrip()) > indent + 4:
                chunks[-1][1] = j  # a continued trailing comment
            elif code.strip() and not code.strip().endswith((';', '{', '}', ':', ',')) \
                    and not re.match(r'^(?:#|template\b|class\b|struct\b|union\b|enum\b)', code.strip()) \
                    and '(' not in code and '{' not in code:
                raise SystemExit('%s:%d: a declaration over several lines' % (klass, j + 1))
        for ch in code:
            if ch == '{':
                depth += 1
            elif ch == '}':
                depth -= 1
            elif ch == '(':
                parens += 1
            elif ch == ')':
                parens -= 1
    texts = [lines[a:b + 1] for a, b, _ in chunks]
    order = sorted(range(len(chunks)), key=lambda k: chunks[k][2])
    moved = sum(1 for k, o in enumerate(order) if k != o)
    if gather:
        # Every member into one block where the last one was, the other
        # lines (functions, types) kept in their order ahead of it; a
        # member with a comment of its own gets a blank line before it.
        taken = set()
        for a, b, _ in chunks:
            taken.update(range(a, b + 1))
        block = []
        for k in order:
            if len(texts[k]) > 1 and block:
                block.append('')
            block.extend(texts[k])
        body = []
        for j in range(start, end):
            if j == chunks[-1][0]:
                if body and body[-1].strip():
                    body.append('')
                body.extend(block)
            if j not in taken:
                body.append(lines[j])
        tidy = []
        for line in body:
            if not line.strip() and (not tidy or not tidy[-1].strip()):
                continue
            tidy.append(line)
        while tidy and not tidy[-1].strip():
            tidy.pop()
        return lines[:start] + tidy + lines[end:], moved, len(chunks)
    out = list(lines)
    # Refill the places from the end, so earlier indices stay valid.
    for k in reversed(range(len(chunks))):
        a, b, _ = chunks[k]
        out[a:b + 1] = texts[order[k]]
    return out, moved, len(chunks)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('header')
    ap.add_argument('classes', nargs='+')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--gather', action='store_true', help='the members as one block after the other lines')
    args = ap.parse_args()
    lines = open(args.header).read().split('\n')
    for klass in args.classes:
        lines, moved, total = reorder(lines, klass, args.gather)
        print('%s: %d of %d members moved' % (klass, moved, total))
    if not args.check:
        open(args.header, 'w').write('\n'.join(lines))


if __name__ == '__main__':
    sys.exit(main())
