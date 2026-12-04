# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only detached publication, scope and strict-oracle regressions."""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_source import write_pyc


def tree(code):
    yield code
    for value in code.co_consts:
        if type(value) is types.CodeType:
            yield from tree(value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--console', type=Path)
    parser.add_argument('--api', type=Path)
    parser.add_argument('--work', required=True, type=Path)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    counts = collections.Counter()
    prefix = 'with guard:\n try:\n  action()\n finally:\n  if guard: cleanup()\n'
    regressions = {
        'ambiguous': prefix + 'if branch:\n def same(x): return x + 1\nelse:\n def same(x): return x - 1\ndef safe(x): return x\n',
        'super_binding': prefix + 'super = factory\nclass Sample:\n def reset(self, *args, **kwargs):\n  super().reset(*args, **kwargs)\ndef safe(x): return x\n',
        'protected': prefix + 'def protected(x):\n try:\n  return x + 1\n except ValueError:\n  return 0\ndef safe(x): return x\n',
        'inlined_lambda_scope': prefix + 'callbacks = [lambda *items: items for item in values]\ndef safe(x): return x\n',
    }
    for name, text in regressions.items():
        pyc = args.work / (name + '.pyc')
        output = pyc.with_suffix('.py')
        original = compile(text, name, 'exec', dont_inherit=True)
        write_pyc(pyc, original)
        proc = subprocess.run([str(args.driver), str(pyc), str(output)], capture_output=True, text=True, timeout=30)
        assert proc.returncode == 2, (name, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] == 'incomplete', (name, result)
        assert unit['structured'] == sum(row['status'] == 'verified' for row in result['code_objects']), result
        counts['context_regressions'] += 1
    # An allocation/work refusal halfway through a signature must not leave
    # partial Python text behind. Generated code is compiled, never executed.
    original = compile(prefix + ''.join('def f%d(a, /, b, *args, key, **kwargs): return a\n' % i for i in range(20)), 'budget', 'exec', dont_inherit=True)
    pyc = args.work / 'budget.pyc'
    write_pyc(pyc, original)
    for budget in (1, 50, 250, 1000):
        output = args.work / ('budget-%d.py' % budget)
        proc = subprocess.run([str(args.driver), str(pyc), str(output), str(budget)], capture_output=True, text=True, timeout=30)
        assert proc.returncode in (1, 2), proc.stderr
        if output.exists():
            compile(output.read_bytes(), 'budget-output', 'exec', dont_inherit=True)
        counts['budget_rollbacks'] += 1
    for fixture in sorted((HERE / 'fixtures/src/detached').glob('*.py')):
        original = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True)
        pyc = args.work / (fixture.stem + '.pyc')
        output = pyc.with_suffix('.py')
        write_pyc(pyc, original)
        proc = subprocess.run([str(args.driver), str(pyc), str(output)], capture_output=True, text=True, timeout=30)
        assert proc.returncode in (0, 2), (fixture.name, proc.stderr)
        unit = json.loads(proc.stdout)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        assert comparison['status'] in ('verified', 'incomplete'), (fixture.name, comparison)
        assert sum(c['status'] == 'verified' for c in comparison['code_objects']) == unit['structured'], comparison
        counts['fixtures'] += 1
        counts['verified_objects'] += unit['structured']
        if fixture.stem != 'safety':
            continue
        codes = list(tree(original))
        def entry(name):
            return unit['code_objects'][next(i for i, c in enumerate(codes) if c.co_name == name)]
        assert entry('<module>')['outcome'] == 'fallback', unit
        for name in ('power', 'parameters', 'good', 'enclosing', 'child', '<lambda>'):
            assert entry(name)['outcome'] == 'structured', (name, unit)
        for name in ('cell', 'implicit_cell'):
            assert entry(name)['outcome'] == 'structured', (name, unit)
        for name in ('Opaque',):
            assert entry(name)['outcome'] == 'fallback', (name, unit)
        assert entry('imported_call')['outcome'] == 'structured', unit
        outcomes = oracle.comparison_outcomes(original, unit)
        if args.api:
            index = next(i for i, c in enumerate(codes) if c.co_name == 'parameters')
            api = subprocess.run([str(args.api), str(pyc), str(index)], capture_output=True, text=True, timeout=30)
            assert api.returncode == 0, (api.stdout, api.stderr)
            counts['api_boundary_groups'] += 13
        printed = output.read_text(encoding='utf-8')
        for before, after in ((' ** value', ' ** (value + 1)'), ('value + 2', 'value - 2'), ('__value + value', '__value - value')):
            assert before in printed, (before, printed)
            wrong = compile(printed.replace(before, after, 1), 'mutation', 'exec', dont_inherit=True)
            result = oracle.compare_objects(original, wrong, outcomes)
            assert result['status'] == 'mismatch', result
            assert not any(row['status'] == 'verified' for row in result['code_objects']), result
            counts['mutations_detected'] += 1
        # Parent-only facts must never earn equivalence credit.
        result = oracle.compare_objects(original, compile(printed + '\nparent_unknown = 99\n', 'opaque-change', 'exec', dont_inherit=True), outcomes)
        assert result['status'] == 'incomplete', result
        assert result['code_objects'][0]['status'] == 'fallback', result
        counts['opaque_parent_uncredited'] += 1
        if args.console:
            listing = subprocess.run([str(args.console), str(pyc), '--list'], capture_output=True, text=True, timeout=30)
            assert listing.returncode == 0 and 'structured' in listing.stdout and 'fallback' in listing.stdout, listing
            for name in ('parameters', 'good', 'cell', '<lambda>', 'imported_call'):
                index = next(i for i, c in enumerate(codes) if c.co_name == name)
                selected = subprocess.run([str(args.console), str(pyc), '--decompile', '#%d' % index], capture_output=True, text=True, timeout=30)
                assert selected.returncode in (0, 2), selected.stderr
                candidate = compile(selected.stdout, 'selected', 'exec', dont_inherit=True)
                if name in ('parameters', '<lambda>', 'good', 'cell', 'imported_call'):
                    child = next(c for c in tree(candidate) if c.co_name == name)
                    result = oracle.compare_objects(codes[index], child)
                    assert result['status'] == 'verified', result
                    assert 'structured' in selected.stderr, selected.stderr
                else:
                    assert 'fallback' in selected.stderr, selected.stderr
                counts['console_selections'] += 1
            by_name = subprocess.run([str(args.console), str(pyc), '--decompile', 'parameters'], capture_output=True, text=True, timeout=30)
            assert by_name.returncode == 0 and 'def parameters' in by_name.stdout, by_name.stderr
            counts['console_selections'] += 1
            module = subprocess.run([str(args.console), str(pyc), '--decompile', '#0'], capture_output=True, text=True, timeout=30)
            assert module.returncode == 2 and module.stdout == printed, module.stderr
            missing = subprocess.run([str(args.console), str(pyc), '--decompile', '#%d' % len(codes)], capture_output=True, text=True, timeout=30)
            assert missing.returncode == 1 and not missing.stdout, missing.stderr
            counts['console_selections'] += 2
    (args.work / 'results.json').write_text(json.dumps({'interpreter': oracle.fingerprint(), 'counts': counts}, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(counts), sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())
