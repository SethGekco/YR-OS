#!/usr/bin/env python3
"""Convert the C++ static initializers of the executable into initial values.

  tools/initializers.py [--out DIR] [--exe FILE] [--objdump PROG] [--jobs N] [--yrpp DIR]

The C runtime's `_cinit` runs the function pointers of the `.CRT$XCU` list at
0x812004 (3,944 entries, the table listed with class `?` in
`ledger/vtables.tsv`). Each is the compiler-generated dynamic initializer of
one global object: most store one or a few constants (`fld c; fstp [g]`,
`xor eax,eax; mov [g],eax`), some call a constructor on a global
(`mov ecx, offset g; call Ctor`) and register the destructor with `atexit`,
a few compute values from other globals or loop over arrays.

This tool disassembles every listed function with objdump (the pseudocode
folds `fld c1; fmul c2` into one hex literal and drops the `this` of a
thiscall, so the disassembly is the evidence; the pseudocode is read as a
cross-check), runs the instructions through a small symbolic executor that
knows registers, the stack, the x87 stack, constant reads from `.rdata` and
a load of what the same function stored earlier, keeping every value both
as text and as an expression tree, and classifies each initializer:

  constant     every store writes a constant (read from the executable's
               bytes for x87 constants); one row per (global, size, type, value)
  constructor  a constructor call on a global (`mov ecx, g; call F`, with the
               pushed arguments), or an inline construction recognised by the
               vtable pointer stored (class name from the MSVC RTTI before the
               vtable); the atexit-registered destructor is noted
  computed     every store is an expression over constants, other globals and
               the game's own math (Math::sqrt/sin/cos/tan/atan…, _ftol), once
               the globals it reads are followed (below)
  other        anything else: the system clock or unconverted functions,
               timer objects (a call result plus an atexit destructor),
               pointers to functions or globals, loops, branches, unsupported
               instructions, reads of globals nothing wrote yet
  empty        a lone `ret`

The resolution pass walks the table in order with a memory of every store:
a read of another global is the value the last earlier initializer stored
there (a constant is folded in; a computed value becomes a reference to its
C++ definition; two words compose a dword, two dwords copying a double are
one double), or the file's bytes for a `.data` global nothing stored yet. A
`.bss` global nothing stored (zero at that point, but as likely a field of
some constructed object) stays unresolved. _CIpow is folded only when its
result is certainly exact (an integral base to a small integral power).

The C++ under src/ is scanned too (its own generated files excepted): which
functions carry a `// gamemd 0x…` marker (a constructor or math function
must be converted before an initializer calling it is generated), which
classes exist (tools/decls.py) and which addresses a header or source
already mentions (a global declared by its owner is not redefined).

Output:
  ledger/initializers.tsv     initializer, kind, global, type, value, name, notes
  ledger/INITIALIZERS.md      counts, what was generated and why not, oddities
  src/game/initialvalues.h    namespace InitialValues: one `inline constexpr`
                              per constant global, marker `// gamemd 0x…` of
                              its initializer on the definition line; `extern`
                              declarations of the computed and constructed
                              globals defined in the .cpp
  src/game/initialvalues.cpp  the computed values (dynamic initializers calling
                              the converted math, hex-float literals) and the
                              constructed globals whose constructor is
                              converted (Wstring, DynamicVectorClass<T *> with
                              T forward-declared, …), in the table's order so
                              that C++ constructs and destroys them as the
                              executable does, one marker line per initializer;
                              the other constructed globals as a comment table
                              with the reason

Names come from ledger/names.tsv (YRpp's DEFINE_REFERENCE globals,
`Scope::Name` -> `Scope_Name`), else `g_<address>`. Types are guessed from the
store width (`fstp QWORD` double, `fstp DWORD` float, 4-byte int, 2-byte
short, 1-byte bool for 0/1 else unsigned char) unless YRpp declares a scalar
type for exactly that address. The x87 values are computed in IEEE double
under the control word the initializers really run with: the CRT starts
`_cinit` at 53-bit precision, round to nearest, but the game's _ftol
(0x7C5F00) loads 0xE7F (round toward zero) on its first call and never
restores it, so every operation after the first conversion (in the list
order: 0x403DB0's call of Math::tan) chops. The computed definitions do the
same arithmetic in C++ (-frounding-math, no contraction) on hex-float
literals, through FPU::Chop_* where the executable chops.
tools/oracle/xcu_oracle.c runs the executable's own initializers to check
this (tests/w27a_initializers_oracle_test.cpp).

The output is deterministic: rerunning writes byte-identical files. A run
takes a few seconds (objdump in parallel).
"""
import concurrent.futures
import csv
import json
import math
import os
import re
import struct
import subprocess
import sys
from collections import Counter, OrderedDict, defaultdict
from fractions import Fraction

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vtables import Image, rtti_name, IMAGE_SCN_CNT_INITIALIZED_DATA, IMAGE_SCN_CNT_CODE  # noqa: E402

LEDGER = os.path.join(ROOT, 'ledger')
DECOMP = os.path.join(ROOT, 're', 'decomp')
INDEX = os.path.join(DECOMP, 'decompile-index.json')
DEFAULT_EXE = os.path.join(ROOT, 're', 'gamemd-spawn.exe')
DEFAULT_OUT = os.path.join(ROOT, 'src', 'game')
DEFAULT_OBJDUMP = 'i686-w64-mingw32-objdump'
YRPP = os.path.expanduser('~/Claude/DossierExt/YRpp')

TABLE = 0x812004            # the .CRT$XCU list (System::GlobalConstructorsBegin + 4)
ATEXIT = 0x7c978a           # CRT atexit (ledger/library.tsv)
FTOL = 0x7c5f00             # CRT _ftol: pops st0, returns eax
# The game's math functions that call _ftol (so the chop mode is on after
# one returns): sin, cos, tan, asin, acos, atan, and atan2's general path.
CHOP_CALLEES = {0x4cacb0, 0x4cad00, 0x4cad50, 0x4cad80, 0x4cadb0, 0x4cade0, 0x4cae30}
# Whether the x87 rounds toward zero at this point of the initializers'
# run (in the list order): off until the first _ftol, then on for good.
CHOP = {'on': False}
CIPOW = 0x7c8fb0            # CRT _CIpow: pops st1 (x) and st0 (y), pushes pow(x, y)
IMAGE_LO = 0x400000

REGS32 = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')
SUBREG = {}
for _i, _r in enumerate(('ax', 'cx', 'dx', 'bx', 'sp', 'bp', 'si', 'di')):
    SUBREG[_r] = (REGS32[_i], 0, 2)
for _i, _r in enumerate(('al', 'cl', 'dl', 'bl')):
    SUBREG[_r] = (REGS32[_i], 0, 1)
for _i, _r in enumerate(('ah', 'ch', 'dh', 'bh')):
    SUBREG[_r] = (REGS32[_i], 8, 1)
SIZES = {'BYTE': 1, 'WORD': 2, 'DWORD': 4, 'QWORD': 8, 'TBYTE': 10}
SUFFIX = {1: 'b', 2: 'w', 8: 'q', 10: 't'}
X87_CONST = {'fld1': 1.0, 'fldz': 0.0, 'fldpi': 3.141592653589793,
             'fldl2e': 1.4426950408889634, 'fldln2': 0.6931471805599453,
             'fldlg2': 0.3010299956639812, 'fldl2t': 3.321928094887362}
SCALAR_TYPES = {
    'int': 'int', 'unsigned int': 'unsigned int', 'DWORD': 'unsigned int',
    'bool': 'bool', 'float': 'float', 'double': 'double', 'char': 'char',
    'byte': 'unsigned char', 'BYTE': 'unsigned char', 'unsigned char': 'unsigned char',
    'short': 'short', 'WORD': 'unsigned short', 'unsigned short': 'unsigned short',
    'long': 'int', 'unsigned long': 'unsigned int', 'COLORREF': 'unsigned int',
}
TYPE_SIZE = {'int': 4, 'unsigned int': 4, 'bool': 1, 'float': 4, 'double': 8,
             'char': 1, 'unsigned char': 1, 'short': 2, 'unsigned short': 2}


# ---------------------------------------------------------------- values

class Val:
    """A value in the executor: an int, an x87 number, a stack pointer or an
    expression over things not known at analysis time (global reads, calls).

    `ast` is the same value as a tree, for the resolution pass and the C++
    rendering: ('int', n) | ('fp', x) | ('read', addr, size, is_fp) |
    ('bin', op, a, b) | ('fbin', op, a, b) | ('i2f', a) | ('f2i', a) |
    ('neg', a) | ('fabs', a) | ('ftol', a) | ('pow', x, y) |
    ('call', target, this, [args], indirect) | ('stack', off) |
    ('unknown', text)."""
    __slots__ = ('kind', 'val', 'text', 'deps', 'calls', 'ast')

    def __init__(self, kind, val=None, text=None, deps=(), calls=(), ast=None):
        self.kind = kind        # 'int' | 'fp' | 'stack' | 'expr'
        self.val = val
        self.text = text
        self.deps = frozenset(deps)
        self.calls = frozenset(calls)
        if ast is None:
            if kind == 'int':
                ast = ('int', val)
            elif kind == 'fp':
                ast = ('fp', val)
            elif kind == 'stack':
                ast = ('stack', val)
            else:
                ast = ('unknown', text)
        self.ast = ast

    def is_const(self):
        return self.kind in ('int', 'fp')

    def is_initial_register(self):
        return self.kind == 'expr' and re.match(r'^e[a-z]{2}0$', self.text or '') is not None

    def render(self):
        if self.kind == 'int':
            v = self.val & 0xffffffff
            return '0x%x' % v if v > 9 else str(v)
        if self.kind == 'fp':
            return repr(self.val)
        if self.kind == 'stack':
            return '&stack[%d]' % self.val
        return self.text


def vint(n):
    return Val('int', n & 0xffffffff)


def vfp(x):
    return Val('fp', float(x))


def vexpr(text, *parts, deps=(), calls=(), ast=None):
    d = set(deps)
    c = set(calls)
    for p in parts:
        d |= p.deps
        c |= p.calls
    return Val('expr', text=text, deps=d, calls=c, ast=ast)


def vread(addr, size, fp):
    """A read of a global that no earlier store in the same function wrote."""
    return Val('expr', text='[0x%x]' % addr, deps={addr}, ast=('read', addr, size, fp))


def as_signed(n):
    n &= 0xffffffff
    return n - 0x100000000 if n & 0x80000000 else n


def binop(op, a, b):
    """a op b for ints; expression otherwise. `or x, -1` and `and x, 0` are
    constants whatever x is (the compiler's way to load -1 and 0)."""
    if op == '|' and (a.kind == 'int' and a.val == 0xffffffff or b.kind == 'int' and b.val == 0xffffffff):
        return vint(0xffffffff)
    if op == '&' and (a.kind == 'int' and a.val == 0 or b.kind == 'int' and b.val == 0):
        return vint(0)
    if op in ('+', '-') and b.kind == 'int' and b.val == 0:
        return a
    if op == '+' and a.kind == 'int' and a.val == 0:
        return b
    if op == '*' and b.kind == 'int' and b.val == 1:
        return a
    if a.kind == 'int' and b.kind == 'int':
        x, y = a.val, b.val
        if op == '+':
            return vint(x + y)
        if op == '-':
            return vint(x - y)
        if op == '&':
            return vint(x & y)
        if op == '|':
            return vint(x | y)
        if op == '^':
            return vint(x ^ y)
        if op == '<<':
            return vint(x << (y & 31))
        if op == '>>':
            return vint(x >> (y & 31))
        if op == '>>a':
            return vint(as_signed(x) >> (y & 31))
        if op == '*':
            return vint(x * y)
    return vexpr('(%s %s %s)' % (a.render(), op, b.render()), a, b, ast=('bin', op, a.ast, b.ast))


def chop_double(q):
    """The exact value q (a Fraction) rounded toward zero to a double."""
    if q == 0:
        return 0.0
    a = abs(q)
    f = float(a)
    if Fraction(f) > a:
        f = math.nextafter(f, 0.0)
    return f if q > 0 else -f


def fbinop(op, a, b):
    """x87 a op b: IEEE double when both are numbers. An op written with a
    leading 'c' ('c*') rounds toward zero (the chop mode), else to nearest."""
    if a.kind == 'fp' and b.kind == 'fp':
        x, y = a.val, b.val
        try:
            if op.startswith('c'):
                if not all(math.isfinite(t) for t in (x, y)) or (op == 'c/' and y == 0):
                    raise OverflowError
                X, Y = Fraction(x), Fraction(y)
                q = {'c+': X + Y, 'c-': X - Y, 'c*': X * Y, 'c/': X / Y if y else None}[op]
                r = chop_double(q)
                if not math.isfinite(r):
                    raise OverflowError
                return vfp(r)
            if op == '+':
                return vfp(x + y)
            if op == '-':
                return vfp(x - y)
            if op == '*':
                return vfp(x * y)
            if op == '/':
                return vfp(x / y)
        except (ZeroDivisionError, OverflowError):
            pass
    return vexpr('(%s %s %s)' % (a.render(), op, b.render()), a, b, ast=('fbin', op, a.ast, b.ast))


def to_fp(v):
    """An integer value loaded by fild: a number when known."""
    if v.kind == 'int':
        return vfp(as_signed(v.val))
    if v.kind == 'fp':
        return v
    return vexpr('(double)%s' % v.render(), v, ast=('i2f', v.ast))


# ----------------------------------------------------------- disassembly

class Insn:
    __slots__ = ('addr', 'raw', 'mnem', 'ops', 'text')

    def __init__(self, addr, raw, mnem, ops, text):
        self.addr, self.raw, self.mnem, self.ops, self.text = addr, raw, mnem, ops, text


LINE = re.compile(r'^\s*([0-9a-f]+):\t((?:[0-9a-f]{2} )+)\s*\t?(.*)$')


