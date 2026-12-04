# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K54 proof mutations through lexical and recovery contexts."""
import argparse
import collections
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

T = Path(__file__).resolve().parent
sys.path.insert(0, str(T))
import compare_code as oracle
import test_314_round2 as h
import test_proof_gaps as bytecode
import damaged_pyc as marshaler
from test_r5_proofs import header, tree

SOURCES = {
    'child': 'def chosen(flag, left, right):\n return apply(left if flag else right)\n',
    'open_span': 'def chosen(flag, left, right):\n if flag:\n  consume(left)\n return apply(left if flag else right)\n',
    'retry': 'def chosen(flag, left, right):\n if flag:\n  value = apply(left)\n else:\n  value = apply(right)\n return value\n',
    'protected': 'def chosen(flag, left, right):\n try:\n  return apply(left if flag else right)\n except LookupError:\n  return right\n',
    'nested': 'def outer():\n retained = (1 << 64) + 1\n def chosen(flag, left, right):\n  return apply(left if flag else right)\n return chosen\n',
    'protected_parent': 'def outer():\n try:\n  retained = (1 << 64) + 1\n  def chosen(flag, left, right):\n   return apply(left if flag else right)\n  return chosen\n finally:\n  cleanup()\n',
    'signature_probe': 'def outer(kind):\n retained = (1 << 64) + 1\n def chosen(value: kind) -> kind:\n  return value\n return chosen\n',
    'class_probe': 'RETAINED = (1 << 64) + 1\nclass Record:\n value: int\n def chosen(self, value: str) -> str:\n  return value\n',
    'cleared_parameter': 'def chosen(value):\n del value\n return value\n',
    'stored_local': 'def chosen(value):\n local = apply(value)\n return local\n',
    'merged_local': 'def chosen(flag, left, right):\n if flag:\n  local = left\n else:\n  local = right\n return apply(local)\n',
    'maybe_local': 'def chosen(flag, left):\n if flag:\n  local = left\n return local\n',
    'generic_function': 'def chosen[T](value: T) -> T:\n return value\n',
    'generic_class': 'class Record[T]:\n def chosen(self, value: T) -> T:\n  return value\n',
    'class_roles': 'class Record:\n getter = lambda value: value\n values = (value for value in items)\n type Alias = int\n',
    'generic_method': 'class Record:\n def chosen[T](self, value: T) -> T:\n  return value\n',
    'while_prefix': 'def chosen(value):\n while not ready(value):\n  value = step(value)\n return value\n',
    'local_slot64': 'def chosen('+','.join('arg%d'%j for j in range(64))+'):\n local = arg0\n return local\n',
    'parameter_slot64': 'def chosen('+','.join('arg%d'%j for j in range(65))+'):\n return arg64\n',
    'local_slot64_merge': 'def chosen('+','.join('arg%d'%j for j in range(64))+'):\n if arg0:\n  local = arg1\n else:\n  local = arg2\n return local\n',
    'lambda_plain': 'chosen = lambda value: (None or namespace.work)(value)\n',
    'lambda_detached': 'RETAINED = (1 << 64) + 1\nchosen = lambda value: (None or namespace.work)(value)\n',
    'lambda_class': 'class Record:\n chosen = lambda value: (None or namespace.work)(value)\n',
    'lambda_direct': 'chosen = lambda value: namespace.work(value)\n',
    'lambda_protected_import': 'try:\n import json as codec\nexcept ImportError:\n codec = None\nelse:\n chosen = lambda: codec.dumps(None)\n',
}
CONTROL_MINIMUM = dict(child=2,open_span=2,retry=2,protected=1,nested=2,protected_parent=2,
    signature_probe=3,class_probe=4,cleared_parameter=2,stored_local=2,merged_local=2,maybe_local=2,
    generic_function=4,generic_class=0,class_roles=3,generic_method=5,while_prefix=2,local_slot64=2,
    parameter_slot64=2,local_slot64_merge=1)
