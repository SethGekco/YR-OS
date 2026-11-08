#!/usr/bin/env python3
"""Add index entries for pseudocode files that re/decomp/decompile-index.json lacks.

  tools/reindex.py [--from DIR [--refresh]] [--dry-run]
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
--refresh    with --from: also replace an existing file by DIR's version when
             the pseudocode (the lines after the // header), the ranges or the
             name differ, and rebuild its index entry; prints each address with
             what changed. A seeded analysis resolves some indirect calls the
             first run left as raw addresses, and the ledger's callees should
             see them. Header lines that differ between any two runs
             (analysis_profile, limitations) do not count as a change.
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


def body_and_shape(path):
    """(pseudocode text after the header, name, ranges) of a function file."""
    with open(path, 'rb') as f:
        lines = f.read().decode('utf-8', errors='replace').split('\n')
    name, ranges = None, []
    i = 0
    while i < len(lines) and lines[i].startswith('//'):
        m = HEADER.match(lines[i])
        if m and m.group(1) == 'name':
            name = m.group(2)
        elif m and m.group(1) == 'range':
            ranges.extend(RANGE.findall(m.group(2)))
        i += 1
    return '\n'.join(lines[i:]), name, ranges


def refresh_from(source, index, dry_run):
    """Replace files whose pseudocode, name or ranges changed in DIR; return the
    refreshed addresses and the addresses DIR lacks."""
    entries = {e['address'].lower(): e for e in index['functions'] if ':' not in e['address']}
    refreshed, absent = [], []
    for path in sorted(glob.glob(os.path.join(FUNCTIONS, '0x*.c'))):
        name = os.path.basename(path)
        other = os.path.join(source, 'functions', name)
        if not os.path.exists(other):
            absent.append(name[:-2])
            continue
        body_a, name_a, ranges_a = body_and_shape(path)
        body_b, name_b, ranges_b = body_and_shape(other)
        what = [w for w, a, b in (('body', body_a, body_b), ('name', name_a, name_b),
                                  ('range', ranges_a, ranges_b)) if a != b]
        if not what:
            continue
        refreshed.append((name[:-2], what))
        if dry_run:
            continue
        shutil.copyfile(other, path)
        entry = entry_from_file(path)
        if entry and entry['address'] in entries:
            entries[entry['address']].clear()
            entries[entry['address']].update(entry)
    for addr, what in refreshed:
        print('%s %s: %s' % ('would refresh' if dry_run else 'refreshed', addr, ', '.join(what)))
    print('%d function files %s from %s; %d functions of re/decomp are not in it (kept)' % (
        len(refreshed), 'would be refreshed' if dry_run else 'refreshed', source, len(absent)))
    if absent:
        print('  not in %s: %s' % (source, ' '.join(absent)))
    return refreshed, absent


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
    refreshed = []
    if '--from' in argv:
        source = argv[argv.index('--from') + 1]
        copy_from(source, dry_run)
        if '--refresh' in argv:
            refreshed, _ = refresh_from(source, index, dry_run)
    elif '--refresh' in argv:
        sys.exit('--refresh needs --from DIR')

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

    if (added or refreshed) and not dry_run:
        native = [e for e in functions if ':' not in e['address']] + added
        native.sort(key=lambda e: int(e['address'], 16))
        index['functions'] = native + [e for e in functions if ':' in e['address']]
        save_index(index)
    print('%d entries %s%s; %d files skipped (no REA header)' % (
        len(added), 'would be added' if dry_run else 'added',
        ' (%s … %s)' % (added[0]['address'], added[-1]['address']) if added else '', skipped))


if __name__ == '__main__':
    main(sys.argv[1:])
