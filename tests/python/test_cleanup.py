# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""P8/P9 cleanup and async protocols, strict oracle and malformed machinery."""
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
    for group in ('p8', 'p9b'):
        for pyc in sorted((HERE/'fixtures/compiled'/tag/group).glob('*.pyc')):
            output = args.work/(pyc.stem+'.py')
            rc, unit = invoke(args.driver, pyc, output)
            result = oracle.compare_paths(pyc, output, unit=unit)
            if rc or result['status'] != 'verified':
                raise AssertionError(str(pyc)+': '+str((unit, result)))
            snapshot = HERE/'fixtures/expected'/tag/group/(pyc.stem+'.py')
            if args.update_snapshots:
                snapshot.parent.mkdir(parents=True, exist_ok=True)
                snapshot.write_bytes(output.read_bytes())
            elif not snapshot.exists() or snapshot.read_bytes() != output.read_bytes():
                raise AssertionError('snapshot differs: '+str(snapshot))
            rows.append({'fixture': group+'/'+pyc.stem, 'objects': unit['structured']})
    if len(rows) != 35 or not any(r['fixture'] == 'p8/loader_like' for r in rows):
        raise AssertionError('missing cleanup/loader fixtures')

    mutations = []
    probes = (
        'def probe(cm):\n with cm as value:\n  use(value)\n',
        'def probe(value):\n try:\n  use(value)\n finally:\n  cleanup(value)\n',
        'async def probe(values):\n async for value in values:\n  await use(value)\n',
        'async def probe(cm):\n async with cm as value:\n  await use(value)\n',
    )
    plumbing = {'SETUP_WITH', 'SETUP_ASYNC_WITH', 'BEFORE_WITH', 'BEFORE_ASYNC_WITH',
                'WITH_EXCEPT_START', 'POP_EXCEPT', 'END_ASYNC_FOR', 'PUSH_EXC_INFO', 'GET_AITER'}
    for number, source in enumerate(probes):
        module = compile(source, '<own-cleanup-mutation>', 'exec', dont_inherit=True)
        child = next(x for x in module.co_consts if type(x) is types.CodeType)
        for instruction in dis.get_instructions(child):
            if instruction.opname not in plumbing:
                continue
            raw = bytearray(child.co_code)
            raw[instruction.offset:instruction.offset+2] = bytes((dis.opmap['NOP'], 0))
            mutations.append((str(number)+'-'+instruction.opname+'-'+str(instruction.offset), module, child,
                              child.replace(co_code=bytes(raw))))
        mutations.append((str(number)+'-stacksize', module, child, child.replace(co_stacksize=child.co_stacksize+1)))
        if sys.version_info >= (3, 11):
            mutations.append((str(number)+'-truncated-table', module, child, child.replace(co_exceptiontable=b'\x80')))
        if number == 1:
            cleanup = [i for i in dis.get_instructions(child) if i.opname == 'LOAD_GLOBAL' and i.argval == 'cleanup']
            if len(cleanup) != 2:
                raise AssertionError('compiler cleanup copy shape changed')
            raw = bytearray(child.co_code)
            raw[cleanup[0].offset+1] = 1 if sys.version_info >= (3, 11) else 0
            mutations.append(('different-cleanup-effect', module, child, child.replace(co_code=bytes(raw))))
    for name, module, child, changed in mutations:
        pyc = args.work/('bad-'+name+'.pyc')
        write_pyc(pyc, module.replace(co_consts=tuple(changed if x is child else x for x in module.co_consts)))
        rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
        if rc == 0 or unit and any(r['outcome'] == 'structured' and r['qualified_name'] == 'probe' for r in unit['code_objects']):
            raise AssertionError('malformed cleanup labelled structured: '+name)

    # Branching copies now have a bounded effect-graph proof. Require full
    # strict equivalence here instead of retaining the historical refusal.
    source = 'def probe(value):\n try:\n  use(value)\n finally:\n  if value:\n   cleanup(value)\n'
    pyc = args.work/'unproven-branching-cleanup.pyc'
    write_pyc(pyc, compile(source, '<own-unproven-cleanup>', 'exec', dont_inherit=True))
    rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
    if rc or not unit['complete'] or oracle.compare_paths(pyc, pyc.with_suffix('.py'), unit=unit)['status'] != 'verified':
        raise AssertionError('branching cleanup did not verify')
    rc, _ = invoke(args.driver, HERE/'fixtures/compiled'/tag/'p8/loader_like.pyc', args.work/'limited.py', 1)
    if not rc:
        raise AssertionError('cleanup work limit ignored')
    report = {'interpreter': oracle.fingerprint(), 'fixtures': rows, 'verified': len(rows),
              'objects': sum(r['objects'] for r in rows), 'malformed_refused': len(mutations), 'branching_verified': 1, 'limits': 1}
    (args.work/'cleanup-report.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({k: v for k, v in report.items() if k not in ('fixtures', 'interpreter')}))


if __name__ == '__main__':
    main()
