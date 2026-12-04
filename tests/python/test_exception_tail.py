# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only exception-tail, cleanup-interval and continuation regressions."""
import argparse, dis, hashlib, json
from pathlib import Path
import sys, types
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from test_generators import invoke, write_pyc

REQUIRED = {
    'compound_finally', 'pending_compound_finally', 'plain_branch', 'bare_for_continue', 'branching_finally', 'cloned_effectful_return', 'cloned_equal_return',
    'finally_then_bare', 'handler_return_tail', 'legacy_branch_return', 'manager_then_bare',
    'pending_branch_finally', 'pending_common_finally', 'pending_effectful_value',
    'pending_if_finally', 'pending_nested_finally', 'pending_not_finally', 'uncovered_nop_prologue',
}
RELEASE_REQUIRED = {
    10: {'cloned_assigned_return', 'bare_then_finally', 'bare_then_manager'},
    11: {'cloned_assigned_return', 'bare_for_break', 'bare_for_raise', 'bare_then_finally', 'bare_then_manager',
         'handler_branch_tail', 'manager_protected_try', 'negative_distinct_tails'},
    12: {'bare_for_break', 'bare_for_raise'},
    13: {'bare_for_break', 'bare_for_raise'},
}

def mutations(args):
    path=HERE/'exception_tail/src/pending_branch_finally.py'
    module=compile(path.read_bytes(),'exception_tail/'+path.name,'exec',dont_inherit=True,optimize=0)
    child=next(c for c in module.co_consts if type(c) is types.CodeType)
    instructions=list(dis.get_instructions(child))
    changes=[('stack-size',child.replace(co_stacksize=child.co_stacksize+1))]
    effect=next(i for i in instructions if i.opname=='LOAD_CONST' and type(i.argval) is int and i.argval==2)
    raw=bytearray(child.co_code);raw[effect.offset+1]=next(i for i,c in enumerate(child.co_consts) if type(c) is int and c==3)
    changes.append(('different-copy-effect',child.replace(co_code=bytes(raw))))
    branch=next(i for i in instructions if 'IF_FALSE' in i.opname)
    raw=bytearray(child.co_code);raw[branch.offset]=dis.opmap[branch.opname.replace('IF_FALSE','IF_TRUE')]
    changes.append(('different-copy-decision',child.replace(co_code=bytes(raw))))
    if sys.version_info.minor>=11:changes.append(('truncated-table',child.replace(co_exceptiontable=b'\x80')))
    rows=[]
    for label,changed in changes:
        pyc=args.work/('bad-'+label+'.pyc');output=pyc.with_suffix('.py')
        write_pyc(pyc,module.replace(co_consts=tuple(changed if c is child else c for c in module.co_consts)))
        rc,unit=invoke(args.driver.resolve(),pyc,output)
        assert rc!=0 and (unit is None or all(o['outcome']!='structured' for o in unit['code_objects'] if o['qualified_name']=='accept')),(label,unit)
        if unit is not None:
            result=oracle.compare_paths(pyc,output,unit=unit)
            assert result['status']=='incomplete',(label,unit,result)
        rows.append(dict(name=label,rc=rc,unit=unit))
    for name in ('bare_for_continue','cloned_equal_return','pending_branch_finally'):
        pyc=args.work/(name+'.pyc')
        rc,unit=invoke(args.driver.resolve(),pyc,args.work/(name+'-limited.py'),1)
        assert rc!=0 and (unit is None or not unit['structured']),(name,'budget',unit)
        rows.append(dict(name=name+'-budget',rc=rc,unit=unit))
    # Exceed the copy cap with source-level alternatives, without executing any.
    source='def many(flag, action, value):\n    try:\n'
    for i in range(66):
        source+='        '+('if' if i==0 else 'elif')+' flag == '+str(i)+':\n            action('+str(i)+')\n'
    source+='        else:\n            action(None)\n    except LookupError:\n        pass\n    return value\n'
    pyc=args.work/'copy-limit.pyc';output=pyc.with_suffix('.py')
    write_pyc(pyc,compile(source,'<own-exception-copy-limit>','exec',dont_inherit=True,optimize=0))
    rc,unit=invoke(args.driver.resolve(),pyc,output)
    assert unit is not None and rc in (0,2)
    result=oracle.compare_paths(pyc,output,unit=unit)
    assert result['status'] in ('verified','incomplete'),(unit,result)
    if sys.version_info.minor==10:assert rc==2 and unit['fallback'],('copy cap',unit)
    rows.append(dict(name='copy-limit',rc=rc,unit=unit))
    return rows

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--explore',action='store_true')
    p.add_argument('--update-snapshots',action='store_true')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2];rows=[]
    for path in sorted((HERE/'exception_tail/src').glob('*.py')):
        code=compile(path.read_bytes(),'exception_tail/'+path.name,'exec',dont_inherit=True,optimize=0)
        pyc=a.work/(path.stem+'.pyc');output=a.work/path.name
        write_pyc(pyc,code)
        rc,unit=invoke(a.driver.resolve(),pyc,output)
        assert unit is not None,(path.name,rc)
        result=oracle.compare_paths(pyc,output,unit=unit)
        if not a.explore:
            assert result['status'] in ('verified','incomplete'),(path.name,unit,result)
            assert unit['failed']==0 and unit['structured']==sum(r['status']=='verified' for r in result['code_objects']),(path.name,unit,result)
        if not a.explore:
            if path.stem in REQUIRED | RELEASE_REQUIRED[sys.version_info.minor]:
                assert rc==0 and result['status']=='verified',(path.name,unit,result)
            if path.stem in ('negative_enclosing_manager','nested_try_finally','module_bare_loop','bare_nested_while','bare_while_fallthrough'):
                assert rc==2 and unit['fallback'],(path.name,unit)
            snapshot=HERE/'exception_tail/expected'/tag/path.name
            if a.update_snapshots:
                snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(output.read_bytes())
            else:assert snapshot.read_bytes()==output.read_bytes(),('snapshot differs',snapshot)
            assert all(o['reason'] for o in unit['code_objects'] if o['outcome']=='fallback')
        rows.append(dict(name=path.name,unit=unit,comparison=result))
        print(path.stem,result['status'],[o['reason'] for o in unit['code_objects'] if o['reason']],flush=True)
    optimization=[]
    if not a.explore:
        assert len(rows)==35,'exception-tail fixture inventory differs'
        for name in ('branching_finally','cloned_equal_return','manager_then_bare'):
            source=(HERE/'exception_tail/src'/(name+'.py')).read_bytes()
            for level in (1,2):
                pyc=a.work/(name+'-opt%d.pyc'%level);output=pyc.with_suffix('.py')
                write_pyc(pyc,compile(source,'exception_tail/'+name+'.py','exec',dont_inherit=True,optimize=level))
                rc,unit=invoke(a.driver.resolve(),pyc,output)
                result=oracle.compare_paths(pyc,output,optimize=level,unit=unit)
                assert rc==0 and result['status']=='verified',(name,level,unit,result)
                optimization.append(dict(name=name,optimize=level,unit=unit,comparison=result))
    negative=mutations(a) if not a.explore else []
    (a.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),driver_sha256=hashlib.sha256(a.driver.read_bytes()).hexdigest(),rows=rows,negative=negative,optimization=optimization),indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
