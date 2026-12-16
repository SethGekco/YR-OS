"""Inventory documentation and saved test outcomes. No builds or game files needed."""
import argparse, csv, hashlib, json, re, shutil, subprocess
from collections import Counter, defaultdict
from pathlib import Path

def features(lines):
    section = None
    table = False
    seen = set()
    for number, line in enumerate(lines, 1):
        if re.match(r'^#{1,6}\s+',line):
            section = line.lstrip('# ').strip()
            table = False
        if line.strip() == '| Change | Kind | State |':
            table = True
            continue
        if not line.startswith('|'):
            table = False
        if not table or line.startswith('|---'):
            continue
        fields = re.split(r'(?<!\\)\|', line.strip()[1:-1])
        if len(fields) != 3:
            raise ValueError(f'Check LIBRARIES.md line {number}')
        change, kind, state = map(str.strip, fields)
        key = hashlib.sha256((section+'|'+change+'|'+kind).encode()).hexdigest()[:16]
        if key in seen:
            raise ValueError(f'Duplicate entry at line {number}')
        seen.add(key)
        status = re.match(r'(built|open|planned|deferred|not built|left as|can\'t test)\b',state,re.I)
        yield dict(id=key, series=section, line=number, change=change, kind=kind,
                   status=status[1].lower() if status else 'other', detail=state)

def outcomes(log):
    """Parse a single CTest log. Ignore the output printed by each test."""
    tests, indices = {}, set()
    total = active = None
    valid, output = True, False
    for line in log.splitlines():
        if output:
            if line == '<end of output>':
                output = False
            continue
        if line == 'Output:':
            output = True
            continue
        m = re.fullmatch(r'(\d+)/(\d+) Testing: (\S+)', line)
        if m:
            index, count, name = int(m[1]), int(m[2]), m[3]
            if (active or index in indices or name in tests or
                    not 1 <= index <= count or total not in (None,count)):
                valid = False
            indices.add(index)
            total, active = count, name
        if line in ('Test Passed.', 'Test Failed.', 'Test Skipped.'):
            if active is None:
                valid = False
                continue
            tests[active] = line.split()[1].rstrip('.')
            active = None
    full = bool(valid and not active and not output and total and total == len(tests)
                and log.rstrip().splitlines()[-1].startswith('End testing:'))
    return tests, total, full

def inventory(folder, expected, results):
    manifest = folder/'tests/CTestTestfile.cmake'
    text = manifest.read_text() if manifest.exists() else ''
    names = re.findall(r'^add_test\(\[=\[(\w+)\]=\]', text, re.M)
    registered = set(names)
    parsed = bool(names and len(registered)==len(names)==len(re.findall(r'^add_test\(',text,re.M)))
    suffix = '.exe' if folder.name=='build-win32' else ''
    present = {f.stem for f in (folder/'tests').glob('*_test'+suffix)
               if f.is_file() and f.stat().st_size}
    return dict(manifest_readable=parsed, expected=len(expected), configured=len(registered),
                present=len(registered & present),
                absent_binaries=sorted(registered-present), unregistered=sorted(expected-registered),
                obsolete=sorted(registered-expected), unexpected_outputs=sorted(present-registered),
                unreported=sorted(registered-results.keys()), unknown_results=sorted(results.keys()-registered))

def write(path, rows, fields):
    with path.open('w', newline='') as f:
        out = csv.DictWriter(f,fieldnames=fields,delimiter='\t',lineterminator='\n')
        out.writeheader()
        out.writerows(rows)

