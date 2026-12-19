#!/usr/bin/env python3
"""The public copy of the history, for tools/publish.sh. Reads the output of
`git fast-export --show-original-ids` on stdin and writes it for
`git fast-import`:

- every author, committer and tagger address becomes the one given (the
  account's GitHub no-reply address), so no private address is published;
- the replacements of the words file are made in every text file's
  contents (a file with a zero byte is binary and left alone) and every
  commit message.

  publish_filter.py <address> <words.tsv> <paths.txt> < export > import

The words file (re/publish-words.tsv, never committed) has a line per
replacement: a file pattern (fnmatch, matched against the file's path;
`*` for every file and the messages), a Python regular expression over
bytes, and its replacement, separated by tabs. Lines starting with # and
blank lines are skipped. A file gets, in the file's order, the
replacements of the first pattern its path matches and those of `*`. The paths file is the output
of `git rev-list --objects <branch>`: a blob's path is the first one
listed for it.

The output is the same for the same history, words and address, so the
public history only grows: a commit already published keeps its id.
"""

import fnmatch
import re
import sys


def read_words(path):
    rules = []
    with open(path, encoding='utf-8') as words:
        for line in words:
            line = line.rstrip('\n')
            if not line.strip() or line.startswith('#'):
                continue
            pattern, expression, replacement = line.split('\t')
            rules.append((pattern, re.compile(expression.encode()), replacement.encode()))
    return rules


def read_paths(path):
    paths = {}
    with open(path, encoding='utf-8', errors='surrogateescape') as listing:
        for line in listing:
            oid, _, name = line.rstrip('\n').partition(' ')
            if name and oid not in paths:
                paths[oid] = name
    return paths


def rules_for(rules, name):
    """The replacements for a file, in the words file's order: those of the
    first pattern its path matches and those of `*`."""
    chosen = None
    for pattern, _, _ in rules:
        if pattern != '*' and name is not None and fnmatch.fnmatchcase(name, pattern):
            chosen = pattern
            break
    return [(e, r) for p, e, r in rules if p in (chosen, '*')]


def replace(data, replacements):
    for expression, replacement in replacements:
        data = expression.sub(replacement, data)
    return data


PERSON = re.compile(rb'^(author|committer|tagger) (.*?) <[^>]*>( .*)?$')


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    address = sys.argv[1].encode()
    rules = read_words(sys.argv[2])
    paths = read_paths(sys.argv[3])
    source = sys.stdin.buffer
    out = sys.stdout.buffer
    kind = None  # b'blob' or b'commit' or b'tag': what the next data is
    oid = None
    while True:
        line = source.readline()
        if not line:
            break
        bare = line.rstrip(b'\n')
        if bare in (b'blob',) or bare.startswith(b'commit ') or bare.startswith(b'tag '):
            kind = bare.split(b' ')[0]
            oid = None
            out.write(line)
        elif bare.startswith(b'original-oid '):
            oid = bare[len(b'original-oid '):].decode()
        elif bare.startswith(b'data '):
            size = int(bare[5:])
            data = source.read(size)
            if len(data) != size:
                sys.exit('publish_filter.py: the export ends inside a data block')
            if kind == b'blob':
                if b'\0' not in data:  # text: a binary file is left as it is
                    data = replace(data, rules_for(rules, paths.get(oid)))
            else:
                data = replace(data, rules_for(rules, None))
            out.write(b'data %d\n' % len(data))
            out.write(data)
        else:
            person = PERSON.match(bare)
            if person:
                out.write(person.group(1) + b' ' + person.group(2) + b' <' + address + b'>'
                          + (person.group(3) or b'') + b'\n')
            else:
                out.write(line)
    out.flush()


if __name__ == '__main__':
    main()
