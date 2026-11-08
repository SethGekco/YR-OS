#!/usr/bin/env python3
"""Write the REA seed file for code Ghidra's auto-analysis made no function at.

  tools/seeds.py [OUT]        writes OUT (default re/seeds.tsv), prints the count
  tools/seeds.py --list       prints "address<TAB>YRpp name" instead

A seed is a function address from the published YRpp list (ledger/names.tsv,
rows whose source is not "(data …)") that is neither a function start nor
inside a function's range in ledger/functions.tsv: vtable-only virtuals and
small getters the auto-analysis never reached.

The file is REA's rea-ghidra-seeds-v1 format, one "0x<hex>\tfunction" line
per address, applied by Ghidra before auto-analysis when REA runs with
REA_GHIDRA_SEED_FILE=<absolute path> (see README.md). No names are given:
Ghidra names the new functions FUN_… like every other one, and the ledger
takes real names from names.tsv itself.
"""
import bisect
import csv
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEDGER = os.path.join(ROOT, 'ledger')
DEFAULT_OUT = os.path.join(ROOT, 're', 'seeds.tsv')
DATA = re.compile(r'\(data\b')


def missing_functions():
    """{address: [YRpp names]} for named code outside every ledger function."""
    starts = set()
    ranges = []
    with open(os.path.join(LEDGER, 'functions.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            start = int(row['address'], 16)
            starts.add(start)
            ranges.append((start, start + int(row['size'])))
    ranges.sort()
    lows = [r[0] for r in ranges]

    def inside(addr):
        i = bisect.bisect_right(lows, addr) - 1
        return i >= 0 and ranges[i][0] <= addr < ranges[i][1]

    missing = {}
    with open(os.path.join(LEDGER, 'names.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            if DATA.search(row['source']):
                continue
            addr = int(row['address'], 16)
            if addr in starts or inside(addr):
                continue
            missing.setdefault(addr, []).append(row['name'])
    return missing


def main(argv):
    missing = missing_functions()
    if argv[1:2] == ['--list']:
        for addr in sorted(missing):
            print('0x%x\t%s' % (addr, ' | '.join(missing[addr])))
        return
    out = argv[1] if len(argv) > 1 else DEFAULT_OUT
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, 'w') as f:
        for addr in sorted(missing):
            f.write('0x%x\tfunction\n' % addr)
    print('%d function seeds -> %s' % (len(missing), os.path.relpath(out, ROOT)))


if __name__ == '__main__':
    main(sys.argv)
