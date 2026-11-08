#!/usr/bin/env python3
"""Add index entries for pseudocode files that re/decomp/decompile-index.json lacks.

  tools/reindex.py [--from DIR] [--dry-run]
  tools/reindex.py --check

REA's decompile-all only indexes the files of its own run. A second run with
other entry points (README: "Functions the first pass missed") writes into a
separate directory; its new function files are copied into
re/decomp/functions/ and this tool adds their entries, built from the header
lines REA writes at the top of every file:

  // name: FUN_00401600
  // address: 0x401600
  // range: 0x401600-0x40160d inclusive      (one line per range)
  // non_contiguous: false
  // limitations: …; …

--from DIR   first copy DIR/functions/0x*.c that re/decomp/functions lacks
             (never overwrites a file)
--dry-run    report what would change, write nothing
--check      rebuild every existing entry from its file and report any that
             differ from the index (a self-test of the header parsing)

Entries are inserted in address order before the EXTERNAL:… entries, with the
same fields as REA's own: address, name, status "written", relative_path,
sha256 (of the file bytes), body.available/ranges/non_contiguous,
limitations. The append-only decompile-journal.jsonl is REA's resume record
and is left alone.
"""
import glob
import hashlib
import json
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DECOMP = os.path.join(ROOT, 're', 'decomp')
INDEX = os.path.join(DECOMP, 'decompile-index.json')
FUNCTIONS = os.path.join(DECOMP, 'functions')

HEADER = re.compile(r'^// ([a-z_]+): (.*)$')
RANGE = re.compile(r'(0x[0-9a-fA-F]+)-(0x[0-9a-fA-F]+)')
# REA joins the limitation sentences with "; "; the sentences themselves may
# contain "; " after a word, so split only after a full stop.
LIMIT_SPLIT = re.compile(r'(?<=\.); ')


def entry_from_file(path):
    """Index entry for one function file, or None if its header is not REA's."""
    with open(path, 'rb') as f:
        data = f.read()
    fields = {}
    ranges = []
    for line in data.decode('utf-8', errors='replace').split('\n'):
        if not line.startswith('//'):
            break
        m = HEADER.match(line)
        if not m:
            continue
        key, value = m.group(1), m.group(2)
        if key == 'range':
            ranges.extend(RANGE.findall(value))
        else:
            fields.setdefault(key, value)
    if 'address' not in fields or 'name' not in fields:
        return None
    address = fields['address'].lower()
    return {
        'address': address,
        'name': fields['name'],
        'status': 'written',
        'relative_path': 'functions/' + os.path.basename(path),
        'sha256': hashlib.sha256(data).hexdigest(),
        'body': {
            'available': fields.get('body', 'available') == 'available',
            'ranges': [{'start': s.lower(), 'end': e.lower()} for s, e in ranges],
            'non_contiguous': fields.get('non_contiguous', 'false') == 'true',
        },
        'limitations': LIMIT_SPLIT.split(fields['limitations']) if fields.get('limitations') else [],
    }


def load_index():
    with open(INDEX) as f:
        return json.load(f)


def save_index(index):
    tmp = INDEX + '.tmp'
    with open(tmp, 'w') as f:
        json.dump(index, f, indent=2, ensure_ascii=False)
        f.write('\n')
    os.replace(tmp, INDEX)


def check(index):
    """Every indexed file, rebuilt from its header, must equal its entry."""
    bad = 0
    for entry in index['functions']:
        if entry.get('status') != 'written':
            continue
        path = os.path.join(DECOMP, entry['relative_path'])
        rebuilt = entry_from_file(path)
        if rebuilt != entry:
            bad += 1
            if bad <= 5:
                for key in entry:
                    if rebuilt is None or rebuilt.get(key) != entry[key]:
                        print('%s: %s differs\n  index: %r\n  file:  %r' % (
                            entry['address'], key, entry[key], rebuilt and rebuilt.get(key)))
    written = sum(1 for e in index['functions'] if e.get('status') == 'written')
    print('%d written entries checked, %d differ' % (written, bad))
    return bad == 0


def copy_from(source, dry_run):
    copied = 0
    for path in sorted(glob.glob(os.path.join(source, 'functions', '0x*.c'))):
        dest = os.path.join(FUNCTIONS, os.path.basename(path))
        if os.path.exists(dest):
            continue
        copied += 1
        if not dry_run:
            shutil.copyfile(path, dest)
    print('%d function files %s from %s' % (copied, 'would be copied' if dry_run else 'copied', source))


def main(argv):
    dry_run = '--dry-run' in argv
    index = load_index()
    if '--check' in argv:
        sys.exit(0 if check(index) else 1)
    if '--from' in argv:
        copy_from(argv[argv.index('--from') + 1], dry_run)

    functions = index['functions']
    known = {e['address'].lower() for e in functions}
    added = []
    skipped = 0
    for path in sorted(glob.glob(os.path.join(FUNCTIONS, '0x*.c'))):
        if os.path.basename(path)[:-2].lower() in known:
            continue
        entry = entry_from_file(path)
        if entry is None or entry['address'] in known:
            skipped += 1
            continue
        known.add(entry['address'])
        added.append(entry)

    if added and not dry_run:
        native = [e for e in functions if ':' not in e['address']] + added
        native.sort(key=lambda e: int(e['address'], 16))
        index['functions'] = native + [e for e in functions if ':' in e['address']]
        save_index(index)
    print('%d entries %s%s; %d files skipped (no REA header)' % (
        len(added), 'would be added' if dry_run else 'added',
        ' (%s … %s)' % (added[0]['address'], added[-1]['address']) if added else '', skipped))


if __name__ == '__main__':
    main(sys.argv[1:])
