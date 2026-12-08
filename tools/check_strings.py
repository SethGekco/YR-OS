#!/usr/bin/env python3
"""Check the conversion's string literals against the executable's.

  tools/check_strings.py [--exe re/gamemd-spawn.exe] [--src src] [--ratio 0.8]

Two checks, over every .cpp and .h under --src:

1. A line holding one string literal (4+ characters) and one address in
   the executable's data whose bytes begin as the literal does: the text
   there must be the literal, whole (a comment quoting a text checks too).
2. A literal in code (comments left out; adjacent literals joined) of 10+
   characters that no NUL-terminated string of the executable ends with,
   while one sharing its first 10 characters is at least --ratio alike:
   a transcription slip, likely ("initilazed" for the executable's
   "initilaized").

A literal the conversion changes on purpose (a FIX's bounded format, a
format the executable passes to sprintf that only yields a fixed name)
shows up in check 2; such lines are listed in ALLOWED below with the
reason. Exits 1 when anything else differs.
"""
import argparse, difflib, os, re, struct, sys

# (file, literal): differences kept on purpose
ALLOWED = {
    ('src/infantrytype/infantrytypeini.cpp', '%d,%d,%d,%9s'): 'FIX InfantryTypeFacingNameBound (the %s bounded)',
    ('src/wol/wdtscreen.cpp', 'WDTTheaterVQA'): 'the name "WDTTheater%02.VQA" (0x84D888) formats to',
}

ESC = {'n': '\n', 't': '\t', 'r': '\r', '\\': '\\', '"': '"', "'": "'", 'a': '\a', '0': '\0', '?': '?'}
LIT = re.compile(r'(u8|u|L)?"((?:[^"\\\n]|\\.)*)"')
ADDR = re.compile(r'0x([0-9A-Fa-f]{6})\b')


def unescape(s):
    out = []
    i = 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            d = s[i + 1]
            if d == 'x':
                m = re.match(r'[0-9A-Fa-f]+', s[i + 2:])
                out.append(chr(int(m.group(0), 16)))
                i += 2 + len(m.group(0))
                continue
            m = re.match(r'[0-7]{1,3}', s[i + 1:])
            if m:
                out.append(chr(int(m.group(0), 8)))
                i += 1 + len(m.group(0))
                continue
            out.append(ESC.get(d, d))
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def strip_comments(text):
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c in '"\'':
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            out.append('\n' * text.count('\n', i, n if j < 0 else j))
            i = n if j < 0 else j + 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


class Image:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        pe = struct.unpack_from('<I', d, 0x3c)[0]
        n = struct.unpack_from('<H', d, pe + 6)[0]
        opt = struct.unpack_from('<H', d, pe + 20)[0]
        base = struct.unpack_from('<I', d, pe + 52)[0]
        self.sections = []
        for i in range(n):
            name, vs, va, rs, ra = struct.unpack_from('<8sIIII', d, pe + 24 + opt + 40 * i)
            self.sections.append((name.rstrip(b'\0').decode(), base + va, max(vs, rs), ra, rs))

    def bytes_at(self, address, length):
        for name, va, size, ra, rs in self.sections:
            if va <= address < va + size and name != '.text':
                off = address - va
                return self.data[ra + off: ra + min(off + length, rs)]
        return None

    def strings(self):
        """Every NUL-terminated string of the data sections, narrow and wide."""
        narrow, wide = set(), set()
        for name, va, size, ra, rs in self.sections:
            if name not in ('.rdata', '.data'):
                continue
            blob = self.data[ra:ra + rs]
            for part in blob.split(b'\0'):
                if len(part) >= 4:
                    narrow.add(part.decode('latin-1'))
                    # after other data (a table's -1 word) a string starts
                    # past the last byte no text holds
                    tail = re.split(rb'[\x00-\x08\x0b\x0c\x0e-\x1f\x7f\xff]', part)[-1]
                    if len(tail) >= 4:
                        narrow.add(tail.decode('latin-1'))
            for start in (0, 1):
                for m in re.finditer(rb'(?:[\x09\x0a\x0d\x20-\x7e]\x00){4,}(?=\x00\x00)', blob[start:]):
                    if (m.start() % 2) == 0:
                        wide.add(m.group(0).decode('utf-16-le'))
        return narrow, wide


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', default='re/gamemd-spawn.exe')
    ap.add_argument('--src', default='src')
    ap.add_argument('--ratio', type=float, default=0.8)
    a = ap.parse_args()
    image = Image(a.exe)
    narrow, wide = image.strings()
    by_prefix = {False: {}, True: {}}
    for w, pool in ((False, narrow), (True, wide)):
        for s in pool:
            by_prefix[w].setdefault(s[:10], []).append(s)
    pool = {False: narrow, True: wide}
    problems = checked = 0
    for dp, dn, fn in os.walk(a.src):
        dn.sort()
        for f in sorted(fn):
            if not f.endswith(('.cpp', '.h')):
                continue
            path = os.path.join(dp, f)
            rel = os.path.relpath(path)
            text = open(path, errors='replace').read()
            stripped = strip_comments(text)
            # 1: a literal in code and its address (often in the line's
            # comment) on one line
            for no, (line, code_line) in enumerate(zip(text.split('\n'), stripped.split('\n')), 1):
                lits, addrs = LIT.findall(code_line), ADDR.findall(line)
                if len(lits) != 1 or len(addrs) != 1:
                    continue
                prefix, body = lits[0]
                literal = unescape(body)
                if len(literal) < 4:
                    continue
                w = prefix in ('u', 'L')
                raw = literal.encode('utf-16-le' if w else 'latin-1', 'replace') + (b'\0\0' if w else b'\0')
                got = image.bytes_at(int(addrs[0], 16), len(raw))
                if not got or got[:4 if w else 2] != raw[:4 if w else 2]:
                    continue
                checked += 1
                if got != raw:
                    problems += 1
                    print('%s:%d: 0x%s holds %r, the line %r' % (rel, no, addrs[0].upper(),
                          got.decode('utf-16-le' if w else 'latin-1', 'replace'), literal))
            # 2: a literal in code the executable nearly holds
            code = re.sub(r'"\s*\n\s*(?:u8|u|L)?"', '', stripped)
            for m in LIT.finditer(code):
                w = m.group(1) in ('u', 'L')
                literal = unescape(m.group(2))
                if len(literal) < 10 or literal in pool[w]:
                    continue
                near = by_prefix[w].get(literal[:10], [])
                if any(s.endswith(literal) for s in near):
                    continue
                best = max(near, key=lambda s: difflib.SequenceMatcher(None, literal, s).ratio(), default=None)
                if best is None or difflib.SequenceMatcher(None, literal, best).ratio() < a.ratio:
                    continue
                if (rel, literal) in ALLOWED:
                    continue
                problems += 1
                print('%s: %r, the executable holds %r' % (rel, literal, best))
    print('%d literals at their addresses checked; %d differences' % (checked, problems), file=sys.stderr)
    sys.exit(1 if problems else 0)


if __name__ == '__main__':
    main()
