# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original legacy shape regressions and strict oracle admission tests.

Only compile, marshal, disassemble and compare. Never execute fixture/output.
"""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

sys.path.insert(0, str(Path(__file__).resolve().parent))
import compare_code as oracle


def replace(code, **changes):
    if hasattr(code, 'replace'):
        return code.replace(**changes)
    fields = ('co_argcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize', 'co_flags',
              'co_code', 'co_consts', 'co_names', 'co_varnames', 'co_filename', 'co_name',
              'co_firstlineno', 'co_lnotab', 'co_freevars', 'co_cellvars')
    return types.CodeType(*(changes.get(field, getattr(code, field)) for field in fields))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    root = Path(__file__).resolve().parent / 'legacy_strict'
    expected = root / 'expected' / tag
    if args.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    header = 12 if sys.version_info[:2] < (3, 7) else 16
    results = []
    for fixture in sorted((root / 'fixtures').glob('*.py')):
        code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
        pyc = args.work / (fixture.stem + '.pyc')
        source = pyc.with_suffix('.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(header - 4) + marshal.dumps(code))
        proc = subprocess.run([args.driver, str(pyc), str(source)], stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=30)
        assert proc.returncode in (0, 2), (fixture.name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout.decode('utf-8'))
        report = args.work / (fixture.stem + '.unit.json')
        report.write_text(json.dumps(unit, indent=2)+'\n', encoding='utf-8')
        result = oracle.compare_paths(pyc, source, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (fixture.name, result)
        if fixture.stem == 'map_order' or fixture.stem.startswith('long_display') or fixture.stem == 'calls' and sys.version_info[:2] < (3, 9):
            assert unit['complete'], (fixture.name, unit)
        if fixture.stem == 'calls':
            required = {'keywords_only', 'merged_keywords', 'explicit_empty', 'literal_keywords',
                        'named_after_star', 'two_literal_keywords', 'empty_literal_keywords'}
            if sys.version_info[:2] < (3, 9):
                required.update(('expand', 'expand_twice', 'tuple_display'))
            assert required <= {r['qualified_name'] for r in unit['code_objects'] if r['outcome'] == 'structured'}
        if fixture.stem == 'folded_slots':
            assert {'positional', 'display', 'configured', 'explicit_literal'} <= {r['qualified_name'] for r in unit['code_objects'] if r['outcome'] == 'structured'}
            if sys.version_info[:2] == (3, 6):
                # K40: the 3.6 scalar fold history is rebuilt; this body was a fallback before.
                assert next(r for r in unit['code_objects'] if r['qualified_name'] == 'folded_history')['outcome'] == 'structured'
        if fixture.stem == 'loop_boundaries':
            assert {'plain', 'exhausted', 'until', 'selected_loop'} <= {r['qualified_name'] for r in unit['code_objects'] if r['outcome'] == 'structured'}
        if fixture.stem == 'assertions':
            assert 'explicit_keyword' in {r['qualified_name'] for r in unit['code_objects'] if r['outcome'] == 'structured'}
        text = source.read_bytes()
        snapshot = expected / fixture.name
        if args.update_snapshots:
            snapshot.write_bytes(text)
        assert snapshot.read_bytes() == text, (tag, fixture.name, 'snapshot differs')
        # Exercise the actual --unit-report CLI, including release admission.
        cli = subprocess.run([sys.executable, '-I', '-B', str(Path(oracle.__file__).resolve()),
                              '--original', str(pyc), '--source', str(source), '--unit-report', str(report), '--json'],
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert cli.returncode == 0, (fixture.name, cli.stdout, cli.stderr)
        assert json.loads(cli.stdout.decode('utf-8'))['status'] == result['status']
        results.append(dict(fixture=fixture.name, unit=unit, comparison=result))
    code = compile('value = 7\n', '<own mutation>', 'exec', dont_inherit=True)
    mutations = dict(co_stacksize=code.co_stacksize+1, co_flags=code.co_flags ^ 32,
                     co_names=('renamed',), co_consts=(True, None), co_name='changed')
    for field, value in mutations.items():
        assert oracle.compare_objects(code, replace(code, **{field: value}))['status'] == 'mismatch', field
    assert oracle.compare_objects(replace(code, co_consts=(0.0, None)),
                                  replace(code, co_consts=(-0.0, None)))['status'] == 'mismatch'
    assert oracle.compare_objects(code, replace(code, co_firstlineno=99, co_filename='elsewhere'))['status'] == 'verified'
    pyc = args.work / 'header.pyc'
    valid = importlib.util.MAGIC_NUMBER + bytes(header-4) + marshal.dumps(code)
    pyc.write_bytes(valid)
    assert oracle.compare_objects(code, oracle.load_pyc(pyc))['status'] == 'verified'
    invalid = [valid[:header], valid + b'x', b'xxxx' + valid[4:]]
    if header == 16:
        invalid.append(valid[:4] + (2).to_bytes(4, 'little') + valid[8:])
    else:
        # 3.6 stores an unrestricted timestamp at this position, not flags.
        pyc.write_bytes(valid[:4] + bytes((255, 255, 255, 255)) + valid[8:])
        assert oracle.compare_objects(code, oracle.load_pyc(pyc))['status'] == 'verified'
    for data in invalid:
        pyc.write_bytes(data)
        try:
            oracle.load_pyc(pyc)
        except (ValueError, EOFError, TypeError):
            pass
        else:
            raise AssertionError('malformed pyc accepted')
    pyc.write_bytes(valid)
    source = pyc.with_suffix('.py')
    source.write_text('value = 7\n', encoding='utf-8')
    bad_units = [dict(structured=1, code_objects=[]),
                 dict(structured=0, code_objects=[dict(outcome='structured')]),
                 dict(structured=1, complete=False, code_objects=[dict(outcome='structured')]),
                 dict(structured=1, code_objects=[dict(outcome='unknown')])]
    for unit in bad_units:
        assert oracle.compare_paths(pyc, source, unit=unit)['status'] == 'invalid_input'
    orphan = 0
    if sys.version_info[:2] < (3, 9):
        import dis
        module = compile('def orphan(left, right):\n return (*left, *right)\n', '<own malformed>', 'exec', dont_inherit=True)
        child = module.co_consts[0]
        raw = bytearray(child.co_code)
        at = next(i.offset for i in dis.get_instructions(child) if i.opname == 'BUILD_TUPLE_UNPACK')
        raw[at] = dis.opmap['BUILD_TUPLE_UNPACK_WITH_CALL']
        module = replace(module, co_consts=(replace(child, co_code=bytes(raw)),) + module.co_consts[1:])
        pyc = args.work / 'orphan.pyc'
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(header-4) + marshal.dumps(module))
        proc = subprocess.run([args.driver, str(pyc), str(pyc.with_suffix('.py'))],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert proc.returncode in (1, 2), (proc.returncode, proc.stdout)
        if proc.returncode == 2:
            unit = json.loads(proc.stdout.decode('utf-8'))
            assert unit['code_objects'][1]['outcome'] != 'structured', unit
        orphan = 1
    (args.work / 'results.json').write_text(json.dumps(results, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(dict(fixtures=len(results), mutations=len(mutations)+1, malformed=len(invalid),
                         invalid_reports=len(bad_units), orphan=orphan)))


if __name__ == '__main__':
    main()
