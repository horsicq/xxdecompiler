# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only generator protocol, snapshot and malformed-shape gates."""
import argparse
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle


def write_pyc(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))


def invoke(driver, pyc, output, limit=None):
    command = [str(driver), str(pyc), str(output)]
    if limit is not None:
        command.append(str(limit))
    proc = subprocess.run(command, capture_output=True, text=True, timeout=30)
    if proc.returncode not in (0, 1, 2):
        raise AssertionError('native crash: '+str(proc.returncode))
    return proc.returncode, json.loads(proc.stdout) if proc.stdout.startswith('{') else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.driver = args.driver.resolve()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    compiled = HERE/'fixtures/compiled'/tag/'p9'
    expected = HERE/'fixtures/expected'/tag/'p9'
    rows = []
    for pyc in sorted(compiled.glob('*.pyc')):
        output = args.work/(pyc.stem+'.py')
        rc, unit = invoke(args.driver, pyc, output)
        if rc or not unit['complete'] or unit['fallback'] or unit['failed']:
            raise AssertionError(pyc.name+': '+str(unit))
        comparison = oracle.compare_paths(pyc, output)
        if comparison['status'] != 'verified':
            raise AssertionError(pyc.name+': '+str(comparison))
        snapshot = expected/(pyc.stem+'.py')
        if args.update_snapshots:
            expected.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        elif not snapshot.exists() or snapshot.read_bytes() != output.read_bytes():
            raise AssertionError('snapshot differs: '+pyc.name)
        rows.append({'fixture': pyc.name, 'objects': unit['structured'], 'status': 'verified'})

    # The sources below are original probes. Mutated code objects are serialized
    # only to the C reader. Never disassemble, import or execute mutated input.
    mutations = []
    for name, source in (
        ('yield', 'def probe(x):\n yield x\n'),
        ('from', 'def probe(x):\n yield from x\n'),
        ('await', 'async def probe(x):\n return await x\n'),
    ):
        module = compile(source, 'protocol-mutation', 'exec', dont_inherit=True)
        child = module.co_consts[0]
        instructions = list(dis.get_instructions(child))
        for ins in instructions:
            if ins.opname not in ('GEN_START', 'RETURN_GENERATOR', 'YIELD_VALUE', 'YIELD_FROM', 'SEND',
                                  'RESUME', 'GET_AWAITABLE', 'GET_YIELD_FROM_ITER', 'END_SEND',
                                  'CLEANUP_THROW', 'CALL_INTRINSIC_1'):
                continue
            raw = bytearray(child.co_code)
            if ins.opname in ('RESUME', 'SEND', 'GEN_START', 'CALL_INTRINSIC_1') or (
                    sys.version_info >= (3, 12) and ins.opname in ('YIELD_VALUE', 'GET_AWAITABLE')):
                raw[ins.offset+1] = 127
            else:
                raw[ins.offset] = dis.opmap['NOP']
                raw[ins.offset+1] = 0
            mutated = child.replace(co_code=bytes(raw))
            mutations.append((name+'-'+ins.opname+'-'+str(ins.offset), module, mutated))
        mutations.append((name+'-stacksize', module, child.replace(co_stacksize=child.co_stacksize+1)))
        mutations.append((name+'-flags', module, child.replace(co_flags=child.co_flags ^ (0x80 if name == 'await' else 0x20))))
        if sys.version_info >= (3, 12):
            mutations.append((name+'-missing-exceptions', module, child.replace(co_exceptiontable=b'')))
            table = bytearray(child.co_exceptiontable)
            table[-1] ^= 1
            mutations.append((name+'-exception-state', module, child.replace(co_exceptiontable=bytes(table))))
    for name, module, mutated in mutations:
        constants = list(module.co_consts)
        constants[0] = mutated
        pyc = args.work/('bad-'+name+'.pyc')
        output = pyc.with_suffix('.py')
        write_pyc(pyc, module.replace(co_consts=tuple(constants)))
        rc, unit = invoke(args.driver, pyc, output)
        if not rc or unit and any(row['outcome'] == 'structured' and row['qualified_name'].endswith('probe')
                                 for row in unit['code_objects']):
            raise AssertionError('malformed protocol labelled structured: '+name)

    module = compile('def probe(xs):\n return (v for v in xs)\n', 'genexpr-mutation', 'exec', dont_inherit=True)
    outer = module.co_consts[0]
    child_index = next(i for i, item in enumerate(outer.co_consts) if type(item) is type(outer))
    child = outer.co_consts[child_index]
    bad_children = [child.replace(co_posonlyargcount=1), child.replace(co_varnames=('wrong',)+child.co_varnames[1:])]
    if sys.version_info >= (3, 11):
        bad_children.append(child.replace(co_qualname='wrong.<genexpr>'))
    for index, bad_child in enumerate(bad_children):
        constants = list(outer.co_consts)
        constants[child_index] = bad_child
        top = list(module.co_consts)
        top[0] = outer.replace(co_consts=tuple(constants))
        pyc = args.work/('bad-genexpr-metadata-%d.pyc' % index)
        write_pyc(pyc, module.replace(co_consts=tuple(top)))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if not rc:
            raise AssertionError('malformed genexpr metadata labelled structured')
    metadata_cases = len(bad_children)

    # The cleanup integration now verifies the former async exclusions.
    integrated = (
        'async def probe(x):\n async for y in x:\n  await y\n',
        'async def probe(x):\n async with x:\n  await x\n',
    )
    for index, source in enumerate(integrated):
        pyc = args.work/('integrated-%d.pyc' % index)
        write_pyc(pyc, compile(source, 'integrated', 'exec', dont_inherit=True))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if rc or oracle.compare_paths(pyc, pyc.with_suffix('.py'))['status'] != 'verified':
            raise AssertionError('async integration did not verify: '+str(unit))
    excluded = ()
    if sys.version_info >= (3, 12):
        excluded += (
            'def probe(xs):\n for x in xs:\n  if x:\n   if str(x):\n    yield x\n',
        )
    if sys.version_info[:2] == (3, 12):
        pyc = args.work/'recovered-filter.pyc'
        source = 'def probe(xs):\n return (\n  x+1\n  for x in xs\n  if x\n )\n'
        write_pyc(pyc, compile(source, 'recovered-filter', 'exec', dont_inherit=True))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if rc or not unit['complete'] or oracle.compare_paths(pyc, pyc.with_suffix('.py'), unit=unit)['status'] != 'verified':
            raise AssertionError('shared-latch generator filter did not verify: '+str(unit))
    for index, source in enumerate(excluded):
        pyc = args.work/('excluded-%d.pyc' % index)
        write_pyc(pyc, compile(source, 'excluded', 'exec', dont_inherit=True))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if rc != 2 or not unit['fallback'] or unit['failed']:
            raise AssertionError('excluded protocol was not a named fallback')
        if not all(row['reason'] for row in unit['code_objects'] if row['outcome'] != 'structured'):
            raise AssertionError('unnamed protocol fallback')
    pyc = compiled/'await_expression.pyc'
    rc, unit = invoke(args.driver, pyc, args.work/'limited.py', 1)
    if rc == 0:
        raise AssertionError('protocol work limit ignored')
    report = {'interpreter': oracle.fingerprint(), 'fixtures': rows,
              'verified': len(rows), 'objects': sum(row['objects'] for row in rows),
              'malformed': len(mutations)+metadata_cases, 'excluded': len(excluded), 'integrated': len(integrated), 'limits': 1}
    (args.work/'generators-report.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({key: value for key, value in report.items() if key not in ('fixtures', 'interpreter')}))


if __name__ == '__main__':
    main()
