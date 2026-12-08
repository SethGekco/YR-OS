#!/usr/bin/env python3
"""Guess how to call an executable function from its disassembly, for
tools/oracle/match cases: which of ECX and EDX it reads before writing
(fastcall or thiscall arguments), how many bytes its `ret N` pops (the
callee-cleaned stack arguments), the stack offsets it reads that lie above
its return address (the arguments a cdecl function takes), and whether it
leaves a value on the x87 stack (a float or double return).

  tools/oracle/match/abi.py 0x4A1FB0 [0x...]

Needs re/text.dis and ledger/functions.tsv. A guess: read the listing
(`-l`) where it matters.
"""
import re, sys

LEDGER = 'ledger/functions.tsv'
DIS = 're/text.dis'


def sizes():
    out = {}
    for line in open(LEDGER):
        f = line.rstrip('\n').split('\t')
        if f[0].startswith('0x'):
            out[int(f[0], 16)] = (int(f[1]), f[2], f[4])
    return out


def listing(address, size):
    lines = []
    want = '  %x:' % address
    with open(DIS) as dis:
        for line in dis:
            if line.startswith(want):
                lines.append(line.rstrip('\n'))
                break
        for line in dis:
            m = re.match(r'\s+([0-9a-f]+):', line)
            if not m:
                continue
            if int(m.group(1), 16) >= address + size:
                break
            lines.append(line.rstrip('\n'))
    return lines


REG = {'ecx': ('ecx', 'cx', 'cl', 'ch'), 'edx': ('edx', 'dx', 'dl', 'dh')}


def guess(address, size):
    code = listing(address, size)
    seen = {}
    depth = 0  # bytes the function has put on the stack (push, sub esp)
    frame = None  # the depth at `mov ebp,esp`
    stack_args = set()
    rets = set()
    fp_ret = False
    at_target = {}  # a jump's target -> the depth the jump leaves (a path
    # that skipped a callee-cleaned call, whose pops this scan cannot see)
    for line in code:
        m = re.match(r'\s+([0-9a-f]+):\s+(\S+)\s*(.*)', line)
        if not m:
            continue
        here, op, rest = int(m.group(1), 16), m.group(2), m.group(3)
        if here in at_target:
            depth = at_target[here]
        if op.startswith('j'):
            t = re.match(r'\s*0x([0-9a-f]+)\s*$', rest)
            if t:
                at_target.setdefault(int(t.group(1), 16), depth)
        dst, _, src = rest.partition(',')
        for reg, names in REG.items():
            if reg in seen:
                continue
            if op == 'push' and dst.strip() in ('ecx', 'edx') and depth == 0 and not src:
                continue  # `push ecx` first thing: a stack slot reserved, not a read (VC6)
            if op == 'cdq' and reg == 'edx':
                seen[reg] = 'written'  # EAX's sign into EDX
                continue
            uses_src = any(re.search(r'\b%s\b' % n, src) for n in names)
            uses_dst = any(re.search(r'\b%s\b' % n, dst) for n in names)
            if op in ('xor', 'sub') and dst.strip() == src.strip() and uses_dst:
                seen[reg] = 'written'
            elif uses_src or (uses_dst and (op not in ('mov', 'lea', 'pop', 'movzx', 'movsx') or '[' in dst)):
                seen[reg] = 'read'
            elif uses_dst:
                seen[reg] = 'written'
            elif op == 'call':
                seen.setdefault(reg, 'written (call)')
        # the stack arguments: [esp+N] above the return address, less what
        # the function has put on the stack so far (a frame's locals too);
        # read before the change an instruction makes
        for off in re.findall(r'\[esp\+0x([0-9a-f]+)\]', rest):
            arg = int(off, 16) - depth
            if arg >= 4:
                stack_args.add(arg)
        if frame is not None:
            for off in re.findall(r'\[ebp\+0x([0-9a-f]+)\]', rest):
                arg = int(off, 16) - frame
                if arg >= 4:
                    stack_args.add(arg)
        if op == 'mov' and dst.strip() == 'ebp' and src.strip() == 'esp' and frame is None:
            frame = depth  # an EBP frame: [ebp+N] is [esp+N] at this point
        if op == 'push':
            depth += 4
        elif op == 'pop':
            depth -= 4
        elif op in ('sub', 'add') and dst.strip() == 'esp' and re.match(r'\s*0x[0-9a-f]+\s*$', src):
            depth += int(src, 16) * (1 if op == 'sub' else -1)
        if op.startswith('ret'):
            rets.add(int(rest, 16) if rest.strip() else 0)
        if op.startswith('fld') or op.startswith('fild'):
            fp_ret = True
        elif op.startswith('fstp') or op.startswith('fistp'):
            fp_ret = False
    return code, seen, rets, sorted(stack_args), fp_ret


def main():
    args = [a for a in sys.argv[1:] if a != '-l']
    show = '-l' in sys.argv
    table = sizes()
    for a in args:
        address = int(a, 16)
        size, name, path = table.get(address, (0x200, '?', '?'))
        code, seen, rets, stack, fp = guess(address, size)
        print('0x%X %s (%s, %d bytes)' % (address, name, path, size))
        print('  ecx %s, edx %s; ret %s; stack args at %s%s' % (
            seen.get('ecx', 'unused'), seen.get('edx', 'unused'),
            '/'.join(str(r) for r in sorted(rets)) or 'none',
            ', '.join('+%d' % s for s in stack) or 'none',
            '; x87 value left at the end (float return?)' if fp else ''))
        if show:
            print('\n'.join(code))


if __name__ == '__main__':
    main()
