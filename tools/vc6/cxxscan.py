"""A light C++ scanner for tools/vc6: comments and literals masked, and a
file cut into units (preprocessor lines, namespaces, classes, enums,
function definitions, declarations), recursively into class and namespace
bodies. Enough structure to translate declaration by declaration; no
expression is parsed.
"""
import re


def mask(text, spans=None):
    """The text with comments blanked (newlines kept) and the inside of
    string and character literals replaced by 'x': the same length, so
    positions match. A raw string R"d(...)d" is masked as one literal.
    With a list as `spans`, each literal's (start, end), quotes included,
    is appended to it."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = text.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if text[k] != '\n':
                    out[k] = ' '
            i = j
        elif c == 'R' and i + 1 < n and text[i + 1] == '"' and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == '_')
                                                                    or text[i - 1] in 'uU8L'):
            close = text.index('(', i)
            delim = ')' + text[i + 2:close] + '"'
            j = text.index(delim, close) + len(delim)
            for k in range(i + 2, j - 1):
                if text[k] != '\n':
                    out[k] = 'x'
            if spans is not None:
                spans.append((i, j))
            i = j
        elif c in '"\'':
            # a digit separator is no literal: 1'000
            if c == "'" and i > 0 and text[i - 1].isalnum() and i + 1 < n and text[i + 1].isalnum() \
                    and re.match(r"[0-9a-fA-FxX]", text[i - 1]) and _in_number(text, i):
                i += 1
                continue
            j = i + 1
            while j < n and text[j] != c:
                if text[j] == '\\':
                    j += 1
                elif text[j] == '\n':
                    break
                j += 1
            for k in range(i + 1, min(j, n)):
                out[k] = 'x'
            if spans is not None:
                spans.append((i, min(j + 1, n)))
            i = j + 1
        else:
            i += 1
    return ''.join(out)


def _in_number(text, i):
    j = i - 1
    while j >= 0 and (text[j].isalnum() or text[j] in "_'."):
        j -= 1
    word = text[j + 1:i]
    return bool(re.match(r'^(0[xXbB])?[0-9][0-9a-fA-F\']*$', word))


def match_close(m, i):
    """Index of the bracket closing m[i] (one of ( [ {)."""
    pairs = {'(': ')', '[': ']', '{': '}'}
    want = []
    for j in range(i, len(m)):
        c = m[j]
        if c in pairs:
            want.append(pairs[c])
        elif c in ')]}':
            if not want or want[-1] != c:
                raise ValueError('unbalanced %r at %d' % (c, j))
            want.pop()
            if not want:
                return j
    raise ValueError('unclosed bracket at %d' % i)


class Unit:
    """A piece of a scope: kind is one of pp, namespace, extern, class,
    enum, function, declaration, access, empty. start/end index the text;
    for namespace, extern and class units, body is (open, close) of the
    braces and children the units inside."""

    def __init__(self, kind, start, end, head_end=None, body=None):
        self.kind, self.start, self.end = kind, start, end
        self.head_end = head_end
        self.body = body
        self.children = []

    def __repr__(self):
        return 'Unit(%s %d-%d)' % (self.kind, self.start, self.end)


CLASS_KEY = re.compile(r'^\s*(?:template\s*<.*>\s*)?(?:class|struct|union)\b', re.S)
ENUM_KEY = re.compile(r'^\s*(?:typedef\s+)?enum\b')


def _strip_template(head):
    head = head.lstrip()
    if head.startswith('template'):
        k = head.index('<')
        depth = 0
        for j in range(k, len(head)):
            if head[j] == '<':
                depth += 1
            elif head[j] == '>':
                depth -= 1
                if depth == 0:
                    return head[j + 1:]
    return head


def units(m, start, end, in_class=False):
    """The units of m[start:end] (masked text)."""
    out = []
    i = start
    while i < end:
        # skip blanks
        while i < end and m[i] in ' \t\r\n':
            i += 1
        if i >= end:
            break
        line_start = m.rfind('\n', 0, i) + 1
        if m[i] == '#' and m[line_start:i].strip() == '':
            j = i
            while True:
                nl = m.find('\n', j)
                if nl < 0:
                    nl = end
                    break
                if m[nl - 1] == '\\':
                    j = nl + 1
                    continue
                break
            out.append(Unit('pp', i, min(nl, end)))
            i = nl
            continue
        if m[i] == ';':
            out.append(Unit('empty', i, i + 1))
            i += 1
            continue
        # scan to the unit's end
        j = i
        unit = None
        while j < end:
            c = m[j]
            if c in '([':
                j = match_close(m, j) + 1
                continue
            if in_class and c == ':' and m[j + 1:j + 2] != ':' and m[j - 1:j] != ':':
                if re.fullmatch(r'\s*(public|private|protected)\s*', m[i:j]):
                    unit = Unit('access', i, j + 1)
                    break
            if c == ';':
                unit = Unit('declaration', i, j + 1)
                break
            if c == '{':
                head = m[i:j]
                close = match_close(m, j)
                h = _strip_template(head)
                if re.match(r'^\s*namespace\b', head):
                    unit = Unit('namespace', i, close + 1, j, (j, close))
                    unit.children = units(m, j + 1, close)
                    break
                if re.match(r'^\s*extern\s+"x*"\s*$', head):
                    unit = Unit('extern', i, close + 1, j, (j, close))
                    unit.children = units(m, j + 1, close)
                    break
                if re.match(r'^\s*(?:class|struct|union)\b', h) and not re.search(r'[()=]', h.split(':')[0]):
                    k = close + 1
                    while k < end and m[k] != ';':
                        k += 1
                    unit = Unit('class', i, k + 1, j, (j, close))
                    unit.children = units(m, j + 1, close, in_class=True)
                    break
                if ENUM_KEY.match(head):
                    k = close + 1
                    while k < end and m[k] != ';':
                        k += 1
                    unit = Unit('enum', i, k + 1, j, (j, close))
                    break
                if re.search(r'\)\s*(?:noexcept\s*)?:(?!:)', head) and re.search(r'[\w>]\s*$', head):
                    # a member's brace initializer in a constructor's
                    # initializer list (`: Origin{0, 0}, ... {`): the body
                    # is the brace after it
                    j = close + 1
                    continue
                if re.search(r'\)\s*(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?(?:final\s*)?(?:->[^{]*)?$', head) or \
                        re.search(r'\)\s*(?:noexcept\s*)?:', head) or re.search(r'\btry\s*$', head):
                    # a function body (a constructor's initializer list included)
                    unit = Unit('function', i, close + 1, j, (j, close))
                    k = close + 1
                    while k < end and m[k] in ' \t\r\n':
                        k += 1
                    if k < end and m[k] == ';':
                        unit.end = k + 1
                    break
                # a brace initializer: part of a declaration
                j = close + 1
                continue
            j += 1
        if unit is None:
            unit = Unit('declaration', i, end)
        out.append(unit)
        i = unit.end
    return out
