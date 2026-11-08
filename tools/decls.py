#!/usr/bin/env python3
"""List every class, struct, union or enum defined in more than one header.

  tools/decls.py            prints one line per duplicate; exit status 1 if any

Every class is declared in exactly one header, its own (src/<area>/<class>.h);
anything else that needs it includes that header. This scans the headers
under src/ for definitions (a name followed by a body: `class X { ... };`,
`enum class E : int { ... };`) and reports a name defined in two or more
files. Forward declarations (`class X;`, `class X * p;`) do not count.
Names are qualified by their enclosing namespaces and classes, so a nested
`Iterator` in two different classes is not a duplicate.

Run it before you finish; it must print nothing.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')
HEADERS = ('.h', '.hpp', '.hh', '.hxx')

# Comments and literals, removed before scanning so a brace or keyword inside
# them cannot open a scope or look like a definition.
STRIP = re.compile(
    r'//[^\n]*'                      # line comment
    r'|/\*.*?\*/'                    # block comment
    r'|"(?:\\.|[^"\\\n])*"'          # string literal
    r"|'(?:\\.|[^'\\\n])*'",         # character literal
    re.S)

# A definition: the keyword, a name, an optional base clause or underlying
# type, then the opening brace. `enum class`, `enum struct`, alignas and
# attributes before the name are allowed; `final` after it as well.
DEFINITION = re.compile(
    r'\b(?P<kind>class|struct|union|enum)\b'
    r'(?:\s+(?:class|struct))?'
    r'(?:\s+alignas\s*\([^)]*\))?'
    r'(?:\s*\[\[[^\]]*\]\])*'
    r'\s+(?P<name>[A-Za-z_]\w*)'
    r'\s*(?:final\b\s*)?'
    r'(?::[^{;]*)?'
    r'\{')
NAMESPACE = re.compile(r'\bnamespace\s*(?P<ns>[A-Za-z_][\w:]*)?\s*\{')
TOKEN = re.compile(r'\{|\}|' + NAMESPACE.pattern + r'|' + DEFINITION.pattern)


def definitions(text):
    """Yield (qualified name, kind) for every definition in one header."""
    text = STRIP.sub(lambda m: ' ' if m.group(0)[0] in '/' else '""', text)
    scopes = []                       # one entry per open brace: a name or None
    pos = 0
    while True:
        m = TOKEN.search(text, pos)
        if not m:
            return
        pos = m.end()
        token = m.group(0)
        if token == '{':
            scopes.append(None)
        elif token == '}':
            if scopes:
                scopes.pop()
        elif token.startswith('namespace'):
            inner = NAMESPACE.match(token)
            scopes.append(inner.group('ns') or '(anonymous)')
        else:
            inner = DEFINITION.match(token)
            qualified = '::'.join([s for s in scopes if s] + [inner.group('name')])
            yield qualified, inner.group('kind')
            scopes.append(inner.group('name'))


def main():
    seen = {}                         # qualified name -> [(kind, relative path)]
    for dirpath, _, files in sorted(os.walk(SRC)):
        for name in sorted(files):
            if not name.endswith(HEADERS):
                continue
            path = os.path.join(dirpath, name)
            with open(path, errors='replace') as f:
                text = f.read()
            rel = os.path.relpath(path, ROOT)
            for qualified, kind in definitions(text):
                seen.setdefault(qualified, []).append((kind, rel))

    duplicates = 0
    for qualified in sorted(seen):
        places = seen[qualified]
        files = sorted({rel for _, rel in places})
        if len(files) < 2:
            continue
        duplicates += 1
        kinds = sorted({kind for kind, _ in places})
        print('%s %s: %s' % ('/'.join(kinds), qualified, ' '.join(files)))
    return 1 if duplicates else 0


if __name__ == '__main__':
    sys.exit(main())
