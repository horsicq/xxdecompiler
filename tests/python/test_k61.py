# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""One-field exception-table mutations and protected literal returns, compile only."""
import argparse
import ast
import collections
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as helpers


def tree(code):
    yield code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            yield from tree(child)


def mutants(code):
    yield ('control', code)
    if sys.version_info[:2] < (3, 11):
        return
    entries = helpers.table_parse(code.co_exceptiontable)
    starts = [i.offset for i in dis.get_instructions(code)] + [len(code.co_code)]
    for i, original in enumerate(entries):
        changes = [('delete', None)]
        for field in range(5):
            values = [original[field] ^ 1] if field == 4 else (
                [original[field] - 1, original[field] + 1] if field == 3 else
                ([e[2] for e in entries if e[2] != original[2]] if field == 2 else
                 [starts[j] for j in (starts.index(original[field]) - 1, starts.index(original[field]) + 1)
                  if 0 <= j < len(starts)]))
            for value in values:
                if value < 0:
                    continue
                edited = list(original)
                edited[field] = value
                if edited[0] < edited[1]:
                    changes.append((str(field) + '=' + str(value), edited))
        for name, edited in changes:
            table = [list(e) for e in entries]
            if edited is None:
                del table[i]
            else:
                table[i] = edited
            # Overlapping entries are a malformed-input case, tested separately
            # by the existing damaged gate. Keep these mutants structurally valid.
            if any(a[1] > b[0] for a, b in zip(table, table[1:])):
                continue
            yield ('entry-%d-%s' % (i, name), code.replace(co_exceptiontable=helpers.table_build(table)))


