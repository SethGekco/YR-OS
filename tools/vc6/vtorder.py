#!/usr/bin/env python3
"""Put a class's own virtual functions in the executable's slot order.

    tools/vc6/vtorder.py HEADER CLASS [CLASS ...] [--check]

The executable's compiler gives a class's new virtual functions their
slots in declaration order, with one exception: all the overloads of a
name sit together where the first of them is declared, the last declared
first. So a call through a slot compiles to the executable's bytes only
when the header declares the class's new virtuals in the executable's
order (tools/vc6/vtables.py reports the classes that do not). Each
declaration of a new virtual (`virtual` without override or final, at
the class's own brace level) moves with the comment lines directly above
it; declarations under one comment with no blank line between them move
as one (each may have comment lines of its own without a slot, such
as its `// gamemd` marker). The slot comes from that comment, `// Slot N
(+0xOFF)` (also `// (?) Slot N`, `// Slots N and M`, `// Slots N to M`);
the offset, when given, must be 4 N. The places the declarations held are refilled in slot order, with a
name's overloads reversed, so the other members, access specifiers and
blank lines stay where they were. A declaration without a slot comment,
a preprocessor line between the first and the last declaration, or a
declaration that would change its access stops the tool. --check prints
what would move and writes nothing."""

import argparse
import re
import sys

HEAD = re.compile(r'^\s*(?:class|struct)\s+(?:OPENYR_NOVTABLE\s+)?(\w+)\b[^;]*$')
SLOT = re.compile(r'^\s*//\s*(?:\(\?\)\s*)?Slots?\s+(\d+)(?:\s*\(\+0x([0-9A-Fa-f]+))?')
ACCESS = re.compile(r'^\s*(public|protected|private)\s*:')


def code_of(line):
    """The line without its // comment and without string or character
    literals (their braces are no code)."""
    line = re.sub(r'"(?:\\.|[^"\\])*"', '""', line)
    line = re.sub(r"'(?:\\.|[^'\\])*'", "''", line)
    return line.split('//', 1)[0]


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
        raise SystemExit('%s: no end of the class body' % klass)
    raise SystemExit('%s: no such class in the header' % klass)


def declaration_end(lines, i, last):
    """The last line of the declaration starting at i: through its `;`,
    or through the brace closing its inline body."""
    depth = 0
    opened = False
    for j in range(i, last):
        code = code_of(lines[j])
        for ch in code:
            if ch in '({':
                depth += 1
                opened = opened or ch == '{'
            elif ch in ')}':
                depth -= 1
        if depth == 0 and (code.rstrip().endswith(';') or (opened and code.rstrip().endswith('}'))):
            return j
    raise SystemExit('line %d: no end of the declaration' % (i + 1))


def name_of(code):
    m = re.search(r'(~?\w+)\s*\(', code)
    return m.group(1) if m else None


def units_of(lines, first, last):
    """The class's new-virtual units: (start, end, slots, names, access)
    in declaration order; start includes the comment lines above."""
    units = []
    depth = 0
    access = 'private' if re.match(r'^\s*class\b', lines[first - 1]) else 'public'
    i = first
    pending = None  # the unit being collected: [start, end, slots, names, access]
    while i < last:
        line = lines[i]
        code = code_of(line)
        if depth == 0:
            am = ACCESS.match(code)
            if am:
                access = am.group(1)
            stripped = code.strip()
            if stripped.startswith('virtual') and not re.search(r'\b(?:override|final)\b', code_of(
                    ' '.join(lines[i:declaration_end(lines, i, last) + 1]))):
                end = declaration_end(lines, i, last)
                # the comment lines directly above
                start = i
                while start > first and lines[start - 1].strip().startswith('//'):
                    start -= 1
                comment = lines[start:i]
                slots = []
                for c in comment:
                    m = SLOT.match(c)
                    if m:
                        slot = int(m.group(1))
                        if m.group(2) and int(m.group(2), 16) != 4 * slot:
                            raise SystemExit('line %d: slot %d is not +0x%s' % (start + 1, slot, m.group(2)))
                        slots.append(slot)
                        more = re.match(r'^\s*//\s*(?:\(\?\)\s*)?Slots\s+\d+\s+(and|to)\s+(\d+)', c)
                        if more and more.group(1) == 'and':
                            slots.append(int(more.group(2)))
                        elif more:
                            slots.extend(range(slot + 1, int(more.group(2)) + 1))
                        break
                name = name_of(code_of(' '.join(lines[i:end + 1])))
                if pending is not None and start == pending[1] + 1 and not slots:
                    # under the same comment (a line of its own, such as
                    # its `// gamemd` marker, aside), no blank line between
                    pending[1] = end
                    pending[3].append(name)
                    if pending[4] != access:
                        raise SystemExit('line %d: one comment over two accesses' % (i + 1))
                else:
                    if not slots:
                        raise SystemExit('line %d: %s has no slot comment' % (i + 1, name))
                    pending = [start, end, slots, [name], access]
                    units.append(pending)
                i = end + 1
                continue
        for ch in code:
            if ch == '{':
                depth += 1
            elif ch == '}':
                depth -= 1
        i += 1
    return units


def target_order(units):
    """The units by slot, a name's overloads (adjacent slots, same name)
    reversed: the compiler puts the last declared first."""
    order = sorted(units, key=lambda u: u[2][0])
    out = []
    k = 0
    while k < len(order):
        j = k + 1
        name = order[k][3]
        while j < len(order) and len(order[j][3]) == 1 and len(name) == 1 and order[j][3] == name:
            j += 1
        out.extend(reversed(order[k:j]))
        k = j
    return out


def reorder(lines, klass):
    first, last = body_of(lines, klass)
    units = units_of(lines, first, last)
    if not units:
        return lines, []
    lo, hi = units[0][0], units[-1][1]
    for n in range(lo, hi + 1):
        if lines[n].lstrip().startswith('#'):
            raise SystemExit('%s: preprocessor line %d among the virtuals' % (klass, n + 1))
    for u in units:
        if u[2] != list(range(u[2][0], u[2][0] + len(u[2]))):
            raise SystemExit('line %d: slots %s under one comment are not adjacent: give each its own'
                             % (u[0] + 1, u[2]))
    want = target_order(units)
    moved = [(a[3], b[3]) for a, b in zip(units, want) if a is not b]
    for a, b in zip(units, want):
        if a[4] != b[4]:
            raise SystemExit('%s: %s (%s) would go where %s (%s) is' % (klass, b[3], b[4], a[3], a[4]))
    out = lines[:lo]
    at = lo
    for place, unit in zip(units, want):
        out.extend(lines[at:place[0]])
        out.extend(lines[unit[0]:unit[1] + 1])
        at = place[1] + 1
    out.extend(lines[at:])
    return out, moved


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('header')
    p.add_argument('classes', nargs='+')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    lines = open(a.header, encoding='utf-8').read().split('\n')
    changed = False
    for klass in a.classes:
        new, moved = reorder(lines, klass)
        if sorted(new) != sorted(lines):
            raise SystemExit('%s: the lines changed, not only their order' % klass)
        print('%s: %d of %d places get another declaration' % (klass, len(moved), len(units_of(new, *body_of(new, klass)))))
        for was, now in moved[:40 if a.check else 0]:
            print('   %s -> %s' % ('/'.join(map(str, was)), '/'.join(map(str, now))))
        changed = changed or bool(moved)
        lines = new
    if changed and not a.check:
        open(a.header, 'w', encoding='utf-8').write('\n'.join(lines))
    return 0


if __name__ == '__main__':
    sys.exit(main())
