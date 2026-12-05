# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only protected exit ownership and one-fact bytecode refusals."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
MINOR = sys.version_info[1]


def mutation(root, kind):
    c = child(root, 'f')
    rows = decode(c)
    if kind in ('global-name-spelling', 'fast-name-spelling', 'cell-load-spelling', 'cell-store-spelling'):
        if kind in ('global-name-spelling', 'fast-name-spelling'):
            old = 'LOAD_GLOBAL' if kind == 'global-name-spelling' else 'LOAD_FAST'
            at = next(i for i, row in enumerate(rows) if row[0] == old and row[1] < len(c.co_names))
            rows[at][0] = 'LOAD_NAME'
        else:
            old = 'LOAD_DEREF' if kind == 'cell-load-spelling' else 'STORE_DEREF'
            at = next(i for i, row in enumerate(rows) if row[0] == old)
            assert rows[at][1] == 0 and c.co_varnames[0] == c.co_cellvars[0]
            rows[at][0] = 'LOAD_FAST' if kind == 'cell-load-spelling' else 'STORE_FAST'
        return with_child(root, 'f', changed(c, co_code=assemble(rows)))
    if kind == 'unused-constant':
        return with_child(root, 'f', changed(c, co_consts=c.co_consts + (99997,)))
    if kind in ('stack-high', 'stack-low', 'generator-flag', 'optimized-flag'):
        fields = {'co_flags': c.co_flags ^ (0x20 if kind == 'generator-flag' else 1)} if kind in ('generator-flag', 'optimized-flag') else {'co_stacksize': c.co_stacksize + (1 if kind == 'stack-high' else -1)}
        return with_child(root, 'f', changed(c, **fields))
    setup = next(i for i, p in enumerate(rows) if p[0] in ('SETUP_EXCEPT', 'SETUP_FINALLY'))
    dispatch = rows[setup][2]
    if kind.startswith('raise-'):
        at = next(i for i, row in enumerate(rows) if row[0] == 'JUMP_FORWARD' and rows[i - 1][0] == 'RAISE_VARARGS')
        condition = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE' and row[2] == at + 1)
        if kind == 'raise-jump-kind':
            rows[at][0] = 'JUMP_ABSOLUTE'
        elif kind == 'raise-jump-target':
            rows[at][2] -= 1
        elif kind == 'raise-jump-nop':
            rows[at] = ['NOP', 0, None]
        elif kind == 'raise-test-invert':
            rows[condition][0] = 'POP_JUMP_IF_TRUE'
        elif kind == 'raise-depth':
            rows[at - 1][1] = 2
        elif kind == 'raise-foreign-entry':
            match = next(i for i in range(dispatch, len(rows)) if rows[i][0] in ('POP_JUMP_IF_FALSE', 'JUMP_IF_NOT_EXC_MATCH'))
            rows[match][2] = at + 2
        else:
            raise AssertionError(kind)
    elif kind.startswith('handler-dead-'):
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_EXCEPT' and rows[i - 1][0] == 'RAISE_VARARGS')
        if kind == 'handler-dead-restore':
            rows[at][0] = 'POP_TOP'
        elif kind == 'handler-dead-jump-kind':
            rows[at + 1][0] = 'JUMP_ABSOLUTE'
        elif kind == 'handler-dead-jump-target':
            rows[at + 1][2] += 1
        elif kind == 'handler-dead-entry':
            rows[dispatch - 1][2] = at
        else:
            raise AssertionError(kind)
    elif kind == 'normal-jump-kind':
        assert rows[dispatch - 1][0] == 'JUMP_FORWARD'
        rows[dispatch - 1][0] = 'JUMP_ABSOLUTE'
    elif kind == 'argument-jump-kind':
        at = next(i for i, p in enumerate(rows[:dispatch - 1]) if p[0] == 'JUMP_FORWARD')
        rows[at][0] = 'JUMP_ABSOLUTE'
    elif kind == 'normal-entry':
        rows[dispatch - 1][2] += 1
    elif kind == 'try-pop':
        assert rows[dispatch - 2][0] == 'POP_BLOCK'
        rows[dispatch - 2] = ['NOP', 0, None]
    elif kind == 'implicit-value':
        assert rows[-2][0] == 'LOAD_CONST' and c.co_consts[rows[-2][1]] is None
        rows[-2][1] = next(i for i, value in enumerate(c.co_consts) if type(value) is int)
    elif kind == 'typed-match':
        at = next(i for i, p in enumerate(rows) if p[0] == ('COMPARE_OP' if MINOR <= 8 else 'JUMP_IF_NOT_EXC_MATCH'))
        if MINOR <= 8:
            assert rows[at][1] == 10
            rows[at][1] = 2
        else:
            rows[at][0] = 'POP_JUMP_IF_FALSE'
    elif kind == 'header-pop':
        at = next(i for i in range(dispatch, len(rows) - 2) if [p[0] for p in rows[i:i + 3]] == ['POP_TOP'] * 3)
        rows[at][0] = 'NOP'
    elif kind == 'restore-pop':
        at = next(i for i, p in enumerate(rows) if p[0] == 'POP_EXCEPT')
        rows[at][0] = 'POP_TOP'
    elif kind == 'return-permutation':
        at = next(i for i, p in enumerate(rows) if p[0] == 'ROT_FOUR')
        rows[at][0] = 'ROT_THREE'
    elif kind == 'tail-padding':
        # One balanced dead statement is not the two-operation compiler exit.
        rows[-2:-2] = [['LOAD_CONST', rows[-2][1], None], ['POP_TOP', 0, None]]
    elif kind in ('latch-target', 'latch-kind', 'foreign-latch-entry', 'iterator-pop'):
        at = max(i for i, p in enumerate(rows) if p[0] == 'JUMP_ABSOLUTE' and p[2] < i)
        if kind == 'latch-target':
            rows[at][2] += 1
        elif kind == 'latch-kind':
            rows[at][0] = 'POP_JUMP_IF_FALSE'
        elif kind == 'foreign-latch-entry':
            rows[dispatch - 1][2] = at
        elif MINOR >= 8:
            assert rows[at - 2][0] == 'POP_TOP'
            rows[at - 2][0] = 'NOP'
        else:
            raise AssertionError('no explicit iterator pop before 3.8')
    else:
        raise AssertionError(kind)
    return with_child(root, 'f', changed(c, co_code=assemble(rows)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k56/expected' / ('py3%d' % MINOR)
    if a.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    records, codes = [], {}

    def check(name, code, positive, kind=None):
        pyc, output = a.work / (name + '.pyc'), a.work / (name + '.py')
        write_pyc(pyc, code)
        unit = run(a.driver.resolve(), pyc, output)
        comparison = verdict(code, unit, output)
        records.append(dict(case=name, kind=kind or ('compiler control' if positive else 'one-fact bytecode refusal'), unit=unit, comparison=comparison))
        (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=records), indent=2) + '\n')
        assert comparison['status'] in ('verified', 'incomplete'), (name, unit, comparison)
        assert not any(x['status'] == 'mismatch' for x in comparison['code_objects']), (name, unit, comparison)
        if positive:
            assert unit['complete'] and comparison['status'] == 'verified', (name, unit, comparison)
            report = a.work / (name + '.unit.json')
            report.write_text(json.dumps(unit))
            proc = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(output), '--unit-report', str(report), '--json'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            (a.work / (name + '.cli.json')).write_bytes(proc.stdout)
            assert proc.returncode == 0, (name, proc.stdout, proc.stderr)
        else:
            target = entry(unit, 'f')
            # K63: an inverted test is another valid program and the oversized raise suite has no K63 bound.
            # Both are now recovered; they must then compare exactly.
            if name.endswith('-raise-test-invert') or name == 'raise-span-over-4096':
                assert (target['outcome'] == 'fallback' and target['reason']) or (unit['complete'] and comparison['status'] == 'verified'), (name, unit, comparison)
                return output
            assert target['outcome'] == 'fallback' and target['reason'], (name, unit, comparison)
        return output

    for source in sorted((HERE / 'k56/sources').glob('*.py')):
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=0)
        codes[source.stem] = code
        output = check(source.stem, code, True)
        snapshot = expected / source.name
        if a.update_snapshots:
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), ('snapshot', source)
    tests = [('terminal_else', kind) for kind in ('normal-jump-kind', 'normal-entry', 'try-pop', 'implicit-value', 'typed-match', 'header-pop', 'tail-padding', 'unused-constant', 'stack-high', 'stack-low', 'generator-flag')]
    tests += [('terminal_else_argument', 'argument-jump-kind'), ('loop_break_argument', 'argument-jump-kind')]
    tests += [('loop_break', kind) for kind in ('latch-target', 'latch-kind', 'foreign-latch-entry', 'restore-pop', 'unused-constant', 'stack-high', 'stack-low', 'generator-flag')]
    if MINOR >= 8:
        tests += [('terminal_else', 'restore-pop'), ('terminal_else_multi', 'return-permutation'), ('loop_break', 'iterator-pop')]
    tests += [(fixture, kind) for fixture in ('protected_raise_else', 'handler_raise_else', 'outside_raise_else', 'handler_raise_both') for kind in ('raise-jump-kind', 'raise-jump-target', 'raise-jump-nop', 'raise-test-invert', 'raise-depth', 'raise-foreign-entry')]
    tests += [('handler_raise_both', kind) for kind in ('handler-dead-restore', 'handler-dead-jump-kind', 'handler-dead-jump-target', 'handler-dead-entry')]
    tests += [(fixture, kind) for fixture in codes for kind in ('global-name-spelling', 'fast-name-spelling') if not (fixture == 'cell_spelling' and kind == 'fast-name-spelling')]
    tests += [(fixture, 'optimized-flag') for fixture in codes]
    tests += [('cell_spelling', kind) for kind in ('cell-load-spelling', 'cell-store-spelling')]
    for fixture, kind in tests:
        check(fixture + '-' + kind, mutation(codes[fixture], kind), False)
    for count in (63, 64):
        text = 'def f(fetch, value):\n    try:\n        result = fetch(value)\n'
        for number in range(count):
            text += '    except Error%d:\n        return %d\n' % (number, number + 11)
        text += '    else:\n        return result\n'
        check('typed-header-boundary-%d' % count, compile(text, '<header-boundary>', 'exec', dont_inherit=True, optimize=0), count == 63, 'compiler boundary control' if count == 63 else 'compiler boundary refusal')
    text = 'def f(flag, step, value):\n    try:\n        if flag:\n            raise ValueError\n        else:\n'
    text += '            step(7)\n' * 1100
    text += '    except LookupError:\n        step(11)\n    return 17\n'
    check('raise-span-over-4096', compile(text, '<span-boundary>', 'exec', dont_inherit=True, optimize=0), False, 'compiler boundary refusal')
    pyc, output = a.work / 'budget.pyc', a.work / 'budget.py'
    write_pyc(pyc, codes['terminal_else'])
    proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(output), '8'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode == 1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr, (proc.returncode, proc.stdout, proc.stderr)
    records.append(dict(case='budget-8', kind='resource refusal', exit=proc.returncode, diagnostic=proc.stderr.decode('utf-8')))
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=records), indent=2) + '\n')
    print('py3%d %d/%d compile-only K56 cases' % (MINOR, len(records), len(records)))


if __name__ == '__main__':
    main()