def objdump(prog, exe, ranges):
    """[Insn] of the function covering the given (lo, hi) ranges."""
    out = []
    for lo, hi in ranges:
        text = subprocess.run(
            [prog, '-d', '-M', 'intel', '--start-address=0x%x' % lo,
             '--stop-address=0x%x' % hi, exe],
            capture_output=True, text=True, check=True).stdout
        pending = None
        for line in text.splitlines():
            m = LINE.match(line)
            if not m:
                continue
            addr = int(m.group(1), 16)
            raw = bytes.fromhex(m.group(2).replace(' ', ''))
            body = m.group(3).strip()
            if not body:                 # continuation line of a long instruction
                if pending is not None:
                    pending.raw += raw
                continue
            body = re.sub(r'\s+#.*$', '', body)      # objdump's address comments
            body = re.sub(r'\s+<[^>]*>$', '', body)
            parts = body.split(None, 1)
            mnem = parts[0]
            ops = []
            if len(parts) > 1:
                ops = [o.strip() for o in parts[1].split(',')]
            pending = Insn(addr, bytearray(raw), mnem, ops, body)
            out.append(pending)
    out.sort(key=lambda i: i.addr)
    return out


MEM = re.compile(r'^(?:(BYTE|WORD|DWORD|QWORD|TBYTE) PTR )?(?:(?:ds|cs|ss|es|fs|gs):)?(0x[0-9a-f]+|\[[^\]]*\])$')


def parse_operand(op):
    """('reg', name) | ('sub', name) | ('imm', n) | ('st', i) |
    ('mem', size, ('abs', addr) | ('stack', off) | ('other', text))."""
    if op in REGS32:
        return ('reg', op)
    if op in SUBREG:
        return ('sub', op)
    if op == 'st' or op == 'st(0)':
        return ('st', 0)
    m = re.match(r'^st\((\d)\)$', op)
    if m:
        return ('st', int(m.group(1)))
    if re.match(r'^-?0x[0-9a-f]+$', op) or re.match(r'^-?\d+$', op):
        return ('imm', int(op, 0) & 0xffffffff)
    m = MEM.match(op)
    if m:
        size = SIZES.get(m.group(1)) if m.group(1) else None
        ref = m.group(2)
        if ref.startswith('0x'):
            return ('mem', size, ('abs', int(ref, 16)))
        inner = ref[1:-1]
        if inner == 'esp':
            return ('mem', size, ('stack', 0))
        m2 = re.match(r'^esp([+-]0x[0-9a-f]+)$', inner)
        if m2:
            return ('mem', size, ('stack', int(m2.group(1), 16)))
        return ('mem', size, ('other', inner))
    return ('unknown', op)


# -------------------------------------------------------------- executor

class Unsupported(Exception):
    pass


class Store:
    __slots__ = ('addr', 'size', 'val', 'insn', 'x87')

    def __init__(self, addr, size, val, insn, x87):
        self.addr, self.size, self.val, self.insn, self.x87 = addr, size, val, insn, x87


class Call:
    __slots__ = ('target', 'this', 'args', 'insn', 'tail', 'indirect')

    def __init__(self, target, this, args, insn, tail=False, indirect=False):
        self.target, self.this, self.args, self.insn = target, this, args, insn
        self.tail, self.indirect = tail, indirect


class Stack:
    """Byte-addressed stack memory: slots of (size, Val) keyed by offset from
    the entry esp; overlapping writes replace, partial reads of integer
    constants compose."""

    def __init__(self):
        self.slots = {}

    def write(self, off, size, v):
        for o in list(self.slots):
            sz = self.slots[o][0]
            if o < off + size and off < o + sz:
                del self.slots[o]
        self.slots[off] = (size, v)

    def read(self, off, size):
        if off in self.slots and self.slots[off][0] == size:
            return self.slots[off][1]
        # compose from smaller integer constants
        value = 0
        for i in range(size):
            found = False
            for o, (sz, v) in self.slots.items():
                if o <= off + i < o + sz:
                    if v.kind != 'int':
                        return Val('expr', text='stack[%d]' % off)
                    byte = (v.val >> (8 * (off + i - o))) & 0xff
                    value |= byte << (8 * i)
                    found = True
                    break
            if not found:
                return Val('expr', text='stack[%d]' % off)
        return vint(value)

    def bytes_at(self, off, limit=16):
        """The slots inside [off, off+limit), for showing a stack struct."""
        out = []
        for o in sorted(self.slots):
            if off <= o < off + limit:
                sz, v = self.slots[o]
                out.append('%s%s' % (v.render(), SUFFIX.get(sz, '')))
        return out


class Executor:
    """Runs one straight-line initializer symbolically."""

    def __init__(self, img, names):
        self.img = img
        self.names = names
        self.rdata = img.section('.rdata')
        self.text = img.section('.text')

    def const_section(self, addr):
        """Is addr in a read-only, file-backed section (its bytes are constants)?"""
        for s in (self.rdata, self.text):
            if s and s['va'] <= addr < s['init_end']:
                return True
        return False

    def read_const(self, addr, size, fp):
        d = self.img.data
        o = self.img.offset(addr)
        if o is None or o + size > len(d):
            raise Unsupported('read outside the file at 0x%x' % addr)
        if fp:
            if size == 8:
                return vfp(struct.unpack_from('<d', d, o)[0])
            if size == 4:
                return vfp(struct.unpack_from('<f', d, o)[0])
            if size == 10:
                return vfp(decode_f80(d[o:o + 10]))
            raise Unsupported('fp read of %d bytes' % size)
        if size == 4:
            return vint(struct.unpack_from('<I', d, o)[0])
        if size == 2:
            return vint(struct.unpack_from('<H', d, o)[0])
        if size == 1:
            return vint(d[o])
        raise Unsupported('int read of %d bytes' % size)

    def run(self, insns):
        self.regs = {r: Val('expr', text=r + '0', deps={r + '0'}) for r in REGS32 if r != 'esp'}
        self.esp = 0
        self.stack = Stack()
        self.x87 = []               # st0 is the last element
        self.stores = []
        self.calls = []
        self.last_call = None
        i = 0
        while i < len(insns):
            insn = insns[i]
            i += 1
            m = insn.mnem
            ops = [parse_operand(o) for o in insn.ops]
            if m == 'ret':
                return
            if m in ('nop', 'int3'):
                continue
            if m.startswith('f'):
                self.x87_insn(insn, m, ops)
                continue
            if m == 'call' or m == 'jmp':
                if ops[0][0] == 'imm':
                    self.call(ops[0][1], insn, tail=(m == 'jmp'))
                elif ops[0][0] == 'mem' and ops[0][2][0] == 'abs':
                    self.call(ops[0][2][1], insn, tail=(m == 'jmp'), indirect=True)
                else:
                    raise Unsupported('indirect %s' % m)
                if m == 'jmp':
                    return
                continue
            if m.startswith('j') or m in ('loop', 'loope', 'loopne'):
                raise Unsupported('branch (%s)' % insn.text)
            if m == 'push':
                v = self.read(ops[0], 4)
                self.esp -= 4
                self.stack.write(self.esp, 4, v)
                continue
            if m == 'pop':
                v = self.stack.read(self.esp, 4)
                self.esp += 4
                self.write(ops[0], v, insn, 4)
                continue
            if m == 'add' and ops[0] == ('reg', 'esp') and ops[1][0] == 'imm':
                self.esp += as_signed(ops[1][1])
                continue
            if m == 'sub' and ops[0] == ('reg', 'esp') and ops[1][0] == 'imm':
                self.esp -= as_signed(ops[1][1])
                continue
            if m == 'mov':
                size = self.op_size(ops[0]) or self.op_size(ops[1]) or 4
                self.write(ops[0], self.read(ops[1], size), insn, size)
                continue
            if m in ('movzx', 'movsx'):
                size = self.op_size(ops[1]) or 1
                v = self.read(ops[1], size)
                if v.kind == 'int' and m == 'movsx':
                    bits = size * 8
                    n = v.val & ((1 << bits) - 1)
                    if n & (1 << (bits - 1)):
                        n -= 1 << bits
                    v = vint(n)
                self.write(ops[0], v, insn, self.op_size(ops[0]) or 4)
                continue
            if m == 'lea':
                self.write(ops[0], self.lea(ops[1]), insn, 4)
                continue
            if m in ('xor', 'or', 'and', 'add', 'sub', 'shl', 'shr', 'sar', 'imul'):
                size = self.op_size(ops[0]) or 4
                if m == 'xor' and ops[0] == ops[1]:
                    self.write(ops[0], vint(0), insn, size)
                    continue
                if m == 'imul' and len(ops) == 3:
                    a = self.read(ops[1], size)
                    b = self.read(ops[2], size)
                    self.write(ops[0], binop('*', a, b), insn, size)
                    continue
                a = self.read(ops[0], size)
                b = self.read(ops[1], size)
                if b.kind == 'int' and size < 4 and m in ('or', 'and', 'xor', 'add', 'sub'):
                    b = vint(b.val & ((1 << (8 * size)) - 1))
                op = {'xor': '^', 'or': '|', 'and': '&', 'add': '+', 'sub': '-',
                      'shl': '<<', 'shr': '>>', 'sar': '>>a', 'imul': '*'}[m]
                self.write(ops[0], binop(op, a, b), insn, size)
                continue
            if m in ('inc', 'dec'):
                size = self.op_size(ops[0]) or 4
                a = self.read(ops[0], size)
                self.write(ops[0], binop('+' if m == 'inc' else '-', a, vint(1)), insn, size)
                continue
            if m == 'neg':
                a = self.read(ops[0], 4)
                self.write(ops[0], binop('-', vint(0), a), insn, 4)
                continue
            if m == 'not':
                a = self.read(ops[0], 4)
                self.write(ops[0], binop('^', a, vint(0xffffffff)), insn, 4)
                continue
            raise Unsupported('instruction %s' % insn.text)
        raise Unsupported('falls off the end without ret')

    def op_size(self, op):
        if op[0] == 'reg':
            return 4
        if op[0] == 'sub':
            return SUBREG[op[1]][2]
        if op[0] == 'mem':
            return op[1]
        return None

    def read(self, op, size):
        kind = op[0]
        if kind == 'imm':
            return vint(op[1])
        if kind == 'reg':
            return self.regs[op[1]]
        if kind == 'sub':
            full, shift, n = SUBREG[op[1]]
            v = self.regs[full]
            if v.kind == 'int':
                return vint((v.val >> shift) & ((1 << (8 * n)) - 1))
            return vexpr('%s(%s)' % (op[1], v.render()), v)
        if kind == 'mem':
            size = op[1] or size
            where = op[2]
            if where[0] == 'abs':
                addr = where[1]
                if self.const_section(addr):
                    return self.read_const(addr, size, fp=False)
                return self.stored(addr, size, fp=False) or vread(addr, size, False)
            if where[0] == 'stack':
                return self.stack.read(self.esp + where[1], size)
            raise Unsupported('addressing [%s]' % where[1])
        raise Unsupported('operand %r' % (op,))

    def stored(self, addr, size, fp):
        """The value this same function stored at addr earlier (a load after
        a store reads it back), or None."""
        for s in reversed(self.stores):
            if s.addr == addr and s.size == size and s.x87 == fp:
                return s.val
            if s.addr < addr + size and addr < s.addr + s.size:
                return None            # a partial overlap: not modelled
        return None

    def write(self, op, v, insn, size, x87=False):
        kind = op[0]
        if kind == 'reg':
            if op[1] == 'esp':
                raise Unsupported('esp written')
            self.regs[op[1]] = v
            return
        if kind == 'sub':
            full, shift, n = SUBREG[op[1]]
            old = self.regs[full]
            if old.kind == 'int' and v.kind == 'int':
                mask = ((1 << (8 * n)) - 1) << shift
                self.regs[full] = vint((old.val & ~mask) | ((v.val << shift) & mask))
            elif v.kind == 'int' and old.is_initial_register():
                # Only the low part is ever defined: treat the register as that part.
                self.regs[full] = vint((v.val & ((1 << (8 * n)) - 1)) << shift)
            else:
                self.regs[full] = vexpr('%s:=%s' % (op[1], v.render()), v, old)
            return
        if kind == 'mem':
            size = op[1] or size
            where = op[2]
            if where[0] == 'abs':
                addr = where[1]
                if self.const_section(addr):
                    raise Unsupported('write into a read-only section at 0x%x' % addr)
                if v.kind == 'int':
                    v = vint(v.val & ((1 << (8 * size)) - 1))
                self.stores.append(Store(addr, size, v, insn, x87))
                return
            if where[0] == 'stack':
                self.stack.write(self.esp + where[1], size, v)
                return
            raise Unsupported('addressing [%s]' % where[1])
        raise Unsupported('write to %r' % (op,))

    def lea(self, op):
        if op[0] != 'mem':
            raise Unsupported('lea of %r' % (op,))
        where = op[2]
        if where[0] == 'stack':
            return Val('stack', self.esp + where[1])
        if where[0] == 'abs':
            return vint(where[1])
        text = where[1]
        m = re.match(r'^(e[a-z]{2})\+(e[a-z]{2})\*(\d)$', text)
        if m and m.group(1) in self.regs and m.group(2) in self.regs:
            return binop('+', self.regs[m.group(1)], binop('*', self.regs[m.group(2)], vint(int(m.group(3)))))
        m = re.match(r'^(e[a-z]{2})\*(\d)(?:([+-]0x[0-9a-f]+))?$', text)
        if m and m.group(1) in self.regs:
            v = binop('*', self.regs[m.group(1)], vint(int(m.group(2))))
            if m.group(3):
                v = binop('+', v, vint(int(m.group(3), 16)))
            return v
        m = re.match(r'^(e[a-z]{2})([+-]0x[0-9a-f]+)$', text)
        if m and m.group(1) in self.regs:
            return binop('+', self.regs[m.group(1)], vint(int(m.group(2), 16)))
        raise Unsupported('lea [%s]' % text)

    # x87
    def st(self, i):
        if i >= len(self.x87):
            if self.last_call is not None and i == len(self.x87):
                # A call returned a number in st0 that we did not model.
                self.x87.insert(0, self.last_call)
            else:
                raise Unsupported('x87 stack underflow')
        return self.x87[-1 - i]

    def set_st(self, i, v):
        self.st(i)
        self.x87[-1 - i] = v

    def x87_insn(self, insn, m, ops):
        if m in X87_CONST:
            self.x87.append(vfp(X87_CONST[m]))
            return
        if m == 'fld':
            if ops[0][0] == 'st':
                self.x87.append(self.st(ops[0][1]))
            else:
                self.x87.append(self.fp_read(ops[0]))
            return
        if m == 'fild':
            self.x87.append(to_fp(self.read(ops[0], ops[0][1] or 4)))
            return
        if m in ('fst', 'fstp'):
            v = self.st(0)
            if ops[0][0] == 'st':
                self.set_st(ops[0][1], v)
            elif ops[0][0] == 'mem' and ops[0][2][0] == 'stack':
                self.stack.write(self.esp + ops[0][2][1], ops[0][1] or 8, v)
            else:
                self.fp_store(ops[0], v, insn)
            if m == 'fstp':
                self.x87.pop()
            return
        if m in ('fistp', 'fist'):
            # fistp rounds in the current mode (nearest while _cinit runs);
            # no initializer uses it, so a constant is truncated as a guess
            # and a computed value stays unresolved (the resolver rejects 'f2i').
            v = self.st(0)
            size = ops[0][1] or 4
            iv = vexpr('(int)%s' % v.render(), v, ast=('f2i', v.ast)) if v.kind != 'fp' else vint(int(v.val))
            self.write(ops[0], iv, insn, size)
            if m == 'fistp':
                self.x87.pop()
            return
        if m == 'fchs':
            v = self.st(0)
            self.set_st(0, vfp(-v.val) if v.kind == 'fp' else vexpr('-%s' % v.render(), v, ast=('neg', v.ast)))
            return
        if m == 'fabs':
            v = self.st(0)
            self.set_st(0, vfp(abs(v.val)) if v.kind == 'fp' else vexpr('fabs(%s)' % v.render(), v, ast=('fabs', v.ast)))
            return
        if m == 'fxch':
            i = ops[0][1] if ops else 1
            a, b = self.st(0), self.st(i)
            self.set_st(0, b)
            self.set_st(i, a)
            return
        arith = {'fadd': '+', 'fsub': '-', 'fsubr': '-r', 'fmul': '*', 'fdiv': '/', 'fdivr': '/r',
                 'faddp': '+', 'fsubp': '-', 'fsubrp': '-r', 'fmulp': '*', 'fdivp': '/', 'fdivrp': '/r'}
        if m in arith:
            op = arith[m]
            if not ops:                                   # faddp = faddp st(1), st
                dst = 1
                a, b = self.st(1), self.st(0)
            elif ops[0][0] == 'mem':
                dst = 0
                a, b = self.st(0), self.fp_read(ops[0])
            else:
                dst = ops[0][1]
                a, b = self.st(ops[0][1]), self.st(ops[1][1])
            if op.endswith('r'):
                a, b = b, a
                op = op[0]
            if CHOP['on']:
                op = 'c' + op
            self.set_st(dst, fbinop(op, a, b))
            if m.endswith('p'):
                self.x87.pop()
            return
        raise Unsupported('x87 instruction %s' % insn.text)

    def fp_read(self, op):
        if op[0] != 'mem':
            raise Unsupported('fp operand %r' % (op,))
        size = op[1] or 8
        where = op[2]
        if where[0] == 'abs':
            if self.const_section(where[1]):
                return self.read_const(where[1], size, fp=True)
            return self.stored(where[1], size, fp=True) or vread(where[1], size, True)
        if where[0] == 'stack':
            return self.stack.read(self.esp + where[1], size)
        raise Unsupported('fp addressing [%s]' % where[1])

    def fp_store(self, op, v, insn):
        size = op[1] or 8
        where = op[2]
        if where[0] != 'abs':
            raise Unsupported('fp store to %r' % (where,))
        if self.const_section(where[1]):
            raise Unsupported('fp write into a read-only section')
        self.stores.append(Store(where[1], size, v, insn, True))

    def call_args(self):
        """The arguments on the stack at a call: the slots between the current
        and the entry esp, nearest first, without saved registers and without
        the bytes of a struct a pointer argument points at."""
        slots = self.stack.slots
        claimed = set()
        for o, (sz, v) in slots.items():
            if v.kind == 'stack':
                for o2 in slots:
                    if v.val <= o2 < v.val + 16 and o2 != o:
                        claimed.add(o2)
        args = []
        for o in sorted(slots):
            if o < self.esp or o >= 0 or o in claimed:
                continue
            sz, v = slots[o]
            if v.is_initial_register():
                continue
            args.append((sz, v))
        return args

    def render_args(self, args):
        out = []
        for a in args:
            if a.kind == 'stack':
                out.append('&{%s}' % ', '.join(self.stack.bytes_at(a.val)))
            else:
                out.append(a.render())
        return out

    def call(self, target, insn, tail=False, indirect=False):
        if target in CHOP_CALLEES and not indirect:
            CHOP['on'] = True            # its _ftol leaves the chop mode on
        slots = self.call_args()
        this = self.regs['ecx']
        # A named callee's signature says how many bytes each argument takes;
        # slots beyond them are the caller's temporaries. A double pushed as
        # two dwords (`push hi; push lo`) is put back together.
        sizes = signature_sizes(self.names.get(target))
        args = []
        if sizes is None:
            args = [v for _, v in slots]
        else:
            i = 0
            for want in sizes:
                if i >= len(slots):
                    break
                sz, v = slots[i]
                if want == 8 and sz == 4 and i + 1 < len(slots) and slots[i + 1][0] == 4:
                    merged = merge_double(v, slots[i + 1][1])
                    if merged is not None:
                        args.append(merged)
                        i += 2
                        continue
                args.append(v)
                i += 1
        if target == FTOL and not indirect:
            v = self.st(0)
            self.x87.pop()
            self.regs['eax'] = vint(ftol(v.val)) if v.kind == 'fp' else vexpr('ftol(%s)' % v.render(), v, ast=('ftol', v.ast))
            self.calls.append(Call(target, None, [], insn, tail))
            CHOP['on'] = True
            return
        if target == CIPOW and not indirect:
            y = self.st(0)
            x = self.st(1)
            self.x87.pop()
            self.x87.pop()
            folded = exact_pow(x, y)
            if folded is not None:
                self.x87.append(folded)
            else:
                self.x87.append(vexpr('pow(%s, %s)' % (x.render(), y.render()), x, y, ast=('pow', x.ast, y.ast)))
            self.calls.append(Call(target, None, [], insn, tail))
            return
        self.calls.append(Call(target, this, args, insn, tail, indirect))
        if target == ATEXIT and not indirect:
            self.regs['eax'] = vexpr('atexit()', calls={target})
            self.last_call = None
            return
        name = self.names.get(target)
        if indirect:
            label = short_name(name) if name else 'import[0x%x]' % target
        else:
            label = short_name(name) if name else 'FUN_%08x' % target
        rendered = self.render_args(args)
        if this.kind == 'int':
            text = '%s(this=0x%x%s)' % (label, this.val, ''.join(', ' + a for a in rendered))
        else:
            text = '%s(%s)' % (label, ', '.join(rendered))
        call_val = Val('expr', text=text, calls={target},
                       deps=set().union(*[a.deps for a in args]) if args else set(),
                       ast=('call', target, this.ast if this.kind == 'int' else None, [a.ast for a in args], indirect))
        self.regs['eax'] = call_val
        self.regs['ecx'] = vexpr('ecx?', calls={target})
        self.regs['edx'] = vexpr('edx?', calls={target})
        self.last_call = call_val


