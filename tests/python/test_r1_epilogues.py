# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K50 proof boundaries: mutate compiled legacy code, never execute specimens.

Each instruction mutation changes one row, operand or destination. Metadata
cases change one field, except adding a local also updates its required count.
The strict comparator is a separate CLI process and its unit report identifies
every structured claim. A refused object must have a diagnostic. JSON retains
each changed fact, including safe mutations that have another faithful spelling.
"""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, decode, recode as legacy_recode, write_pyc

NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
MINOR = sys.version_info[1]


def recode(code, rows):
    result = legacy_recode(code, rows)
    # Keep line metadata identical whenever instruction widths are unchanged.
    # Relocated larger shapes use the helper's valid single-line table.
    return changed(result, co_lnotab=code.co_lnotab) if len(result.co_code) == len(code.co_code) else result


def mutations(code):
    rows = decode(code)
    for i, (op, arg, target) in enumerate(rows):
        replacements = []
        if op in ('POP_TOP', 'POP_EXCEPT', 'RETURN_VALUE', 'END_FINALLY', 'ROT_FOUR'):
            replacements.append(('nop', ['NOP', 0, None]))
        if op == 'DUP_TOP':
            replacements.append(('wrong-header-value', ['LOAD_FAST', 0, None]))
        if op == 'COMPARE_OP' and arg == 10:
            replacements.append(('non-exception-match', [op, 2, None]))
        if op == 'RERAISE':
            replacements.append(('reraiser-lasti', [op, 1, None]))
        if op == 'ROT_FOUR':
            replacements.append(('wrong-return-permutation', ['ROT_THREE', 0, None]))
        if op == 'POP_JUMP_IF_FALSE':
            replacements.append(('inverted-match-or-condition', ['POP_JUMP_IF_TRUE', arg, target]))
        if op == 'JUMP_IF_NOT_EXC_MATCH':
            replacements.append(('ordinary-condition', ['POP_JUMP_IF_FALSE', arg, target]))
        if op == 'JUMP_FORWARD':
            replacements.append(('absolute-exit', ['JUMP_ABSOLUTE', arg, target]))
        if target is not None:
            for step in (-1, 1):
                dest = target + step
                if 0 <= dest < len(rows) and (op not in ('JUMP_FORWARD', 'SETUP_EXCEPT', 'SETUP_FINALLY') or dest > i):
                    replacements.append(('target_%+d' % step, [op, arg, dest]))
        if op in ('LOAD_CONST', 'LOAD_FAST', 'LOAD_GLOBAL', 'LOAD_NAME'):
            pool = code.co_consts if op == 'LOAD_CONST' else code.co_varnames if op == 'LOAD_FAST' else code.co_names
            if len(pool) > 1:
                replacements.append(('other-table-slot', [op, (arg + 1) % len(pool), target]))
        for kind, replacement in replacements:
            fresh = [p[:] for p in rows]
            fresh[i] = replacement
            yield '%03d_%s_%s' % (i, op, kind), recode(code, fresh), dict(
                instruction=i, before=rows[i], after=replacement)
    for flag in (1, 2, 0x20, 0x40, 0x80, 0x200):
        yield 'flag_%x' % flag, changed(code, co_flags=code.co_flags ^ flag), dict(field='co_flags', xor=flag)
    for delta in (-1, 1):
        yield 'stack_%+d' % delta, changed(code, co_stacksize=code.co_stacksize + delta), dict(field='co_stacksize', delta=delta)
    if len(rows) >= 2 and rows[-2][0] == 'LOAD_CONST' and rows[-1][0] == 'RETURN_VALUE':
        at = len(rows) - 2
        fresh = [p[:] for p in rows]
        for p in fresh:
            if p[2] is not None and p[2] >= at:
                p[2] += 2
        fresh[at:at] = [[rows[-2][0], rows[-2][1], None], ['POP_TOP', 0, None]]
        yield 'tail-padding', recode(code, fresh), dict(field='implicit-tail extent', insert_at=at, insert=fresh[at:at + 2])
    yield 'unused-constant', changed(code, co_consts=code.co_consts + (917,)), dict(field='co_consts', append='917')
    yield 'unused-name', changed(code, co_names=code.co_names + ('r1_unused',)), dict(field='co_names', append='r1_unused')
    yield 'unused-local', changed(code, co_varnames=code.co_varnames + ('r1_unused',), co_nlocals=code.co_nlocals + 1), dict(field='co_varnames', append='r1_unused')
    yield 'first-line', changed(code, co_firstlineno=code.co_firstlineno + 19), dict(field='co_firstlineno', delta=19)
    yield 'line-table-empty', changed(code, co_lnotab=b''), dict(field='co_lnotab', value='empty')
    yield 'line-table-255', changed(code, co_lnotab=bytes((255, 0))), dict(field='co_lnotab', value='ff00')
    if code.co_names:
        yield 'name-keyword', changed(code, co_names=('while',) + code.co_names[1:]), dict(field='co_names[0]', value='while')
    if code.co_consts and code.co_consts[0] is None:
        for value in (False, 0, 'r1 docstring'):
            yield 'slot-zero-' + type(value).__name__, changed(code, co_consts=(value,) + code.co_consts[1:]), dict(field='co_consts[0]', value=repr(value))


def replace_f(root, replacement):
    if root.co_name == 'f':
        return replacement(root)
    return changed(root, co_consts=tuple(replace_f(c, replacement) if type(c) is types.CodeType else c for c in root.co_consts))


def scenarios():
    for path in sorted((HERE / 'k50/sources').glob('*.py')):
        yield path.stem, path.read_text(encoding='utf-8'), 'direct'
    # Private exception-suite recovery, nested child publication, legacy
    # branch recovery and conditional-expression candidates around each proof.
    for name in ('bare_else', 'typed_returns', 'typed_literal_returns'):
        text = (HERE / 'k50/sources' / (name + '.py')).read_text(encoding='utf-8')
        yield name + '_nested', 'def outer():\n' + ''.join(' ' + line + '\n' for line in text.splitlines()) + ' return f\n', 'child'
        yield name + '_branch', text.replace(' try:\n', ' if flag and work:\n  work(flag)\n try:\n', 1), 'branch/private suite'
        yield name + '_conditional', text.replace('work()', 'work(flag if flag else work)'), 'conditional-expression candidate'
    yield 'nested_handlers', (
        'def f(work, flag):\n try:\n  work()\n except ValueError:\n'
        '  try:\n   work(1)\n  except:\n   work(2)\n except:\n  work(3)\n else:\n  work(4)\n return flag\n'), 'nested block states'
    text = (HERE / 'k50/sources/bare_else.py').read_text(encoding='utf-8')
    yield 'bare_else_fallback_parent', 'async def outer():\n' + ''.join(' ' + line + '\n' for line in text.splitlines()) + ' await token\n return f\n', 'fallback-parent candidate'
    for clauses in (63, 64):
        text = 'def f(work, flag):\n try:\n  work()\n'
        for i in range(clauses):
            text += ' except E%d:\n  work(flag)\n' % i
        text += ' except:\n  work(flag)\n else:\n  work(flag)\n return flag\n'
        yield 'header_%d' % clauses, text, 'header boundary'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    native = p.add_mutually_exclusive_group(required=True)
    native.add_argument('--console', type=Path)
    native.add_argument('--driver', type=Path)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--witnesses-only', action='store_true', help='the four one-fact jump-kind regressions and their compiler controls')
    p.add_argument('--observe', action='store_true', help='retain findings without failing the exploratory run')
    a = p.parse_args()
    assert sys.version_info[:2] in ((3, 6), (3, 7), (3, 8), (3, 9)), sys.version
    a.work.mkdir(parents=True, exist_ok=True)
    records, failures, witnesses = [], [], 0

    def check(name, root, fact, context, control=False):
        pyc, source, report = (a.work / (name + suffix) for suffix in ('.pyc', '.py', '.unit.json'))
        write_pyc(pyc, root)
        command = [str(a.driver.resolve()), str(pyc), str(source)] if a.driver else [str(a.console.resolve()), str(pyc), '--report', '--output', str(source)]
        proc = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=NO_WINDOW)
        row = dict(name=name, release='py3%d' % MINOR, context=context, fact=fact, native_exit=proc.returncode)
        if proc.returncode not in (0, 2):
            row.update(result='refused', diagnostic=proc.stderr.decode('utf-8', 'replace'))
            if proc.returncode != 1 or not row['diagnostic']:
                row['error'] = 'crash or missing refusal diagnostic'
        else:
            unit = json.loads(proc.stdout.decode('utf-8'))
            report.write_text(json.dumps(unit), encoding='utf-8')
            comparison_command = [sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc),
                                  '--source', str(source), '--unit-report', str(report), '--json']
            compared = subprocess.run(comparison_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=NO_WINDOW)
            comparison = json.loads(compared.stdout.decode('utf-8'))
            target = next(o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == 'f')
            good = comparison['status'] in ('verified', 'incomplete') and compared.returncode == 0
            good = good and unit['structured'] == sum(o['status'] == 'verified' for o in comparison.get('code_objects', []))
            good = good and all(o['reason'] for o in unit['code_objects'] if o['outcome'] != 'structured')
            row.update(result=('structured-and-matching' if target['outcome'] == 'structured' else 'refused') if good else 'MISMATCH',
                       unit=unit, comparison=comparison, comparator_exit=compared.returncode)
            if not good:
                row['error'] = 'structured output failed strict comparison or refusal lacks a reason'
            if control and context == 'direct' and not unit['complete']:
                row['error'] = 'original K50 compiler control lost coverage'
        records.append(row)
        if row.get('error'):
            failures.append(name)
        return row

    for name, text, context in scenarios():
        witness = name in ('bare_else_conditional', 'typed_returns_conditional', 'typed_literal_returns_conditional', 'nested_handlers')
        if a.witnesses_only and not witness:
            continue
        root = compile(text, name + '.py', 'exec', dont_inherit=True, optimize=0)
        check(name + '_control', root, dict(kind='compiler control'), context, True)
        def find(c):
            if c.co_name == 'f':
                return c
            for value in c.co_consts:
                if type(value) is types.CodeType:
                    found = find(value)
                    if found is not None:
                        return found
        code = find(root)
        for label, mutated, fact in mutations(code):
            nested_jump = '018_JUMP_FORWARD_absolute-exit' if MINOR == 9 else '019_JUMP_FORWARD_absolute-exit'
            exact_witness = witness and label == (nested_jump if name == 'nested_handlers' else '005_JUMP_FORWARD_absolute-exit')
            if a.witnesses_only and not exact_witness:
                continue
            if exact_witness:
                witnesses += 1
                fields = ('co_argcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize', 'co_flags', 'co_consts',
                          'co_names', 'co_varnames', 'co_filename', 'co_name', 'co_firstlineno', 'co_lnotab', 'co_freevars', 'co_cellvars')
                assert len(code.co_code) == len(mutated.co_code)
                assert all(getattr(code, field) == getattr(mutated, field) for field in fields)
            if context == 'header boundary' and label not in ('001_LOAD_FAST_other-table-slot', 'stack_-1', 'unused-constant'):
                continue
            # The larger indirect shapes repeat the metadata and protocol
            # boundaries; avoid enumerating every ordinary LOAD twice.
            if context != 'direct' and 'instruction' in fact and fact['before'][0].startswith('LOAD_'):
                continue
            if context != 'direct' and 'instruction' not in fact and label not in (
                    'flag_20', 'stack_-1', 'stack_+1', 'unused-constant', 'line-table-empty'):
                continue
            row = check(name + '_' + label, replace_f(root, lambda c, m=mutated: m), fact, context)
            if exact_witness and not a.observe:
                target = next(o for o in row.get('unit', {}).get('code_objects', []) if o['qualified_name'] == 'f')
                reason = 'legacy try normal exit is not JUMP_FORWARD' if name == 'nested_handlers' else 'legacy conditional value arm exit is not JUMP_FORWARD'
                if target['outcome'] != 'fallback' or reason not in target['reason']:
                    row['error'] = 'jump-kind witness did not reach its named guard'
                    if row['name'] not in failures:
                        failures.append(row['name'])
        (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=records, failures=failures), indent=2) + '\n', encoding='utf-8')
        print(name, len(records), 'cases;', len(failures), 'findings', flush=True)
    assert witnesses == 4, ('missing jump-kind witness', witnesses)
    if a.witnesses_only:
        assert len(records) == 8
        print(json.dumps(dict(collections.Counter(r['result'] for r in records)), sort_keys=True), flush=True)
        return int(bool(failures) and not a.observe)
    root = compile((HERE / 'k50/sources/bare_else.py').read_text(encoding='utf-8') + '\ndef peer(work, flag):\n return flag\n',
                   'child-binding.py', 'exec', dont_inherit=True, optimize=0)
    check('child-binding_control', root, dict(kind='compiler control'), 'creation site', True)
    rows = decode(root)
    fslot = next(i for i, c in enumerate(root.co_consts) if type(c) is types.CodeType and c.co_name == 'f')
    peer = next(i for i, c in enumerate(root.co_consts) if type(c) is types.CodeType and c.co_name == 'peer')
    at = next(i for i, row in enumerate(rows) if row[0] == 'LOAD_CONST' and row[1] == fslot)
    rows[at][1] = peer
    check('child-binding_other-code', recode(root, rows), dict(instruction=at, field='code-child identity', before=fslot, after=peer), 'creation site')
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=records, failures=failures), indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(collections.Counter(r['result'] for r in records)), sort_keys=True), flush=True)
    return int(bool(failures) and not a.observe)


if __name__ == '__main__':
    raise SystemExit(main())