def main(root, dest):
    dest.mkdir(parents=True,exist_ok=True)
    def git(*args):
        return subprocess.check_output(['git','-C',root,*args],text=True).strip()
    head = git('rev-parse','HEAD')
    dirty = git('status','--porcelain').splitlines()
    data = (root/'docs/LIBRARIES.md').read_bytes()
    rows = list(features(data.decode().splitlines()))
    if not rows: raise ValueError('No change tables detected')
    committed = list(features(git('show','HEAD:docs/LIBRARIES.md').splitlines()))
    old = {r['id']:r['status'] for r in committed}
    pending = [dict(id=r['id'],series=r['series'],line=r['line'],committed=old.get(r['id'],'absent'),
                    current=r['status']) for r in rows if old.get(r['id'])!=r['status']]
    current_ids={t['id'] for t in rows}
    for r in committed:
        if r['id'] not in current_ids:
            pending.append(dict(id=r['id'],series=r['series'],line='',committed=r['status'],current='absent'))
    header = (root/'src/library/library.h').read_text()
    cpp = (root/'src/library/library.cpp').read_text()
    ids = re.findall(r'^\s*(\w+),',header.split('enum class Id : int {')[1].split('};')[0],re.M)
    names = re.findall(r'"(\w+)"',cpp.split('Names[] = {')[1].split('};')[0])
    if not ids or ids != names: raise ValueError('Library IDs and names need review')
    documented = {r['series'].split(' (')[0].replace(' ','') for r in rows}
    mentions=defaultdict(set)
    tests = list((root/'tests').glob('*_test.cpp'))
    review = []
    for path in sorted(tests):
        source=path.read_text(errors='replace')
        for tag in set(re.findall(r'Id::(\w+)',source)): mentions[tag].add(path.stem)
        for i,line in enumerate(source.splitlines(),1):
            if re.search(r'code review',line,re.I):
                review.append(dict(file=path.name,line=i))
    cmake = (root/'tests/CMakeLists.txt').read_text()
    excluded = set(re.search(r'set\(OPENYR_POSIX_ONLY_TESTS\s+([^)]+)\)',cmake)[1].split())
    inputs = [p.stat().st_mtime_ns for area in ('src','tests') for p in (root/area).rglob('*') if p.is_file()]
    logs = {}
    runrows = []
    for d in sorted(root.glob('build*')):
        log = d/'Testing/Temporary/LastTest.log'
        if not log.is_file(): continue
        raw = log.read_bytes()
        content = raw.decode(errors='replace')
        results,total,full = outcomes(content)
        config = d/'CMakeCache.txt'
        flags = dict(re.findall(r'^OPENYR_(FIXES|LIBRARIES):BOOL=(\w+)',config.read_text(),re.M)) if config.exists() else {}
        expected = {p.stem for p in tests}
        if d.name == 'build-win32':
            expected -= excluded
        audit = inventory(d, expected, results)
        log_time = log.stat().st_mtime_ns
        logs[d.name] = dict(inventory=audit,log_sha256=hashlib.sha256(raw).hexdigest(),
                            newer_files=sum(t>log_time for t in inputs),start=content.splitlines()[0] if content else 'empty',
                            flags=flags, total=total, complete=full,counts=dict(Counter(results.values())),
                            missing_current_names=sorted(expected-results.keys()))
        runrows.extend(dict(build=d.name,test=k,result=v) for k,v in sorted(results.items()))
    registration=[]
    for name in sorted(set(ids)|documented):
        record=dict(series=name,registered=name in ids,documented=name in documented,
                    direct_test_mentions=len(mentions[name]))
        for build in logs:
            passed={r['test'] for r in runrows if r['build']==build and r['result']=='Passed'}
            record[build]=len(mentions[name]&passed)
        registration.append(record)
    write(dest/'registry.tsv',registration,registration[0].keys())
    write(dest/'pending.tsv',pending,['id','series','line','committed','current'])
    counts = defaultdict(Counter)
    for row in rows: counts[row['series']][row['status']]+=1
    free = shutil.disk_usage(root).free/2**30
    info = dict(head=head,dirty_files=len(dirty),docs_sha256=hashlib.sha256(data).hexdigest(),
                free_GiB=round(free,2),logs=logs,series=counts,tests=len(tests),review_mentions=len(review))
    lines = ['# QA snapshot' ,'',f'Base commit `{head}` with {len(dirty)} working tree changes. Free space {free:.1f} GiB.',
             '', '## Saved runs','', 'These logs have no proven commit association. A complete log covers its own configured suite. The source tree currently contains '+str(len(tests))+' test files.',
             '', '| Build | Saved start | Fixes | Libraries | Passed | Failed | Skipped | Log total | Full log |','|---|---|---|---|---:|---:|---:|---:|---|']
    for name,r in logs.items():
        c,f=r['counts'],r['flags']
        lines.append(f"| {name} | {r['start']} | {f.get('FIXES','?')} | {f.get('LIBRARIES','?')} | {c.get('Passed',0)} | {c.get('Failed',0)} | {c.get('Skipped',0)} | {r['total']} | {r['complete']} |")
    lines += ['', '## Current test inventory', '',
              '| Build | Expected | Registered | Binaries present | Registered without saved result | Newer files |',
              '|---|---:|---:|---:|---:|---:|']
    for name,record in logs.items():
        a = record['inventory']
        if not a['manifest_readable']:
            lines.append(f'| {name} | {a["expected"]} | unknown | unknown | unknown | {record["newer_files"]} |')
            continue
        lines.append(f"| {name} | {a['expected']} | {a['configured']} | {a['present']} | {len(a['unreported'])} | {record['newer_files']} |")
    lines += ['', 'Expected excludes POSIX-only tests for build-win32. Binaries are nonempty files with registered names. Newer files count files under src and tests modified after the log. File times cannot establish revision identity. See snapshot.json for individual omissions and log hashes.']
    lines += ['', '## Library selection' ,'',f'{len(ids)} selectable names agree with the ID list. {len(documented)} documented series. {len(pending)} status changes relative to HEAD. See registry.tsv and pending.tsv. Test mentions are textual references only.','', '## Documentation claims','',f'{len(rows)} changes across {len(counts)} series. Built means the author labeled the row built. Independent test coverage is unassigned. Other includes notes and intentional exclusions.',
              '', '| Series | Built | Planned | Open | Deferred | Not built | Left unchanged | Cannot test | Other |','|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    columns = ['built','planned','open','deferred','not built','left as',"can't test",'other']
    for name,c in [*counts.items(),('Total',Counter(r['status'] for r in rows))]:
        lines.append('| '+name+' | '+' | '.join(str(c[k]) for k in columns)+' |')
    lines += ['',f'{len(review)} mentions of code review in {len(set(t["file"] for t in review))} test files. These are candidates for manual inspection, not confirmed coverage gaps.','']
    write(dest/'changes.tsv',rows,rows[0].keys())
    write(dest/'queue.tsv',[r for r in rows if r['status'] not in ('built','other')],rows[0].keys())
    write(dest/'review.tsv',review,['file','line'])
    write(dest/'runs.tsv',runrows,['build','test','result'])
    (dest/'snapshot.json').write_text(json.dumps(info,indent=2)+'\n')
    (dest/'STATUS.md').write_text('\n'.join(lines))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('root',type=Path)
    parser.add_argument('dest',type=Path)
    args=parser.parse_args()
    main(args.root,args.dest)