CONTROL_MINIMUM.update(lambda_plain=1,lambda_detached=1,lambda_class=2,lambda_direct=2)
CONTROL_MINIMUM['lambda_protected_import']=2


def member_blob(payload, code, member, new):
    """Use the project's marshal walker; retain all other shared byte strings."""
    walker,_=marshaler.walk(payload,16,'3.14')
    matches=[]
    for node in walker.nodes:
        if node.type!=ord('c'): continue
        data=marshaler.resolve(walker,node.fields['code'])
        if payload[slice(*data.payload)]==code.co_code: matches.append(node)
    assert len(matches)==1
    field=matches[0].fields[member]
    value=marshaler.resolve(walker,field)
    old=payload[slice(*value.payload)]
    edits=[(field.start,field.end,bytes([ord('s') | (128 if field.flag else 0)])+len(new).to_bytes(4,'little')+new)]
    if field.flag:
        for node in walker.nodes:
            if node.type==ord('r') and node.target==field.ref:
                assert not node.flag
                edits.append((node.start,node.end,b's'+len(old).to_bytes(4,'little')+old))
    for first,end,data in sorted(edits,reverse=True): payload=payload[:first]+data+payload[end:]
    return payload


def cases(module):
    payload = h.pyc_bytes(module)
    yield '<module>', 'control', payload
    if 'codec' in module.co_names and 'chosen' in module.co_names:
        stores=[i for i in h.instructions(module) if i.opname=='STORE_NAME' and i.argval=='codec']
        if stores:
            yield '<lambda>','actual_import_store',h.apply(payload,h.patch(module,[(stores[0].offset,None,module.co_names.index('chosen'))]))
    for c in tree(module):
        if payload.count(c.co_code) != 1:
            continue
        if c.co_name in ('chosen','<lambda>'):
            yield c.co_qualname, 'method_flag', header(payload, c, -9, c.co_flags ^ 0x8000000)
            if c.co_name=='<lambda>':
                yield c.co_qualname, 'lambda_nested_flag', header(payload,c,-9,c.co_flags ^ 16)
            for i in h.instructions(c):
                if i.opname in ('LOAD_FAST', 'LOAD_FAST_BORROW'):
                    yield c.co_qualname, 'checked_read_%d'%i.offset, h.apply(payload,h.patch(c,[(i.offset,h.OP['LOAD_FAST_CHECK'],None)]))
                if i.opname in ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE'):
                    yield c.co_qualname, 'none_test_%d'%i.offset, h.apply(payload,h.patch(c,[(i.offset,h.OP['POP_JUMP_IF_NONE'],None)]))
            if c.co_linetable:
                yield c.co_qualname, 'no_locations', member_blob(payload,c,'linetable',bytecode.no_lines(len(c.co_code)))
            if not c.co_exceptiontable:
                # This entry is well-formed and aligned. It protects the first
                # value-producing operation and targets the terminal return.
                # Its semantics cannot be erased by an ordinary-flow proof.
                instructions=h.instructions(c)
                first=next(j for j,i in enumerate(instructions) if i.opname.startswith('LOAD_'))
                start=instructions[first].offset
                table=bytecode.table_build([(start,instructions[first+1].offset,instructions[-1].offset,0,0)])
                yield c.co_qualname, 'exception_entry', member_blob(payload,c,'exceptiontable',table)
            original=bytecode.decode(c)
            branch=next((r for r in original if r['name']=='POP_JUMP_IF_TRUE'),None)
            if branch and any(r['name']=='JUMP_BACKWARD' for r in original):
                # One semantic change: a value lives below the whole loop.
                # Balance it at the exit and retain well-formed jump/line data.
                rows=[]; mapping={}
                for j,row in enumerate(original):
                    if j==1: rows.append(bytecode.ins('LOAD_FAST',0))
                    mapping[j]=len(rows)
                    if j==branch['target']: rows.append(bytecode.ins('POP_TOP'))
                    rows.append(dict(row))
                for row in rows:
                    if row['target'] is not None: row['target']=mapping[row['target']]
                raw=bytecode.assemble(rows)
                changed=member_blob(payload,c,'linetable',bytecode.no_lines(len(raw)))
                changed=header(changed,c,-13,c.co_stacksize+1)
                yield c.co_qualname,'while_live_prefix',member_blob(changed,c,'code',raw)
        if c.co_name=='__annotate__':
            yield c.co_qualname,'helper_stacksize',header(payload,c,-13,c.co_stacksize+1)
            if c.co_qualname.startswith('outer.'):
                old=c.co_qualname.encode()
                if payload.count(old)==1:
                    yield 'alien'+c.co_qualname[5:],'helper_qualified_owner',h.apply(payload,h.bytes_patch(old,b'alien'+old[5:]))
            guard=h.nth(c,'LOAD_SMALL_INT')
            yield c.co_qualname,'helper_format_constant',h.apply(payload,h.patch(c,[(guard.offset,None,3)]))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--observe',action='store_true')
    p.add_argument('--console',type=Path)
    a=p.parse_args(); a.work.mkdir(parents=True,exist_ok=True)
    rows=[]; errors=[]
    for context,text in SOURCES.items():
        module=compile(text,context+'.py','exec',dont_inherit=True,optimize=0)
        for n,(target,shape,payload) in enumerate(cases(module)):
            name=context+'_%03d'%n
            pyc=a.work/(name+'.pyc'); source=a.work/(name+'.py'); unit_path=a.work/(name+'.unit.json')
            pyc.write_bytes(payload)
            command=[str(a.console.resolve()),str(pyc),'--syntax','source','--output',str(source),'--report'] if a.console else [
                str(a.driver.resolve()),str(pyc),str(source)]
            proc=subprocess.run(command,capture_output=True,timeout=60,creationflags=subprocess.CREATE_NO_WINDOW)
            row=dict(name=name,context=context,target=target,shape=shape,rc=proc.returncode)
            if proc.returncode not in (0,2):
                row.update(result='native_error',stderr=proc.stderr.decode(errors='replace'))
            else:
                unit=json.loads(proc.stdout); unit_path.write_text(json.dumps(unit,indent=2)+'\n')
                # Exercise the unchanged public comparator command, including
                # the per-object report, on every contextual counterexample.
                flags=marshal.loads(payload[16:]).co_flags & 0x1fe0000
                cmd=[sys.executable,'-I','-B',str(T/'compare_code.py'),'--original',str(pyc),'--source',str(source),
                    '--unit-report',str(unit_path),'--flags',str(flags),'--json']
                checked=subprocess.run(cmd,capture_output=True,timeout=60,creationflags=subprocess.CREATE_NO_WINDOW)
                comparison=json.loads(checked.stdout)
                if comparison['status'] not in ('verified','incomplete','mismatch'):
                    errors.append(name+': input/output comparison error '+comparison['status'])
                (a.work/(name+'.compare.json')).write_text(json.dumps(comparison,indent=2)+'\n')
                result='refused' if not unit['structured'] else 'MISMATCH' if comparison['status'] not in ('verified','incomplete') else (
                    'structured-and-matching' if any(o['qualified_name']==target and o['outcome']=='structured'
                        for o in unit['code_objects']) else 'refused')
                row.update(result=result,unit=unit,comparison=comparison,comparator_command=cmd)
                if shape=='control' and unit['structured']<CONTROL_MINIMUM[context]:
                    errors.append(name+': compiler control lost coverage')
                if comparison['status'] in ('verified','incomplete') and unit['structured']!=sum(
                        x['status']=='verified' for x in comparison.get('code_objects',[])):
                    errors.append(name+': credit count')
            if row['result'] in ('native_error','MISMATCH'):
                errors.append(name+': '+row['result'])
                print(name,shape,row['result'],row.get('comparison',{}).get('reason'),flush=True)
            rows.append(row)
        (a.work/'summary.json').write_text(json.dumps(rows,indent=2)+'\n')
    print(len(rows),collections.Counter(r['result'] for r in rows),flush=True)
    if not a.observe: assert not errors,errors


if __name__=='__main__':
    main()
