# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only, one-fact mutations of K54 proof inputs. Never execute data."""
import argparse
import collections
import dis
import json
from pathlib import Path
import subprocess
import sys
import types

T = Path(__file__).resolve().parent
sys.path.insert(0, str(T))
import compare_code as oracle
import test_314_round2 as h


def tree(c):
    yield c
    for v in c.co_consts:
        if type(v) is types.CodeType:
            yield from tree(v)


def header(payload, c, relative, value):
    assert payload.count(c.co_code) == 1
    at = payload.index(c.co_code)
    assert payload[at-5] & 127 == ord('s')
    raw = bytearray(payload)
    raw[at+relative:at+relative+4] = value.to_bytes(4, 'little')
    return bytes(raw)


def variants(module):
    payload = h.pyc_bytes(module)
    for c in tree(module):
        qual = c.co_qualname
        if payload.count(c.co_code) != 1:
            continue
        # Header-only edits preserve the compiler's 3.14 locals-plus kind bits.
        yield qual, 'stacksize_plus_one', header(payload, c, -13, c.co_stacksize+1)
        for flag in (0x10, 0x40, 0x1000000, 0x2000000):
            yield qual, 'flags_xor_%x'%flag, header(payload, c, -9, c.co_flags ^ flag)
        instructions = h.instructions(c)
        for i in instructions:
            swaps = {
                'LOAD_FAST_BORROW': ('LOAD_FAST', 'LOAD_FAST_CHECK'),
                'LOAD_FAST': ('LOAD_FAST_BORROW', 'LOAD_FAST_CHECK'),
                'LOAD_FAST_CHECK': ('LOAD_FAST', 'LOAD_FAST_BORROW'),
                'POP_JUMP_IF_FALSE': ('POP_JUMP_IF_TRUE', 'POP_JUMP_IF_NONE', 'POP_JUMP_IF_NOT_NONE'),
                'POP_JUMP_IF_TRUE': ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_NONE', 'POP_JUMP_IF_NOT_NONE'),
                'POP_JUMP_IF_NONE': ('POP_JUMP_IF_NOT_NONE', 'POP_JUMP_IF_FALSE'),
                'POP_JUMP_IF_NOT_NONE': ('POP_JUMP_IF_NONE', 'POP_JUMP_IF_TRUE'),
            }
            for name in swaps.get(i.opname, ()):
                yield qual, '%d_%s_to_%s'%(i.offset,i.opname,name), h.apply(payload,h.patch(c,[(i.offset,h.OP[name],None)]))
            values = []
            if i.opname in ('IS_OP', 'CONTAINS_OP'):
                values = [i.arg ^ 1]
            elif i.opname == 'COMPARE_OP':
                values = [v for v in (2,18,42,58,68,88,98,104,132,148) if v != i.arg]
            elif i.opname == 'LOAD_SMALL_INT':
                values = [(i.arg+1)%256]
            elif i.opname == 'LOAD_COMMON_CONSTANT':
                values = [v for v in range(5) if v != i.arg]
            elif i.opname == 'SET_FUNCTION_ATTRIBUTE':
                values = [v for v in (1,2,4,8,16) if v != i.arg]
            elif i.opname in ('LOAD_CONST',):
                values = [j for j,v in enumerate(c.co_consts) if j != i.arg and type(v) is type(i.argval)]
            elif i.opname in ('LOAD_FAST', 'LOAD_FAST_BORROW', 'LOAD_FAST_CHECK'):
                values = [j for j in range(len(c.co_varnames)) if j != i.arg]
            elif i.opname in ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE', 'POP_JUMP_IF_NONE', 'POP_JUMP_IF_NOT_NONE', 'JUMP_FORWARD', 'JUMP_BACKWARD'):
                # The same-kind neighbouring target is a real instruction boundary.
                end = i.offset + 2 + (2 if i.opname.startswith('POP_JUMP') or i.opname=='JUMP_BACKWARD' else 0)
                for other in instructions:
                    if other.opname != i.opname or other.argval == i.argval:
                        continue
                    delta = end-other.argval if 'BACKWARD' in i.opname else other.argval-end
                    if delta >= 0 and not delta%2 and delta//2 < 256:
                        values.append(delta//2)
            for value in dict.fromkeys(values):
                if 0 <= value < 256:
                    yield qual, '%d_%s_arg_%d'%(i.offset,i.opname,value), h.apply(payload,h.patch(c,[(i.offset,None,value)]))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--observe', action='store_true')
    p.add_argument('--console', type=Path)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    rows=[]
    errors=[]
    expected={'detached_calls.py':3,'detached_class.py':6,'detached_module.py':5,'detached_nested.py':6,
        'detached_order.py':7,'flow_lines.py':3,'flow_positive.py':5,'flow_values.py':6,'flow_while.py':5,
        'future_annotations.py':6,'future_detached.py':4,'import_context.py':4}
    fixtures = sorted((T/'k54/fixtures').glob('*.py'))
    for path in fixtures:
        module=compile(path.read_bytes(),path.name,'exec',dont_inherit=True,optimize=0)
        cases=[('<module>','control',h.pyc_bytes(module))]+list(variants(module))
        for n,(target,shape,payload) in enumerate(cases):
            name='%s_%04d'%(path.stem,n)
            pyc=a.work/(name+'.pyc'); source=a.work/(name+'.py')
            pyc.write_bytes(payload)
            # Unmarshal only as inert code-object data, never exec/import it.
            import marshal
            changed=marshal.loads(payload[16:])
            command = [str(a.console.resolve()),str(pyc),'--syntax','source','--output',str(source),'--report'] if a.console else [
                str(a.driver.resolve()),str(pyc),str(source)]
            proc=subprocess.run(command,capture_output=True,timeout=60,
                creationflags=subprocess.CREATE_NO_WINDOW)
            row=dict(name=name,fixture=path.name,target=target,shape=shape,rc=proc.returncode)
            if proc.returncode not in (0,2):
                row.update(result='refused' if proc.returncode==1 and b'unsupported construct' in proc.stderr else 'native_error',
                    stderr=proc.stderr.decode(errors='replace'))
            else:
                unit=json.loads(proc.stdout)
                comparison=oracle.compare_paths(pyc,source,flags=changed.co_flags & 0x1fe0000,unit=unit)
                if comparison['status'] not in ('verified','incomplete','mismatch'):
                    errors.append(name+': input/output comparison error '+comparison['status'])
                selected=[o for o in unit['code_objects'] if o['qualified_name']==target]
                result='refused' if not unit['structured'] else 'MISMATCH' if comparison['status'] not in ('verified','incomplete') else (
                    'structured-and-matching' if any(o['outcome']=='structured' for o in selected) else 'refused')
                row.update(result=result,unit=unit,comparison=comparison)
                if shape=='control' and unit['structured']!=expected[path.name]:
                    errors.append(name+': control lost coverage')
                if comparison['status'] in ('verified','incomplete') and unit['structured'] != sum(
                        x['status']=='verified' for x in comparison.get('code_objects',[])):
                    errors.append(name+': structured credit count differs')
                (a.work/(name+'.unit.json')).write_text(json.dumps(unit,indent=2)+'\n')
            rows.append(row)
            if row['result'] in ('MISMATCH','native_error'):
                print(name,target,shape,row['result'],row.get('comparison',{}).get('reason'),flush=True)
                errors.append(name+': '+row['result'])
        (a.work/'summary.json').write_text(json.dumps(rows,indent=2)+'\n')
        print(path.name,collections.Counter(r['result'] for r in rows),flush=True)
    print('TOTAL',len(rows),collections.Counter(r['result'] for r in rows),flush=True)
    if not a.observe:
        assert not errors, errors


if __name__=='__main__':
    main()
