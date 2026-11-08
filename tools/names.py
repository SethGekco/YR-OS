#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Harvest function and global names for gamemd addresses from the YRpp headers.

  tools/names.py [path/to/YRpp]     writes ledger/names.tsv and ledger/NAMES.md

YRpp (https://github.com/Phobos-developers/YRpp) is a published address list of
the modding community: C++ class declarations whose methods are stubs such as
`void Fire(...) { JMP_THIS(0x4733A0); }`.  This tool reads those headers with a
small purpose-built C++ scanner (no compiler, stdlib only) and records every
address it can attach a name to.

Output columns: address<TAB>name<TAB>source
  address  lowercase 0x%06x
  name     Scope::Method(param types) for functions, Scope::Name for globals,
           Scope::? when a stub's declaration could not be parsed
  source   YRpp/<file>:<line>, optionally followed by a tag in parentheses:
             (unparsed)   JMP_* stub whose declaration did not parse
             (via MACRO)  declaration produced by a local macro such as ACTION_FUNC
             (call)       the method is a wrapper whose body is one CALL/THISCALL
             (comment)    the address was carried by a comment
             (data)       a global (DEFINE_REFERENCE, vtable constant, ...), not code

Rows of one address are ordered worst to best so that tools/ledger.py, which
keeps the last row it reads per address, takes the most reliable name.
"""
import bisect
import os
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEDGER = os.path.join(ROOT, 'ledger')
DEFAULT_YRPP = os.path.expanduser('~/Claude/DossierExt/YRpp')

ADDR_MIN, ADDR_MAX = 0x400000, 0xC00000          # the executable's image

# Stub macros: the enclosing declaration is the function at the address.
JMP_MACROS = ('JMP_THIS', 'JMP_STD', 'JMP_FAST', 'JMP', 'JUMP_STD', 'JUMP_THIS')
CALL_MACROS = ('THISCALL', 'CALL')
# Data macros from Helpers/CompileTime.h: name is the second-to-last argument,
# address the last.
DATA_MACROS = ('DEFINE_REFERENCE', 'DEFINE_NONSTATIC_REFERENCE',
               'DEFINE_ARRAY_REFERENCE', 'DEFINE_NONSTATIC_ARRAY_REFERENCE',
               'DEFINE_POINTER', 'DEFINE_NONSTATIC_POINTER')
# Macros that stand as a statement without a trailing semicolon, or as a body.
STATEMENT_MACROS = DATA_MACROS + JMP_MACROS + CALL_MACROS + (
    'R0', 'RX', 'RT', 'PROTECTED_PROPERTY', 'DECLARE_PROPERTY',
    'DECLARE_PROPERTY_ARRAY', 'PUSH_IMM', 'PUSH_VAR32', 'PUSH_VAR16',
    'PUSH_VAR8', 'PUSH_VAR64', 'PUSH_PTR', 'PUSH_REG', 'POP_REG', 'SET_REG32',
    'SET_REG8', 'GET_REG32', 'GET_REG8', 'ZERO_REG', 'ADD_ESP', 'SUB_ESP',
    'MEM_READ8', 'MEM_READ16', 'MEM_READ32', 'MEM_WRITE8', 'MEM_WRITE16',
    'MEM_WRITE32', 'MEM_WRITEIMM8', 'MEM_WRITEIMM16', 'MEM_WRITEIMM32',
    'THISCALL_EX', 'THISCALL_VT', 'CALL_VT', 'THISCALL_EX_VT',
    'VAR32_REG', 'VAR8_REG', 'EPILOG_THISCALL', 'EPILOG_STDCALL')
CLASS_MACROS = ('DEFINE_BLITTER', 'DEFINE_RLE_BLITTER')   # expand to `class x`

TRAILING_QUALIFIERS = {'const', 'volatile', 'noexcept', 'override', 'final',
                       '&', '&&', 'R0', 'RX', 'constexpr'}
TYPE_KEYWORDS = {
    'int', 'char', 'short', 'long', 'unsigned', 'signed', 'float', 'double',
    'bool', 'void', 'wchar_t', 'auto', 'const', 'volatile', 'size_t', 'byte',
    'DWORD', 'WORD', 'BYTE', 'BOOL', 'HRESULT', 'LPVOID', 'REFIID', 'REFCLSID',
    'LPSTR', 'LPCSTR', 'LPWSTR', 'LPCWSTR', 'HWND', 'HANDLE', 'HDC', 'LPARAM',
    'WPARAM', 'UINT', 'INT', 'LONG', 'ULONG', 'LPDWORD', 'LPRECT', 'LPSTREAM',
    'LPUNKNOWN', 'LPPERSISTSTREAM', 'uintptr_t', 'intptr_t', 'int8_t',
    'int16_t', 'int32_t', 'int64_t', 'uint8_t', 'uint16_t', 'uint32_t',
    'uint64_t', 'nullptr_t', 'char8_t', 'char16_t', 'char32_t', '...',
}
RANK = {'': 0, 'via': 0, 'call': 1, 'comment': 2, 'unparsed': 3, 'data': 4}
NOT_NAMES = TYPE_KEYWORDS | {'if', 'while', 'for', 'switch', 'return', 'sizeof',
                             'static_assert', 'decltype', 'alignof', 'typeid'}

HEX = r'0x[0-9A-Fa-f]{5,8}'
TOKEN_RE = re.compile(
    r'[A-Za-z_]\w*|0[xX][0-9A-Fa-f]+[uUlL]*|\d\w*|::|->|&&|\|\||##|==|!=|<=|>=|'
    r'\.\.\.|\+=|-=|\*=|/=|[^\s]')
ADDR_RE = re.compile(r'\b(%s)\b' % HEX)
STUB_CALL_RE = re.compile(r'\b(?:%s)\s*\(' % '|'.join(JMP_MACROS + CALL_MACROS))
PROSE_NAME_RE = re.compile(
    r'\b([A-Z]\w*(?:::~?\w+)+)\s*(\([^()]*\))?\s*(?:\(|at\s+|@\s*|:\s*|-\s*)?\s*(%s)\b' % HEX)
# "{ JMP_THIS(0x...); }" / "JMP_STD(0x...)" with optional words after it
MACRO_FORM_RE = re.compile(
    r'^\{?\s*(%s)\s*\(\s*(%s)[uUlL]*\s*\)\s*;?\s*\}?(\s.*)?$'
    % ('|'.join(JMP_MACROS + CALL_MACROS), HEX), re.S)
# "0x..." alone, with optional words after it
BARE_FORM_RE = re.compile(r'^(%s)[uUlL]*\s*;?(\s.*)?$' % HEX, re.S)
CALL_COMMENT_RE = re.compile(r'^\s*([A-Za-z_]\w*(?:::~?\w+)*)\s*\(([^()]*)\)\s*;?\s*$')
FNPTR_RE = re.compile(
    r'\(\s*(?:\w+\s+)*\*\s*(\w+)\s*\)\s*\(([^()]*)\)\s*=[^;]*?(%s)[uUlL]*\s*;' % HEX)
STATIC_DATA_RE = re.compile(
    r'\bstatic\b[^;{}=()]*?\b(\w+)\s*=\s*(?:\(\s*[^()]*\)\s*|\*?\s*reinterpret_cast\s*<[^;]*?>\s*\(\s*)?(%s)[uUlL]*\s*\)?\s*;' % HEX)
STATIC_REF_RE = re.compile(
    r'\bstatic\b[^;{}=()]*?&\s*(\w+)\s*=\s*\*\s*reinterpret_cast\s*<[^;]*?>\s*\(\s*(%s)[uUlL]*\s*\)\s*;' % HEX)
REFERENCE_TMPL_RE = re.compile(
    r'\b(?:reference|constant_ptr)\s*<[^;{}]*?,\s*(%s)[uUlL]*\s*(?:,\s*\w+\s*)?>\s*(?:const\s+)?(\w+)\s*(?:\{\s*\}|;|=)' % HEX)
MEMINIT_TAIL_RE = re.compile(r'^[\s{};]*(?::\s*\w+\s*\((?:[^()]|\([^()]*\))*\)\s*)?[\s{};]*$')


def data_tag(tag):
    """Tag for a global: 'data', keeping how it was reached ('data via ALIAS')."""
    return 'data' + (' ' + tag if tag else '')


def parse_addr(text):
    """Integer value of a leading hex literal, or None."""
    m = re.match(r'\s*(0[xX][0-9A-Fa-f]+)', text or '')
    return int(m.group(1), 16) if m else None


def tokenize(text):
    return [(m.group(0), m.start()) for m in TOKEN_RE.finditer(text)]


def strip_code(text):
    """Blank comments and string/char literals (keeping length and newlines).

    Returns (code, comments) where comments is a list of (start, end, text).
    """
    out = []
    comments = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = text.find('\n', i)
            j = n if j < 0 else j
            while j < n and text[j - 1] == '\\':      # backslash-continued // comment
                k = text.find('\n', j + 1)
                j = n if k < 0 else k
            comments.append((i, j, text[i + 2:j]))
            out.append(' ' * (j - i))
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            body = text[i + 2:j - 2] if j - 2 >= i + 2 else ''
            comments.append((i, j, body))
            out.append(re.sub(r'[^\n]', ' ', text[i:j]))
            i = j
        elif c in '"\'':
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            j = min(j + 1, n)
            out.append(c + ' ' * max(0, j - i - 2) + (c if j - i >= 2 else ''))
            i = j
        else:
            out.append(c)
            i += 1
    return ''.join(out), comments


def harvest_defines(code):
    """name -> (params or None, body) for every #define in `code`."""
    defines = {}
    lines = code.split('\n')
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.lstrip().startswith('#'):
            joined = line
            while joined.rstrip().endswith('\\') and i + 1 < len(lines):
                i += 1
                joined = joined.rstrip()[:-1] + ' ' + lines[i]
            m = re.match(r'\s*#\s*define\s+(\w+)(\(([^)]*)\))?\s*(.*)$', joined, re.S)
            if m:
                params = None
                if m.group(2) is not None:
                    params = [p.strip() for p in m.group(3).split(',') if p.strip()]
                defines[m.group(1)] = (params, m.group(4).strip())
        i += 1
    return defines


def blank_preprocessor(code):
    """Blank preprocessor lines to spaces (same length) so offsets stay valid."""
    res = []
    for m in re.finditer(r'[^\n]*\n|[^\n]+$', code):
        line = m.group(0)
        if line.lstrip().startswith('#') or res and res[-1][1]:
            cont = line.rstrip('\n').rstrip().endswith('\\')
            res.append((re.sub(r'[^\n]', ' ', line), cont))
        else:
            res.append((line, False))
    return ''.join(l for l, _ in res)


def split_args(text):
    """Split a macro argument list on top-level commas."""
    args, depth, cur = [], 0, []
    for ch in text:
        if ch in '([{<':
            depth += 1
        elif ch in ')]}>':
            depth -= 1
        if ch == ',' and depth == 0:
            args.append(''.join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    tail = ''.join(cur).strip()
    if tail or args:
        args.append(tail)
    return args


def balanced_end(text, start, open_ch='(', close_ch=')'):
    """Index just past the group that opens at text[start]; -1 if unbalanced."""
    depth = 0
    for i in range(start, len(text)):
        if text[i] == open_ch:
            depth += 1
        elif text[i] == close_ch:
            depth -= 1
            if depth == 0:
                return i + 1
    return -1


def expand_macro(name, args, defines, depth=0):
    """Textually expand a function-like macro invocation; None if unknown."""
    if name not in defines or depth > 4:
        return None
    params, body = defines[name]
    if params is None:
        return None
    if params and params[-1] == '...':
        params = params[:-1]
        args = args[:len(params)] + [', '.join(args[len(params):])]
    if len(args) != len(params):
        if not (len(params) == 1 and not args):
            return None
        args = ['']
    text = re.sub(r'\s*##\s*', '\x01', body)          # token pasting marker
    for p, a in zip(params, args):
        text = re.sub(r'(?<!\x01)#\s*\b%s\b' % re.escape(p), '"%s"' % a.replace('"', ''), text)
        text = re.sub(r'(?<!\w)%s(?!\w)' % re.escape(p), lambda m: a, text)
    text = text.replace('\x01', '')
    for _ in range(3):                      # object-like macros used in the body
        changed = False
        for mname, (mparams, mbody) in defines.items():
            if mparams is None and re.search(r'\b%s\b' % re.escape(mname), text):
                text = re.sub(r'\b%s\b' % re.escape(mname), lambda m: mbody, text)
                changed = True
        if not changed:
            break
    # nested function-like macros (DECLARE_CONVENTION -> DECLARE_CONVENTION_)
    for m in list(re.finditer(r'\b([A-Za-z_]\w*)\s*\(', text)):
        inner = m.group(1)
        if inner in defines and defines[inner][0] is not None \
                and inner not in STATEMENT_MACROS and inner != name:
            end = balanced_end(text, m.end() - 1)
            if end < 0:
                continue
            sub = expand_macro(inner, split_args(text[m.end():end - 1]), defines, depth + 1)
            if sub is not None:
                text = text[:m.start()] + sub + text[end:]
                break
    return text


class Declarator:
    """Parse the text of one function declaration (no body)."""

    def __init__(self, span):
        self.ok = False
        self.name = None
        self.params = None
        self.template_spec = False
        self.return_type = ''
        self._parse(span)

    @staticmethod
    def _fmt(tokens):
        out = ''
        prev = ''
        for t in tokens:
            if out and not (t in ('*', '&', '&&', '::', '>', ',', ')', ']', '[', '(', '<')
                            or prev in ('::', '<', '(', '[', '~', '!')
                            or (prev in ('*', '&', '&&') and t in ('*', '&', '&&'))):
                out += ' '
            out += t
            prev = t
        return out.replace(' ,', ',').replace('> >', '>>')

    @staticmethod
    def _param_type(tokens):
        depth = 0
        for i, t in enumerate(tokens):          # remove default argument
            if t in ('(', '<', '[', '{'):
                depth += 1
            elif t in (')', '>', ']', '}'):
                depth -= 1
            elif t == '=' and depth == 0:
                tokens = tokens[:i]
                break
        if not tokens:
            return None
        if tokens == ['void']:
            return ''
        # name inside a pointer/reference declarator: (*name) / (&name)
        for i in range(len(tokens) - 3):
            if tokens[i] == '(' and tokens[i + 1] in ('*', '&', '&&') \
                    and re.match(r'[A-Za-z_]\w*$', tokens[i + 2]) and tokens[i + 3] == ')':
                del tokens[i + 2]
                return Declarator._fmt(tokens)
        arr = []
        while len(tokens) >= 3 and tokens[-1] == ']':     # trailing name[...]
            j = len(tokens) - 1
            while j >= 0 and tokens[j] != '[':
                j -= 1
            if j <= 0:
                break
            arr = tokens[j:] + arr
            tokens = tokens[:j]
        last = tokens[-1]
        if len(tokens) >= 2 and re.match(r'[A-Za-z_]\w*$', last) and last not in TYPE_KEYWORDS:
            prev = tokens[-2]
            drop = prev not in ('::', '<', '(', ',', 'unsigned', 'signed', 'struct',
                                'class', 'enum', 'typename', 'const', 'volatile')
            if prev in ('const', 'volatile') and len(tokens) >= 3 and tokens[-3] in ('*', '&', '&&'):
                drop = True
            if drop:
                tokens = tokens[:-1]
        return Declarator._fmt(tokens + arr)

    @staticmethod
    def _match_back(toks, i, open_ch='(', close_ch=')'):
        depth = 0
        while i >= 0:
            if toks[i] == close_ch:
                depth += 1
            elif toks[i] == open_ch:
                depth -= 1
                if depth == 0:
                    return i
            i -= 1
        return -1

    def _strip_tail(self, toks):
        """Remove trailing qualifiers, pure/default/delete and member initializers."""
        changed = True
        while toks and changed:
            changed = False
            if toks[-1] in TRAILING_QUALIFIERS:
                toks.pop()
                changed = True
            elif toks[-1] == ')' and len(toks) >= 3:
                j = self._match_back(toks, len(toks) - 1)
                if j > 0 and (toks[j - 1] in ('noexcept', 'RT', 'alignas', 'throw')
                              or toks[j - 1] in JMP_MACROS + CALL_MACROS):
                    toks = toks[:j - 1]
                    changed = True
            elif toks[-1] == ']' and len(toks) >= 4 and toks[-2] == ']':
                j = len(toks) - 1
                while j > 0 and not (toks[j] == '[' and toks[j - 1] == '['):
                    j -= 1
                if j > 0:
                    toks = toks[:j - 1]
                    changed = True
            elif len(toks) >= 2 and toks[-2] == '=' and toks[-1] in ('0', 'default', 'delete'):
                toks = toks[:-2]
                changed = True
            if changed:
                continue
            # member initializer list of a constructor: ": A(x), B<T>(y)"; the
            # initializers are removed one at a time from the right, so a ','
            # leaves ": A(x)" for the next pass.
            if len(toks) >= 4 and toks[-1] in (')', '}'):
                j = self._match_back(toks, len(toks) - 1, '(' if toks[-1] == ')' else '{',
                                     toks[-1])
                if j > 1 and re.match(r'[A-Za-z_]\w*$', toks[j - 1]):
                    before = toks[j - 2]
                    if before in (':', ','):
                        toks = toks[:j - 2]
                        changed = True
                    elif before == '>':
                        k = self._match_back(toks, j - 2, '<', '>')
                        if k > 1 and re.match(r'[A-Za-z_]\w*$', toks[k - 1]) \
                                and toks[k - 2] in (':', ','):
                            toks = toks[:k - 2]
                            changed = True
        return toks

    def _parse(self, span):
        toks = [t for t, _ in tokenize(span)]
        while len(toks) >= 2 and toks[0] in ('public', 'private', 'protected') and toks[1] == ':':
            toks = toks[2:]
        while toks and toks[0] == 'template':
            if len(toks) < 2 or toks[1] != '<':
                return
            depth, i = 0, 1
            while i < len(toks):
                if toks[i] == '<':
                    depth += 1
                elif toks[i] == '>':
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            self.template_spec = (i == 2)      # template<>
            toks = toks[i + 1:]
        if not toks:
            return
        for i in range(len(toks) - 1, 0, -1):       # trailing return type
            if toks[i] == '->' and toks[i - 1] == ')':
                toks = toks[:i]
                break
        toks = self._strip_tail(toks)
        if not toks or toks[-1] != ')':
            return
        j = self._match_back(toks, len(toks) - 1)
        if j <= 0:
            return
        params = toks[j + 1:-1]
        head = toks[:j]
        if not head:
            return
        k = len(head) - 1
        o = k
        while o >= 0 and k - o <= 4 and head[o] != 'operator':
            o -= 1
        if o >= 0 and head[o] == 'operator':
            tail = head[o + 1:]
            if tail and re.match(r'[A-Za-z_]', tail[0]):
                name = 'operator ' + self._fmt(tail)
            else:
                name = 'operator' + ''.join(tail)
            head = head[:o]
        elif re.match(r'[A-Za-z_]\w*$', head[k]):
            name = head[k]
            head = head[:k]
            if head and head[-1] == '~':
                name = '~' + name
                head = head[:-1]
            if head and head[-1] == '::':         # Class::Method out of line
                head = head[:-1]
                if head and re.match(r'[A-Za-z_]\w*$', head[-1]):
                    name = head[-1] + '::' + name
                    head = head[:-1]
        elif head[k] == '>':
            a = self._match_back(head, k, '<', '>')     # Foo<int>(...)
            if a <= 0 or not re.match(r'[A-Za-z_]\w*$', head[a - 1]):
                return
            name = head[a - 1] + self._fmt(head[a:k + 1])
            head = head[:a - 1]
        else:
            return
        if name in NOT_NAMES or name in STATEMENT_MACROS:
            return
        plist, depth, cur = [], 0, []
        for t in params:
            if t in ('(', '<', '[', '{'):
                depth += 1
            elif t in (')', '>', ']', '}'):
                depth -= 1
            if t == ',' and depth == 0:
                plist.append(cur)
                cur = []
            else:
                cur.append(t)
        if cur or plist:
            plist.append(cur)
        types = []
        for p in plist:
            if not p:
                return
            ty = self._param_type(list(p))
            if ty is None:
                return
            if ty != '':
                types.append(ty)
        self.params = ', '.join(types)
        self.name = name
        self.return_type = self._fmt([t for t in head if t not in (
            'virtual', 'static', 'inline', 'explicit', 'constexpr', 'friend',
            '__forceinline', '__declspec', '__cdecl', '__stdcall', '__fastcall',
            '__thiscall', 'extern', 'NOINLINE')])
        self.ok = True


class Harvest:
    def __init__(self):
        self.rows = {}              # (addr, name) -> (rank, source, tag, kind)
        self.notes = Counter()      # what the parser skipped, by reason
        self.unparsed_examples = []
        self.skipped_examples = defaultdict(list)
        self.macro_uses = Counter()

    @staticmethod
    def rank(tag):
        if 'unparsed' in tag:
            return RANK['unparsed']
        return RANK[tag.split()[0] if tag else '']

    def add(self, addr, name, source, tag='', kind='func'):
        if addr is None:
            self.notes['address not a hex literal'] += 1
            return
        if not ADDR_MIN <= addr < ADDR_MAX:
            self.notes['address outside the image (0x400000-0xC00000)'] += 1
            self.skipped_examples['outside'].append('%s %s %s' % (hex(addr), name, source))
            return
        key = (addr, name)
        cur = self.rows.get(key)
        rank = self.rank(tag)
        if cur is None or rank < cur[0]:
            self.rows[key] = (rank, source, tag, kind)

    def is_unknown(self, key):
        return key[1] == '?' or key[1].endswith('::?')


class FileScanner:
    """Scan one header: track class scopes, find address-bearing constructs."""

    def __init__(self, rel, text, defines, global_defines, harvest):
        self.rel = rel
        self.harvest = harvest
        self.defines = dict(global_defines)
        self.defines.update(defines)
        self.code, self.comments = strip_code(text)
        self.code = blank_preprocessor(self.code)
        self.text = text
        self.statement_cut = re.compile(
            r'\b(%s)\b\s*(\()?' % '|'.join(map(re.escape, STATEMENT_MACROS)))

    def line_at(self, pos):
        return self.code.count('\n', 0, pos) + 1

    def source(self, line, tag=''):
        s = 'YRpp/%s:%d' % (self.rel, line)
        return '%s (%s)' % (s, tag) if tag else s

    def run(self):
        self.analyze(self.code, [], self.line_at, '', self.harvest)
        self.scan_comments()

    # -- the core walk -----------------------------------------------------
    def walk(self, code, base_scopes, stop=None):
        """Yield (index, token, pos, stack) walking `code`; stack is live."""
        toks = tokenize(code)
        stack = [{'pos': -1, 'name': s} for s in base_scopes]
        pending = None
        enum_seen = False
        n = len(toks)
        for i, (t, pos) in enumerate(toks):
            if stop is not None and pos >= stop:
                break
            if t == '{':
                stack.append({'pos': pos, 'name': pending[0] if pending else None})
                pending = None
            elif t == '}':
                if len(stack) > len(base_scopes):
                    stack.pop()
            elif t == 'enum':
                enum_seen = True
                continue
            elif t in ('class', 'struct', 'union'):
                if not enum_seen:
                    head = self.class_head(toks, i)
                    if head is not None:
                        pending = head
            elif t == 'namespace':
                j = i + 1
                name = ''
                if j < n and re.match(r'[A-Za-z_]\w*$', toks[j][0]):
                    name = toks[j][0]
                    j += 1
                if j < n and toks[j][0] == '{':
                    pending = (name, 'namespace')
            elif t in CLASS_MACROS and i + 3 < n and toks[i + 1][0] == '(' \
                    and toks[i + 3][0] == ')':
                pending = (toks[i + 2][0], 'class')
            enum_seen = False
            yield i, toks, stack

    def analyze(self, code, base_scopes, line_at, tag, harvest):
        """Walk `code` (a whole file or a fragment) and record rows in `harvest`."""
        for i, toks, stack in self.walk(code, base_scopes):
            t, pos = toks[i]
            nxt = toks[i + 1][0] if i + 1 < len(toks) else ''
            if t in JMP_MACROS and nxt == '(':
                self.on_stub(code, toks, i, stack, line_at, tag, 'jmp', harvest)
            elif t in CALL_MACROS and nxt == '(':
                self.on_stub(code, toks, i, stack, line_at, tag, 'call', harvest)
            elif t in DATA_MACROS and nxt == '(':
                end = balanced_end(code, toks[i + 1][1])
                if end > 0:
                    args = split_args(code[toks[i + 1][1] + 1:end - 1])
                    if len(args) >= 2:
                        harvest.add(parse_addr(args[-1]), self.qualify(stack, args[-2]),
                                    self.source(line_at(pos), data_tag(tag)), data_tag(tag), 'data')
            elif t == 'PUSH_IMM':
                harvest.notes['PUSH_IMM(address): an argument pushed, not named'] += 1
            elif nxt == '(' and t in self.defines and self.defines[t][0] is not None \
                    and t not in STATEMENT_MACROS and t not in CLASS_MACROS \
                    and re.match(r'[A-Za-z_]\w*$', t):
                self.on_macro(code, toks, i, stack, line_at, tag, harvest)
        # globals declared without a macro
        for rx in (STATIC_REF_RE, STATIC_DATA_RE):
            for m in rx.finditer(code):
                scope = self.scope_names(self.stack_at(code, m.start(), base_scopes))
                harvest.add(parse_addr(m.group(2)), self.qualify_names(scope, m.group(1)),
                            self.source(line_at(m.start()), data_tag(tag)), data_tag(tag), 'data')
        for m in REFERENCE_TMPL_RE.finditer(code):
            scope = self.scope_names(self.stack_at(code, m.start(), base_scopes))
            harvest.add(parse_addr(m.group(1)), self.qualify_names(scope, m.group(2)),
                        self.source(line_at(m.start()), data_tag(tag)), data_tag(tag), 'data')
        for m in FNPTR_RE.finditer(code):
            scope = self.scope_names(self.stack_at(code, m.start(), base_scopes))
            d = Declarator('void %s(%s)' % (m.group(1), m.group(2)))
            if d.ok:
                harvest.add(parse_addr(m.group(3)),
                            self.qualify_names(scope, '%s(%s)' % (d.name, d.params)),
                            self.source(line_at(m.start()), tag), tag, 'func')

    def stack_at(self, code, pos, base_scopes):
        """Brace stack (list of {pos, name}) at `pos`."""
        stack = [{'pos': -1, 'name': s} for s in base_scopes]
        for _, _, stack in self.walk(code, base_scopes, stop=pos):
            pass
        return stack

    @staticmethod
    def scope_names(stack):
        return [s['name'] for s in stack if s['name']]

    def qualify(self, stack, name):
        return self.qualify_names(self.scope_names(stack), name)

    @staticmethod
    def qualify_names(scope_names, name):
        return '::'.join(scope_names + [name]) if scope_names else name

    @staticmethod
    def body_index(stack):
        """Index in `stack` of the brace that opens a member body, or None."""
        named_idx = -1
        for k in range(len(stack) - 1, -1, -1):
            if stack[k]['name'] is not None:
                named_idx = k
                break
        return named_idx + 1 if named_idx + 1 < len(stack) else None

    def class_head(self, toks, i):
        """toks[i] is class/struct/union.  Return (name, kind) if a definition follows."""
        n = len(toks)
        j = i + 1
        name = None
        while j < n:
            t = toks[j][0]
            if re.match(r'[A-Za-z_]\w*$', t):
                if t != 'final':
                    name = t
                j += 1
                if j < n and toks[j][0] == '(' and name == t \
                        and (t.startswith('__') or t in ('alignas', 'DECLSPEC_UUID')):
                    depth = 0
                    while j < n:
                        if toks[j][0] == '(':
                            depth += 1
                        elif toks[j][0] == ')':
                            depth -= 1
                            if depth == 0:
                                j += 1
                                break
                        j += 1
                    name = None
                continue
            if t == '[' and j + 1 < n and toks[j + 1][0] == '[':
                depth = 0
                while j < n:
                    if toks[j][0] == '[':
                        depth += 1
                    elif toks[j][0] == ']':
                        depth -= 1
                        if depth == 0:
                            j += 1
                            break
                    j += 1
                continue
            break
        if j >= n:
            return None
        t = toks[j][0]
        if t == '<' and name:
            depth = 0
            while j < n:
                if toks[j][0] == '<':
                    depth += 1
                elif toks[j][0] == '>':
                    depth -= 1
                    if depth == 0:
                        j += 1
                        break
                j += 1
            if j >= n:
                return None
            t = toks[j][0]
            if t == 'final':
                j += 1
                t = toks[j][0] if j < n else ''
        if t == '{':
            return (name, 'class')
        if t == ':':
            while j < n and toks[j][0] not in ('{', ';'):
                j += 1
            if j < n and toks[j][0] == '{':
                return (name, 'class')
        return None

    def cut_statements(self, span):
        """Drop everything up to the last statement-like macro that is followed
        by more text (a stub without ';' ends the previous declaration); a macro
        at the very end is left for Declarator to strip."""
        while True:
            cut = -1
            for m in self.statement_cut.finditer(span):
                if m.group(2):
                    end = balanced_end(span, m.end() - 1)
                elif m.group(1) in ('R0', 'RX', 'EPILOG_THISCALL', 'EPILOG_STDCALL'):
                    end = m.end()
                else:
                    continue
                if end > 0 and span[end:].strip():
                    cut = max(cut, end)
            if cut < 0:
                return span
            span = span[cut:]

    def span_before(self, code, pos, skip_semicolon=True):
        """Declaration text ending just before `pos`."""
        j = pos - 1
        while j >= 0 and code[j] in ' \t\r\n':
            j -= 1
        if skip_semicolon and j >= 0 and code[j] == ';':
            j -= 1
        end = j + 1
        while j >= 0 and code[j] not in ';{}':
            j -= 1
        return self.cut_statements(code[j + 1:end])

    def span_after(self, code, pos):
        """Declaration text starting at `pos`, if it is one without a stub."""
        j = pos
        while j < len(code) and code[j] not in ';{}':
            j += 1
        if j >= len(code) or code[j] == '}':
            return None
        span = code[pos:j]
        if STUB_CALL_RE.search(span):
            return None
        if code[j] == '{':
            end = balanced_end(code, j, '{', '}')
            if end < 0 or STUB_CALL_RE.search(code[j:end]):
                return None
        return self.cut_statements(span)

    def declaration_span(self, code, stack, macro_pos):
        """Text of the declaration a stub macro at `macro_pos` belongs to."""
        b = self.body_index(stack)
        if b is not None:
            decl_end = stack[b]['pos']
            if decl_end < 0:
                return None
        else:
            decl_end = macro_pos
        return self.span_before(code, decl_end, skip_semicolon=False)

    def on_stub(self, code, toks, i, stack, line_at, tag, kind, harvest):
        t, pos = toks[i]
        end = balanced_end(code, toks[i + 1][1])
        if end < 0:
            return
        addr = parse_addr(code[toks[i + 1][1] + 1:end - 1])
        if addr is None:
            harvest.notes['%s with a non-literal argument' % t] += 1
            return
        line = line_at(pos)
        scope = self.scope_names(stack)
        if kind == 'call':
            b = self.body_index(stack)
            if b is None or stack[b]['pos'] < 0:
                harvest.notes['CALL/THISCALL outside a method body'] += 1
                return
            bstart = stack[b]['pos']
            bend = balanced_end(code, bstart, '{', '}')
            body = code[bstart:bend if bend > 0 else len(code)]
            if len(STUB_CALL_RE.findall(body)) != 1:
                # a comment on the same line may name the callee: CALL(0x..); // Foo()
                if code is self.code:
                    eol = code.find('\n', end)
                    eol = len(code) if eol < 0 else eol
                    for cs, ce, cbody in self.comments:
                        if end <= cs < eol:
                            cm = CALL_COMMENT_RE.match(cbody)
                            if cm:
                                d = Declarator('void f(%s)' % cm.group(2))
                                name = '%s(%s)' % (cm.group(1), d.params if d.ok else '')
                                harvest.add(addr, name, self.source(line, 'comment'), 'comment', 'func')
                                return
                harvest.notes['CALL/THISCALL in a body with several calls (name would be wrong)'] += 1
                harvest.skipped_examples['multicall'].append(
                    '%s YRpp/%s:%d' % (hex(addr), self.rel, line))
                return
            tag = tag or 'call'
        span = self.declaration_span(code, stack, pos)
        d = Declarator(span) if span is not None else None
        if d is None or not d.ok:
            utag = (tag + ' ' if tag else '') + 'unparsed'
            harvest.add(addr, self.qualify_names(scope, '?'), self.source(line, utag), utag, 'func')
            harvest.unparsed_examples.append(
                '%s YRpp/%s:%d: %s' % (hex(addr), self.rel, line, ' '.join((span or '').split())[:120]))
            return
        name = d.name
        if d.template_spec and d.return_type:
            name += '<%s>' % d.return_type.rstrip('*& ')
        name = '%s(%s)' % (name, d.params)
        harvest.add(addr, self.qualify_names(scope, name), self.source(line, tag), tag, 'func')

    def on_macro(self, code, toks, i, stack, line_at, tag, harvest):
        t, pos = toks[i]
        end = balanced_end(code, toks[i + 1][1])
        if end < 0:
            return
        args = split_args(code[toks[i + 1][1] + 1:end - 1])
        expanded = expand_macro(t, args, self.defines)
        if expanded is None or not ADDR_RE.search(expanded):
            return
        harvest.macro_uses[t] += 1
        line = line_at(pos)
        subtag = (tag + ' ' if tag else '') + 'via ' + t
        self.analyze(expanded, self.scope_names(stack), lambda p, l=line: l, subtag, harvest)

    # -- comments ----------------------------------------------------------
    def grouped_comments(self):
        """Merge runs of whole-line // comments on adjacent lines into one."""
        groups = []
        for start, end, body in self.comments:
            is_line = self.text.startswith('//', start)
            ls = self.code.rfind('\n', 0, start) + 1
            own_line = self.code[ls:start].strip() == ''
            if groups and is_line and own_line:
                pstart, pend, pbody, pown, pline = groups[-1]
                if pown and pline and self.code.count('\n', pend, start) == 1:
                    groups[-1] = (pstart, end, pbody + '\n' + body, True, True)
                    continue
            groups.append((start, end, body, own_line, is_line))
        return groups

    def scan_comments(self):
        for start, end, body, own_line, _ in self.grouped_comments():
            if not ADDR_RE.search(body):
                continue
            text = re.sub(r'^[ \t]*(?://+|\*+(?!/))', '', body, flags=re.M)
            # "copy ctor// JMP_THIS(0x...)": words before an inner // are dropped
            text = re.sub(r'^[^\n]*?//\s*(?=(?:%s)\s*\()' % '|'.join(JMP_MACROS + CALL_MACROS),
                          '', text, flags=re.M)
            stack = self.stack_at(self.code, start, [])
            scope = self.scope_names(stack)
            line = self.line_at(start)
            b = self.body_index(stack)
            before = len(self.harvest.rows)
            # (a) a commented-out declaration with its stub, or a macro call
            stub_fragment = False
            if STUB_CALL_RE.search(text) or FNPTR_RE.search(text) or STATIC_DATA_RE.search(text) \
                    or REFERENCE_TMPL_RE.search(text) or any(
                    re.search(r'\b%s\s*\(' % m, text) for m, (p, _) in self.defines.items()
                    if p is not None and m not in STATEMENT_MACROS):
                frag, _ = strip_code(text)
                frag = blank_preprocessor(frag)
                tmp = Harvest()
                self.analyze(frag, scope, lambda p, l=line: l, 'comment', tmp)
                good = {k: v for k, v in tmp.rows.items() if not tmp.is_unknown(k)}
                for k, v in good.items():
                    self.harvest.add(k[0], k[1], v[1], v[2], v[3])
                if good:
                    continue
                stub_fragment = bool(tmp.rows)
            # (b) the address belongs to the declaration next to the comment
            stripped = text.strip()
            m = MACRO_FORM_RE.match(stripped)
            addr = None
            bare = False
            if m:
                addr = parse_addr(m.group(2))
                is_jmp = m.group(1) in JMP_MACROS
            elif stub_fragment:
                # "{ JMP_THIS(0x..); }" or ": Base(x) { JMP_THIS(0x..); }" after braces
                mm = STUB_CALL_RE.search(stripped)
                mac = ADDR_RE.search(stripped, mm.end())
                if mac and MEMINIT_TAIL_RE.match(stripped[:mm.start()]):
                    addr = parse_addr(mac.group(1))
                    is_jmp = stripped[mm.start():mm.end() - 1].strip() in JMP_MACROS
            else:
                mb = BARE_FORM_RE.match(stripped)
                if mb and (not own_line or not mb.group(2)):
                    addr = parse_addr(mb.group(1))
                    is_jmp = True
                    bare = True
            if addr is not None:
                spans = []
                if b is not None:                   # inside a reimplemented body
                    if bare:
                        self.harvest.notes['bare address in a comment inside a body (not the function)'] += 1
                        continue
                    if not is_jmp:
                        self.harvest.notes['CALL/THISCALL commented out inside a body (a callee, not the function)'] += 1
                        continue
                    spans.append(self.span_before(self.code, stack[b]['pos'], skip_semicolon=False))
                else:
                    spans.append(self.span_before(self.code, start))
                    if own_line and not bare:       # "// JMP_THIS(0x..)" above its declaration
                        spans.append(self.span_after(self.code, end))
                named = False
                for span in spans:
                    d = Declarator(span) if span else None
                    if d is not None and d.ok:
                        self.harvest.add(addr, self.qualify_names(scope, '%s(%s)' % (d.name, d.params)),
                                         self.source(line, 'comment'), 'comment', 'func')
                        named = True
                        break
                if named:
                    continue
            # (c) prose: Class::Method (0xADDR)
            found = False
            for pm in PROSE_NAME_RE.finditer(text):
                name = pm.group(1)
                if pm.group(2):
                    d = Declarator('void f' + pm.group(2))
                    name += '(%s)' % (d.params if d.ok else '')
                self.harvest.add(parse_addr(pm.group(3)), name, self.source(line, 'comment'),
                                 'comment', 'func')
                found = True
            if not found and len(self.harvest.rows) == before:
                known = {k[0] for k in self.harvest.rows}
                addrs = [int(a, 16) for a in ADDR_RE.findall(text)]
                if addrs and all(a in known for a in addrs):
                    self.harvest.notes['comment repeats an address already named from code'] += 1
                    continue
                self.harvest.notes['comment address without a recognisable name'] += 1
                self.harvest.skipped_examples['comment'].append(
                    'YRpp/%s:%d: %s' % (self.rel, line, ' '.join(text.split())[:100]))


def load_functions():
    path = os.path.join(LEDGER, 'functions.tsv')
    funcs = []
    if not os.path.exists(path):
        return funcs
    with open(path) as f:
        next(f, None)
        for line in f:
            parts = line.rstrip('\n').split('\t')
            if len(parts) >= 2 and parts[0].startswith('0x'):
                funcs.append((int(parts[0], 16), int(parts[1] or 0)))
    funcs.sort()
    return funcs


def main():
    yrpp = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_YRPP
    if not os.path.isdir(yrpp):
        sys.exit('no YRpp checkout at %s' % yrpp)
    files = []
    for dirpath, dirs, names in os.walk(yrpp):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        for name in sorted(names):
            if name.endswith(('.h', '.hpp')):
                files.append(os.path.join(dirpath, name))
    texts = {}
    per_file_defines = {}
    global_defines = {}
    for path in files:
        rel = os.path.relpath(path, yrpp)
        with open(path, errors='replace') as f:
            text = f.read().replace('\r\n', '\n')
        texts[rel] = text
        code, _ = strip_code(text)
        defines = harvest_defines(code)
        # #defines inside commented-out blocks (MPGameModeClass.h) still explain
        # the macro calls in those comments
        for k, v in harvest_defines(text).items():
            defines.setdefault(k, v)
        per_file_defines[rel] = defines
        for k, v in defines.items():
            global_defines.setdefault(k, v)

    harvest = Harvest()
    for rel in sorted(texts):
        FileScanner(rel, texts[rel], per_file_defines[rel], global_defines, harvest).run()

    # ---- names.tsv: worst row first per address; ledger.py keeps the last
    rows = sorted(harvest.rows.items(), key=lambda kv: (kv[0][0], -kv[1][0], kv[0][1]))
    os.makedirs(LEDGER, exist_ok=True)
    with open(os.path.join(LEDGER, 'names.tsv'), 'w') as f:
        f.write('address\tname\tsource\n')
        for (addr, name), (rank, source, tag, kind) in rows:
            f.write('0x%06x\t%s\t%s\n' % (addr, name, source))

    # ---- statistics against the ledger
    funcs = load_functions()
    starts = {a for a, _ in funcs}
    fstarts = [a for a, _ in funcs]

    def inside(addr):
        k = bisect.bisect_right(fstarts, addr) - 1
        if k < 0:
            return False
        a, size = funcs[k]
        return a < addr < a + size

    func_rows = [(k, v) for k, v in rows if v[3] == 'func']
    data_rows = [(k, v) for k, v in rows if v[3] == 'data']
    func_addrs = {k[0] for k, _ in func_rows}
    data_addrs = {k[0] for k, _ in data_rows}
    all_addrs = func_addrs | data_addrs
    named_func_addrs = {k[0] for k, v in func_rows if not harvest.is_unknown(k)}
    in_ledger = {a for a in func_addrs if a in starts}
    hook_sites = {a for a in func_addrs if a not in starts and inside(a)}
    gaps = func_addrs - in_ledger - hook_sites
    data_in_ledger = {a for a in data_addrs if a in starts}
    data_hook = {a for a in data_addrs if a not in starts and inside(a)}

    base = defaultdict(set)
    for (addr, name), v in func_rows:
        if not harvest.is_unknown((addr, name)):
            base[addr].add(name.split('(')[0])
    conflicts = {a: s for a, s in base.items() if len(s) > 1}

    per_class = defaultdict(set)
    for (addr, name), v in func_rows:
        if '::' not in name or harvest.is_unknown((addr, name)):
            continue
        per_class[name.rsplit('::', 1)[0]].add(addr)
    top = sorted(per_class.items(), key=lambda kv: (-len(kv[1]), kv[0]))[:10]

    tags = Counter(v[2].split()[0] if v[2] else 'stub' for _, v in rows)
    unparsed = sum(1 for k, v in rows if harvest.is_unknown(k))
    gap_names = {}
    for (addr, name), v in func_rows:
        if addr in gaps and not harvest.is_unknown((addr, name)):
            gap_names.setdefault(addr, name)

    def pct(a, b):
        return '%.1f%%' % (100.0 * a / b) if b else '-'

    md = []
    md.append('# Names from YRpp\n')
    md.append('Generated by `tools/names.py` from the YRpp headers; do not edit. '
              '`ledger/names.tsv` has one row per distinct (address, name); the rows of '
              'one address run from least to most reliable, because `tools/ledger.py` '
              'keeps the last row it reads for an address.\n')
    md.append('## Counts\n')
    md.append('| What | Count |\n|---|---:|')
    md.append('| Header files scanned | %d |' % len(texts))
    md.append('| Rows in names.tsv | %d |' % len(rows))
    md.append('| Distinct addresses named | %d |' % len(all_addrs))
    md.append('| &nbsp;&nbsp;function addresses (stubs, wrappers, comments) | %d |' % len(func_addrs))
    md.append('| &nbsp;&nbsp;&nbsp;&nbsp;with a parsed `Class::Method(...)` name | %d |' % len(named_func_addrs))
    md.append('| &nbsp;&nbsp;&nbsp;&nbsp;only `Class::?` (stub whose declaration did not parse) | %d |' % len(func_addrs - named_func_addrs))
    md.append('| &nbsp;&nbsp;global/data addresses (DEFINE_REFERENCE, vtables, strings) | %d |' % len(data_addrs))
    md.append('| Function addresses that are a function start in `ledger/functions.tsv` | %d (%s) |' % (len(in_ledger), pct(len(in_ledger), len(func_addrs))))
    md.append('| Function addresses inside a function\'s range but not its start (hook sites, not functions) | %d |' % len(hook_sites))
    md.append('| Function addresses in no function of the ledger (code Ghidra made no function of) | %d |' % len(gaps))
    md.append('| Data addresses that coincide with a function start | %d |' % len(data_in_ledger))
    md.append('| Data addresses inside a function\'s range | %d |' % len(data_hook))
    md.append('| Addresses with more than one distinct `Class::Method` name | %d |' % len(conflicts))
    md.append('| Rows with `?` for the method | %d |' % unparsed)
    md.append('| Functions in the ledger | %d |' % len(funcs))
    md.append('| Ledger functions that now have a YRpp name | %d (%s) |\n' % (
        len(in_ledger & named_func_addrs), pct(len(in_ledger & named_func_addrs), len(funcs))))
    md.append('Rows by source kind: ' + ', '.join(
        '%s %d' % (k, v) for k, v in sorted(tags.items(), key=lambda kv: -kv[1])) + '.\n')
    md.append('## Ten classes with the most named methods\n')
    md.append('Distinct function addresses with a parsed name, per enclosing scope.\n')
    md.append('| Class | Named methods |\n|---|---:|')
    for cls, addrs in top:
        md.append('| `%s` | %d |' % (cls, len(addrs)))
    md.append('')
    if gaps:
        md.append('## Function addresses the ledger does not have\n')
        md.append('%d addresses that YRpp declares as functions are neither a function start '
                  'nor inside a function in `ledger/functions.tsv`: Ghidra\'s auto-analysis '
                  'made no function there (typically code reached only through a vtable or a '
                  'computed call), or YRpp is wrong. They are candidates for a second '
                  'decompilation pass with these entry points given. First thirty:\n' % len(gaps))
        for a in sorted(gaps)[:30]:
            md.append('- `0x%06x` %s' % (a, gap_names.get(a, '')))
        md.append('')
    if conflicts:
        md.append('## Addresses with several names\n')
        md.append('%d addresses carry more than one `Class::Method` in YRpp (all rows are kept '
                  'in names.tsv). First twenty:\n' % len(conflicts))
        for a in sorted(conflicts)[:20]:
            md.append('- `0x%06x`: %s' % (a, ', '.join('`%s`' % n for n in sorted(conflicts[a]))))
        md.append('')
    md.append('## Parser notes\n')
    md.append('Macros expanded to reach a stub (`(via MACRO)` rows): ' +
              (', '.join('%s %d' % (k, v) for k, v in sorted(harvest.macro_uses.items())) or 'none') + '.\n')
    if harvest.notes:
        md.append('Skipped, by reason:\n')
        for reason, count in sorted(harvest.notes.items(), key=lambda kv: -kv[1]):
            md.append('- %s: %d' % (reason, count))
        md.append('')
    if harvest.unparsed_examples:
        md.append('Stubs whose declaration did not parse (`Class::?` rows):\n')
        for ex in harvest.unparsed_examples[:40]:
            md.append('- `%s`' % ex)
        if len(harvest.unparsed_examples) > 40:
            md.append('- ... %d more' % (len(harvest.unparsed_examples) - 40))
        md.append('')
    if harvest.skipped_examples.get('comment'):
        md.append('Comment addresses without a recognisable name (not recorded):\n')
        for ex in harvest.skipped_examples['comment'][:40]:
            md.append('- `%s`' % ex)
        md.append('')
    if harvest.skipped_examples.get('multicall'):
        md.append('CALL/THISCALL sites in bodies with several calls (the enclosing method is not their name):\n')
        md.append('- ' + ', '.join('`%s`' % e for e in harvest.skipped_examples['multicall'][:30]))
        md.append('')
    if harvest.skipped_examples.get('outside'):
        md.append('Addresses outside the image (not recorded):\n')
        md.append('- ' + ', '.join('`%s`' % e for e in harvest.skipped_examples['outside'][:20]))
        md.append('')
    with open(os.path.join(LEDGER, 'NAMES.md'), 'w') as f:
        f.write('\n'.join(md) + '\n')

    print('%d rows, %d addresses (%d function, %d data); %d function addresses are ledger starts, '
          '%d are hook sites, %d in no function; %d unparsed rows, %d conflicts' % (
              len(rows), len(all_addrs), len(func_addrs), len(data_addrs), len(in_ledger),
              len(hook_sites), len(gaps), unparsed, len(conflicts)))
    for reason, count in sorted(harvest.notes.items(), key=lambda kv: -kv[1]):
        print('  skipped: %s: %d' % (reason, count))


if __name__ == '__main__':
    main()
