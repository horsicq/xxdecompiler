# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only comprehension, namespace, generator and bounded-work proofs."""
import argparse
import dis
import json
from pathlib import Path
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_generators import invoke, write_pyc

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.driver = args.driver.resolve()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []
    for source in sorted((HERE/'tail/fixtures').glob('*.py')):
        code = compile(source.read_bytes(), 'tail/'+source.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work/(source.stem+'.pyc'), args.work/source.name
        write_pyc(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        assert rc == 0 and unit['complete'] and comparison['status'] == 'verified', (source, unit, comparison)
        snapshot = HERE/'tail/expected'/tag/source.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        else:
            assert snapshot.read_bytes() == output.read_bytes(), ('snapshot', source)
        rows.append(dict(fixture=source.name, unit=unit, comparison=comparison))
        # An explicit tiny budget must remain a hard cap, even after the
        # redundant constant-table scan has been removed.
        limited, report = invoke(args.driver, pyc, args.work/(source.stem+'-limited.py'), 1)
        assert limited != 0 and (report is None or not report['complete'])
    # Serialize malformed original bytecode only to the native validator.
    original = compile('def build(items):\n return {x:x for x in items}\n', 'bad-map-depth', 'exec', dont_inherit=True)
    def damage(code):
        constants = tuple(damage(v) if type(v) is types.CodeType else v for v in code.co_consts)
        raw = bytearray(code.co_code)
        for op in dis.get_instructions(code):
            if op.opname == 'MAP_ADD': raw[op.offset + 1] = 255
        return code.replace(co_code=bytes(raw), co_consts=constants)
    pyc = args.work/'bad-map.pyc'
    write_pyc(pyc, damage(original))
    rc, unit = invoke(args.driver, pyc, args.work/'bad-map.py')
    assert rc != 0 and (unit is None or not unit['complete']), unit
    namespace = compile('def outer(value):\n class Inner:\n  item=value\n return Inner\n', 'bad-namespace-index', 'exec', dont_inherit=True)
    def bad_namespace(code):
        constants = tuple(bad_namespace(v) if type(v) is types.CodeType else v for v in code.co_consts)
        raw = bytearray(code.co_code)
        for op in dis.get_instructions(code):
            if op.opname in ('LOAD_CLASSDEREF', 'LOAD_FROM_DICT_OR_DEREF'):
                raw[op.offset + 1] = 255
        return code.replace(co_code=bytes(raw), co_consts=constants)
    pyc = args.work/'bad-namespace.pyc'
    write_pyc(pyc, bad_namespace(namespace))
    rc, unit = invoke(args.driver, pyc, args.work/'bad-namespace.py')
    assert rc != 0 and (unit is None or not unit['complete']), unit
    # A speculative child containing a closure cell remains a precise fallback;
    # it must never leave the recursion-in-progress state behind.
    code = compile('def build(items):\n return [lambda: x for x in items]\n', 'cell-comp', 'exec', dont_inherit=True)
    pyc = args.work/'cell.pyc'
    write_pyc(pyc, code)
    rc, unit = invoke(args.driver, pyc, args.work/'cell.py')
    comparison = oracle.compare_paths(pyc, args.work/'cell.py', unit=unit)
    assert comparison['status'] in ('verified', 'incomplete'), comparison
    assert all(o['reason'] != 'definition recursion limit' for o in unit['code_objects']), unit
    (args.work/'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), rows=rows,
        limit_checks=len(rows), malformed_checks=2, rollback_checks=1), indent=2)+'\n')
    print(tag, 'verified fixtures', len(rows), 'objects', sum(r['unit']['structured'] for r in rows))
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
