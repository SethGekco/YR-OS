#!/usr/bin/env python3
"""List the candidate engine limits in the converted source.

  tools/limits.py            writes ledger/limits.tsv
  tools/limits.py --summary  prints the counts per kind and folder

Not a game tool: a finder for docs/LIMITS.md, the list of limits the
new engine may raise. It reads src/ only (our own code) and records:

  buffer   a fixed char/wchar_t buffer inside a function (a value, line or
           name the game reads into it is cut at its size)
  array    a fixed array declared in a header (a per-object or per-type
           table: its size is a count the layout fixes)
  comment  a comment that states a bound ("at most N", "N characters",
           "limit", "cap", "no more than", "up to N", "maximum")
  const    a named constant or enumerator that reads as a count (MAX_*,
           *_MAX, *Count = N, *Limit = N, *Max = N)

Each row: kind, folder, file:line, size (when one is written), the
enclosing function or class (best effort), and the line itself. The table
is a starting point to read, not a verdict: most buffers are never full,
and only some arrays are limits a modder meets.
"""

import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / 'src'
OUT = ROOT / 'ledger' / 'limits.tsv'

BUFFER = re.compile(r'^\s*(?:unsigned\s+)?(?:char|wchar_t|WCHAR|TCHAR)\s+(\w+)\s*\[\s*(0x[0-9A-Fa-f]+|\d+)\s*\]\s*(?:=[^;]*)?;')
ARRAY = re.compile(r'^\s*(?:static\s+)?(?:const\s+)?[\w:<>,\s\*]+?\s\**(\w+)\s*\[\s*(0x[0-9A-Fa-f]+|\d+)\s*\](?:\s*\[\s*(?:0x[0-9A-Fa-f]+|\d+)\s*\])*\s*(?:=[^;]*)?;')
COMMENT = re.compile(r'//.*?\b(?:at most [\d,]+|[\d,]{2,} (?:characters|bytes|entries|items|slots|cells|objects)|limit(?:ed|s)?\b|capped\b|\bcap\b|no more than|up to [\d,]+|maximum\b|the most\b)', re.I)
CONST = re.compile(r'\b(MAX_\w+|\w+_MAX|\w*(?:Max|Limit|Count)\w*)\s*=\s*(0x[0-9A-Fa-f]+|\d+)\b')
FUNC = re.compile(r'^[\w:<>~\*&\s,]+?\b([\w:~]+)\s*\([^;]*\)\s*(?:const\s*)?(?:override\s*)?$')
CLASS = re.compile(r'^\s*(?:class|struct|union)\s+(?:OPENYR_NOVTABLE\s+)?(\w+)\b[^;]*$')
SIZE = re.compile(r'(0x[0-9A-Fa-f]+|\d[\d,]*)')


def number(text):
    m = SIZE.search(text or '')
    if not m:
        return ''
    t = m.group(1).replace(',', '')
    try:
        return str(int(t, 16) if t.lower().startswith('0x') else int(t))
    except ValueError:
        return ''


def scan(path):
    rows = []
    rel = path.relative_to(SRC).as_posix()
    folder = rel.split('/', 1)[0]
    header = path.suffix == '.h'
    where = ''
    for no, line in enumerate(path.read_text(errors='replace').splitlines(), 1):
        code = line.split('//', 1)[0]
        f = FUNC.match(code)
        if f and not code.startswith((' ', '\t')):
            where = f.group(1)
        c = CLASS.match(code)
        if c and header:
            where = c.group(1)
        text = line.strip()
        b = BUFFER.match(code)
        if b and not header:
            rows.append(('buffer', folder, '%s:%d' % (rel, no), number(b.group(2)), where, text))
            continue
        a = ARRAY.match(code)
        if a and header and '(' not in code.split('[', 1)[0]:
            rows.append(('array', folder, '%s:%d' % (rel, no), number(a.group(2)), where, text))
            continue
        k = CONST.search(code)
        if k:
            rows.append(('const', folder, '%s:%d' % (rel, no), number(k.group(2)), where, text))
            continue
        m = COMMENT.search(line)
        if m:
            rows.append(('comment', folder, '%s:%d' % (rel, no), number(m.group(0)), where, text))
    return rows


def main():
    rows = []
    for path in sorted(SRC.rglob('*')):
        if path.suffix in ('.h', '.cpp'):
            rows.extend(scan(path))
    if '--summary' in sys.argv:
        for kind, n in Counter(r[0] for r in rows).most_common():
            print(kind, n)
        for folder, n in Counter((r[0], r[1]) for r in rows).most_common(25):
            print(folder, n)
        return
    OUT.parent.mkdir(exist_ok=True)
    with OUT.open('w') as out:
        out.write('kind\tfolder\tplace\tsize\twhere\tline\n')
        for r in rows:
            out.write('\t'.join(x.replace('\t', ' ') for x in r) + '\n')
    print('%s: %d rows' % (OUT.relative_to(ROOT), len(rows)))


if __name__ == '__main__':
    main()
