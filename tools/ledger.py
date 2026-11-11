#!/usr/bin/env python3
"""Build the function ledger from REA's decompilation and the C++ in src/.

  tools/ledger.py            rewrites ledger/functions.tsv and ledger/SUMMARY.md

Status per function, from the evidence present:
  pseudocode  REA wrote pseudocode; nothing converted yet
  converted   a file under src/ carries the marker "// gamemd 0xADDRESS" (CMake
              globs src/, so the function is in the build)
  verified    tests/ holds a test that names the address (VERIFIES 0xADDRESS)

A seam is not a status. A function that other converted code must call before
it can be converted itself (call cycles) is declared, and its body is the
single call `Pending::Call<...>(0xADDRESS, ...)` under the marker
"// pending 0xADDRESS Name": the call aborts unless a test installed a
handler (src/runtime/pending.h). Such a function stays `pseudocode`; the
`seam` column says `pending`, and tools/frontier.py lets its callers through.
Converting it replaces the marker with "// gamemd" and the call with the body.

Names: Ghidra's FUN_ names stay until a conversion gives the function a real
name in a NAME comment next to the marker: "// gamemd 0x4733A0 TechnoClass::Fire".
Callees come from the FUN_/thunk calls inside each pseudocode file.
"""
import json
import os
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DECOMP = os.path.join(ROOT, 're', 'decomp')
LEDGER = os.path.join(ROOT, 'ledger')
# The name may be any C++ declarator text (operators included) and may end in
# "(?)" when it was chosen by behavior rather than taken from a source.
MARK = re.compile(r'//\s*gamemd\s+(0x[0-9a-fA-F]{6,8})(?:\s+([A-Za-z_~][\w:~<>,\s*&()\[\]=!?+\-/%^|.]*?))?\s*$', re.M)
PENDING = re.compile(MARK.pattern.replace('gamemd', 'pending'), re.M)
NAMES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'ledger', 'names.tsv')
VERIFY = re.compile(r'VERIFIES\s+(0x[0-9a-fA-F]{6,8})')
CALL = re.compile(r'\b(?:FUN_|thunk_FUN_)([0-9a-fA-F]{8})\s*\(')


def norm(addr):
    return '0x%06x' % int(addr, 16)


def scan_tree(subdir, pattern):
    found = defaultdict(list)
    base = os.path.join(ROOT, subdir)
    for dirpath, _, files in os.walk(base):
        for name in files:
            if not name.endswith(('.cpp', '.h', '.hpp', '.cc', '.c')):
                continue
            path = os.path.join(dirpath, name)
            with open(path, errors='replace') as f:
                text = f.read()
            for m in pattern.finditer(text):
                found[norm(m.group(1))].append((os.path.relpath(path, ROOT), m))
    return found


def main():
    index_path = os.path.join(DECOMP, 'decompile-index.json')
    if not os.path.exists(index_path):
        sys.exit('no %s: run REA first (README)' % os.path.relpath(index_path, ROOT))
    with open(index_path) as f:
        index = json.load(f)
    functions = index['functions']

    markers = scan_tree('src', MARK)
    pending = scan_tree('src', PENDING)
    both = sorted(set(markers) & set(pending))
    if both:
        sys.exit('converted and pending at once (drop the pending seam): ' + ' '.join(both))
    verified = scan_tree('tests', VERIFY)
    # Reference names (address -> name, source), written by tools/names.py.
    known = {}
    if os.path.exists(NAMES):
        with open(NAMES) as f:
            next(f, None)
            for line in f:
                parts = line.rstrip('\n').split('\t')
                if len(parts) >= 2 and parts[0].startswith('0x'):
                    known[norm(parts[0])] = parts[1]

    rows = []
    for fn in functions:
        if ':' in fn['address']:
            continue            # EXTERNAL:… imports have no body to convert
        addr = norm(fn['address'])
        ranges = fn.get('body', {}).get('ranges') or []
        size = sum(int(r['end'], 16) - int(r['start'], 16) + 1 for r in ranges)
        callees = []
        path = os.path.join(DECOMP, fn.get('relative_path') or '')
        if fn.get('relative_path') and os.path.exists(path):
            with open(path, errors='replace') as f:
                body = f.read()
            callees = sorted({norm(c) for c in CALL.findall(body)} - {addr})
        name = known.get(addr) or fn.get('name', '')
        status = 'pseudocode' if fn.get('status') == 'written' else 'no-body'
        where = ''
        seam = ''
        if addr in pending:
            rel, m = pending[addr][0]
            where = rel
            seam = 'pending'
            if m.group(2):
                name = m.group(2).strip()
        if addr in markers:
            rel, m = markers[addr][0]
            where = rel
            if m.group(2):
                name = m.group(2).strip()
            # Every file under src/ is in the build (CMake globs them), so a
            # marker means the function compiles.
            status = 'verified' if addr in verified else 'converted'
        rows.append((addr, size, name, status, where, len(callees), ' '.join(callees), seam))

    os.makedirs(LEDGER, exist_ok=True)
    with open(os.path.join(LEDGER, 'functions.tsv'), 'w') as f:
        f.write('address\tsize\tname\tstatus\tfile\tcallee_count\tcallees\tseam\n')
        for row in rows:
            f.write('\t'.join(str(x) for x in row) + '\n')

    counts = Counter(r[3] for r in rows)
    total = len(rows)
    bytes_total = sum(r[1] for r in rows)
    bytes_done = sum(r[1] for r in rows if r[3] in ('converted', 'verified'))
    leaves = sum(1 for r in rows if r[5] == 0 and r[3] == 'pseudocode')
    seams = sum(1 for r in rows if r[7])
    with open(os.path.join(LEDGER, 'SUMMARY.md'), 'w') as f:
        f.write('# Ledger summary\n\nGenerated by `tools/ledger.py`; do not edit.\n\n')
        f.write('| Status | Functions |\n|---|---:|\n')
        for status in ('verified', 'converted', 'pseudocode', 'no-body'):
            f.write('| %s | %d |\n' % (status, counts.get(status, 0)))
        f.write('| **total** | **%d** |\n\n' % total)
        f.write('Code bytes converted: %d of %d (%.1f%%).\n\n' % (bytes_done, bytes_total, 100.0 * bytes_done / max(1, bytes_total)))
        f.write('Leaf functions still at pseudocode (call nothing, convertible now): %d.\n' % leaves)
        f.write('\nPending seams (declared, body not converted; a call aborts unless a test '
                'installed a handler): %d.\n' % seams)
    print('%d functions; %s; %d leaves open; %d pending seams' % (total, dict(counts), leaves, seams))


if __name__ == '__main__':
    main()
