# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K40: 3.6-3.9 compiler-history fixtures and hand-built counterexamples. Compile only.

Fixtures under k40/sources are original probes; each must be recovered completely and pass the
strict comparator under the matching interpreter. The counterexamples are mutated code objects
that CPython cannot emit: every new proof (source-suite placement of inaccessible jumps, 3.6
scalar fold history, threaded loop-tail tests, the whole-test `not` merge) must refuse them with
a named reason while the unmutated compiler form next to it keeps its recovery. Nothing is
executed or imported.
"""
import argparse
import dis
import importlib.util
import json
import marshal
import opcode
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

MINOR = sys.version_info[1]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
FIELDS = ('co_argcount', 'co_posonlyargcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize',
          'co_flags', 'co_code', 'co_consts', 'co_names', 'co_varnames', 'co_filename', 'co_name',
          'co_firstlineno', 'co_lnotab', 'co_freevars', 'co_cellvars')


def changed(code, **fields):
    if hasattr(code, 'replace'):
        return code.replace(**fields)
    names = [name for name in FIELDS if name != 'co_posonlyargcount']
    return types.CodeType(*(fields.get(name, getattr(code, name)) for name in names))


def child(code, name):
    return next(c for c in code.co_consts if type(c) is types.CodeType and c.co_name == name)


def with_child(code, name, replacement):
    return changed(code, co_consts=tuple(replacement if type(c) is types.CodeType and c.co_name == name else c
                                         for c in code.co_consts))


def decode(code):
    """Instructions as [name, arg, target index or None]."""
    raw, rows, at, extended, starts = code.co_code, [], 0, 0, {}
    first = 0
    while at < len(raw):
        op, arg = raw[at], raw[at + 1] | extended
        if op == opcode.EXTENDED_ARG:
            extended = arg << 8
            at += 2
            continue
        starts[first] = len(rows)
        rows.append([opcode.opname[op], arg, None, at + 2])
        at += 2
        extended, first = 0, at
    for row in rows:
        op = opcode.opmap[row[0]]
        if op in dis.hasjrel:
            row[2] = starts[row[3] + row[1]]
        elif op in dis.hasjabs:
            row[2] = starts[row[1]]
    return [row[:3] for row in rows]


def assemble(rows):
    args = [row[1] for row in rows]
    for _ in range(16):
        offsets, at = [], 0
        for arg in args:
            prefix = 0
            while arg >> (8 * (prefix + 1)):
                prefix += 1
            offsets.append(at)
            at += 2 * prefix + 2
        offsets.append(at)
        fresh = []
        for index, (name, arg, target) in enumerate(rows):
            if target is None:
                fresh.append(arg)
            elif opcode.opmap[name] in dis.hasjrel:
                fresh.append(offsets[target] - offsets[index + 1])
            else:
                fresh.append(offsets[target])
        if fresh == args:
            break
        args = fresh
    else:
        raise AssertionError('jump relocation did not converge')
    out = bytearray()
    for (name, _, _), arg in zip(rows, args):
        assert arg >= 0, (name, arg)
        for shift in (24, 16, 8):
            if arg >> shift:
                out += bytes((opcode.EXTENDED_ARG, (arg >> shift) & 255))
        out += bytes((opcode.opmap[name], arg & 255))
    return bytes(out)


def recode(code, rows, **more):
    # One line for the whole body: no 255 byte, so the peephole pass counts as run.
    return changed(code, co_code=assemble(rows), co_lnotab=b'', **more)


def write_pyc(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + bytes(8 if MINOR < 7 else 12) + marshal.dumps(code))


def run(driver, pyc, output):
    p = subprocess.run([str(driver), str(pyc), str(output)], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       timeout=60, creationflags=NO_WINDOW)
    assert p.returncode in (0, 2), (pyc, p.returncode, p.stderr[:400])
    return json.loads(p.stdout.decode('utf-8'))


def verdict(code, unit, output):
    candidate = compile(output.read_bytes(), '<recovered>', 'exec', dont_inherit=True, optimize=0)
    return oracle.compare_objects(code, candidate, oracle.comparison_outcomes(code, unit))


def entry(unit, name):
    return next(o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name)


def module(source):
    return compile(source, '<k40>', 'exec', dont_inherit=True, optimize=0)


# ---- counterexample builders: each returns (module code, function name, reason part) ----

def placement_jump_without_suite():
    """A dead jump after a return inside an if that has no else: no suite boundary owns it."""
    root = module('def f(a, b):\n    if a:\n        return 1\n    if b:\n        return 2\n    return 3\n')
    body = child(root, 'f')
    rows = decode(body)
    at = next(i for i, row in enumerate(rows) if row[0] == 'RETURN_VALUE')
    rows.insert(at + 1, ['JUMP_FORWARD', 0, None])
    rows[at + 1][2] = at + 2
    for row in rows:
        if row[2] is not None and row is not rows[at + 1] and row[2] > at:
            row[2] += 1
    return with_child(root, 'f', recode(body, rows)), 'f', ('placement proof',)


def placement_exit_without_else():
    """A dead implicit exit after a final return with no terminal if before it."""
    root = module('def f(a, b):\n    x = 0\n    if a:\n        x = 1\n    if b:\n        x = 2\n    return x\n')
    body = child(root, 'f')
    rows = decode(body)
    none = body.co_consts.index(None)
    rows += [['LOAD_CONST', none, None], ['RETURN_VALUE', 0, None]]
    return with_child(root, 'f', recode(body, rows)), 'f', ('placement proof',)


def placement_continue_outside_tail():
    """An else suite whose only possible owner ends in a continue away from the loop tail."""
    root = module('def f(xs, a, c):\n    for x in xs:\n        if a:\n            if c:\n                x.one()\n'
                  '                continue\n            return 7\n        else:\n            x.two()\n        x.three()\n    return 0\n')
    body = child(root, 'f')
    rows = decode(body)
    # Put back the forward jump over the else suite that the peephole pass deleted after
    # `return 7`: it now asks for an else suite inside the body of `if a`.
    at = next(i for i, row in enumerate(rows) if row[0] == 'RETURN_VALUE')
    join = max(i for i, row in enumerate(rows) if row[0] in ('LOAD_ATTR', 'LOAD_METHOD') and body.co_names[row[1]] == 'three') - 1
    rows.insert(at + 1, ['JUMP_FORWARD', 0, join])
    for row in rows:
        if row[2] is not None and row[2] > at:
            row[2] += 1
    return with_child(root, 'f', recode(body, rows)), 'f', ('placement proof',)


def fold_wrong_operand():
    """A negative slot whose stored operand is not its negation."""
    root = module('def f(a):\n    return a[-1]\n')
    body = child(root, 'f')
    consts = tuple(2 if c == 1 and type(c) is int else c for c in body.co_consts)
    return with_child(root, 'f', changed(body, co_consts=consts)), 'f', ('constant', 'stacksize')


def fold_wrong_product():
    """A product slot that differs from the product of its operands in the last bit."""
    root = module('def f(a):\n    return a * (1.5 * 4)\n')
    body = child(root, 'f')
    consts = tuple(6.000000000000001 if c == 6.0 and type(c) is float else c for c in body.co_consts)
    return with_child(root, 'f', changed(body, co_consts=consts)), 'f', ('constant', 'stacksize')


def fold_duplicate_source_constant():
    """Two equal source constants below the appended result: the code generator shares them, so
    the product cannot be `60 * 60`. The table is still what `+60 * 60` compiles to; that spelling
    (or a refusal) is the only acceptable answer."""
    root = module('def f(a):\n    return a + 60 * 61\n')
    body = child(root, 'f')
    consts = tuple(60 if c == 61 and type(c) is int else (3600 if c == 3660 and type(c) is int else c)
                   for c in body.co_consts)
    return with_child(root, 'f', changed(body, co_consts=consts)), 'f', ('constant', 'stacksize')


def fold_bool_operand():
    """True is not a number for the replay although True + 1 == 2."""
    root = module('def f(a):\n    return a + (1 + 1)\n')
    body = child(root, 'f')
    rows = decode(body)
    consts = list(body.co_consts)
    consts[consts.index(1)] = True
    return with_child(root, 'f', changed(body, co_consts=tuple(consts))), 'f', ('constant', 'stacksize')


def latch_other_target():
    """A backward test edge that enters the loop body after its header."""
    root = module('def f(xs, out):\n    for x in xs:\n        if x:\n            out.append(x)\n    return out\n')
    body = child(root, 'f')
    rows = decode(body)
    head = next(i for i, row in enumerate(rows) if row[0] == 'FOR_ITER')
    test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
    assert rows[test][2] == head, rows
    rows[test][2] = head - 1  # GET_ITER: not the loop header
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def latch_value_jump():
    """A value-keeping jump cannot be a threaded statement test."""
    root = module('def f(xs, out):\n    for x in xs:\n        if x:\n            out.append(x)\n    return out\n')
    body = child(root, 'f')
    rows = decode(body)
    test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
    rows[test][0] = 'JUMP_IF_FALSE_OR_POP'
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def whole_test_not():
    """A surviving UNARY_NOT in front of the whole test of an if that has an else suite."""
    root = module('def f(a, b):\n    if a:\n        if not b:\n            return 1\n        else:\n            return 2\n    return 3\n')
    body = child(root, 'f')
    rows = decode(body)
    test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_TRUE')
    rows[test][0] = 'POP_JUMP_IF_FALSE'
    rows.insert(test, ['UNARY_NOT', 0, None])
    for row in rows:
        if row[2] is not None and row[2] > test:
            row[2] += 1
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


JOIN = ('def f(o, ok):\n    if ok:\n        o.a()\n        if o.x:\n            o.b()\n    else:\n        o.c()\n'
        '    return o\n')
LOOP = ('def f(q):\n    while True:\n        item = q.get()\n        if item is None:\n            break\n'
        '        q.done(item)\n    return q\n')
ELSE_LATCH = ('def f(xs, out, strict):\n    for x in xs:\n        if strict:\n            x = x.strip()\n'
              '            if x:\n                out.append(x)\n        else:\n            out.append(x)\n    return out\n')


def join_other_target():
    """A tail test whose false edge enters the else suite instead of skipping it."""
    root = module(JOIN)
    body = child(root, 'f')
    rows = decode(body)
    tests = [i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE']
    assert len(tests) == 2 and rows[tests[1]][2] > rows[tests[0]][2], rows
    rows[tests[1]][2] = rows[tests[0]][2]
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def join_other_skip():
    """The jump that ends the body leads somewhere else than the tail test's false edge."""
    root = module(JOIN)
    body = child(root, 'f')
    rows = decode(body)
    tests = [i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE']
    skip = rows[tests[0]][2] - 1
    assert rows[skip][0] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and rows[skip][2] == rows[tests[1]][2], rows
    rows[skip][2] = len(rows) - 2  # straight to `return o`: skips nothing else, but is another target
    rows[tests[1]][2] = rows[tests[1]][2]
    last_call = max(i for i, row in enumerate(rows) if row[0] == 'POP_TOP')
    rows[tests[1]][2] = last_call  # the false edge now lands inside the else suite's last statement
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def infinite_other_exit():
    """A break that leaves the constant-test loop for another instruction than the one behind it."""
    root = module(LOOP)
    body = child(root, 'f')
    rows = decode(body)
    if MINOR >= 8:
        test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
        out = test + 1
        assert rows[out][0] in ('JUMP_ABSOLUTE', 'JUMP_FORWARD'), rows
        rows[out][2] = len(rows) - 1  # RETURN_VALUE with nothing on the stack
    else:
        setup = next(i for i, row in enumerate(rows) if row[0] == 'SETUP_LOOP')
        rows[setup][2] = len(rows) - 1
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def infinite_conditional_exit():
    """A conditional edge out of the body makes it a tested loop, not a constant-test one."""
    root = module(LOOP)
    body = child(root, 'f')
    rows = decode(body)
    test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
    exit_ = max(i for i, row in enumerate(rows) if row[0] == 'JUMP_ABSOLUTE') + (2 if MINOR < 8 else 1)
    rows[test][0] = 'POP_JUMP_IF_TRUE'
    rows[test][2] = exit_
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


def empty_if_inverted():
    """`if x is not None: pass` with the opposite jump: the identity test has no inverted spelling here."""
    root = module('def f(x):\n    if x is not None:\n        pass\n    return x\n')
    body = child(root, 'f')
    rows = decode(body)
    test = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
    rows[test][0] = 'POP_JUMP_IF_TRUE'
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


DEFAULTS = 'def f():\n    def g(a=1, b=2, c=3, d=4, e=5):\n        return a\n    return g\n'


def defaults_stack():
    """A folded default tuple whose recorded stack size is one slot short of its pre-fold build."""
    root = module(DEFAULTS)
    body = child(root, 'f')
    assert body.co_stacksize >= 5, body.co_stacksize
    return with_child(root, 'f', changed(body, co_stacksize=body.co_stacksize - 1)), 'f', ('stack',)


def else_latch_other():
    """The inner test jumps to the else suite, so the body's last jump is not proven an else jump."""
    root = module(ELSE_LATCH)
    body = child(root, 'f')
    rows = decode(body)
    tests = [i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE']
    assert len(tests) == 2, rows
    rows[tests[1]][2] = rows[tests[0]][2]
    return with_child(root, 'f', recode(body, rows)), 'f', ('',)


COUNTEREXAMPLES = [
    ('join-other-target', join_other_target, (6, 7, 8, 9)),
    ('join-other-skip', join_other_skip, (6, 7, 8, 9)),
    ('infinite-other-exit', infinite_other_exit, (6, 7, 8, 9)),
    ('infinite-conditional-exit', infinite_conditional_exit, (6, 7, 8, 9)),
    ('empty-if-inverted', empty_if_inverted, (6, 7, 8, 9)),
    ('else-latch-other', else_latch_other, (6, 7, 8, 9)),
    ('defaults-stack', defaults_stack, (7, 8, 9)),
    ('placement-jump-without-suite', placement_jump_without_suite, (6, 7, 8, 9)),
    ('placement-exit-without-else', placement_exit_without_else, (6, 7, 8, 9)),
    ('placement-continue-outside-tail', placement_continue_outside_tail, (6, 7, 8, 9)),
    ('fold-wrong-operand', fold_wrong_operand, (6,)),
    ('fold-wrong-product', fold_wrong_product, (6,)),
    ('fold-duplicate-source-constant', fold_duplicate_source_constant, (6,)),
    ('fold-bool-operand', fold_bool_operand, (6,)),
    ('latch-other-target', latch_other_target, (6, 7, 8, 9)),
    ('latch-value-jump', latch_value_jump, (6, 7, 8, 9)),
    ('whole-test-not', whole_test_not, (6,)),
]

# A mutation that happens to equal another compiler output may verify instead of being refused.
MAY_VERIFY = ('fold-duplicate-source-constant', 'join-other-target', 'join-other-skip', 'infinite-other-exit',
              'infinite-conditional-exit', 'empty-if-inverted', 'else-latch-other')

CONTROLS = [
    ('control-placement', 'def f(a, b):\n    if a:\n        return 1\n    elif b:\n        return 2\n    else:\n        return 3\n', (6, 7, 8, 9)),
    ('control-fold', 'def f(a):\n    return a[-1], a * (1.5 * 4), a + 60 * 61, a + (1 + 1)\n', (6,)),
    ('control-latch', 'def f(xs, out):\n    for x in xs:\n        if x:\n            out.append(x)\n    return out\n', (6, 7, 8, 9)),
    ('control-not', 'def f(a, b):\n    if a and not b:\n        return 1\n    return 3\n', (6,)),
    ('control-join', JOIN, (6, 7, 8, 9)),
    ('control-loop', LOOP, (6, 7, 8, 9)),
    ('control-else-latch', ELSE_LATCH, (6, 7, 8, 9)),
    ('control-empty-if', 'def f(x):\n    if x is not None:\n        pass\n    return x\n', (6, 7, 8, 9)),
    ('control-defaults', DEFAULTS, (6, 7, 8, 9)),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    assert sys.version_info[:2] in ((3, 6), (3, 7), (3, 8), (3, 9)), sys.version
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py3%d' % MINOR
    snapshots = HERE/'k40/expected'/tag
    if args.update_snapshots:
        snapshots.mkdir(parents=True, exist_ok=True)
    rows = []
    for path in sorted((HERE/'k40/sources').glob('*.py')):
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, source = args.work/(path.stem + '.pyc'), args.work/path.name
        write_pyc(pyc, code)
        unit = run(args.driver, pyc, source)
        comparison = verdict(code, unit, source)
        print(path.name, comparison['status'], unit['structured'], '/', len(unit['code_objects']), flush=True)
        rows.append(dict(input=path.name, unit=unit, comparison=comparison))
        if path.stem == 'refusals':
            # Shapes that must stay named fallbacks; the rest of the module still verifies.
            assert comparison['status'] in ('verified', 'incomplete'), rows[-1]
            if MINOR == 6:
                wide = entry(unit, 'wide_line')
                assert wide['outcome'] == 'fallback' and '255 line-table byte' in wide['reason'], wide
        else:
            assert comparison['status'] == 'verified' and unit['complete'], rows[-1]
        snapshot = snapshots/path.name
        if args.update_snapshots:
            snapshot.write_bytes(source.read_bytes())
        else:
            assert snapshot.read_bytes() == source.read_bytes(), (tag, path.name, 'snapshot')
    for label, text, minors in CONTROLS:
        if MINOR not in minors:
            continue
        code = module(text)
        pyc, source = args.work/(label + '.pyc'), args.work/(label + '.py')
        write_pyc(pyc, code)
        unit = run(args.driver, pyc, source)
        comparison = verdict(code, unit, source)
        print(label, comparison['status'], flush=True)
        assert comparison['status'] == 'verified' and unit['complete'], (label, unit, comparison)
        rows.append(dict(input=label, unit=unit, comparison=comparison))
    for label, build, minors in COUNTEREXAMPLES:
        if MINOR not in minors:
            continue
        code, name, reason = build()
        pyc, source = args.work/(label + '.pyc'), args.work/(label + '.py')
        write_pyc(pyc, code)
        unit = run(args.driver, pyc, source)
        found = entry(unit, name)
        print(label, found['outcome'], '|', found['reason'], flush=True)
        # Whatever was printed must compile and must not be a structured mismatch.
        comparison = verdict(code, unit, source)
        assert comparison['status'] in ('verified', 'incomplete'), (label, comparison)
        if label in MAY_VERIFY and found['outcome'] == 'structured':
            assert comparison['status'] == 'verified', (label, comparison)
        else:
            assert found['outcome'] != 'structured', (label, found)
            assert any(part in found['reason'] for part in reason), (label, found)
        rows.append(dict(input=label, unit=unit, comparison=comparison))
    (args.work/'summary.json').write_text(json.dumps(rows, indent=2) + '\n', encoding='utf-8')
    print('K40 legacy cases', len(rows), flush=True)


if __name__ == '__main__':
    main()