def ftol(x):
    """_ftol: the double truncated to 64 bits, of which the caller keeps the
    low 32; out of range or NaN gives the x87 indefinite (low dword 0)."""
    if x != x or not (-9223372036854775808.0 <= x < 9223372036854775808.0):
        return 0
    return int(x) & 0xffffffff


def exact_pow(x, y):
    """pow(x, y) when the CRT's _CIpow must have given exactly this value: an
    integral base and a small non-negative integral exponent whose integer
    power fits 53 bits. Anything else is left as an expression (the x87
    _CIpow is not reproduced bit for bit here)."""
    if x.kind != 'fp' or y.kind != 'fp':
        return None
    bx, by = x.val, y.val
    if bx != bx or by != by or bx != int(bx) or by != int(by) or by < 0 or by > 64:
        return None
    n = int(bx) ** int(by)
    if abs(n) >= 1 << 53:
        return None
    return vfp(float(n))


def merge_double(lo, hi):
    """One 8-byte x87 value from the two dwords pushed for a double argument,
    or None when they are not the halves of one constant or of one global."""
    if lo.kind == 'int' and hi.kind == 'int':
        return vfp(struct.unpack('<d', struct.pack('<II', lo.val, hi.val))[0])
    a, b = lo.ast, hi.ast
    if a[0] == 'read' and b[0] == 'read' and a[2] == 4 and b[2] == 4 and not a[3] and not b[3] and b[1] == a[1] + 4:
        return vread(a[1], 8, True)
    return None


def signature_sizes(name):
    """Stack bytes of each argument a `Scope::Method(T1, T2, ...)` takes
    (double and __int64 8, everything else 4), or None when the name has no
    list or a variable one."""
    if not name or '(' not in name or not name.endswith(')'):
        return None
    inner = name[name.index('(') + 1:-1].strip()
    if inner in ('', 'void'):
        return []
    depth = 0
    params = ['']
    for ch in inner:
        if ch in '<(':
            depth += 1
        elif ch in '>)':
            depth -= 1
        if ch == ',' and depth == 0:
            params.append('')
        else:
            params[-1] += ch
    sizes = []
    for p in params:
        p = p.strip()
        if p == '...':
            return None
        base = re.sub(r'\b(const|volatile|unsigned|signed)\b', '', p).strip()
        sizes.append(8 if ('*' not in base and '&' not in base and re.search(r'\b(double|__int64|long long|int64_t|uint64_t)\b', base)) else 4)
    return sizes


def signature_bytes(name):
    """Bytes of stack arguments a `Scope::Method(T1, T2, ...)` takes, or None."""
    sizes = signature_sizes(name)
    return None if sizes is None else sum(sizes)


def decode_f80(b):
    mant = struct.unpack_from('<Q', b, 0)[0]
    se = struct.unpack_from('<H', b, 8)[0]
    sign = -1.0 if se & 0x8000 else 1.0
    exp = se & 0x7fff
    if exp == 0 and mant == 0:
        return 0.0 * sign
    if exp == 0x7fff:
        return sign * float('inf')
    return sign * mant * 2.0 ** (exp - 16383 - 63)


def short_name(name):
    """`Scope::Method(args)` -> `Scope::Method`."""
    return re.sub(r'\(.*$', '', name)


# ---------------------------------------------------------------- inputs