def fixture_source():
    """The complete version-dependent input owned by the coverage snapshot."""
    text = (HERE / 'k61/src/coverage.py').read_text()
    if sys.version_info[:2] >= (3, 11):
        text += '\n' + (HERE / 'k61/src/protocols.py').read_text()
    return text + '\n' + (HERE / 'k61/src/expressions.py').read_text()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--snapshots-only', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    text = fixture_source()
    fixture = compile(text, 'coverage.py', 'exec', dont_inherit=True)
    fixture_pyc, fixture_out = a.work / 'coverage.pyc', a.work / 'coverage.py'
    fixture_pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(fixture))
    proc = subprocess.run([str(a.driver.resolve()), str(fixture_pyc), str(fixture_out)], capture_output=True, timeout=120,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode in (0, 2), (proc.returncode, proc.stderr)
    unit = json.loads(proc.stdout)
    comparison = oracle.compare_paths(fixture_pyc, fixture_out, unit=unit)
    assert comparison['status'] in ('verified', 'incomplete'), comparison
    assert sum(o['status'] == 'verified' for o in comparison['code_objects']) == unit['structured'], comparison
    snapshot = HERE / 'k61/expected' / ('py%d%d' % sys.version_info[:2]) / 'coverage.py'
    if a.update_snapshots:
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        snapshot.write_bytes(fixture_out.read_bytes())
    else:
        assert snapshot.read_bytes() == fixture_out.read_bytes(), 'coverage snapshot differs'
    if a.snapshots_only:
        return 0
    sources = {n.name: ast.get_source_segment(text, n) + '\n' for n in ast.parse(text).body if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef))}
    results, problems = [], []
    for name, source in sources.items():
        original = next(c for c in tree(compile(source, '<k61>', 'exec', dont_inherit=True)) if c.co_name == name)
        cases = list(mutants(original))
        if name in ('nested_async_exit', 'split_group'):
            # One edit per field per entry is sufficient for these additional
            # protocols; the primary fixture checks both boundary directions.
            unique = {}
            for case in cases:
                unique.setdefault(case[0].split('=')[0], case)
            cases = list(unique.values())
        if sys.version_info[:2] in ((3, 10), (3, 11)) and name == 'literal_return':
            raw = bytearray(original.co_code)
            ins = next(i for i in dis.get_instructions(original) if i.opname == 'LOAD_CONST' and i.argval == 5)
            raw[ins.offset + 1] = original.co_consts.index(7)
            cases.append(('retained-constant', original.replace(co_code=bytes(raw))))
        for nested in (False, True):
            # A damaged child can invalidate its entire marshal module. Keep
            # each one-field experiment isolated from every positive control.
            batch = 1
            chunks = [cases[i:i + batch] for i in range(0, len(cases), batch)]
            for chunk, selected in enumerate(chunks):
                pieces = []
                for i, (case, code) in enumerate(selected):
                    renamed = source.replace('def ' + name + '(', 'def ' + name + '__%d(' % i, 1)
                    if nested:
                        renamed = 'def outer_%d():\n' % i + ''.join('    ' + line for line in renamed.splitlines(True))
                    pieces.append(renamed)
                module = compile('\n\n'.join(pieces), '<k61>', 'exec', dont_inherit=True)
                def edit(code):
                    code = code.replace(co_consts=tuple(edit(x) if type(x) is types.CodeType else x for x in code.co_consts))
                    if code.co_name.startswith(name + '__'):
                        i = int(code.co_name.rsplit('__', 1)[1])
                        changed = selected[i][1]
                        fields = dict(co_code=changed.co_code)
                        if sys.version_info >= (3, 11):
                            fields['co_exceptiontable'] = changed.co_exceptiontable
                        code = code.replace(**fields)
                    return code
                # CodeType.replace in 3.14 drops the locals-plus parameter
                # kind bits. Preserve the compiled marshal envelope and edit
                # only the two byte-string fields this test actually mutates.
                if sys.version_info < (3, 14):
                    module = edit(module)
                stem = a.work / ('%s-%d-%d' % (name, nested, chunk))
                pyc, output = stem.with_suffix('.pyc'), stem.with_suffix('.py')
                payload = importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(module)
                if sys.version_info >= (3, 14):
                    target = next(c for c in tree(module) if c.co_name == name + '__0')
                    for old, new in ((target.co_code, selected[0][1].co_code),
                                     (target.co_exceptiontable, selected[0][1].co_exceptiontable)):
                        if old == new:
                            continue
                        patterns = [bytes([kind]) + len(old).to_bytes(4, 'little') + old for kind in (0x73, 0xf3)]
                        found = [pattern for pattern in patterns if payload.count(pattern)]
                        assert len(found) == 1 and payload.count(found[0]) == 1, 'ambiguous serialized field'
                        payload = payload.replace(found[0], found[0][:1] + len(new).to_bytes(4, 'little') + new)
                pyc.write_bytes(payload)
                run = subprocess.run([str(a.driver.resolve()), str(pyc), str(output)], capture_output=True, timeout=120,
                                     creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
                if run.returncode not in (0, 2):
                    problems.append('%s: driver exit %s' % (stem.name, run.returncode))
                    continue
                unit = json.loads(run.stdout)
                comparison = oracle.compare_paths(pyc, output, unit=unit)
                structured = sum(x['status'] == 'verified' for x in comparison['code_objects'])
                damaged = selected[0][0] != 'control' and unit['failed'] and not unit['structured']
                if not damaged and (comparison['status'] not in ('verified', 'incomplete') or structured != unit['structured'] or unit['failed']):
                    problems.append('%s: %s %s' % (stem.name, comparison['status'], comparison.get('reason')))
                for obj in unit['code_objects']:
                    short = obj['qualified_name'].rsplit('.', 1)[-1]
                    if not short.startswith(name + '__'):
                        continue
                    index = int(short.rsplit('__', 1)[1])
                    case = selected[index][0]
                    if case == 'control' and obj['outcome'] != 'structured':
                        problems.append('%s control lost: %s' % (name, obj['reason']))
                    results.append(dict(function=name, nested=nested, case=case, outcome=obj['outcome'], reason=obj['reason']))
    from test_k61_expressions import run_cases
    expression_results, expression_problems = run_cases(a.driver, a.work / 'expressions', mutants)
    results.extend(expression_results)
    problems.extend(expression_problems)
    summary = dict(release='py%d%d' % sys.version_info[:2], counts=collections.Counter(r['outcome'] for r in results),
                   cases=results, problems=problems)
    (a.work / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(summary['release'], summary['counts'], problems)
    return bool(problems)


if __name__ == '__main__':
    raise SystemExit(main())
