# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only combined handler, comprehension and suspension verification."""
import argparse
import dis
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_generators import invoke, write_pyc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    args = parser.parse_args()
    args.driver = args.driver.resolve()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    fixtures = HERE / 'fixtures/compiled' / tag / 'integration'
    rows = []
    for pyc in sorted(fixtures.glob('*.pyc')):
        output = args.work / pyc.with_suffix('.py').name
        rc, unit = invoke(args.driver, pyc, output)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        if rc or comparison['status'] != 'verified':
            raise AssertionError(pyc.name + ': ' + str((unit, comparison)))
        rows.append({'fixture': pyc.name, 'objects': unit['structured']})
    if len(rows) < 14:
        raise AssertionError('missing integration fixtures')

    # Inspect only original compiler output. Mutated bytecode is serialized
    # exclusively for the native reader and never read by a Python oracle.
    mutations = []
    for stem in ('yield_except', 'delegation_except', 'handler_await', 'try_comprehension_async'):
        source = (HERE / 'fixtures/src/integration' / (stem + '.py')).read_bytes()
        module = compile(source, '<integration-mutation>', 'exec', dont_inherit=True)
        child = next(x for x in module.co_consts if type(x) is types.CodeType)
        for instruction in dis.get_instructions(child):
            if instruction.opname in ('POP_EXCEPT', 'DELETE_FAST', 'LOAD_FAST_AND_CLEAR', 'CLEANUP_THROW'):
                raw = bytearray(child.co_code)
                raw[instruction.offset:instruction.offset+2] = bytes((dis.opmap['NOP'], 0))
                mutations.append((stem + '-' + instruction.opname + '-' + str(instruction.offset), module,
                                  child, child.replace(co_code=bytes(raw))))
            if instruction.opname == 'YIELD_VALUE' and sys.version_info[:2] == (3, 12):
                raw = bytearray(child.co_code)
                raw[instruction.offset+1] = 1
                mutations.append((stem + '-exception-depth-' + str(instruction.offset), module,
                                  child, child.replace(co_code=bytes(raw))))
        if sys.version_info >= (3, 11):
            mutations.append((stem + '-truncated-table', module, child, child.replace(co_exceptiontable=b'\x80')))
    for name, module, original, changed in mutations:
        pyc = args.work / ('bad-' + name + '.pyc')
        write_pyc(pyc, module.replace(co_consts=tuple(changed if x is original else x for x in module.co_consts)))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if rc == 0 or unit and any(row['outcome'] == 'structured' and row['qualified_name'] == original.co_name
                                   for row in unit['code_objects']):
            raise AssertionError('malformed combined protocol labelled structured: ' + name)
    invalid_descendants = 0
    if sys.version_info >= (3, 11):
        module = compile('def outer(value):\n def inner(other):\n  return value + other\n return inner\n',
                         '<invalid-descendant>', 'exec', dont_inherit=True)
        outer = module.co_consts[0]
        inner = next(x for x in outer.co_consts if type(x) is types.CodeType)
        changed = inner.replace(co_linetable=b'\x80')
        outer = outer.replace(co_consts=tuple(changed if x is inner else x for x in outer.co_consts))
        pyc = args.work / 'invalid-descendant.pyc'
        write_pyc(pyc, module.replace(co_consts=(outer,) + module.co_consts[1:]))
        proc = subprocess.run([str(args.driver), str(pyc), str(pyc.with_suffix('.py'))], capture_output=True, text=True, timeout=3)
        unit = json.loads(proc.stdout)
        if proc.returncode != 2 or unit['failed'] != 1 or unit['structured']:
            raise AssertionError('invalid descendant reached source recovery: ' + str(unit))
        invalid_descendants = 1
    rc, _ = invoke(args.driver, fixtures / 'handler_await.pyc', args.work / 'limited.py', 1)
    if rc == 0:
        raise AssertionError('work limit ignored')
    report = {'interpreter': oracle.fingerprint(), 'fixtures': rows, 'verified': len(rows),
              'objects': sum(row['objects'] for row in rows), 'refused_mutations': len(mutations),
              'invalid_descendants': invalid_descendants, 'limits': 1}
    (args.work / 'integration-report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({k: v for k, v in report.items() if k not in ('fixtures', 'interpreter')}))


if __name__ == '__main__':
    main()
