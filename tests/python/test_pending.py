# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only cleanup-copy and pending-exit regression gate."""
import argparse
import collections
import dis
import hashlib
import json
from pathlib import Path
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_generators import invoke, write_pyc

REFUSALS = {'multiple_three', 'ordinary_returns', 'while_continue',
            'negative_nested_handler', 'protected_context_branch'}  # K80: negative_none_branch is now verified (bare return in a with suite)
RELEASE_REFUSALS = {'py310': {'mixed_async_sync','mixed_sync_async'},
                    'py311': {'loop_break_join'}, 'py312': {'mixed_async_sync'}, 'py313': {'mixed_async_sync'}}

def mutations(args):
    refused = 0
    for name in ('finally_await', 'multiple_value', 'loop_continue'):
        module = compile((HERE/'pending/src'/(name+'.py')).read_bytes(), '<own-pending-mutation>',
                         'exec', dont_inherit=True, optimize=0)
        child = next(c for c in module.co_consts if type(c) is types.CodeType)
        instructions = list(dis.get_instructions(child))
        changes = [('stacksize', child.replace(co_stacksize=child.co_stacksize+1))]
        if sys.version_info >= (3,11):
            changes.append(('truncated-table', child.replace(co_exceptiontable=b'\x80')))
        def altered(label, instruction, opcode=None, arg=None):
            raw = bytearray(child.co_code)
            if opcode is not None: raw[instruction.offset] = dis.opmap[opcode]
            if arg is not None: raw[instruction.offset+1] = arg
            changes.append((label, child.replace(co_code=bytes(raw))))
        if name == 'finally_await':
            copied = [i for i in instructions if i.opname == 'LOAD_GLOBAL' and i.argval == 'cleanup']
            assert len(copied) == 2
            altered('different-cleanup-effect', copied[0], arg=copied[0].arg-(2 if sys.version_info >= (3,11) else 1))
            suspension = next(i for i in instructions if i.opname in ('SEND','YIELD_FROM'))
            altered('missing-suspension', suspension, opcode='NOP', arg=0)
        else:
            suppress = next(i for i in instructions if 'JUMP' in i.opname and i.opname.endswith('IF_TRUE'))
            altered('inverted-suppression', suppress, opcode=suppress.opname.replace('IF_TRUE','IF_FALSE'))
            call = next(i for i in instructions if i.opname in ('CALL','CALL_FUNCTION') and i.arg in (2,3))
            altered('wrong-exit-arity', call, arg=1)
            if name == 'multiple_value':
                swap = next(i for i in instructions if i.opname in ('SWAP','ROT_TWO'))
                altered('wrong-pending-slot', swap, opcode='ROT_THREE' if swap.opname=='ROT_TWO' else None,
                        arg=None if swap.opname=='ROT_TWO' else 3)
                changes.append(('missing-header-positions', child.replace(co_linetable=b'')))
            else:
                back = next(i for i in instructions if i.opname in ('JUMP_BACKWARD','JUMP_ABSOLUTE'))
                altered('backedge-outside-code', back, arg=255)
        for label, changed in changes:
            pyc = args.work/('bad-'+name+'-'+label+'.pyc')
            write_pyc(pyc, module.replace(co_consts=tuple(changed if c is child else c for c in module.co_consts)))
            rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
            assert rc != 0 and (unit is None or all(r['outcome']!='structured' for r in unit['code_objects']
                                                   if r['qualified_name'] in ('acquire','visit'))), (name,label,unit)
            refused += 1
        pyc = args.work/(name+'.pyc')
        rc, unit = invoke(args.driver, pyc, args.work/(name+'-limited.py'), 1)
        assert rc != 0 and (unit is None or not unit['structured']), (name,'work limit',unit)
    return refused

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--explore', action='store_true')
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows, counts = [], collections.Counter()
    for path in sorted((HERE/'pending/src').glob('*.py')):
        code = compile(path.read_bytes(), 'pending/'+path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work/(path.stem+'.pyc'), args.work/path.name
        write_pyc(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        result = oracle.compare_paths(pyc, output, unit=unit)
        print(path.name, rc, result['status'], result['reason'],
              [r['reason'] for r in unit['code_objects'] if r['reason']], flush=True)
        assert result['status'] in ('verified', 'incomplete'), (path.name, result)
        if not args.explore:
            refused = path.stem in REFUSALS or path.stem in RELEASE_REFUSALS[tag]
            assert (rc == 2 and unit['fallback'] == 1) if refused else (rc == 0 and result['status'] == 'verified'), (path.name, unit)
            assert all(r['reason'] for r in unit['code_objects'] if r['outcome']=='fallback'), (path.name,unit)
            snapshot = HERE/'pending/expected'/tag/path.name
            if args.update_snapshots:
                snapshot.parent.mkdir(parents=True, exist_ok=True)
                snapshot.write_bytes(output.read_bytes())
            else:
                assert snapshot.read_bytes() == output.read_bytes(), ('snapshot differs', snapshot)
        counts[result['status']] += 1
        counts['structured_objects'] += unit['structured']
        counts['fallback_objects'] += unit['fallback']
        rows.append(dict(name=path.name, unit=unit, comparison=result))
    if not args.explore:
        assert len(rows) == 26, 'pending fixture inventory differs'
        counts['malformed_refused'] = mutations(args)
        counts['limits'] = 3
        for name in ('finally_await', 'multiple_value', 'loop_continue', 'finally_constants'):
            source = (HERE/'pending/src'/(name+'.py')).read_bytes()
            for optimize in (1,2):
                pyc, output = args.work/(name+'-opt%d.pyc'%optimize), args.work/(name+'-opt%d.py'%optimize)
                write_pyc(pyc, compile(source, '<own-pending-optimization>', 'exec', dont_inherit=True, optimize=optimize))
                rc, unit = invoke(args.driver, pyc, output)
                result = oracle.compare_paths(pyc, output, optimize=optimize, unit=unit)
                assert rc == 0 and result['status']=='verified', (name,optimize,unit,result)
                counts['optimization'] += 1
    report = dict(interpreter=oracle.fingerprint(), counts=counts, rows=rows,
                  driver_sha256=hashlib.sha256(args.driver.read_bytes()).hexdigest())
    (args.work/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(counts),flush=True)

if __name__ == '__main__':
    main()
