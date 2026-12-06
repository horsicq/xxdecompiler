# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K75 loop exits on 3.6-3.9: strict fixture controls and one-fact refusals.

Compile only: fixtures and edited code objects are marshalled, decompiled and
compared; nothing is executed or imported.
"""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

RELEASE = sys.version_info[:2]
TAG = 'py%d%d' % RELEASE
# Objects of the fixture that each release must verify (3.8/3.9 keep no loop
# block, so the shapes that need one are 3.6/3.7 only).
LEGACY_ONLY = {'nested_first', 'inner_once', 'skip_or_stop'}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    assert (3, 6) <= RELEASE <= (3, 9), RELEASE
    args.work.mkdir(parents=True, exist_ok=True)
    records = []

    def check(label, root, refuse=None, verify=None):
        pyc = args.work / (label + '.pyc')
        output = args.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(args.driver, pyc, output)
        verdict = support.verdict(root, unit, output)
        row = dict(case=label, unit=unit, comparison=verdict)
        records.append(row)
        (args.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        # Never a structured body that does not compile back exactly.
        assert verdict['status'] in ('verified', 'incomplete'), row
        assert sum(o['status'] == 'verified' for o in verdict['code_objects']) == unit['structured'], row
        if refuse:
            assert support.entry(unit, refuse)['outcome'] in ('fallback', 'failed'), row
        if verify:
            for name in verify:
                assert support.entry(unit, name)['outcome'] == 'structured', (name, row)
        return output

    source = HERE / 'k75/sources/loop_exits.py'
    root = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
    names = [c.co_name for c in root.co_consts if hasattr(c, 'co_code')]
    wanted = [n for n in names if RELEASE < (3, 8) or n not in LEGACY_ONLY]
    output = check('fixture', root, verify=wanted)
    expected = HERE / 'k75/expected' / TAG / 'loop_exits.py'
    if args.update_snapshots:
        expected.parent.mkdir(parents=True, exist_ok=True)
        expected.write_bytes(output.read_bytes())
    assert expected.read_bytes() == output.read_bytes(), 'snapshot ' + str(expected)

    refusals = 0

    def edit(label, src, name, change):
        """Change one fact of function `name`; the result must be refused."""
        nonlocal refusals
        base = support.module(src)
        body = support.child(base, name)
        rows = support.decode(body)
        fields = change(rows, body)
        if fields is None:
            fields = dict(co_code=support.assemble(rows))
        check(label, support.with_child(base, name, support.changed(body, **fields)), refuse=name)
        refusals += 1

    def index(rows, opname, nth=0):
        hits = [i for i, r in enumerate(rows) if r[0] == opname]
        return hits[nth]

    def retarget(opname, nth, where):
        def change(rows, body):
            i = index(rows, opname, nth)
            rows[i][2] = where(rows, i)
        return change

    # 1. Inaccessible latch of a for loop whose body ends with break.
    src = 'def f(items):\n    x = 0\n    for a in items:\n        x = a\n        break\n    return x\n'
    check('for-break', support.module(src), verify=['f'])
    if RELEASE < (3, 8):
        latch = lambda rows: [i for i, r in enumerate(rows) if r[0] == 'JUMP_ABSOLUTE'][-1]
        edit('for-break-latch-target', src, 'f', lambda rows, body: rows[latch(rows)].__setitem__(2, latch(rows) - 1))
        edit('for-break-setup-target', src, 'f', retarget('SETUP_LOOP', 0, lambda rows, i: rows[i][2] - 1))
        edit('for-break-iter-exit', src, 'f', retarget('FOR_ITER', 0, lambda rows, i: rows[i][2] - 1))
    else:
        jumps = lambda rows: [i for i, r in enumerate(rows) if r[0] == 'JUMP_ABSOLUTE']
        edit('for-break-latch-target', src, 'f', lambda rows, body: rows[jumps(rows)[-1]].__setitem__(2, jumps(rows)[-1] - 1))
        edit('for-break-break-target', src, 'f', lambda rows, body: rows[jumps(rows)[0]].__setitem__(2, rows[jumps(rows)[0]][2] + 1))

    # 2. Constant-test loop whose body ends with break.
    src = 'def g(log):\n    while True:\n        log.append(1)\n        break\n    return log\n'
    check('while-break', support.module(src), verify=['g'])
    if RELEASE < (3, 8):
        edit('while-break-latch-target', src, 'g', retarget('JUMP_ABSOLUTE', 0, lambda rows, i: rows[i][2] + 1))
        edit('while-break-setup-target', src, 'g', retarget('SETUP_LOOP', 0, lambda rows, i: rows[i][2] - 1))
        edit('while-break-pop-block', src, 'g', lambda rows, body: rows[index(rows, 'POP_BLOCK')].__setitem__(0, 'NOP'))
    else:
        edit('while-break-latch-target', src, 'g', retarget('JUMP_ABSOLUTE', 1, lambda rows, i: rows[i][2] + 1))

    # 3. 3.6/3.7: for loop whose final return deleted latch and nothing else.
    if RELEASE < (3, 8):
        src = 'def h(t):\n    for k in t:\n        v = t[k]\n        return k, v\n    raise KeyError\n'
        check('for-return', support.module(src), verify=['h'])
        edit('for-return-pop-block', src, 'h', lambda rows, body: rows[index(rows, 'POP_BLOCK')].__setitem__(0, 'NOP'))
        edit('for-return-setup-target', src, 'h', retarget('SETUP_LOOP', 0, lambda rows, i: rows[i][2] + 1))
        edit('for-return-iter-exit', src, 'h', retarget('FOR_ITER', 0, lambda rows, i: rows[i][2] + 1))

    # 4. `while not test:` (one header test that jumps when true).
    src = 'def w(d, i):\n    while not d:\n        i += 1\n        d = i\n    return d\n'
    check('while-not', support.module(src), verify=['w'])
    edit('while-not-latch-target', src, 'w', retarget('JUMP_ABSOLUTE', 0, lambda rows, i: rows[i][2] + 1))
    edit('while-not-exit', src, 'w', retarget('POP_JUMP_IF_TRUE', 0, lambda rows, i: rows[i][2] + 1))

    # 5. 3.6/3.7 tested while whose body ends with return (latch deleted).
    if RELEASE < (3, 8):
        src = 'def s(a, b):\n    while a:\n        if b:\n            continue\n        return False\n    return True\n'
        check('while-return', support.module(src), verify=['s'])
        edit('while-return-setup-target', src, 's', retarget('SETUP_LOOP', 0, lambda rows, i: rows[i][2] - 1))
        edit('while-return-exit', src, 's', retarget('POP_JUMP_IF_FALSE', 0, lambda rows, i: rows[i][2] + 1))
        edit('while-return-tail', src, 's',
             lambda rows, body: rows[[i for i, r in enumerate(rows) if r[0] == 'RETURN_VALUE'][0]].__setitem__(0, 'POP_TOP'))

    # 6. Assertions closing a loop body (the dead latch follows the raise).
    src = 'def c(rows):\n    for r in rows:\n        assert r, "m"\n        assert r == r\n'
    check('assert-tail', support.module(src), verify=['c'])
    jumps = lambda rows: [i for i, r in enumerate(rows) if r[0] == 'JUMP_ABSOLUTE']
    edit('assert-tail-latch', src, 'c', lambda rows, body: rows[jumps(rows)[-1]].__setitem__(2, jumps(rows)[-1] - 1))
    edit('assert-tail-test', src, 'c', retarget('POP_JUMP_IF_TRUE', 1, lambda rows, i: i + 1))

    # 6b. The same code with a line marker on the inaccessible jump is a
    # source `continue` after the assertion, not the compiler latch.
    plain = 'def k(rows):\n    for r in rows:\n        assert r\n'
    marked = 'def k(rows):\n    for r in rows:\n        assert r\n        continue\n'
    base = support.module(plain)
    check('assert-plain', base, verify=['k'])
    left, right = support.child(base, 'k'), support.child(support.module(marked), 'k')
    # The marked table adds exactly one entry: a new line at the plain
    # code's inaccessible latch (the last instruction before the exit).
    assert right.co_lnotab[:len(left.co_lnotab)] == left.co_lnotab and len(right.co_lnotab) == len(left.co_lnotab) + 2
    rows = support.decode(left)
    raise_at = index(rows, 'RAISE_VARARGS')
    assert rows[raise_at + 1][0] == 'JUMP_ABSOLUTE', rows
    # 3.9 threads the passing jump through that jump; a marked one is refused.
    # Before 3.9 the placement proof owns it and the strict comparison decides.
    marked_case = support.with_child(base, 'k', support.changed(left, co_lnotab=right.co_lnotab))
    if RELEASE == (3, 9):
        check('assert-line-marked', marked_case, refuse='k')
        refusals += 1
    else:
        check('assert-line-marked', marked_case)

    # 7. Empty constant-test loop.
    src = 'def e(flag):\n    if flag:\n        while True:\n            pass\n    return flag\n'
    check('while-pass', support.module(src), verify=['e'])
    edit('while-pass-self', src, 'e', retarget('JUMP_ABSOLUTE', 0, lambda rows, i: i - 1))

    # 8. Gemini review counterexamples (K75 follow-up). Rows are
    # [name, arg, target index]; delete/insert keep the other targets.
    def delete(rows, d):
        del rows[d]
        for r in rows:
            if r[2] is not None and r[2] > d:
                r[2] -= 1

    def insert(rows, k, row):
        for r in rows:
            if r[2] is not None and r[2] >= k:
                r[2] += 1
        rows.insert(k, row)

    def jumps_to(rows, opname):
        return [i for i, r in enumerate(rows) if r[0] == opname]

    if RELEASE == (3, 9):
        # Hole 1: the assertion of an if suite may only aim at its own join.
        src = ('def t(rows, flag):\n    for row in rows:\n        if flag:\n            assert row, "flag row"\n'
               '        else:\n            row = 1\n    return flag\n')
        check('checked-tail', support.module(src), verify=['t'])
        edit('checked-tail-assert-to-header', src, 't',
             lambda rows, body: rows[index(rows, 'POP_JUMP_IF_TRUE')].__setitem__(2, index(rows, 'FOR_ITER')))

        def forward_dead(rows, body):
            r = index(rows, 'RAISE_VARARGS')
            rows[r + 1] = ['JUMP_FORWARD', 0, jumps_to(rows, 'JUMP_ABSOLUTE')[-1]]
        edit('checked-tail-dead-jump-forward', src, 't', forward_dead)

        def marked_dead(rows, body):
            # Insert one line start at the inaccessible jump (one more than
            # the line in effect there); re-encode the 3.9 co_lnotab pairs.
            at = 2 * (index(rows, 'RAISE_VARARGS') + 1)
            tab, pairs, addr, line = body.co_lnotab, [], 0, body.co_firstlineno
            for i in range(0, len(tab), 2):
                addr += tab[i]
                line += tab[i + 1] - 256 if tab[i + 1] >= 128 else tab[i + 1]
                pairs.append((addr, line))
            current = ([body.co_firstlineno] + [l for a, l in pairs if a <= at])[-1]
            pairs = sorted(pairs + [(at, current + 1)], key=lambda p: p[0])
            out, addr, line = bytearray(), 0, body.co_firstlineno
            for a, l in pairs:
                out += bytes([a - addr, (l - line) & 255])
                addr, line = a, l
            return dict(co_lnotab=bytes(out))
        edit('checked-tail-dead-jump-line-marked', src, 't', marked_dead)
        nested = ('def t(rows, flag, other):\n    for row in rows:\n        if flag:\n            assert row\n'
                  '        else:\n            if other:\n                row = 1\n            else:\n                row = 2\n'
                  '    return flag\n')
        check('checked-tail-nested', support.module(nested), verify=['t'])

        def inner_latch(rows, body):
            a, r = index(rows, 'POP_JUMP_IF_TRUE'), index(rows, 'RAISE_VARARGS')
            rows[a][2] = [i for i in jumps_to(rows, 'JUMP_ABSOLUTE') if i > r + 1][0]
        edit('checked-tail-assert-to-inner-latch', nested, 't', inner_latch)

    # Hole 2: a top-level assert followed by an injected dead jump.
    def injected(rows, body):
        r = index(rows, 'RAISE_VARARGS')
        insert(rows, r + 1, ['JUMP_FORWARD', 0, None])
        rows[r + 1][2] = r + 2
    edit('top-assert-dead-jump', 'def f(a, b):\n    if a:\n        x = 1\n    assert b\n', 'f', injected)

    if RELEASE < (3, 8):
        # Hole 3: after a raise the latch survives; a deleted one is impossible.
        src = ('def w(a, b):\n    while a:\n        if b:\n            continue\n        raise RuntimeError\n'
               '    return True\n')
        check('while-raise', support.module(src), verify=['w'])
        edit('while-raise-latch-deleted', src, 'w', lambda rows, body: delete(rows, index(rows, 'RAISE_VARARGS') + 1))
        src = 'def h(t):\n    for k in t:\n        raise KeyError(k)\n    return 0\n'
        check('for-raise', support.module(src), verify=['h'])
        edit('for-raise-latch-deleted', src, 'h', lambda rows, body: delete(rows, index(rows, 'RAISE_VARARGS') + 1))
        src = 'def q(a):\n    while 1:\n        if a:\n            continue\n        raise KeyError\n'
        check('while1-raise', support.module(src), verify=['q'])

        def latch_and_pop(rows, body):
            r = index(rows, 'RAISE_VARARGS')
            assert rows[r + 1][0] == 'JUMP_ABSOLUTE' and rows[r + 2][0] == 'POP_BLOCK', rows
            delete(rows, r + 2)
            delete(rows, r + 1)
            rows[index(rows, 'SETUP_LOOP')][2] = r + 1
        edit('while1-raise-latch-pop-deleted', src, 'q', latch_and_pop)

        # Hole 5: an inner latchless for may not take the outer POP_BLOCK.
        src = ('def s(a, b, items):\n    while a:\n        if b:\n            continue\n        for x in items:\n'
               '            return x\n')
        check('inner-for', support.module(src), verify=['s'])

        def steal(rows, body):
            setups, pops = jumps_to(rows, 'SETUP_LOOP'), jumps_to(rows, 'POP_BLOCK')
            assert rows[pops[0] + 1][0] == 'JUMP_ABSOLUTE', rows
            delete(rows, pops[0] + 1)
            delete(rows, pops[0])
            rows[setups[1]][2] = pops[1] - 2
            rows[index(rows, 'FOR_ITER')][2] = pops[1] - 2
        edit('inner-for-steals-outer-pop-block', src, 's', steal)

        # Section 3: BREAK_LOOP in a for block whose POP_BLOCK was removed.
        src = ('def b(it, y):\n    for x in it:\n        if x:\n            break\n        if y:\n            continue\n'
               '        return x\n    return 0\n')

        def no_pop(rows, body):
            setup = index(rows, 'SETUP_LOOP')
            delete(rows, index(rows, 'POP_BLOCK'))
            rows[index(rows, 'FOR_ITER')][2] = rows[setup][2]
        edit('break-for-without-pop-block', src, 'b', no_pop)
        # Section 4: while-return POP_BLOCK -> NOP; a while with no back edge keeps its refusal.
        src = 'def v(a, b):\n    while a:\n        if b:\n            continue\n        return False\n    return True\n'
        edit('while-return-pop-block-nop', src, 'v', lambda rows, body: rows[index(rows, 'POP_BLOCK')].__setitem__(0, 'NOP'))
        check('while-no-back-edge', support.module('def v(a):\n    while a:\n        return False\n    return True\n'), refuse='v')
        refusals += 1

    print(json.dumps(dict(release=TAG, cases=len(records), refusals=refusals)))


if __name__ == '__main__':
    main()
