# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only elif contexts, real creation sites and detached selections."""
import argparse
import ast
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
from table_history_snapshots import snapshot_path


def tree(code):
    yield code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            yield from tree(child)


def signature(node):
    fields = ('args', 'returns', 'decorator_list', 'type_params') if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)) else ('bases', 'keywords', 'decorator_list', 'type_params')
    def value(x):
        return ast.dump(x, include_attributes=False) if isinstance(x, ast.AST) else [value(v) for v in x] if isinstance(x, list) else x
    return {f: value(getattr(node, f, None)) for f in fields}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--selection', required=True, type=Path)
    p.add_argument('--console', type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    counts = collections.Counter()
    rows = []
    for fixture in sorted((HERE / 'elif/src').glob('*.py')):
        original = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
        codes = list(tree(original))
        parents = {id(child): parent_index for parent_index, parent in enumerate(codes)
                   for child in parent.co_consts if type(child) is types.CodeType}
        pyc, output = a.work / (fixture.stem + '.pyc'), a.work / fixture.name
        write_pyc(pyc, original)
        proc = subprocess.run([str(a.driver), str(pyc), str(output)], capture_output=True, text=True, timeout=30)
        assert proc.returncode in (0, 2), (fixture.name, proc.stderr)
        unit = json.loads(proc.stdout)
        compared = oracle.compare_paths(pyc, output, unit=unit)
        assert compared['status'] in ('verified', 'incomplete'), (fixture.name, compared)
        assert unit['structured'] == sum(r['status'] == 'verified' for r in compared['code_objects']), compared
        text = output.read_text(encoding='utf-8')
        if fixture.stem != 'detached' and not fixture.stem.startswith('selection'):
            assert 'elif ' in text, (fixture.name, text, unit)
        if fixture.stem in ('module', 'loops', 'protected', 'match_cases') or fixture.stem.startswith('selection'):
            assert unit['complete'], (fixture.name, unit)
        if fixture.stem == 'function_class':
            # The exact class prologue and branch scope now recover together.
            assert unit['code_objects'][2]['outcome'] == ('fallback' if sys.version_info.minor in (10,12) else 'structured'), unit
            assert unit['fallback'] == (1 if sys.version_info.minor in (10,12) else 0), unit
        if fixture.stem == 'comments' and unit['fallback']:
            assert '# FALLBACK' in text and 'elif second:' in text, text
            counts['fallback_comments_retained'] += 1
        if fixture.stem == 'comments_owned':
            assert 'else:\n    def opaque' in text and 'elif second:' not in text, text
            counts['else_owned_fallback_retained'] += 1
        snapshot = snapshot_path(HERE / 'elif/expected' / tag / fixture.name)
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        else:
            assert snapshot.read_bytes() == output.read_bytes(), ('snapshot differs', snapshot)
        rows.append(dict(fixture=fixture.name, unit=unit, comparison=compared))
        counts['fixtures'] += 1
        counts['verified_objects'] += unit['structured']
        if fixture.stem not in ('detached', 'comments', 'comments_owned') and not fixture.stem.startswith('selection'):
            continue
        original_nodes = [n for n in ast.walk(ast.parse(fixture.read_bytes())) if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef))]
        for index, code in enumerate(codes[1:], 1):
            selected = a.work / ('%s-%d.py' % (fixture.stem, index))
            run = subprocess.run([str(a.selection), str(pyc), str(selected), str(index)], capture_output=True, text=True, timeout=30)
            assert run.returncode in (0, 2), (fixture.name, index, run.stderr)
            report = json.loads(run.stdout)
            source = selected.read_text(encoding='utf-8')
            candidate = compile(source, '<selection>', 'exec', dont_inherit=True)
            if code.co_name == '<genexpr>':
                assert run.returncode == 2 and report['code_objects'][index]['outcome'] == 'fallback', report
                assert '# detached definition;' not in source, source
                counts['implicit_iterator_signature_refusals'] += 1
                if a.console:
                    console = subprocess.run([str(a.console), str(pyc), '--decompile', '#%d' % index], capture_output=True, text=True, timeout=5)
                    assert console.returncode == 2 and console.stdout == source, (console.returncode, console.stderr)
                    counts['console_selections'] += 1
                continue
            printed_codes = list(tree(candidate))
            known = unit['code_objects'][parents[id(code)]]['outcome'] == 'structured'
            if known:
                assert '# detached definition;' not in source or code.co_name == 'method', source
                candidates = [v for v in printed_codes if getattr(v, 'co_qualname', v.co_name) == getattr(code, 'co_qualname', code.co_name)]
                assert candidates, (code.co_name, source)
                if report['code_objects'][index]['outcome'] == 'structured':
                    result = oracle.compare_objects(code, candidates[0])
                    assert result['status'] == 'verified', (fixture.name, code.co_name, result, source)
                # Check all parent-owned signature facts independently of the
                # selected body's comparator credit, including repeated names.
                if code.co_name == '<lambda>':
                    expected = next(n for n in ast.walk(ast.parse(fixture.read_bytes())) if isinstance(n, ast.Lambda))
                    actual = next(n for n in ast.walk(ast.parse(source)) if isinstance(n, ast.Lambda))
                    assert ast.dump(expected.args) == ast.dump(actual.args)
                else:
                    start = code.co_firstlineno
                    expected = next(n for n in original_nodes if n.name == code.co_name and min([n.lineno] + [d.lineno for d in n.decorator_list]) == start)
                    actual = next(n for n in ast.walk(ast.parse(source)) if isinstance(n, type(expected)) and n.name == code.co_name)
                    assert signature(expected) == signature(actual), (code.co_name, signature(expected), signature(actual), source)
                counts['real_creation_sites'] += 1
            else:
                assert '# detached definition;' in source or report['code_objects'][index]['outcome'] == 'fallback', source
                counts['opaque_creation_sites'] += 1
            # Context may be printed, but no unrelated body receives credit.
            selected_names = {getattr(v, 'co_qualname', v.co_name) for v in tree(code)}
            assert all(r['outcome'] != 'structured' or r['qualified_name'] in selected_names for r in report['code_objects']), report
            counts['api_selections'] += 1
            if a.console:
                for selector in ('#%d' % index, code.co_name):
                    console = subprocess.run([str(a.console), str(pyc), '--decompile', selector], capture_output=True, text=True, timeout=30)
                    assert console.returncode in (0, 2), console.stderr
                    if selector.startswith('#') or code.co_name != 'repeated':
                        assert console.stdout == source, (selector, console.stdout, source)
                    counts['console_selections'] += 1
        # Output/work failures must remain atomic and bounded.
        for budget, limit in ((1, 0), (50, 0), (0, 10)):
            capped = a.work / ('%s-limit-%d-%d.py' % (fixture.stem, budget, limit))
            run = subprocess.run([str(a.selection), str(pyc), str(capped), '1', str(budget), str(limit)], capture_output=True, text=True, timeout=30)
            assert run.returncode in (1, 2), (run.returncode, run.stdout)
            if capped.exists(): compile(capped.read_bytes(), '<capped>', 'exec', dont_inherit=True)
            counts['selection_limits'] += 1
    # Line/position tables can differ; those fields are deliberately excluded
    # by the unchanged comparator. Opcode/exception/scope equality is required.
    nested = 'if first:\n one()\nelse:\n if second:\n  two()\n else:\n  three()\n'
    flat = 'if first:\n one()\nelif second:\n two()\nelse:\n three()\n'
    b, c = compile(nested, '<nested>', 'exec', dont_inherit=True), compile(flat, '<flat>', 'exec', dont_inherit=True)
    proof = oracle.compare_objects(b, c)
    assert proof['status'] == 'verified', proof
    line_tables_equal = (b.co_linetable == c.co_linetable) if hasattr(b, 'co_linetable') else b.co_lnotab == c.co_lnotab
    result = dict(interpreter=oracle.fingerprint(), counts=counts, rows=rows, spelling_probe=proof, line_tables_equal=line_tables_equal)
    (a.work / 'report.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(counts=counts, line_tables_equal=line_tables_equal)), flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