def load_table(img):
    """The initializer addresses, from ledger/vtables.tsv, checked against the bytes."""
    addrs = []
    with open(os.path.join(LEDGER, 'vtables.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            if int(row['vtable'], 16) == TABLE:
                addrs.append((int(row['slot']), int(row['target'], 16)))
    addrs.sort()
    targets = [t for _, t in addrs]
    if not targets:
        sys.exit('ledger/vtables.tsv has no table at 0x%x: run tools/vtables.py' % TABLE)
    for i, t in enumerate(targets):
        if img.u32(TABLE + 4 * i) != t:
            sys.exit('ledger/vtables.tsv disagrees with the executable at 0x%x' % (TABLE + 4 * i))
    return targets


def load_functions():
    """address -> (size, name, status, file) from the ledger."""
    out = {}
    with open(os.path.join(LEDGER, 'functions.tsv')) as f:
        for row in csv.DictReader(f, delimiter='\t'):
            out[int(row['address'], 16)] = (int(row['size']), row['name'], row['status'], row['file'])
    return out


def load_ranges(targets):
    """address -> [(lo, hi)] from the decompile index, when present."""
    out = {}
    if not os.path.exists(INDEX):
        return out
    wanted = set(targets)
    with open(INDEX) as f:
        for e in json.load(f)['functions']:
            if ':' in e['address']:
                continue
            a = int(e['address'], 16)
            if a in wanted and e.get('body', {}).get('ranges'):
                out[a] = [(int(r['start'], 16), int(r['end'], 16) + 1) for r in e['body']['ranges']]
    return out


def load_names():
    """address -> best name (functions and data) from ledger/names.tsv; the
    last row per address is the most reliable (tools/names.py)."""
    out = {}
    path = os.path.join(LEDGER, 'names.tsv')
    if os.path.exists(path):
        with open(path) as f:
            for row in csv.DictReader(f, delimiter='\t'):
                out[int(row['address'], 16)] = row['name']
    return out


def load_yrpp_types(path):
    """address -> declared type text of YRpp's DEFINE_*REFERENCE globals."""
    out = {}
    if not os.path.isdir(path):
        return out
    pat = re.compile(r'DEFINE_(?:NONSTATIC_)?(ARRAY_)?REFERENCE\s*\(\s*(\([^)]*\)|[^,]+),\s*(?:\[[^\]]*\]\s*,\s*)?([A-Za-z_]\w*)\s*,\s*(0x[0-9A-Fa-f]+)')
    for dirpath, _, files in sorted(os.walk(path)):
        for name in sorted(files):
            if not name.endswith('.h'):
                continue
            with open(os.path.join(dirpath, name), errors='replace') as f:
                for m in pat.finditer(f.read()):
                    t = m.group(2).strip()
                    if t.startswith('('):
                        t = t[1:-1].strip()
                    if m.group(1):
                        t += '[]'
                    out.setdefault(int(m.group(4), 16), t)
    return out


class Vtables:
    """Class names of vtables: ledger/vtables.tsv for the tables it lists, the
    RTTI locator before the pointer for the 1-slot vtables it does not."""

    def __init__(self, img):
        self.img = img
        self.known = {}
        with open(os.path.join(LEDGER, 'vtables.tsv')) as f:
            for row in csv.DictReader(f, delimiter='\t'):
                if row['slot'] == '0':
                    self.known[int(row['vtable'], 16)] = row['class']
        self.data_sections = [s for s in img.sections
                              if s['flags'] & IMAGE_SCN_CNT_INITIALIZED_DATA
                              and not s['flags'] & IMAGE_SCN_CNT_CODE
                              and s['name'] != '.rsrc']
        self.cache = {}

    def lookup(self, addr):
        """Class name, '?' for an unnamed table, or None when addr is no vtable."""
        if addr in self.cache:
            return self.cache[addr]
        name = self.known.get(addr)
        if name is None:
            rdata = self.img.section('.rdata')
            text = self.img.section('.text')
            if rdata and rdata['va'] <= addr < rdata['init_end']:
                slot = self.img.u32(addr)
                if slot is not None and text['va'] <= slot < text['init_end']:
                    name = rtti_name(self.img, addr, self.data_sections)
                    if name:
                        name += ' (1-slot vtable, not in vtables.tsv)'
        self.cache[addr] = name
        return name


PSEUDO_STORE = re.compile(r'\b_?(?:DAT|PTR_[A-Za-z_]+)_([0-9a-f]{8})(?:\._(\d+)_\d+_)?\s*=[^=]')
PSEUDO_HEX = re.compile(r'\b_?DAT_([0-9a-f]{8})\s*=\s*(0x[0-9a-f]{16})\b')


def pseudocode(addr):
    """(body text, {stored addresses}, {addr: hex double literal}) or None."""
    path = os.path.join(DECOMP, 'functions', '0x%x.c' % addr)
    if not os.path.exists(path):
        return None
    with open(path, errors='replace') as f:
        text = f.read()
    i = text.find('\n{\n')
    j = text.rfind('\n}')
    body = text[i + 3:j] if i >= 0 and j > i else ''
    stores = set()
    for m in PSEUDO_STORE.finditer(body):
        stores.add(int(m.group(1), 16) + (int(m.group(2)) if m.group(2) else 0))
    hexes = {int(m.group(1), 16): int(m.group(2), 16) for m in PSEUDO_HEX.finditer(body)}
    return body, stores, hexes


# ---------------------------------------------------------- classification

class Row:
    def __init__(self, init, kind, glob, type_, value, name, notes):
        self.init, self.kind, self.glob, self.type, self.value, self.name, self.notes = (
            init, kind, glob, type_, value, name, notes)


def where(img, addr):
    s = img.section_of(addr)
    if s is None:
        return 'outside'
    if addr >= s['init_end']:
        return '.bss'
    return s['name']


def is_ctor_name(name):
    """True for `Class::Class(...)`, False for another named method, None when
    the function has no real name."""
    if not name or name.startswith('FUN_') or name.startswith('thunk_'):
        return None
    base = short_name(name)
    parts = base.split('::')
    if len(parts) < 2:
        return False
    last = parts[-1]
    cls = re.sub(r'<.*$', '', parts[-2])
    return re.sub(r'<.*$', '', last) == cls


def guess_type(store, yrpp_type):
    """(type, note) for a constant or computed store."""
    note = ''
    if store.x87:
        t = {8: 'double', 4: 'float', 10: 'long double'}.get(store.size)
    else:
        t = {4: 'int', 2: 'short', 1: 'unsigned char'}.get(store.size)
        if store.size == 1 and store.val.kind == 'int' and store.val.val in (0, 1):
            t = 'bool'
    if yrpp_type is not None:
        y = SCALAR_TYPES.get(yrpp_type)
        if y is not None and TYPE_SIZE[y] == store.size and (y in ('float', 'double')) == bool(store.x87):
            if y != t:
                note = 'type from YRpp (%s)' % yrpp_type
            t = y
        else:
            note = 'YRpp declares %s' % yrpp_type
    return t, note


def cxx_literal(t, v):
    """(C++ literal, readable value) for a constant of type t."""
    if t in ('double', 'float', 'long double'):
        x = v.val
        if t == 'float':
            x = struct.unpack('<f', struct.pack('<f', x))[0]
        if x != x or x in (float('inf'), float('-inf')):
            if x != x:
                return 'std::numeric_limits<%s>::quiet_NaN()' % t, 'nan'
            return ('-' if x < 0 else '') + 'std::numeric_limits<%s>::infinity()' % t, repr(x)
        lit = re.sub(r'\.?0+p', 'p', float(x).hex())      # 0x1.8000000000000p+1 -> 0x1.8p+1, exact
        if t == 'float':
            lit += 'f'
        elif t == 'long double':
            lit += 'L'
        return lit, repr(x)
    n = v.val & 0xffffffff
    if t == 'bool':
        return ('true' if n else 'false'), str(n)
    if t == 'int':
        if n & 0x80000000:
            return 'static_cast<int>(0x%x)' % n, str(as_signed(n))
        return str(n), str(n)
    if t == 'short':
        n &= 0xffff
        s = n - 0x10000 if n & 0x8000 else n
        return ('static_cast<short>(0x%x)' % n if s < 0 else str(n)), str(s)
    if t in ('unsigned int', 'unsigned short'):
        return ('0x%x' % n if n > 9 else str(n)), str(n)
    if t == 'char':
        n &= 0xff
        return ('static_cast<char>(0x%x)' % n if n & 0x80 else str(n)), str(n)
    n &= 0xff
    return ('0x%02x' % n if n > 9 else str(n)), str(n)


def identifier(name):
    s = re.sub(r'<[^<>]*>', '', name)
    s = s.replace('::', '_')
    s = re.sub(r'[^A-Za-z0-9_]', '_', s)
    s = re.sub(r'_+', '_', s).strip('_')
    if not s or s[0].isdigit():
        s = 'g_' + s
    return s


def unique(seq):
    seen = set()
    out = []
    for x in seq:
        if x not in seen:
            seen.add(x)
            out.append(x)
    return out


def function_label(ctx, target):
    name = ctx['names'].get(target)
    if name:
        return short_name(name)
    return ctx['functions'].get(target, (0, 'FUN_%08x' % target))[1]


def pointer_kind(ctx, value):
    """What a 4-byte constant points at when it lies in the image:
    ('vtable', class) | ('function', name) | ('string', text) | ('rdata', None)
    | ('global', name) | None when it is just a number."""
    img, vt = ctx['img'], ctx['vtables']
    if value < IMAGE_LO:
        return None
    sec = where(img, value)
    if sec == 'outside':
        return None
    cls = vt.lookup(value)
    if cls is not None:
        return ('vtable', cls)
    if sec == '.text':
        if value in ctx['functions']:
            return ('function', function_label(ctx, value))
        return None                      # a number that happens to fall in .text
    if sec == '.rdata':
        txt = img.cstring(value, 256)
        if txt and all(32 <= b < 127 for b in txt):
            return ('string', txt.decode('latin1'))
        return ('rdata', None)
    if value & 3 == 0 and (value in ctx['names'] or value in ctx['yrpp']):
        return ('global', ctx['names'].get(value) or ctx['yrpp'].get(value))
    return None


def classify(ctx, init, insns, ps):
    """-> (kind, [Row], info dict) for one initializer. The info carries what
    the resolution pass and the C++ output need: the stores and calls, the
    atexit destructor, and for a constructed global the constructor details."""
    img, names, functions, yrpp = ctx['img'], ctx['names'], ctx['functions'], ctx['yrpp']
    ex = Executor(img, ctx['callee_names'])
    info = {'stores': [], 'calls': [], 'dtor': None, 'followed': False, 'ctor': None, 'plain_calls': []}
    try:
        ex.run(insns)
    except Unsupported as e:
        note = 'unsupported: %s' % e
        if ps and ps[0]:
            first = re.sub(r'\s+', ' ', ps[0].strip())[:160]
            note += '; pseudocode: ' + first
        return 'other', [Row(init, 'other', '', '', '', '', note)], info
    stores, calls = ex.stores, ex.calls
    info['stores'], info['calls'], info['followed'] = stores, calls, True
    if not stores and not calls:
        return 'empty', [Row(init, 'empty', '', '', '', '', 'ret only')], info

    # atexit registration
    dtor = None
    plain_calls = []
    for c in calls:
        if c.target == ATEXIT and not c.indirect:
            if c.args and c.args[0].kind == 'int':
                dtor = c.args[0].val
            continue
        plain_calls.append(c)
    info['dtor'] = dtor
    info['plain_calls'] = plain_calls
    dtor_note = ''
    if dtor is not None:
        dtor_note = 'atexit destructor 0x%x' % dtor
        if dtor in functions:
            dtor_note += ' (%s)' % functions[dtor][1]
        elif dtor in names:
            dtor_note += ' (%s, not a ledger function)' % names[dtor]
        else:
            dtor_note += ' (not a ledger function)'

    # Pseudocode cross-check of the stored addresses.
    xcheck = ''
    if ps is not None:
        mine = {s.addr for s in stores}
        theirs = ps[1]
        if mine != theirs:
            xcheck = 'pseudocode stores %s' % ' '.join(
                '0x%x' % a for a in sorted(theirs)) if theirs else 'pseudocode shows no store'
    info['xcheck'] = xcheck

    def pointer_of(s):
        if s.val.kind == 'int' and s.size == 4 and not s.x87:
            return pointer_kind(ctx, s.val.val)
        return None

    pointers = {id(s): pointer_of(s) for s in stores}
    vtable_stores = [s for s in stores if pointers[id(s)] and pointers[id(s)][0] == 'vtable']
    other_pointers = [s for s in stores if pointers[id(s)] and pointers[id(s)][0] != 'vtable']
    value_calls = [c for c in plain_calls if c.target in (FTOL, CIPOW) and not c.indirect]
    real_calls = [c for c in plain_calls if c not in value_calls]
    thiscalls = [c for c in real_calls if c.this is not None and c.this.kind == 'int'
                 and where(img, c.this.val) in ('.data', '.bss')]

    # (b) constructor: the first real call is a thiscall to a constructor (by
    # name) or to an unnamed function (presumed), every other call is a
    # thiscall too (base constructors, Link, ...), or there is no call but a
    # vtable store, or an atexit destructor with constant fields.
    first_ctor = None
    if real_calls and real_calls[0] in thiscalls:
        c = real_calls[0]
        name = names.get(c.target) or functions.get(c.target, (0, 'FUN_%08x' % c.target))[1]
        kind = is_ctor_name(name)
        if kind is not False and all(x in thiscalls for x in real_calls):
            first_ctor = (c, name, kind)
    inline_ctor = not real_calls and (vtable_stores or (dtor is not None and stores and all(s.val.is_const() for s in stores)))
    if first_ctor or inline_ctor:
        addrs = [s.addr for s in stores] + [c.this.val for c in thiscalls]
        base = min(addrs)
        notes = []
        cls = ''
        at_base = [s for s in vtable_stores if s.addr == base]
        if at_base:
            cls = pointers[id(at_base[-1])][1]        # the last vtable stored at +0 is the most derived
        rtti_cls = cls
        ctor = {'base': base, 'target': None, 'name': None, 'named': None, 'args': [], 'this_off': 0,
                'calls': len(real_calls), 'stores': stores, 'vtables': [(s.addr - base, pointers[id(s)][1]) for s in vtable_stores],
                'value_calls': bool(value_calls), 'dtor': dtor, 'rtti': rtti_cls, 'yrpp': yrpp.get(base)}
        if first_ctor:
            c, name, kind = first_ctor
            if not cls and kind:
                cls = short_name(name).rsplit('::', 1)[0]
            value = '0x%x %s(%s)' % (c.target, short_name(name), ', '.join(ex.render_args(c.args)))
            ctor.update(target=c.target, name=name, named=kind, args=c.args, this_off=c.this.val - base)
            if c.this.val != base:
                notes.append('constructor on +0x%x' % (c.this.val - base))
            if kind is None:
                notes.append('constructor presumed (unnamed function)')
            if c.tail:
                notes.append('tail call')
            for x in real_calls[1:]:
                n = names.get(x.target) or functions.get(x.target, (0, 'FUN_%08x' % x.target))[1]
                notes.append('then 0x%x %s(this=+0x%x%s)' % (
                    x.target, short_name(n), x.this.val - base, ''.join(', ' + a for a in ex.render_args(x.args))))
        else:
            value = 'inline %s' % (cls or '(no vtable)')
        if yrpp.get(base):
            # YRpp's declared type names the whole object; the vtable at +0 may
            # be that of a base class or of the first member.
            notes.append('YRpp declares %s' % yrpp[base])
            cls = yrpp[base]
        for s in vtable_stores:
            notes.append('vtable 0x%x %s at +0x%x' % (s.val.val, pointers[id(s)][1], s.addr - base))
        fields = []
        for s in sorted(stores, key=lambda s: (s.addr, s.insn.addr)):
            if s in vtable_stores:
                continue
            p = pointers[id(s)]
            text = '+0x%x=%s%s' % (s.addr - base, s.val.render(), SUFFIX.get(s.size, ''))
            if p:
                text += ' (%s %s)' % (p[0], p[1]) if p[1] else ' (%s)' % p[0]
            fields.append(text)
        if fields:
            notes.append('fields ' + ' '.join(fields))
        if any(not s.val.is_const() for s in stores):
            notes.append('non-constant field')
        if value_calls:
            notes.append('uses ' + ', '.join(unique('_ftol' if c.target == FTOL else '_CIpow' for c in value_calls)))
        if dtor_note:
            notes.append(dtor_note)
        if xcheck:
            notes.append(xcheck)
        info['ctor'] = ctor
        return 'constructor', [Row(init, 'constructor', '0x%x' % base, cls, value, '', '; '.join(notes))], info

    # (a) constants
    if not plain_calls and stores and all(s.val.is_const() for s in stores) and not other_pointers and not vtable_stores and dtor is None:
        return 'constant', constant_rows(ctx, init, stores, insns, ps, [xcheck] if xcheck else []), info

    # (c) everything else, one row per store (or one row for the initializer)
    rows = []
    common = []
    if plain_calls:
        labels = []
        for c in plain_calls:
            label = function_label(ctx, c.target) if not c.indirect else (
                short_name(names[c.target]) if c.target in names else 'import[0x%x]' % c.target)
            labels.append('0x%x %s' % (c.target, label))
        common.append('calls ' + ', '.join(unique(labels)))
    if len(plain_calls) == 1 and plain_calls[0].tail and not stores and not thiscalls:
        common.append('a 5-byte jmp thunk: the initializer\'s body is that function')
    if dtor_note:
        common.append(dtor_note)
    if xcheck:
        common.append(xcheck)
    for s in sorted(stores, key=lambda s: (s.addr, s.insn.addr)):
        notes = list(common)
        t = ''
        if s.val.is_const():
            t, tnote = guess_type(s, yrpp.get(s.addr))
            if tnote:
                notes.append(tnote)
            p = pointers[id(s)]
            if p:
                if p[0] == 'vtable':
                    notes.append('vtable of %s' % p[1])
                    t = 'vtable pointer'
                elif p[0] == 'function':
                    notes.append('pointer to function 0x%x %s' % (s.val.val, p[1]))
                    t = 'function pointer'
                elif p[0] == 'string':
                    notes.append('pointer to string %r' % p[1])
                    t = 'char const *'
                elif p[0] == 'rdata':
                    notes.append('pointer into .rdata 0x%x' % s.val.val)
                    t = 'pointer'
                else:
                    notes.append('pointer to global 0x%x %s' % (s.val.val, p[1]))
                    t = 'pointer'
        else:
            t = {8: 'double', 4: 'float', 10: 'long double'}.get(s.size, '') if s.x87 else {4: 'int', 2: 'short', 1: 'byte'}.get(s.size, '')
            deps = sorted(d for d in s.val.deps if isinstance(d, int))
            regs = sorted(d for d in s.val.deps if not isinstance(d, int))
            if deps:
                notes.append('reads ' + ' '.join('0x%x' % d for d in deps))
            if regs:
                notes.append('uses entry register ' + ' '.join(regs))
        rows.append(Row(init, 'other', '0x%x' % s.addr, t, s.val.render(), '', '; '.join(notes)))
    if not rows:
        notes = list(common)
        for c in plain_calls:
            notes.append(c.insn.text)
        rows.append(Row(init, 'other', '', '', '', '', '; '.join(notes) or 'no store, no known call'))
    return 'other', rows, info


def constant_rows(ctx, init, stores, insns, ps, extra_notes):
    """One constant row per store (all of them constants)."""
    img, yrpp = ctx['img'], ctx['yrpp']
    rows = []
    base = min(s.addr for s in stores)
    for s in sorted(stores, key=lambda s: (s.addr, s.insn.addr)):
        t, tnote = guess_type(s, yrpp.get(s.addr))
        lit, readable = cxx_literal(t, s.val)
        notes = []
        if tnote:
            notes.append(tnote)
        if s.x87:
            if t == 'float':
                bits = struct.pack('<f', struct.unpack('<f', struct.pack('<f', s.val.val))[0])
            else:
                bits = struct.pack('<d', float(s.val.val))
            notes.append('bits 0x' + bits[::-1].hex())
            if ps and s.addr in ps[2]:
                g = ps[2][s.addr]
                if t == 'double' and g != struct.unpack('<Q', bits)[0]:
                    notes.append('Ghidra folded 0x%016x' % g)
            expr = x87_expression(s, insns, img)
            if expr:
                notes.append(expr)
        elif s.size == 4 and looks_like_float(s.val.val):
            notes.append('bits read as float: %r' % struct.unpack('<f', struct.pack('<I', s.val.val))[0])
        if len(stores) > 1:
            notes.append('one of %d stores, +0x%x of 0x%x' % (len(stores), s.addr - base, base))
        notes.extend(extra_notes)
        sec = where(img, s.addr)
        if sec != '.bss':
            notes.append('global in %s' % sec)
        rows.append(Row(init, 'constant', '0x%x' % s.addr, t, readable, lit, '; '.join(notes)))
    return rows


def looks_like_float(n):
    """Would these 4 bytes make a plausible float (magnitude 1e-3 .. 1e6, short repr)?"""
    e = (n >> 23) & 0xff
    if not (117 <= e <= 147):
        return False
    f = struct.unpack('<f', struct.pack('<I', n))[0]
    return len(repr(f)) <= 8


def x87_expression(store, insns, img):
    """`from [c1]=v1 * [c2]=v2` text for a value computed from .rdata
    constants, from the x87 instructions before the store (informational)."""
    parts = []
    for insn in insns:
        if insn.addr >= store.insn.addr:
            break
        m = re.match(r'^(fld|fmul|fadd|fsub|fdiv|fsubr|fdivr)\s+(QWORD|DWORD|TBYTE) PTR (?:ds:)?(0x[0-9a-f]+)$', insn.text)
        if m:
            a = int(m.group(3), 16)
            o = img.offset(a)
            if o is None:
                continue
            size = SIZES[m.group(2)]
            if size == 8:
                v = struct.unpack_from('<d', img.data, o)[0]
            elif size == 4:
                v = struct.unpack_from('<f', img.data, o)[0]
            else:
                v = decode_f80(img.data[o:o + 10])
            op = {'fld': '', 'fmul': '* ', 'fadd': '+ ', 'fsub': '- ', 'fdiv': '/ ', 'fsubr': 'r- ', 'fdivr': 'r/ '}[m.group(1)]
            parts.append('%s[0x%x]=%r' % (op, a, v))
        elif insn.mnem in X87_CONST or insn.mnem in ('fchs', 'fabs'):
            parts.append(insn.mnem)
        elif insn.mnem == 'fild' and insn.ops:
            parts.append('fild %s' % insn.ops[0])
    if parts:
        return 'from ' + ' '.join(parts)
    return ''


# ------------------------------------------------------------- the sources

MARK = re.compile(r'//\s*gamemd\s+(0x[0-9a-fA-F]{6,8})\b')
ADDRESS = re.compile(r'\b0[xX]0*([0-9a-fA-F]{6})\b')
USE = re.compile(r'\bInitialValues::(\w+)')
GENERATED = ('initialvalues.h', 'initialvalues.cpp')


def scan_sources(src_dir):
    """What the C++ under src/ already has (its own generated files left out):
    markers    {address of a converted function}
    mentions   {address: [relative header/source paths that mention it]}
               (declarations carry their global's address in a comment)
    uses       {name of a generated global some source refers to as
               InitialValues::<name>}; such a source binds its own name to
               the generated object instead of declaring another one
    classes    {qualified class name: (header path under src/, class|struct|union|enum)}
               (tools/decls.py)"""
    import decls
    markers = set()
    mentions = defaultdict(set)
    uses = set()
    classes = {}
    root = os.path.dirname(src_dir)
    for dirpath, _, files in sorted(os.walk(src_dir)):
        for name in sorted(files):
            if not name.endswith(('.h', '.hpp', '.cpp', '.cc')) or name in GENERATED:
                continue
            path = os.path.join(dirpath, name)
            with open(path, errors='replace') as f:
                text = f.read()
            rel = os.path.relpath(path, root)
            for m in MARK.finditer(text):
                markers.add(int(m.group(1), 16))
            for m in ADDRESS.finditer(text):
                mentions[int(m.group(1), 16)].add(rel)
            uses.update(USE.findall(text))
            if name.endswith(('.h', '.hpp')):
                for qualified, kind in decls.definitions(text):
                    classes.setdefault(qualified, (rel[len('src/'):] if rel.startswith('src/') else rel, kind))
    return {'markers': markers, 'mentions': {a: sorted(v) for a, v in mentions.items()}, 'uses': uses,
            'classes': classes}


# Game functions a computed initial value may call, with the C++ that stands
# for them: address -> (name, header, argument kinds). Each must be converted
# (its marker found under src/) for an initializer calling it to be generated.
CALLABLE = {
    0x4cac40: ('Math::sqrt', 'runtime/math.h', ('fp',)),
    0x4cacb0: ('Math::sin', 'runtime/math.h', ('fp',)),
    0x4cad00: ('Math::cos', 'runtime/math.h', ('fp',)),
    0x4cad50: ('Math::tan', 'runtime/math.h', ('fp',)),
    0x4cad80: ('Math::asin', 'runtime/math.h', ('fp',)),
    0x4cadb0: ('Math::acos', 'runtime/math.h', ('fp',)),
    0x4cade0: ('Math::atan', 'runtime/math.h', ('fp',)),
    0x4cae30: ('Math::atan2', 'runtime/math.h', ('fp', 'fp')),
}
FTOL_CXX = ('FPU::Ftol', 'runtime/fpu.h')
# Beyond this distance below a read .data address a constructed object's
# fields are not assumed to reach (the objects' sizes are unknown).
OBJECT_REACH = 0x10000
SCALAR_ELEMENTS = {'int', 'unsigned', 'unsigned int', 'long', 'unsigned long', 'short', 'unsigned short',
                   'char', 'unsigned char', 'signed char', 'bool', 'float', 'double', 'wchar_t', 'void'}


class Unresolved(Exception):
    pass


class Resolver:
    """Follows the globals' values through the table in order: a read of a
    global is the value the last earlier initializer stored there (a
    constant: folded; a computed value: a reference to its C++ definition),
    the file's bytes for a .data global nothing stored yet, and unresolved
    for a .bss global nothing stored (zero at that point, but a field of
    some constructed object as likely as not) or one an unconverted
    initializer wrote."""

    def __init__(self, ctx, sources):
        self.ctx = ctx
        self.img = ctx['img']
        self.sources = sources
        self.memory = {}          # addr -> (size, fp, state, Val | None, init)
        self.objects = []         # (base, init) of constructed objects in .data
        self.defined = {}         # addr -> init that defines it in the C++
        self.headers = set()      # C++ headers the computed definitions need
        self.pow_note = False

    def record(self, stores, state, init, val_of=lambda s: s.val):
        for s in stores:
            self.memory[s.addr] = (s.size, s.x87, state, val_of(s) if state == 'const' else None, init)

    def record_addrs(self, addrs, init):
        for a in addrs:
            self.memory[a] = (4, False, 'unknown', None, init)

    def record_object(self, base, init):
        if where(self.img, base) == '.data':
            self.objects.append((base, init))

    def file_backed(self, addr):
        s = self.img.section_of(addr)
        return s is not None and s['name'] in ('.data', '.rdata') and addr < s['init_end']

    def compose(self, addr, size):
        """An integer read wider than the constant stores that cover it (a
        dword over two words), put together little-endian; None otherwise."""
        value = 0
        at = addr
        while at < addr + size:
            m = self.memory.get(at)
            if m is None or m[2] != 'const' or m[1] or m[3].kind != 'int' or at + m[0] > addr + size:
                return None
            value |= (m[3].val & ((1 << (8 * m[0])) - 1)) << (8 * (at - addr))
            at += m[0]
        return vint(value)

    def resolve(self, ast):
        """-> (node, Val or None): the node with reads replaced by what they
        read, and the value when the whole thing is a constant."""
        k = ast[0]
        if k == 'int':
            return ast, vint(ast[1])
        if k == 'fp':
            return ast, vfp(ast[1])
        if k == 'read':
            addr, size, fp = ast[1], ast[2], ast[3]
            m = self.memory.get(addr)
            if m is None:
                for base, init in self.objects:
                    if base <= addr < base + OBJECT_REACH:
                        raise Unresolved('reads 0x%x, possibly a field of the object constructed at 0x%x by 0x%x' % (addr, base, init))
                if self.file_backed(addr):
                    v = Executor(self.img, {}).read_const(addr, size, fp)
                    return ('data', addr, v, fp), v
                raise Unresolved('reads 0x%x, which no earlier initializer stores' % addr)
            msize, mfp, state, val, init = m
            if msize != size or mfp != fp:
                composed = self.compose(addr, size) if not fp else None
                if composed is not None:
                    return ('data', addr, composed, False), composed
                raise Unresolved('reads 0x%x as a %d-byte %s but it was stored as a %d-byte %s' % (
                    addr, size, 'x87 value' if fp else 'integer', msize, 'x87 value' if mfp else 'integer'))
            if state == 'const':
                return ('global', addr, val, fp), val
            if state == 'dyn':
                return ('global', addr, None, fp), None
            raise Unresolved('reads 0x%x, stored by the unconverted initializer 0x%x' % (addr, init))
        if k in ('bin', 'fbin'):
            op = ast[1]
            if k == 'fbin' and op.startswith('c'):
                self.headers.add(FTOL_CXX[1])
            a, va = self.resolve(ast[2])
            b, vb = self.resolve(ast[3])
            if va is not None and vb is not None:
                v = (binop if k == 'bin' else fbinop)(op, va, vb)
                if v.is_const():
                    return (k, op, a, b), v
            return (k, op, a, b), None
        if k == 'i2f':
            a, va = self.resolve(ast[1])
            if va is not None:
                return ('i2f', a), to_fp(va)
            return ('i2f', a), None
        if k == 'neg':
            a, va = self.resolve(ast[1])
            return ('neg', a), (vfp(-va.val) if va is not None and va.kind == 'fp' else None)
        if k == 'fabs':
            a, va = self.resolve(ast[1])
            return ('fabs', a), (vfp(abs(va.val)) if va is not None and va.kind == 'fp' else None)
        if k == 'ftol':
            a, va = self.resolve(ast[1])
            if va is not None and va.kind == 'fp':
                return ('ftol', a), vint(ftol(va.val))
            self.headers.add(FTOL_CXX[1])
            return ('ftol', a), None
        if k == 'f2i':
            raise Unresolved('fistp of a computed value (rounds in the current mode; not modelled)')
        if k == 'pow':
            x, vx = self.resolve(ast[1])
            y, vy = self.resolve(ast[2])
            if vx is not None and vy is not None:
                v = exact_pow(vx, vy)
                if v is not None:
                    return ('fp', v.val), v
            raise Unresolved('_CIpow of operands whose exact result is not certain')
        if k == 'call':
            target, this, args, indirect = ast[1], ast[2], ast[3], ast[4]
            if indirect:
                raise Unresolved('calls the import at 0x%x' % target)
            if target not in CALLABLE:
                raise Unresolved('calls 0x%x %s' % (target, function_label(self.ctx, target)))
            name, header, kinds = CALLABLE[target]
            if target not in self.sources['markers']:
                raise Unresolved('calls %s (0x%x), not converted yet' % (name, target))
            if this is not None:
                raise Unresolved('calls %s with a this pointer' % name)
            if len(args) != len(kinds):
                raise Unresolved('calls %s with %d arguments instead of %d' % (name, len(args), len(kinds)))
            out = []
            for arg, kind in zip(args, kinds):
                node, _ = self.resolve(arg)
                if kind == 'fp' and not is_fp_node(node):
                    raise Unresolved('calls %s with an integer argument' % name)
                out.append(node)
            self.headers.add(header)
            return ('call', name, out), None
        if k == 'stack':
            raise Unresolved('stores a stack address')
        raise Unresolved('depends on %s' % (ast[1] if len(ast) > 1 else k))


def is_fp_node(node):
    k = node[0]
    if k in ('fp', 'fbin', 'i2f', 'neg', 'fabs', 'call'):
        return True
    if k in ('global', 'data'):
        return node[3]
    return False


def describe(node):
    """The resolved expression as text, with the values read from globals."""
    k = node[0]
    if k == 'int':
        return vint(node[1]).render()
    if k == 'fp':
        return repr(node[1])
    if k == 'global':
        return '[0x%x]' % node[1] + ('=%s' % node[2].render() if node[2] is not None else '')
    if k == 'data':
        return '[0x%x]=%s' % (node[1], node[2].render())
    if k in ('bin', 'fbin'):
        return '(%s %s %s)' % (describe(node[2]), node[1].lstrip('c') if k == 'fbin' else node[1], describe(node[3]))
    if k == 'i2f':
        return '(double)%s' % describe(node[1])
    if k == 'neg':
        return '-%s' % describe(node[1])
    if k == 'fabs':
        return 'fabs(%s)' % describe(node[1])
    if k == 'ftol':
        return 'ftol(%s)' % describe(node[1])
    if k == 'call':
        return '%s(%s)' % (node[1], ', '.join(describe(a) for a in node[2]))
    return '?'


def strip_parens(text):
    if text.startswith('(') and text.endswith(')'):
        depth = 0
        for i, ch in enumerate(text):
            if ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
                if depth == 0 and i != len(text) - 1:
                    return text
        return text[1:-1]
    return text


def cxx(node, idents):
    """The resolved expression as C++: x87 constants as hex-float literals
    (exact), globals by their identifiers, the game's math by its converted
    functions, _ftol by FPU::Ftol."""
    k = node[0]
    if k == 'int':
        return cxx_literal('int', vint(node[1]))[0]
    if k == 'fp':
        return cxx_literal('double', vfp(node[1]))[0]
    if k == 'global':
        return idents[node[1]][0]
    if k == 'data':
        v = node[2]
        return cxx_literal('double' if v.kind == 'fp' else 'int', v)[0]
    if k == 'bin':
        op, a, b = node[1], cxx(node[2], idents), cxx(node[3], idents)
        if op == '>>':
            return 'static_cast<int>(static_cast<unsigned>(%s) >> %s)' % (strip_parens(a), b)
        if op == '>>a':
            op = '>>'
        return '(%s %s %s)' % (a, op, b)
    if k == 'fbin':
        if node[1].startswith('c'):
            fn = {'c+': 'Add', 'c-': 'Subtract', 'c*': 'Multiply', 'c/': 'Divide'}[node[1]]
            return 'FPU::Chop_%s(%s, %s)' % (fn, strip_parens(cxx(node[2], idents)), strip_parens(cxx(node[3], idents)))
        return '(%s %s %s)' % (cxx(node[2], idents), node[1], cxx(node[3], idents))
    if k == 'i2f':
        return 'static_cast<double>(%s)' % strip_parens(cxx(node[1], idents))
    if k == 'neg':
        return '(-%s)' % cxx(node[1], idents)
    if k == 'fabs':
        return 'std::fabs(%s)' % strip_parens(cxx(node[1], idents))
    if k == 'ftol':
        return '%s(%s)' % (FTOL_CXX[0], strip_parens(cxx(node[1], idents)))
    if k == 'call':
        return '%s(%s)' % (node[1], ', '.join(strip_parens(cxx(a, idents)) for a in node[2]))
    raise ValueError(node)


def node_globals(node, out):
    if node[0] == 'global':
        out.add(node[1])
    elif node[0] in ('bin', 'fbin'):
        node_globals(node[2], out)
        node_globals(node[3], out)
    elif node[0] in ('i2f', 'neg', 'fabs', 'ftol'):
        node_globals(node[1], out)
    elif node[0] == 'call':
        for a in node[2]:
            node_globals(a, out)
    return out


def resolve_others(ctx, targets, insns_of, pseudo_of, infos, rows_of, sources):
    """The pass over the 'other' initializers: the ones whose every store is,
    after following the globals they read, a constant become 'constant'
    rows; the ones that need the game's converted math at startup become
    'computed' rows (a dynamic initializer each); the rest keep their notes
    plus the reason. Returns the resolver (its headers and definitions)."""
    res = Resolver(ctx, sources)
    yrpp = ctx['yrpp']
    for a in targets:
        info = infos[a]
        kind = info['kind']
        if kind == 'constant':
            res.record(info['stores'], 'const', a)
            for s in info['stores']:
                res.defined.setdefault(s.addr, a)
            continue
        if kind == 'constructor':
            res.record(info['stores'], 'unknown', a)
            res.record_object(info['ctor']['base'], a)
            continue
        if kind != 'other':
            continue
        ps = pseudo_of(a)
        if not info['followed']:
            if ps:
                res.record_addrs(ps[1], a)
            continue
        stores = info['stores']
        reason = None
        if not stores:
            reason = 'no store'
        elif info['dtor'] is not None:
            reason = 'registers a destructor (an object, not a value)'
        else:
            for c in info['plain_calls']:
                if c.indirect or c.target not in CALLABLE and c.target not in (FTOL, CIPOW):
                    reason = 'calls 0x%x %s' % (c.target, function_label(ctx, c.target))
                    break
        resolved = []
        if reason is None:
            stores = coalesce_double_copies(stores, res)
            try:
                for s in sorted(stores, key=lambda s: (s.insn.addr, s.addr)):
                    if s.addr in res.defined:
                        raise Unresolved('0x%x is already defined by initializer 0x%x' % (s.addr, res.defined[s.addr]))
                    node, val = res.resolve(s.val.ast)
                    resolved.append((s, node, val))
            except Unresolved as e:
                reason = str(e)
        if reason is not None:
            res.record(stores, 'unknown', a)
            info['reason'] = reason
            for r in rows_of[a]:
                r.notes = ('; '.join([r.notes, 'not generated: ' + reason]) if r.notes else 'not generated: ' + reason)
            continue
        if all(val is not None for _, _, val in resolved):
            folded = [Store(s.addr, s.size, val, s.insn, s.x87) for s, _, val in resolved]
            origin = {s.addr: 'from ' + describe(node) for s, node, _ in resolved}
            new_rows = constant_rows(ctx, a, folded, insns_of(a), ps, [])
            for r in new_rows:
                r.notes = '; '.join(filter(None, [r.notes, origin[int(r.glob, 16)]]))
            rows_of[a] = new_rows
            info['kind'] = 'constant'
            info['folded'] = True
            info['stores'] = folded
            res.record(folded, 'const', a)
            for s in folded:
                res.defined.setdefault(s.addr, a)
            continue
        new_rows = []
        for s, node, val in sorted(resolved, key=lambda t: (t[0].addr, t[0].insn.addr)):
            t, tnote = guess_type(s, yrpp.get(s.addr))
            notes = []
            if tnote:
                notes.append(tnote)
            reads = sorted(node_globals(node, set()))
            if reads:
                notes.append('reads ' + ' '.join('0x%x' % d for d in reads))
            calls = sorted({c.target for c in info['plain_calls']})
            if calls:
                notes.append('calls ' + ', '.join('0x%x %s' % (c, function_label(ctx, c)) for c in calls))
            if info.get('xcheck'):
                notes.append(info['xcheck'])
            new_rows.append(Row(a, 'computed', '0x%x' % s.addr, t, describe(node), '', '; '.join(notes)))
        info['computed'] = [(s, node) for s, node, _ in resolved]
        info['kind'] = 'computed'
        rows_of[a] = new_rows
        res.record(stores, 'dyn', a)
        for s in stores:
            res.defined.setdefault(s.addr, a)
    return res


def coalesce_double_copies(stores, resolver):
    """Two dword stores that copy the halves of one double global into two
    adjacent dwords (`mov eax,[g]; mov ecx,[g+4]; mov [d],eax; mov [d+4],ecx`:
    how MSVC copies a double without the x87) become one 8-byte store."""
    by_addr = {s.addr: s for s in stores}
    out = []
    skip = set()
    for s in sorted(stores, key=lambda s: s.addr):
        if id(s) in skip:
            continue
        hi = by_addr.get(s.addr + 4)
        a = s.val.ast
        if (hi is not None and s.size == 4 and hi.size == 4 and not s.x87 and not hi.x87
                and a[0] == 'read' and hi.val.ast[0] == 'read' and a[2] == 4 and hi.val.ast[2] == 4
                and not a[3] and not hi.val.ast[3] and hi.val.ast[1] == a[1] + 4):
            m = resolver.memory.get(a[1])
            if m is not None and m[0] == 8 and m[1]:
                out.append(Store(s.addr, 8, vread(a[1], 8, True), s.insn, True))
                skip.add(id(hi))
                continue
        out.append(s)
    return out


def cstring_at(ctx, value, resolver):
    """The text a constructor argument points at: a NUL-terminated printable
    string in .rdata or in the file-backed .data that no earlier initializer
    wrote into; None otherwise."""
    img = ctx['img']
    if value < IMAGE_LO or where(img, value) not in ('.rdata', '.data'):
        return None
    raw = img.cstring(value, 512)
    if raw is None or not all(32 <= b < 127 for b in raw):
        return None
    if where(img, value) == '.data':
        for addr in resolver.memory:
            if value <= addr <= value + len(raw):
                return None
    return raw.decode('latin1')


def c_string_literal(text):
    out = '"'
    for ch in text:
        if ch == '"':
            out += '\\"'
        elif ch == '\\':
            out += '\\\\'
        elif ch == '?':
            out += '\\?'
        else:
            out += ch
    return out + '"'


def plan_constructed(ctx, targets, infos, rows_of, sources, resolver):
    """Decides for each constructed global whether its C++ definition can be
    generated: the constructor must be the object's own (not a base's or a
    member's), converted (marker under src/), on a class defined under src/
    (its header is included), with arguments that are integers or string
    literals; an inlined DynamicVectorClass<T> must store exactly the default
    constructor's fields and T must be a scalar or a pointer to a class
    defined at namespace scope under src/ (forward-declared, so that the
    generated files depend on no game header). A global that some header or
    source already mentions by address is not redefined, unless a source
    refers to the generated object itself (InitialValues::<its name>). Returns
    {init: plan} for the ones generated; every row gets a note either way."""
    img = ctx['img']
    classes, markers, mentions = sources['classes'], sources['markers'], sources['mentions']
    plans = {}
    for a in targets:
        info = infos[a]
        if info['kind'] != 'constructor':
            continue
        ctor = info['ctor']
        base = ctor['base']
        row = rows_of[a][0]
        plan = None
        reason = None
        yrpp_name = ctx['names'].get(base)
        if yrpp_name and '(' not in yrpp_name:
            bound = identifier(yrpp_name) in sources['uses']
        else:
            bound = 'g_%x' % base in sources['uses']
        if base in mentions and not bound:
            reason = 'declared in %s; not redefined (wire the constructor there)' % ', '.join(mentions[base])
        elif ctor['target'] is not None:
            name = ctor['name']
            if ctor['this_off'] != 0 or ctor['stores']:
                reason = 'the constructor builds a base or member of the object; the object\'s own constructor is inlined'
            elif ctor['calls'] != 1 or ctor['value_calls']:
                reason = 'more than the one constructor call'
            elif ctor['named'] is not True:
                reason = 'the constructor is not named (FUN_)'
            elif ctor['target'] not in markers:
                reason = 'constructor 0x%x %s not converted' % (ctor['target'], short_name(name))
            else:
                cls = short_name(name).rsplit('::', 1)[0]
                header = classes.get(cls, (None, None))[0]
                if header is None:
                    reason = 'class %s not defined under src/' % cls
                else:
                    args = []
                    for v in ctor['args']:
                        if v.kind == 'int':
                            text = cstring_at(ctx, v.val, resolver)
                            if text is not None:
                                args.append(c_string_literal(text))
                            elif v.val >= IMAGE_LO and where(img, v.val) != 'outside':
                                reason = 'argument 0x%x points into the image (%s)' % (v.val, where(img, v.val))
                                break
                            else:
                                args.append(str(as_signed(v.val)))
                        else:
                            reason = 'argument %s is not a constant' % v.render()
                            break
                    if reason is None:
                        plan = {'type': cls, 'args': args, 'headers': {header}, 'forward': None,
                                'desc': '%s(%s)' % (short_name(name), ', '.join(args))}
        else:
            m = re.match(r'^DynamicVectorClass<(.+)>$', ctor['rtti'] or '')
            if not m:
                reason = 'inlined constructor of %s' % (ctor['rtti'] or ctor['yrpp'] or 'an unnamed class')
            elif len(ctor['vtables']) != 1 or ctor['vtables'][0][0] != 0:
                reason = 'vtables stored at %s' % ' '.join('+0x%x' % off for off, _ in ctor['vtables'])
            elif 'DynamicVectorClass' not in classes:
                reason = 'DynamicVectorClass not defined under src/'
            else:
                element = normalize_type(m.group(1))
                declared = ctor['yrpp']
                if declared and type_key(declared) != type_key('DynamicVectorClass<%s>' % element):
                    reason = 'YRpp declares it a %s (the vtable is DynamicVectorClass<%s>\'s)' % (declared, element)
                else:
                    fields = {s.addr - base: (s.size, s.val.val if s.val.kind == 'int' else None) for s in ctor['stores']}
                    fields.pop(0, None)                     # the vtable
                    expected = {4: (4, 0), 8: (4, 0), 0xc: (1, 1), 0xd: (1, 0), 0x10: (4, 0), 0x14: (4, 10)}
                    if fields != expected:
                        reason = 'fields differ from the default constructor\'s: %s' % ' '.join(
                            '+0x%x=%s' % (off, v[1]) for off, v in sorted(fields.items()))
                    else:
                        headers = {classes['DynamicVectorClass'][0]}
                        forward = None
                        core = re.sub(r'\s*\*+$', '', element)
                        core = re.sub(r'\bconst\b', '', core).strip()
                        words = core.split()
                        if words and all(w in SCALAR_ELEMENTS for w in words):
                            pass
                        elif not element.endswith('*'):
                            reason = 'element %s is held by value and needs its complete type (game headers are not included here)' % core
                        elif '::' in core or '<' in core:
                            reason = 'element class %s is nested or a template; a forward declaration cannot name it' % core
                        elif core in classes:
                            forward = (classes[core][1], core)
                        else:
                            reason = 'element class %s not defined under src/' % core
                        if reason is None:
                            plan = {'type': 'DynamicVectorClass<%s>' % element, 'args': [], 'headers': headers,
                                    'forward': forward, 'desc': 'DynamicVectorClass<%s>()' % element}
        if plan is not None:
            plan['base'] = base
            plans[a] = plan
            row.notes = '; '.join(filter(None, [row.notes, 'defined in initialvalues.cpp']))
        else:
            info['reason'] = reason
            row.notes = '; '.join(filter(None, [row.notes, 'not generated: ' + reason]))
    return plans


def normalize_type(text):
    """`X const*` and `X const *` and `const X *` spelled one way."""
    t = re.sub(r'\s+', ' ', text.strip())
    t = re.sub(r'\s*\*', ' *', t)
    t = re.sub(r'\s*<\s*', '<', t)
    t = re.sub(r'\s*>', '>', t)
    t = re.sub(r'^const (\w+)', r'\1 const', t)
    t = re.sub(r'<const (\w+)', r'<\1 const', t)
    return t.strip()


WINDOWS_TYPES = {'ULONG': 'unsigned long', 'DWORD': 'unsigned long', 'UINT': 'unsigned int',
                 'WORD': 'unsigned short', 'BYTE': 'unsigned char', 'BOOL': 'int', 'LONG': 'long'}


def type_key(text):
    """The type for comparing YRpp's declaration with the RTTI name: spacing
    and const (YRpp leaves it out) and Windows' typedefs do not count."""
    t = normalize_type(text)
    t = re.sub(r'\bconst\b', '', t)
    t = re.sub(r'\b(%s)\b' % '|'.join(WINDOWS_TYPES), lambda m: WINDOWS_TYPES[m.group(1)], t)
    return re.sub(r'\s+', '', t)


# ---------------------------------------------------------------- output

def write_tsv(path, rows):
    with open(path, 'w') as f:
        f.write('initializer\tkind\tglobal\ttype\tvalue\tname\tnotes\n')
        for r in rows:
            f.write('\t'.join(['0x%x' % r.init, r.kind, r.glob, r.type, r.value, r.name, r.notes]) + '\n')


def pick_names(rows, names, plans):
    """C++ identifier per generated global (constant, computed, constructed):
    YRpp's name when exact, else g_<addr>."""
    used = {}
    out = {}
    wanted = []
    for r in rows:
        if r.kind in ('constant', 'computed'):
            wanted.append(int(r.glob, 16))
    for a in sorted(plans):
        wanted.append(plans[a]['base'])
    for a in wanted:
        if a in out:
            continue
        name = names.get(a)
        if name and '(' not in name:
            ident = identifier(name)
            source = name
        else:
            ident = 'g_%x' % a
            source = ''
        if ident in used and used[ident] != a:
            ident = '%s_%x' % (ident, a)
        used[ident] = a
        out[a] = (ident, source)
    return out


HEADER_NOTE = '''\
// Generated by tools/initializers.py from re/gamemd-spawn.exe, ledger/vtables.tsv
// (the .CRT$XCU list at 0x812004), ledger/names.tsv, re/decomp and the C++ under
// src/ (which constructors and math functions are converted, which globals are
// declared already); do not edit. Regenerate with:  tools/initializers.py
//
// The C runtime runs the executable's %d static initializers before WinMain;
// each stores the initial value of one global object. The %d that store only
// constants (after following the globals they read) are converted here as the
// values themselves: one constant per global, named from YRpp (ledger/names.tsv)
// when it names the address, else g_<address>. The %d that need the game's own
// math at startup (its table-driven sqrt, tan, atan, sin, cos, and _ftol) are
// defined in initialvalues.cpp in the executable's order, as are the %d globals
// whose constructor is converted; both are declared below. The initializer's
// marker is on each definition, so tools/ledger.py counts it as converted; the
// comment before it gives the global's address, the value and where it came from.
// ledger/initializers.tsv lists every initializer, including the ones not
// generated, with its notes.
'''


def write_sources(out_dir, rows, idents, counts, targets, infos, plans, resolver, sources, ctx):
    os.makedirs(out_dir, exist_ok=True)
    mentions = sources['mentions']
    consts = [r for r in rows if r.kind == 'constant']
    by_global = OrderedDict()
    for r in consts:
        by_global.setdefault(int(r.glob, 16), []).append(r)
    n_total = sum(counts.values())
    note = HEADER_NOTE % (n_total, counts['constant'], counts['computed'], len(plans))
    includes = set()
    forwards = set()
    for p in plans.values():
        includes |= p['headers']
        if p.get('forward'):
            forwards.add(p['forward'])
    header = ['#pragma once', note, '#include <limits>']
    for h in sorted(includes):
        header.append('#include "%s"' % h)
    if forwards:
        header += ['', '// The element classes of the constructed vectors (pointers only, so a',
                   '// declaration is enough; their headers are not pulled in here).']
        for kind, name in sorted(forwards, key=lambda f: f[1]):
            header.append('%s %s;' % (kind, name))
    header += ['', 'namespace InitialValues {', '']
    for a in sorted(by_global):
        rs = by_global[a]
        r = rs[-1]                     # the last initializer to run decides
        ident, source = idents[a]
        comment = '0x%x' % a
        if source:
            comment += ' %s' % source
        if r.type in ('double', 'float', 'long double'):
            comment += ' = %s' % r.value
        notes = [n for n in r.notes.split('; ') if n and not n.startswith('one of ')]
        if a in mentions:
            notes.append('also declared in ' + ', '.join(mentions[a]))
        if notes:
            comment += ': ' + '; '.join(notes)
        if len(rs) > 1:
            comment += '; also stored by ' + ' '.join('0x%x' % x.init for x in rs[:-1])
        header.append('// %s' % comment)
        header.append('inline constexpr %s %s = %s; // gamemd 0x%x' % (r.type, ident, r.name, r.init))

    computed = [a for a in targets if infos[a]['kind'] == 'computed']
    row_index = {(r.init, int(r.glob, 16)): r for r in rows if r.kind == 'computed'}
    if computed:
        header += ['',
                   '// Values computed at startup by %d initializers (%d globals), defined in' % (len(computed), sum(len(infos[a]['computed']) for a in computed)),
                   '// initialvalues.cpp in the executable\'s order. Each comment gives the',
                   '// expression as the instructions compute it, with the values of the globals',
                   '// it reads when they are constants.']
        for a in computed:
            for s, node in infos[a]['computed']:
                row = row_index[(a, s.addr)]
                ident, source = idents[s.addr]
                comment = '0x%x%s = %s (0x%x)' % (s.addr, ' %s' % source if source else '', describe(node), a)
                if s.addr in mentions:
                    comment += '; also declared in ' + ', '.join(mentions[s.addr])
                header.append('// %s' % comment)
                header.append('extern %s %s;' % (row.type, ident))
    if plans:
        header += ['',
                   '// Globals constructed by their class\'s (converted) constructor, %d of the %d;' % (len(plans), counts['constructor']),
                   '// defined in initialvalues.cpp in the executable\'s order. The rest are listed',
                   '// there as a comment table.']
        for a in targets:
            if a in plans:
                p = plans[a]
                ident, source = idents[p['base']]
                header.append('// 0x%x%s: %s (0x%x)' % (p['base'], ' %s' % source if source else '', p['desc'], a))
                header.append('extern %s %s;' % (p['type'], ident))
    header += ['', '} // namespace InitialValues', '']
    with open(os.path.join(out_dir, 'initialvalues.h'), 'w') as f:
        f.write('\n'.join(header))

    cpp = [note, '#include "game/initialvalues.h"', '']
    for h in sorted(resolver.headers):
        cpp.append('#include "%s"' % h)
    if resolver.headers:
        cpp.append('')
    if any(needs_cmath(node) for a in computed for _, node in infos[a]['computed']):
        cpp += ['#include <cmath>', '']
    cpp += ['namespace InitialValues {', '',
            '// Dynamic initializers, in the order of the executable\'s table (the C++',
            '// initializes the objects of one translation unit in definition order, and',
            '// destroys them in reverse, which is what the executable\'s atexit calls do).',
            '// x87 constants are hex-float literals, so the compiler cannot change them;',
            '// the comment gives the decimal value.']
    exit_marked = set()
    for a in targets:
        if a in plans:
            p = plans[a]
            ident, source = idents[p['base']]
            cpp.append('')
            cpp.append('// 0x%x%s: %s' % (p['base'], ' %s' % source if source else '', p['desc']))
            cpp.append('// gamemd 0x%x' % a)
            # The exit routine the initializer registers with atexit
            # (`mov ecx, global; jmp destructor`): the C++ static's own
            # destruction is its conversion, so it takes its marker here.
            dtor = infos[a].get('dtor')
            fn = ctx['functions'].get(dtor) if dtor is not None else None
            o = ctx['img'].offset(dtor) if fn else None
            d = ctx['img'].data
            # The `mov ecx, global` may follow a guard bit (a once-only
            # destructor); an inline destructor (a vector's) instead stores
            # the vtable into the global first: `mov dword ptr [global], vtable`.
            if (o is not None and dtor not in exit_marked
                    and (fn[2] == 'pseudocode' or fn[3] == 'src/game/initialvalues.cpp')
                    and (any(d[o + i + 5] in (0xE8, 0xE9) for i in range(fn[0] - 5)
                             if d[o + i] == 0xB9 and struct.unpack_from('<I', d, o + i + 1)[0] == p['base'])
                         or b'\xC7\x05' + struct.pack('<I', p['base']) in d[o:o + fn[0]])):
                exit_marked.add(dtor)
                cpp.append('// gamemd 0x%x %s exit routine (?)' % (dtor, source or ident))
            cpp.append('%s %s%s;' % (p['type'], ident, '(%s)' % ', '.join(p['args']) if p['args'] else ''))
        elif infos[a]['kind'] == 'computed':
            cpp.append('')
            for s, node in infos[a]['computed']:
                ident, source = idents[s.addr]
                cpp.append('// 0x%x%s = %s' % (s.addr, ' %s' % source if source else '', describe(node)))
            cpp.append('// gamemd 0x%x' % a)
            for s, node in infos[a]['computed']:
                row = row_index[(a, s.addr)]
                ident, _ = idents[s.addr]
                expr = strip_parens(cxx(node, idents))
                if row.type not in ('int', 'double'):
                    expr = 'static_cast<%s>(%s)' % (row.type, expr)
                cpp.append('%s %s = %s;' % (row.type, ident, expr))
    cpp += ['', '} // namespace InitialValues']

    ctors = [r for r in rows if r.kind == 'constructor' and r.init not in plans]
    cpp += ['',
            '// Globals constructed by their class\'s constructor that are not defined above',
            '// (%d of %d initializers): the constructor is not converted, is a base or' % (len(ctors), counts['constructor']),
            '// member constructor (the object\'s own is inlined), takes a pointer, or the',
            '// global is declared by its owner already (wire the constructor there). "inline"',
            '// means the compiler inlined the constructor: the class is read from the vtable',
            '// pointer the initializer stores (RTTI name), the fields from its stores; field',
            '// offsets are from the global\'s address, a suffix b/w/q marks a byte/word/qword.',
            '//',
            '// global      class                                     constructor (arguments) | notes']
    for r in sorted(ctors, key=lambda r: (int(r.glob, 16), r.init)):
        line = '// %-11s %-41s %s | initializer 0x%x' % (r.glob, r.type or '?', r.value, r.init)
        if r.notes:
            line += '; ' + r.notes
        cpp.append(line)
    empties = [r for r in rows if r.kind == 'empty']
    if empties:
        cpp += ['',
                '// Initializers that are a lone ret (nothing to convert; marked so the ledger',
                '// does not list them as pending):']
        for r in empties:
            cpp.append('// gamemd 0x%x' % r.init)
    others = Counter(r.init for r in rows if r.kind == 'other')
    cpp += ['',
            '// %d initializers are not generated: they store the system clock or the' % len(others),
            '// results of unconverted functions, build timer objects or arrays in loops',
            '// (rep stos), or read globals that no earlier initializer wrote.',
            '// ledger/initializers.tsv records each with the expression read from its',
            '// instructions and the reason. They are converted by hand with the class or',
            '// module that owns the global.',
            '']
    with open(os.path.join(out_dir, 'initialvalues.cpp'), 'w') as f:
        f.write('\n'.join(cpp))


def needs_cmath(node):
    k = node[0]
    if k == 'fabs':
        return True
    if k in ('bin', 'fbin'):
        return needs_cmath(node[2]) or needs_cmath(node[3])
    if k in ('i2f', 'neg', 'ftol'):
        return needs_cmath(node[1])
    if k == 'call':
        return any(needs_cmath(a) for a in node[2])
    return False


def write_md(path, rows, counts, infos, ctx, idents, oddities, exe, plans, sources):
    functions, names = ctx['functions'], ctx['names']
    mentions = sources['mentions']
    consts = [r for r in rows if r.kind == 'constant']
    globals_valued = {int(r.glob, 16) for r in consts}
    named = sum(1 for a, (ident, src) in idents.items() if src)
    ctor_counter = Counter()
    for r in rows:
        if r.kind == 'constructor':
            if r.value.startswith('inline'):
                ctor_counter['inline %s' % (r.type or '(no vtable)')] += 1
            else:
                ctor_counter[r.value.split('(')[0]] += 1
    types = Counter(r.type for r in consts)
    with open(path, 'w') as f:
        w = f.write
        w('# Static initializers\n\n')
        w('Generated by `tools/initializers.py` from `%s` and the C++ under `src/`; do not edit. '
          '`ledger/initializers.tsv` has one row per initializer and global; '
          '`src/game/initialvalues.h` holds the constants and declares the rest, `src/game/initialvalues.cpp` '
          'defines the computed values and the constructed globals in the executable\'s order and lists '
          'the constructed globals it cannot define yet.\n\n' % os.path.relpath(exe, ROOT))
        w('The `.CRT$XCU` list at 0x812004 holds %d function pointers, run in order by the '
          'C runtime before `WinMain`. Each is the dynamic initializer of one global object. '
          'The disassembly (objdump) is the evidence: the pseudocode folds `fld c1; fmul c2` '
          'into one literal and drops the `this` register of a constructor call. Values are '
          'computed in IEEE double: the CRT runs the initializers under its default control '
          'word (53-bit precision, round to nearest; `_controlfp` to chop mode comes later, '
          'in `WinMain`). A read of another global is followed through the table: the value '
          'the last earlier initializer stored there, or the file\'s bytes for a `.data` global '
          'nothing stored yet.\n\n' % sum(counts.values()))
        w('## Counts\n\n| Kind | Initializers | Rows | Generated as |\n|---|---:|---:|---|\n')
        what = {'constant': '`inline constexpr` in initialvalues.h',
                'computed': 'dynamic initializers in initialvalues.cpp (the game\'s math at startup)',
                'constructor': '%d defined in initialvalues.cpp, %d listed there as a comment table' % (len(plans), counts['constructor'] - len(plans)),
                'other': 'not generated (notes in the TSV)',
                'empty': 'a marker each (nothing to convert)'}
        for k in ('constant', 'computed', 'constructor', 'other', 'empty'):
            w('| %s | %d | %d | %s |\n' % (k, counts[k], sum(1 for r in rows if r.kind == k), what[k]))
        w('| **total** | **%d** | **%d** | |\n\n' % (sum(counts.values()), len(rows)))
        computed_globals = {int(r.glob, 16) for r in rows if r.kind == 'computed'}
        constructed_globals = {p['base'] for p in plans.values()}
        w('Globals that got a constant: %d (%d named from YRpp); computed at startup: %d (%d named); constructed: %d (%d named). ' % (
            len(globals_valued), sum(1 for a in globals_valued if idents[a][1]),
            len(computed_globals), sum(1 for a in computed_globals if idents[a][1]),
            len(constructed_globals), sum(1 for a in constructed_globals if idents[a][1])))
        w('Constant initializers storing to more than one global: %d (the largest %d stores).\n\n' % (
            oddities['multi'], oddities['multi_max']))
        w('Types of the constants: %s.\n\n' % ', '.join('%s %d' % (t, n) for t, n in sorted(types.items(), key=lambda kv: (-kv[1], kv[0]))))
        w('## Computed values\n\n')
        shapes = Counter()
        for r in rows:
            if r.kind == 'computed':
                shapes[re.sub(r'0x[0-9a-f]+', 'A', re.sub(r'=[-0-9.e+]+', '', r.value))] += 1
        w('The %d computed globals by the shape of their expression (`[A]` a global read):\n\n| Expression | Globals |\n|---|---:|\n' % len(computed_globals))
        for shape, n in shapes.most_common(20):
            w('| `%s` | %d |\n' % (shape.replace('|', '\\|'), n))
        w('\n## Constructed globals defined\n\n| Constructor | Globals |\n|---|---:|\n')
        defined = Counter(re.sub(r'\(.*$', '', p['desc']) for p in plans.values())
        for name, n in defined.most_common():
            w('| `%s` | %d |\n' % (name, n))
        w('\n## Constructed globals not defined, by reason\n\n| Reason | Globals |\n|---|---:|\n')
        reasons = Counter()
        for a, info in infos.items():
            if info['kind'] == 'constructor' and a not in plans:
                reasons[re.sub(r'0x[0-9a-f]+', 'A', re.sub(r'declared in .*', 'declared in src/ already', info.get('reason', '?')))] += 1
        for reason, n in reasons.most_common():
            w('| %s | %d |\n' % (reason.replace('|', '\\|'), n))
        w('\n## Globals declared under src/ already\n\n')
        collided_ctors = [(infos[a]['ctor']['base'], a) for a in infos if infos[a]['kind'] == 'constructor' and infos[a]['ctor']['base'] in mentions]
        w('%d constructed globals are mentioned by address in a header or source under `src/` and are not redefined; '
          'their owner wires the constructor (the TSV names the files). ' % len(collided_ctors))
        collided_values = sorted({int(r.glob, 16) for r in rows if r.kind in ('constant', 'computed') and int(r.glob, 16) in mentions})
        w('%d constant or computed globals are also mentioned there; their values are generated regardless '
          '(a value, not an object) and the header notes the files:\n\n' % len(collided_values))
        for g in collided_values:
            kinds = sorted({r.kind for r in rows if r.kind in ('constant', 'computed') and int(r.glob, 16) == g})
            w('- 0x%x (%s%s): %s\n' % (g, '/'.join(kinds), ' %s' % names[g] if g in names else '', ', '.join(mentions[g])))
        w('\n## The 20 most common constructors\n\n| Constructor | Globals |\n|---|---:|\n')
        for name, n in ctor_counter.most_common(20):
            w('| `%s` | %d |\n' % (name, n))
        w('\n## Oddities\n\n')
        for line in oddities['lines']:
            w('- %s\n' % line)
        w('\n## Other initializers by the reason they are not generated\n\n')
        w('The TSV holds each store\'s expression and the reason.\n\n')
        w('| Reason | Initializers |\n|---|---:|\n')
        shapes = Counter()
        for init, info in infos.items():
            if info['kind'] != 'other':
                continue
            reason = info.get('reason', '(unknown)')
            reason = re.sub(r'0x[0-9a-f]+', 'A', re.sub(r';.*$', '', reason))
            shapes[reason] += 1
        for key, n in shapes.most_common(60):
            w('| %s | %d |\n' % (key.replace('|', '\\|'), n))


# ------------------------------------------------------------------ main

def main(argv):
    exe = DEFAULT_EXE
    out_dir = DEFAULT_OUT
    prog = DEFAULT_OBJDUMP
    jobs = os.cpu_count() or 4
    yrpp_path = YRPP
    args = argv[1:]
    while args:
        a = args.pop(0)
        if a == '--out':
            out_dir = args.pop(0)
        elif a == '--exe':
            exe = args.pop(0)
        elif a == '--objdump':
            prog = args.pop(0)
        elif a == '--jobs':
            jobs = int(args.pop(0))
        elif a == '--yrpp':
            yrpp_path = args.pop(0)
        else:
            sys.exit('usage: initializers.py [--out DIR] [--exe FILE] [--objdump PROG] [--jobs N] [--yrpp DIR]')
    if not os.path.exists(exe):
        sys.exit('no %s: copy the executable there first (README)' % os.path.relpath(exe, ROOT))

    img = Image(exe)
    targets = load_table(img)
    functions = load_functions()
    ranges = load_ranges(targets)
    names = load_names()
    yrpp = load_yrpp_types(yrpp_path)
    # The callee names the executor uses for signatures and labels: YRpp's,
    # else the name a conversion gave the function (ledger/functions.tsv).
    callee_names = {a: f[1] for a, f in functions.items() if not f[1].startswith(('FUN_', 'thunk_'))}
    callee_names.update(names)
    sources = scan_sources(os.path.join(ROOT, 'src'))
    ctx = {'img': img, 'names': names, 'functions': functions, 'vtables': Vtables(img), 'yrpp': yrpp,
           'callee_names': callee_names}

    def fn_ranges(a):
        if a in ranges:
            return ranges[a]
        size = functions.get(a, (16,))[0]
        return [(a, a + size)]

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        disasm = dict(zip(targets, pool.map(lambda a: objdump(prog, exe, fn_ranges(a)), targets)))

    pseudo = {a: pseudocode(a) for a in targets}
    rows_of = OrderedDict()
    infos = OrderedDict()
    CHOP['on'] = False
    for a in targets:
        kind, rs, info = classify(ctx, a, disasm[a], pseudo[a])
        info['kind'] = kind
        if kind == 'other' and rs and rs[0].notes.startswith('unsupported'):
            info['reason'] = rs[0].notes.split(';')[0]
        rows_of[a] = rs
        infos[a] = info

    resolver = resolve_others(ctx, targets, lambda a: disasm[a], lambda a: pseudo[a], infos, rows_of, sources)
    plans = plan_constructed(ctx, targets, infos, rows_of, sources, resolver)
    rows = []
    counts = Counter()
    for a in targets:
        counts[infos[a]['kind']] += 1
        rows.extend(rows_of[a])

    # Oddities
    odd = {'lines': []}
    multi = [a for a, info in infos.items() if info['kind'] == 'constant' and len(info['stores']) > 1]
    odd['multi'] = len(multi)
    odd['multi_max'] = max((len(infos[a]['stores']) for a in multi), default=0)
    stored_by = defaultdict(list)
    for r in rows:
        if r.kind == 'constant':
            stored_by[int(r.glob, 16)].append(r.init)
    twice = {g: inits for g, inits in stored_by.items() if len(unique(inits)) > 1}
    if twice:
        odd['lines'].append('%d globals are stored by more than one constant initializer (the last in table order decides the value in the header): %s' % (
            len(twice), ', '.join('0x%x (%s)' % (g, ' '.join('0x%x' % i for i in unique(inits))) for g, inits in sorted(twice.items())[:10])))
    else:
        odd['lines'].append('No global is stored by two constant initializers.')
    same = Counter()
    for a, info in infos.items():
        if info['kind'] == 'constant':
            seen = Counter(s.addr for s in info['stores'])
            if any(n > 1 for n in seen.values()):
                same[a] += 1
    if same:
        odd['lines'].append('%d constant initializers store twice to the same address (the later store wins; both rows are in the TSV).' % len(same))
    folded = [a for a, info in infos.items() if info.get('folded')]
    odd['lines'].append('%d initializers that read other globals fold to constants once those globals\' values are followed through the table (%s; noted `from ...` in the TSV).' % (
        len(folded), ' '.join('0x%x' % a for a in folded)))
    non_const = [r for r in rows if r.kind == 'other' and r.glob and r.value and not r.notes.startswith('unsupported')]
    odd['lines'].append('%d stores in %d initializers are neither constants nor computable from the converted math (the clock, unconverted functions, timer objects, fields of constructed objects); their expressions are in the TSV.' % (
        len(non_const), len({r.init for r in non_const})))
    unsupported = Counter(r.notes.split(';')[0] for r in rows if r.kind == 'other' and r.notes.startswith('unsupported'))
    if unsupported:
        odd['lines'].append('%d initializers the executor could not follow (loops over arrays, rep stos): %s.' % (
            sum(unsupported.values()), '; '.join('%s (%d)' % (k, n) for k, n in unsupported.most_common(8))))
    dtors = [info['dtor'] for info in infos.values() if info.get('dtor') is not None]
    missing_dtors = sorted({d for d in dtors if d not in functions})
    odd['lines'].append('%d initializers register a destructor with atexit; %d distinct destructor stubs, %d of them are no function in the ledger (Ghidra made labels of them; a seeded pass can add them). A constructed global defined in C++ gets its destructor run at exit by the language.' % (
        len(dtors), len(set(dtors)), len(missing_dtors)))
    one_slot = sum(1 for r in rows if r.kind == 'constructor' and '1-slot vtable' in r.type + r.notes)
    if one_slot:
        odd['lines'].append('%d constructed globals use a 1-slot vtable that tools/vtables.py does not list (it needs runs of two pointers); the class name is read from its RTTI locator here.' % one_slot)
    xchecks = sum(1 for r in rows if 'pseudocode' in r.notes and r.kind != 'other')
    odd['lines'].append('%d rows where the pseudocode\'s stored addresses differ from the disassembly\'s (noted in the TSV).' % xchecks)
    ghidra_diff = sum(1 for r in rows if 'Ghidra folded' in r.notes)
    odd['lines'].append('%d double constants where Ghidra\'s folded literal differs from the value computed here.' % ghidra_diff)
    floaty = sum(1 for r in rows if 'bits read as float' in r.notes)
    odd['lines'].append('%d 4-byte integer constants whose bits also read as a plausible float (noted; typed int unless YRpp says float).' % floaty)
    in_data = sum(1 for r in rows if r.kind == 'constant' and 'global in .data' in r.notes)
    odd['lines'].append('%d constants overwrite a global that has file-backed bytes in .data (the rest are in .bss).' % in_data)
    yr_types = sum(1 for r in rows if r.kind == 'constant' and 'type from YRpp' in r.notes)
    yr_decl = sum(1 for r in rows if r.kind == 'constant' and 'YRpp declares' in r.notes)
    odd['lines'].append('%d constants typed from YRpp\'s declaration; %d where YRpp declares a non-scalar or different-size type (kept the store width, noted).' % (yr_types, yr_decl))
    odd['lines'].append('%d initializers are a lone ret; they carry a marker in initialvalues.cpp (nothing to convert).' % counts['empty'])
    odd['lines'].append('The computed values call %s; %d of them reach a global declared under src/ already (the header notes it).' % (
        ', '.join(sorted({c for a in infos if infos[a]['kind'] == 'computed' for c in {CALLABLE[x.target][0] if x.target in CALLABLE else FTOL_CXX[0] for x in infos[a]['plain_calls']}})) or 'nothing',
        sum(1 for r in rows if r.kind == 'computed' and int(r.glob, 16) in sources['mentions'])))

    idents = pick_names(rows, names, plans)
    # The TSV's name column: the C++ a computed or constructed global is
    # defined with (constants have their literal there already).
    for a in targets:
        if infos[a]['kind'] == 'computed':
            exprs = {s.addr: strip_parens(cxx(node, idents)) for s, node in infos[a]['computed']}
            for r in rows_of[a]:
                r.name = '%s = %s' % (idents[int(r.glob, 16)][0], exprs[int(r.glob, 16)])
        elif a in plans:
            p = plans[a]
            rows_of[a][0].name = '%s %s%s' % (p['type'], idents[p['base']][0], '(%s)' % ', '.join(p['args']) if p['args'] else '')
    os.makedirs(LEDGER, exist_ok=True)
    write_tsv(os.path.join(LEDGER, 'initializers.tsv'), rows)
    write_md(os.path.join(LEDGER, 'INITIALIZERS.md'), rows, counts, infos, ctx, idents, odd, exe, plans, sources)
    write_sources(out_dir, rows, idents, counts, targets, infos, plans, resolver, sources, ctx)
    print('%d initializers: %s; %d constructed globals defined; %d globals named -> %s, %s, %s' % (
        len(targets), dict(counts), len(plans), sum(1 for v in idents.values() if v[1]),
        os.path.relpath(os.path.join(LEDGER, 'initializers.tsv'), ROOT),
        os.path.relpath(os.path.join(LEDGER, 'INITIALIZERS.md'), ROOT),
        os.path.relpath(out_dir, ROOT)))


if __name__ == '__main__':
    main(sys.argv)
