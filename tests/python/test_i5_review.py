# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""CR7 compile-only controls and hand-built bytecode counterexamples."""
from __future__ import print_function
import argparse
import dis
import io
import json
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
import test_i4fix_review as runner

V = sys.version_info[:2]


def varint(value, start=False):
    parts = [value & 63]
    value >>= 6
    while value:
        parts.append((value & 63) | 64)
        value >>= 6
    parts.reverse()
    if start:
        parts[0] |= 128
    return bytes(parts)


def table(entries):
    return b''.join(varint(a // 2, True) + varint((b - a) // 2) + varint(t // 2)
                    + varint(d * 2 + lasti) for a, b, t, d, lasti in entries)


def fast_table(source, kind):
    def change(code):
        ops = list(dis.get_instructions(code))
        common = next(i for i, op in enumerate(ops) if op.opname == 'LOAD_COMMON_CONSTANT')
        begin = ops[common - 1].offset  # COPY 1
        slow = next(op.argval for op in ops[common:] if op.opname == 'POP_JUMP_IF_FALSE')
        entries = []
        changed = False
        for e in dis.Bytecode(code).exception_entries:
            left, right = max(begin, e.start), min(slow, e.end)
            if left < right:
                changed = True
                if e.start < left:
                    entries.append((e.start, left, e.target, e.depth, e.lasti))
                if kind != 'gap':
                    cut = left + 2 if kind == 'split' and left == begin else right
                    entries.append((left, cut, e.target, e.depth if kind != 'depth' else e.depth + 1,
                                    e.lasti if kind != 'lasti' else not e.lasti))
                    if cut < right:
                        entries.append((cut, right, e.target, e.depth, e.lasti))
                if right < e.end:
                    entries.append((right, e.end, e.target, e.depth, e.lasti))
            else:
                entries.append((e.start, e.end, e.target, e.depth, e.lasti))
        assert changed, (kind, begin, slow, list(dis.Bytecode(code).exception_entries))
        return support.replace(code, co_exceptiontable=table(entries))
    return support.rebuild(support.module(source), 'f', change)


def external_entry():
    # Both paths reach the original FOR_ITER with one stack slot. The branch
    # uses an iterator, while the ordinary guard enters with its generator.
    source = 'if flag:\n    it\nelse:\n    r = all(x for x in y)\nfinish()\n'
    code = support.module(source)
    ops = list(dis.get_instructions(code))
    common = next(i for i, op in enumerate(ops) if op.opname == 'LOAD_COMMON_CONSTANT')
    loop = next(op for op in ops[common:] if op.opname == 'FOR_ITER')
    load = next(i for i, op in enumerate(ops) if op.opname == 'LOAD_NAME' and op.argval == 'it')
    pop = ops[load + 1]
    jump = ops[load + 2]
    assert pop.opname == 'POP_TOP' and jump.opname in ('JUMP_FORWARD', 'RETURN_CONST', 'LOAD_CONST'), (pop, jump)
    raw = bytearray(code.co_code)
    raw[pop.offset] = dis.opmap['GET_ITER']
    # Module terminal arms may return instead of jump; reserve three source
    # statements so the compiler emits a forward join in the selected shape.
    assert jump.opname == 'JUMP_FORWARD', jump
    raw[jump.offset + 1] = (loop.offset - jump.offset - 2) // 2
    return support.replace(code, co_code=bytes(raw))


def inplace_annotation():
    # Replace the ordinary addition operand with the compiler's in-place
    # addition operand. BINARY_OP keeps the same cache and stack layout.
    prefix = 'x = []\nclass C:\n x: list\n'
    control = support.module(prefix + ' x += [1]\n')
    cls = next(c for c in control.co_consts if hasattr(c, 'co_code') and c.co_name == 'C')
    inplace = next(op.arg for op in dis.get_instructions(cls) if op.opname == 'BINARY_OP')
    def change(code):
        op = next(op for op in dis.get_instructions(code) if op.opname == 'BINARY_OP')
        assert op.arg != inplace
        raw = bytearray(code.co_code)
        raw[op.offset + 1] = inplace
        return support.replace(code, co_code=bytes(raw))
    return support.rebuild(support.module(prefix + ' x = x + [1]\n'), 'C', change)


def cases():
    if V == (2, 7):
        import opcode
        for suffix, final in [('implicit', ''), ('explicit', ' return None\n')]:
            source = ('def f(a):\n "history"\n zero = 0\n two = 2\n four = 4\n'
                      ' try:\n  a()\n except E:\n  return None\n value = 1 << 16\n'
                      ' if a:\n  return None\n' + final)
            yield 'fold_none_' + suffix, support.module(source), 'verified'
        for arg, text in [(6, 'in'), (7, 'not in'), (8, 'is'), (9, 'is not')]:
            source = 'if a ' + text + ' b:\n use(a)\n'
            clean = support.module(source)
            yield 'compare_%d_control' % arg, clean, 'verified'
            raw = bytearray(clean.co_code)
            positions = []
            pc = 0
            while pc < len(raw):
                op = raw[pc]
                positions.append((pc, op))
                pc += 3 if op >= opcode.HAVE_ARGUMENT else 1
            jump = next(pc for pc, op in positions if op == opcode.opmap['POP_JUMP_IF_FALSE'])
            raw[jump] = opcode.opmap['POP_JUMP_IF_TRUE']
            changed = ''.join(chr(b) for b in raw)
            yield 'compare_%d_inverted_jump' % arg, support.replace(clean, co_code=changed), 'refused'
        return
    assert V == (3, 14), V
    for builtin in ('all', 'any', 'tuple'):
        source = 'def f(y):\n try:\n  g()\n except E:\n  r = ' + builtin + '(x for x in y)\n'
        yield builtin + '_protected_control', support.module(source), 'verified'
        for kind in ('gap', 'split', 'depth', 'lasti'):
            yield builtin + '_fast_' + kind, fast_table(source, kind), 'refused'
        yield builtin + '_tail_control', support.module('def f(y):\n return ' + builtin + '(x for x in y)\n'), 'verified'
    yield 'annotation_augmented', support.module('x = []\nclass C:\n x: list\n x += [1]\n'), 'verified'
    yield 'annotation_inplace_mutated', inplace_annotation(), 'verified'
    yield 'annotation_plain', support.module('class C:\n x: list = [1]\n'), 'verified'
    yield 'fast_external_entry', external_entry(), 'refused'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', required=True)
    parser.add_argument('--observe', action='store_true')
    args = parser.parse_args()
    if not os.path.isdir(args.work):
        os.makedirs(args.work)
    rows = []
    failures = []
    for name, code, expectation in cases():
        row = runner.run_case(args.driver, args.work, name, code)
        row['expectation'] = expectation
        unit = row.get('unit', {})
        comparison = row.get('comparison', {})
        safe = row['status'] != 'crash' and row['status'] != 'does_not_compile' and all(
            o['status'] == 'verified' for o in comparison.get('code_objects', []) if o.get('outcome') == 'structured')
        if unit.get('structured'):
            safe = safe and sum(o['status'] == 'verified' for o in comparison.get('code_objects', [])) == unit['structured']
        ok = safe and ((expectation == 'verified' and row['status'] == 'verified' and unit.get('complete'))
                       or (expectation == 'refused' and not unit.get('complete') and (
                           not unit or any(o['outcome'] != 'structured' and o['reason'] for o in unit['code_objects']))))
        row['ok'] = bool(ok)
        rows.append(row)
        if not ok:
            failures.append(name)
        print(name, row['status'], 'PASS' if ok else 'FAIL')
        sys.stdout.flush()
    with io.open(os.path.join(args.work, 'summary.json'), 'w', encoding='utf-8') as out:
        out.write(type(u'')(json.dumps(dict(rows=rows, failures=failures), indent=2)))
    print('cases', len(rows), 'failures', failures)
    return int(bool(failures) and not args.observe)


if __name__ == '__main__':
    sys.exit(main())
