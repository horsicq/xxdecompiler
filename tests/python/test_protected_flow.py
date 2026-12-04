# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only protected-flow recovery and hand-built exception-table probes."""
import argparse
import importlib.util
import json
import marshal
import opcode
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode


def run(driver, work, name, code, optimization=0):
    pyc, source = work/(name+'.pyc'), work/(name+'.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
    proc = subprocess.run([str(driver.resolve()), str(pyc), str(source)], capture_output=True,
                          timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
    unit = json.loads(proc.stdout)
    result = oracle.compare_paths(pyc, source, flags=code.co_flags & 0x1fe0000, unit=unit, optimize=optimization) if unit['structured'] else dict(status='incomplete',code_objects=[])
    compile(source.read_bytes(), name, 'exec', dont_inherit=True, optimize=optimization)
    assert result['status'] in ('verified', 'incomplete'), (name, result)
    assert sum(o['status']=='verified' for o in result['code_objects']) == unit['structured'], (name, result, unit)
    assert not unit['failed'], (name, unit)
    assert all(o['reason'] for o in unit['code_objects'] if o['outcome'] != 'structured'), (name, unit)
    row = dict(name=name, unit=unit, comparison=result)
    (work/(name+'.json')).write_text(json.dumps(row,indent=2)+'\n',encoding='utf-8')
    return row, source


def mutate_table(code, kind):
    def change(body):
        entries = bytecode.table_parse(body.co_exceptiontable)
        rows = bytecode.decode(body)
        # Split an actual compiler entry around the second predicate load.
        tests = [r for r in rows if r['name'].startswith('POP_JUMP')]
        at = next(r for r in rows if r['offset'] > tests[0]['offset'] and r['name'] == 'LOAD_FAST')
        start, end = at['offset'], at['end']
        selected = next(e for e in entries if e[0] <= start and end <= e[1])
        replacement = []
        for entry in entries:
            if entry is not selected:
                replacement.append(entry)
                continue
            a,b,target,depth,lasti = entry
            if a < start: replacement.append([a,start,target,depth,lasti])
            if kind == 'gap': pass
            elif kind == 'lasti': replacement.append([start,end,target,depth,1-lasti])
            elif kind == 'target':
                other = next(e[2] for e in entries if e[2] != target and e[3] == depth and e[4] == lasti)
                replacement.append([start,end,other,depth,lasti])
            if end < b: replacement.append([end,b,target,depth,lasti])
        return body.replace(co_exceptiontable=bytecode.table_build(replacement))
    return bytecode.rebuild(code,'guarded_choice',change)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--observe',action='store_true')
    p.add_argument('--update-snapshots',action='store_true')
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]
    expected=HERE/'protected_flow/expected'/tag
    rows=[]
    for path in sorted((HERE/'protected_flow/src').glob('*.py')):
        code=compile(path.read_bytes(),path.name,'exec',dont_inherit=True,optimize=0)
        row,source=run(args.driver,args.work,path.stem,code);rows.append(row)
        if not args.observe:
            required = {
                'decisions': {'guarded_choice','loop_guard','protected_loop','outside_guard','handler_guard'},
                'cleanup_decisions': {'managed_guard','managed_loop','final_guard','final_loop'},
                'fragments': {'final_fragment','final_forward','manager_forward'},
                'suspension': {'saved_suspension'},
            }[path.stem].copy()
            if sys.version_info[:2] == (3,10):
                required -= {'guarded_choice','handler_guard','final_guard'}
            if sys.version_info[:2] == (3,13):
                required -= {'loop_guard'}
            recovered={o['qualified_name'].split('.')[-1] for o in row['unit']['code_objects'] if o['outcome']=='structured'}
            assert required <= recovered,(path,required-recovered,row['unit'])
            if args.update_snapshots:
                expected.mkdir(parents=True,exist_ok=True)
                (expected/path.name).write_bytes(source.read_bytes())
            else:
                assert source.read_bytes()==(expected/path.name).read_bytes(),(path,'snapshot')
    for optimization in (1, 2):
        for path in sorted((HERE/'protected_flow/src').glob('*.py')):
            code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True, optimize=optimization)
            row, _ = run(args.driver, args.work, path.stem+'_opt'+str(optimization), code, optimization)
            rows.append(row)
    if sys.version_info >= (3,12):
        code = compile((HERE/'protected_flow/src/fragments.py').read_bytes(), '<fragment-probe>', 'exec', dont_inherit=True, optimize=0)
        row, _ = run(args.driver, args.work, 'fragment_control', code); rows.append(row)
        def uninterruptible(body):
            entries = bytecode.table_parse(body.co_exceptiontable)
            instruction = next(r for r in bytecode.decode(body) if r['name'] == 'JUMP_BACKWARD'
                               and not any(e[0] <= r['offset'] < e[1] for e in entries))
            size = instruction['end']-instruction['offset']
            assert size in (2, 4) and instruction['arg'] < 256
            assert bytecode.caches(opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']) == 0
            raw = bytearray(body.co_code)
            raw[instruction['offset']] = opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']
            # 3.13's interruptible backedge has one cache unit. Preserve every
            # byte offset and the target when replacing it by the cacheless
            # opcode, and retain the unused unit as an unreachable NOP.
            raw[instruction['offset']+1] = instruction['arg']-(size-2)//2
            for at in range(instruction['offset']+2, instruction['end'], 2):
                raw[at:at+2] = bytes((opcode.opmap['NOP'], 0))
            return body.replace(co_code=bytes(raw))
        mutated = bytecode.rebuild(code, 'final_fragment', uninterruptible)
        row, _ = run(args.driver, args.work, 'fragment_uninterruptible', mutated); rows.append(row)
        loop_code = compile((HERE/'protected_flow/src/decisions.py').read_bytes(), '<loop-gap-probe>', 'exec', dont_inherit=True, optimize=0)
        mutated_loop = bytecode.rebuild(loop_code, 'protected_loop', uninterruptible)
        loop_row, _ = run(args.driver, args.work, 'loop_uninterruptible', mutated_loop); rows.append(loop_row)
        if not args.observe:
            assert next(o for o in loop_row['unit']['code_objects'] if o['qualified_name'].split('.')[-1]=='protected_loop')['outcome'] == 'fallback', loop_row

        if not args.observe:
            assert next(o for o in row['unit']['code_objects'] if o['qualified_name'].split('.')[-1]=='final_fragment')['outcome'] == 'fallback', row
    if sys.version_info >= (3,11):
        base=compile('def guarded_choice(a,b,c,d,emit):\n    try:\n        if (a or b or c) and d:\n            emit(a)\n    except LookupError:\n        emit(b)\n    try:\n        emit(c)\n    except ValueError:\n        emit(a)\n    return c\n','<protected-flow-probe>','exec',dont_inherit=True,optimize=0)
        row,_=run(args.driver,args.work,'table_control',base);rows.append(row)
        if not args.observe:
            assert row['unit']['code_objects'][1]['outcome']=='structured',row
        for kind in ('gap','lasti','target'):
            row,_=run(args.driver,args.work,'table_'+kind,mutate_table(base,kind));rows.append(row)
            if not args.observe:
                assert row['unit']['code_objects'][1]['outcome']=='fallback',(kind,row)
    (args.work/'summary.json').write_text(json.dumps(dict(tag=tag,rows=rows),indent=2)+'\n',encoding='utf-8')
    print(tag,[(r['name'],r['comparison']['status'],r['unit']['structured'],r['unit']['fallback']) for r in rows])

if __name__=='__main__':main()
