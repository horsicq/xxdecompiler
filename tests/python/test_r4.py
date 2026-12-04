# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K53 proof audit: every structured object must match strictly.

One-fact mutations use the project's assembler, preserve tables and positions
when bytecode size is unchanged, and pass an independent normal-edge stack
check. Children, detached bodies, open spans, protected views and value probes
use the same contract. No specimen or generated source is ever executed.
"""
import argparse
import collections
import contextlib
import dis
import importlib.util
import io
import json
import marshal
import opcode
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bc
from test_k53 import function, swap_constants
from r4_cases import mutants, well_formed, targeted_cases, SHAPES, sources


def cases():
    minor = sys.version_info[1]
    selected = {'pick', 'check_ready', 'clamp_code', 'item', 'bounded', 'report', 'restore', 'copy_bytes',
                'is_folder', 'copy_attributes', 'weights', 'first_pairs', 'skip_spaces', 'drain'}
    for path in sorted((HERE/'k53/src').glob('*.py')):
        if minor == 14 and path.stem not in ('table_order', 'try_else'):
            continue
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True, optimize=0)
        yield path.stem+'_control', code, None, False
        seen = set()
        for c in bc.tree(code):
            if c.co_name not in selected:
                continue
            for name, changed in mutants(c):
                data = marshal.dumps(changed)
                if data in seen:
                    continue
                seen.add(data)
                try:
                    valid = well_formed(changed)
                except (KeyError, IndexError, ValueError):
                    valid = False
                if valid:
                    yield path.stem+'_'+c.co_name+'_'+name, bc.rebuild(code, c.co_name, lambda _: changed), c.co_name, False
    if minor in (10, 11):
        code = bc.module('def f(a,sink):\n value=None if 3 else 3\n return sink(value,4)\n')
        yield 'scalar_anchor_control', code, 'f', False
        def missing_anchor(c):
            raw = bytearray(c.co_code)
            load = next(i for i in dis.get_instructions(c) if i.opname == 'LOAD_CONST' and type(i.argval) is int and i.argval == 4)
            raw[load.offset+1] = c.co_consts.index(None)
            return c.replace(co_code=bytes(raw))
        yield 'scalar_missing_anchor', bc.rebuild(code, 'f', missing_anchor), 'f', True
        code = bc.module('def f(x):\n value=x[0 if 1 else 1]\n return value,4\n')
        yield 'subscript_anchor_control', code, 'f', False
    if minor == 11:
        code = bc.module('def f(x):\n "doc"\n if x is None:\n  return 0\n return 0\n')
        yield 'none_table_control', code, 'f', False
        yield 'none_table_unused_none', bc.rebuild(code, 'f', lambda c: c.replace(co_consts=c.co_consts+(None,))), 'f', True
        yield 'none_table_fake_anchor', bc.rebuild(code, 'f', lambda c: c.replace(co_consts=c.co_consts+(3,None))), 'f', True
    if minor == 14:
        return
    for name, code in targeted_cases():
        yield name, code, 'f', name in ('last_unary_not', 'tail_both_raw_nones')
    if minor in (12, 13):
        for n in (63, 64, 65, 66, 129, 130):
            for kind in ('parameters', 'locals'):
                if kind == 'parameters':
                    source = 'def f('+','.join('p%d' % i for i in range(n))+'):\n if p0:\n  marker()\n return p%d\n' % (n-1)
                else:
                    source = 'def f(a):\n'+''.join(' v%d=a\n' % i for i in range(n))+' if a:\n  marker()\n return v%d\n' % (n-1)
                code = bc.module(source)
                label = 'local_boundary_%s_%d' % (kind, n)
                yield label+'_control', code, 'f', False
                def flip_last(c):
                    raw = bytearray(c.co_code)
                    load = [i for i in dis.get_instructions(c) if i.opname in ('LOAD_FAST', 'LOAD_FAST_CHECK')][-1]
                    raw[load.offset] = opcode.opmap['LOAD_FAST_CHECK' if load.opname == 'LOAD_FAST' else 'LOAD_FAST']
                    return c.replace(co_code=bytes(raw))
                yield label+'_wrong_check', bc.rebuild(code, 'f', flip_last), 'f', True
        code = bc.module('def f('+','.join('p%d' % i for i in range(65))+'):\n return p64\n')
        yield 'local_entry_65_control', code, 'f', False
        yield 'local_entry_65_wrong_check', bc.rebuild(code, 'f', flip_last), 'f', True
        code = bc.module('def f('+','.join('p%d' % i for i in range(65))+'):\n return p64, p64\n')
        yield 'local_repeated_65_control', code, 'f', False
        def flip_repeat(c, index):
            raw = bytearray(c.co_code)
            loads = [i for i in dis.get_instructions(c) if i.opname in ('LOAD_FAST', 'LOAD_FAST_CHECK')]
            load = loads[index]
            raw[load.offset] = opcode.opmap['LOAD_FAST_CHECK' if load.opname == 'LOAD_FAST' else 'LOAD_FAST']
            return c.replace(co_code=bytes(raw))
        yield 'local_repeated_65_first_wrong', bc.rebuild(code, 'f', lambda c: flip_repeat(c, 0)), 'f', True
        yield 'local_repeated_65_second_wrong', bc.rebuild(code, 'f', lambda c: flip_repeat(c, -1)), 'f', True
        code = bc.module('def f(a, xs):\n result=[a for a in xs]\n return a, result\n')
        yield 'inline_restore_control', code, 'f', False
        def unchecked_restore(c):
            raw = bytearray(c.co_code)
            loads = [i for i in dis.get_instructions(c) if i.opname == 'LOAD_FAST_CHECK' and i.argval == 'a']
            assert loads
            raw[loads[-1].offset] = opcode.opmap['LOAD_FAST']
            return c.replace(co_code=bytes(raw))
        yield 'inline_restore_missing_check', bc.rebuild(code, 'f', unchecked_restore), 'f', True
        code = bc.module('def f(a):\n def inner():\n  return a\n return inner\n')
        yield 'closure_cell_control', code, 'f', False
        def checked_cell(c):
            raw = bytearray(c.co_code)
            load = next(i for i in dis.get_instructions(c) if i.opname in ('LOAD_CLOSURE', 'LOAD_FAST') and i.argval == 'a')
            raw[load.offset] = opcode.opmap['LOAD_FAST_CHECK']
            return c.replace(co_code=bytes(raw))
        yield 'closure_cell_wrong_load', bc.rebuild(code, 'f', checked_cell), 'f', True
    if minor == 13:
        code = bc.module('def f(subject):\n match subject:\n  case [item]:\n   return item\n  case _:\n   return None\n')
        yield 'match_length_control', code, 'f', False
        def bool_length(c):
            raw = bytearray(c.co_code)
            compare = next(i for i in dis.get_instructions(c) if i.opname == 'COMPARE_OP')
            raw[compare.offset+1] ^= 16
            return c.replace(co_code=bytes(raw))
        yield 'match_length_wrong_bool', bc.rebuild(code, 'f', bool_length), 'f', True
    code = bc.module('def f(sink, c):\n return sink((lambda: 1) if c else (lambda: 2))\n')
    yield 'child_identity_control', code, 'f', False
    def other_child(c):
        slots = [i for i, value in enumerate(c.co_consts) if type(value) is type(c)]
        assert len(slots) == 2
        return swap_constants(c, *slots)
    yield 'child_identity_table_swap', bc.rebuild(code, 'f', other_child), 'f', False
    suite = ' try:\n  x=b(v)\n except ValueError:\n  continue\n else:\n  sink("body",x)\n'
    code = bc.module('def f(a,b,sink):\n for v in a:\n'+''.join(' '+line+'\n' for line in (suite*33).splitlines())+' return a\n')
    yield 'try_retry_33_candidates', code, 'f', False
    for shape, body in SHAPES.items():
        for context, source in sources(body):
            code = compile(source, shape+'_'+context, 'exec', dont_inherit=True, optimize=0)
            yield shape+'_'+context+'_control', code, 'f', False
            c = function(code, 'f')
            selected = set()
            for name, changed in mutants(c):
                family = name.split('_')[0]
                if family in ('target', 'operand', 'opcode', 'exception'):
                    if family in selected:
                        continue
                elif name not in ('stack_extra', 'no_lines', 'flag_1', 'unused_constant'):
                    continue
                try:
                    valid = well_formed(changed)
                except (KeyError, IndexError, ValueError):
                    valid = False
                if valid:
                    selected.add(family)
                    yield shape+'_'+context+'_'+name, bc.rebuild(code, 'f', lambda _: changed), 'f', False


def main():
    p = argparse.ArgumentParser(description=__doc__)
    native = p.add_mutually_exclusive_group(required=True)
    native.add_argument('--driver', type=Path)
    native.add_argument('--console', type=Path)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--comparator-cli', action='store_true')
    p.add_argument('--resume', action='store_true')
    p.add_argument('--only', help='run names containing this text')
    p.add_argument('--observe', action='store_true', help='retain the pre-fix ledger without stopping on mismatches')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    rows, failures, counts = [], [], collections.Counter()
    no_window = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
    for name, code, target, refused in cases():
        if a.only and a.only not in name:
            continue
        saved = a.work/(name+'.result.json')
        if a.resume and saved.exists():
            row = json.loads(saved.read_text(encoding='utf-8'))
            # Old exploratory ledgers treated a named input-validation
            # refusal as a harness error; replay it under the final contract.
            if row['errors'] != ['missing explicit refusal']:
                rows.append(row); counts[row['outcome']] += 1
                if row['errors']: failures.append(name)
                continue
        pyc = a.work/(name+'.pyc')
        output = a.work/(name+'.py')
        report = a.work/(name+'.unit.json')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
        command = ([str(a.console.resolve()), str(pyc), '--report', '--output', str(output)] if a.console
                   else [str(a.driver.resolve()), str(pyc), str(output)])
        proc = subprocess.run(command, capture_output=True, timeout=60, creationflags=no_window)
        errors, unit = [], {}
        if proc.returncode == 1 and not proc.stdout:
            outcome, result = 'refused', dict(status='refused', reason=proc.stderr.decode('utf-8', 'replace'))
        elif proc.returncode not in (0, 2):
            outcome, result = 'MISMATCH', dict(status='native failure', exit=proc.returncode)
            errors.append('native failure')
        else:
            unit = json.loads(proc.stdout)
            report.write_bytes(proc.stdout)
            if a.comparator_cli:
                compare_command = [sys.executable, '-I', '-B', str(HERE/'compare_code.py'), '--original', str(pyc),
                                   '--source', str(output), '--unit-report', str(report), '--json']
                # Exercise the unchanged --unit-report argument parser in the
                # already-running matching interpreter, avoiding one interpreter
                # startup per mutation. main only compiles and compares data.
                previous = sys.argv
                sys.argv = compare_command[3:]
                captured = io.StringIO()
                try:
                    with contextlib.redirect_stdout(captured):
                        oracle.main()
                finally:
                    sys.argv = previous
                result = json.loads(captured.getvalue())
            else:
                result = oracle.compare_paths(pyc, output, unit=unit)
            if result['status'] not in ('verified', 'incomplete'):
                errors.append('strict comparison failed')
            if unit['structured'] != sum(r['status'] == 'verified' for r in result.get('code_objects', [])):
                errors.append('structured object without strict verification')
            if any(not r['reason'] for r in unit['code_objects'] if r['outcome'] in ('fallback', 'failed')):
                errors.append('missing explicit refusal')
            if name.endswith('_control') and unit['failed']:
                errors.append('compiler control failed validation')
            bodies = [r for r in unit['code_objects'] if target is None or r['qualified_name'].split('.')[-1] == target]
            if (name in ('inline_restore_control', 'closure_cell_control', 'match_length_control', 'local_entry_65_control', 'local_repeated_65_control', 'scalar_anchor_control', 'subscript_anchor_control', 'none_table_control') or name.startswith('local_boundary_') and name.endswith('_control')) and (not bodies or any(r['outcome'] != 'structured' for r in bodies)):
                errors.append('compiler control lost its verified recovery')
            if refused and (not bodies or any(r['outcome'] != 'fallback' for r in bodies)):
                errors.append('known hostile shape did not fall back')
            outcome = ('MISMATCH' if errors else 'structured-and-matching' if any(r['outcome'] == 'structured' for r in bodies) else 'refused')
        row = dict(name=name, release='%d.%d' % sys.version_info[:2], target=target, outcome=outcome,
                   unit=unit, comparison=result, errors=errors)
        rows.append(row)
        counts[outcome] += 1
        (a.work/(name+'.result.json')).write_text(json.dumps(row, indent=2)+'\n', encoding='utf-8')
        if errors:
            failures.append(name)
            print(name, errors, result.get('reason'), flush=True)
    summary = dict(interpreter=oracle.fingerprint(), counts=dict(counts), rows=rows, failures=failures)
    (a.work/'summary.json').write_text(json.dumps(summary, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(dict(cases=len(rows), counts=dict(counts), failures=len(failures))), flush=True)
    return int(bool(failures) and not a.observe)


if __name__ == '__main__':
    raise SystemExit(main())
