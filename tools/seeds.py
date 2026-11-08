#!/usr/bin/env python3
"""Write the REA seed file for code Ghidra's auto-analysis made no function at.

  tools/seeds.py [OUT]        writes OUT (default re/seeds.tsv), prints the counts
  tools/seeds.py --list       prints "address<TAB>source<TAB>name" instead

A seed is an address that is neither a function start nor inside a function's
range in ledger/functions.tsv, from one of these sources:

  names    the published YRpp list (ledger/names.tsv, rows whose source is not
           "(data …)"): vtable-only virtuals and small getters
  vtable   every slot target of an RTTI-named vtable in ledger/vtables.tsv
           (tools/vtables.py) that is not a function start; one inside another
           function's range is seeded too, it splits a merged pair
  table    every slot target of an unnamed table in ledger/vtables.tsv that is
           inside no function (CRT initializer lists, callback arrays)

The file is cumulative: the addresses already in OUT are kept, so the seeded
run stays complete when the ledger already knows the functions an earlier
seeded run produced (they are function starts then and would be deduplicated
away). Its `#` comment lines record each source and are kept too.

The file is REA's rea-ghidra-seeds-v1 format, one "0x<hex>\tfunction" line
per address, applied by Ghidra before auto-analysis when REA runs with
REA_GHIDRA_SEED_FILE=<absolute path> (see README.md). No names are given:
Ghidra names the new functions FUN_… like every other one, and the ledger
takes real names from names.tsv itself.
"""
import csv
import datetime
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vtables import load_functions, make_inside  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEDGER = os.path.join(ROOT, 'ledger')
DEFAULT_OUT = os.path.join(ROOT, 're', 'seeds.tsv')
DATA = re.compile(r'\(data\b')


def missing_functions():
    """{address: {source: [names]}} for code outside every ledger function."""
    starts, ranges = load_functions()
    inside = make_inside(ranges)
    missing = {}

    def add(addr, source, name):
        missing.setdefault(addr, {}).setdefault(source, []).append(name)

    with open(os.path.join(LEDGER, 'names.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            if DATA.search(row['source']):
                continue
            addr = int(row['address'], 16)
            if addr in starts or inside(addr):
                continue
            add(addr, 'names', row['name'])

    vtables = os.path.join(LEDGER, 'vtables.tsv')
    if os.path.exists(vtables):
        with open(vtables) as f:
            for row in csv.DictReader(f, delimiter='\t'):
                addr = int(row['target'], 16)
                if addr in starts:
                    continue
                if row['class'] != '?':
                    add(addr, 'vtable', '%s[%s]' % (row['class'], row['slot']))
                elif not inside(addr):
                    add(addr, 'table', '%s[%s]' % (row['vtable'], row['slot']))
    return missing


def read_existing(path):
    """(comment lines, {address}) of an existing seed file."""
    comments, addrs = [], set()
    if not os.path.exists(path):
        return comments, addrs
    with open(path) as f:
        for line in f:
            line = line.rstrip('\n')
            if line.startswith('#'):
                comments.append(line)
            elif line.strip():
                addrs.add(int(line.split('\t')[0], 16))
    return comments, addrs


def main(argv):
    missing = missing_functions()
    if argv[1:2] == ['--list']:
        for addr in sorted(missing):
            for source, names in sorted(missing[addr].items()):
                print('0x%x\t%s\t%s' % (addr, source, ' | '.join(names)))
        return
    out = argv[1] if len(argv) > 1 else DEFAULT_OUT
    comments, kept = read_existing(out)
    new = {a: s for a, s in missing.items() if a not in kept}
    per_source = {}
    for sources in new.values():
        for source in sources:
            per_source[source] = per_source.get(source, 0) + 1
    today = datetime.date.today().isoformat()
    if not comments:
        comments.append('# rea-ghidra-seeds-v1: function seeds for Ghidra, written by tools/seeds.py '
                        '(README: "Functions the first pass misses"); cumulative, one line per source')
    for source, count in sorted(per_source.items()):
        where = {'names': 'ledger/names.tsv (YRpp-named code that is no ledger function)',
                 'vtable': 'ledger/vtables.tsv RTTI-named vtable slots that are no function start',
                 'table': 'ledger/vtables.tsv unnamed table slots inside no function'}[source]
        comments.append('# %s %s: %d addresses from %s' % (today, source, count, where))
    every = sorted(kept | set(new))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, 'w') as f:
        for line in comments:
            f.write(line + '\n')
        for addr in every:
            f.write('0x%x\tfunction\n' % addr)
    print('%d new function seeds (%s) + %d kept = %d -> %s' % (
        len(new), ', '.join('%s %d' % kv for kv in sorted(per_source.items())) or 'none',
        len(kept), len(every), os.path.relpath(out, ROOT)))


if __name__ == '__main__':
    main(sys.argv)
