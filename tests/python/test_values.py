# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only conditional-value fixtures and malformed graph counterexamples."""
import argparse
import json
import subprocess
from pathlib import Path
import sys
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_proof_gaps import module, rebuild, decode, recode, write_pyc, run, ins


def verify(driver, work, name, code):
    pyc, output = work/(name+'.pyc'), work/(name+'.py')
    write_pyc(pyc, code)
    unit = run(driver, pyc, output)
    compile(output.read_bytes(), '<conditional-output>', 'exec', dont_inherit=True, optimize=0)
    checked = oracle.compare_paths(pyc, output, unit=unit)
    assert checked['status'] in ('verified', 'incomplete'), (name, checked)
    assert not unit['failed'], (name, unit)
    assert unit['structured'] == sum(r['status']=='verified' for r in checked.get('code_objects', [])), (name, unit, checked)
    assert all(r['reason'] for r in unit['code_objects'] if r['outcome']=='fallback'), (name, unit)
    return output, unit, checked


def mutate_suffix(code):
    rows = decode(code)
    # A return-copy proof cannot factor a raise terminal, even when both
    # consume one result and the typed stack remains valid.
    leaves = [r for r in rows if r['name']=='RETURN_VALUE']
    if len(leaves) < 2:
        return None
    leaves[0]['name']='RAISE_VARARGS'; leaves[0]['arg']=1
    return recode(code, rows)



def mutate_predicate(code):
    rows = decode(code)
    tests = [r for r in rows if 'POP_JUMP' in r['name']]
    assert len(tests) >= 2
    # Redirect the later predicate into an operand evaluation rather than an
    # arm entry. It retains a live prefix and must not become a Boolean tree.
    tests[1]['target'] = next(i+1 for i,r in enumerate(rows) if r is tests[1])
    return recode(code, rows)


def mutate_entry(code):
    rows = decode(code)
    tests = [r for r in rows if 'POP_JUMP' in r['name']]
    assert len(tests) >= 2
    # The first statement's edge bypasses the value test and enters its arm.
    tests[0]['target'] = next(i+1 for i,r in enumerate(rows) if r is tests[1])
    return recode(code, rows)


def mutate_copy(code):
    rows=decode(code)
    copies=[r for r in rows if r['name']=='COPY']
    if not copies:
        return None
    copies[0]['arg']=2
    return recode(code,rows)


def mutate_conversion(code):
    rows=decode(code)
    conversions=[r for r in rows if r['name']=='TO_BOOL']
    if not conversions:
        return None
    conversions[0]['name']='NOP';conversions[0]['arg']=0
    return recode(code,rows)


def mutate_negated_test(code):
    rows=decode(code)
    conversions=[r for r in rows if r['name']=='TO_BOOL']
    if not conversions:
        return None
    conversions[0]['name']='UNARY_NOT';conversions[0]['arg']=0
    return recode(code,rows)


def mutate_none_return(code):
    rows=decode(code)
    early=next((i for i,r in enumerate(rows) if r['name']=='RETURN_CONST' and code.co_consts[r['arg']] is None),None)
    if early is None:
        return None
    argument=rows[early]['arg']
    for row in rows:
        if row['target'] is not None and row['target']>early:
            row['target']+=1
    rows[early:early+1]=[dict(name='LOAD_CONST',arg=argument,target=None),dict(name='RETURN_VALUE',arg=0,target=None)]
    return recode(code,rows)


def mutate_shared_store(code):
    if sys.version_info[1]<12:
        return None
    rows=decode(code)
    store=next(r for r in reversed(rows) if r['name'] in ('STORE_FAST','STORE_GLOBAL','STORE_DEREF'))
    # The shared store now binds a parameter instead of the returned slot.
    # This is stack-balanced and must not evade the exit-history guard.
    store['name']='STORE_FAST';store['arg']=0
    return recode(code,rows)


def mutate_prefix_alias(code):
    rows=decode(code);minor=sys.version_info[1]
    at=next(i for i,r in enumerate(rows) if (r['name']=='LOAD_FAST' and r['arg']==3)
            or (r['name']=='LOAD_FAST_LOAD_FAST' and r['arg']&15==3))
    row=rows[at]
    if row['name']=='LOAD_FAST_LOAD_FAST':
        replacements=[ins('LOAD_FAST',row['arg']>>4),ins('COPY',3)]
    elif minor==13:
        replacements=[ins('COPY',3)]
    elif minor>=11:
        replacements=[ins('COPY',2)]
    else:
        replacements=[ins('ROT_TWO'),ins('DUP_TOP'),ins('ROT_THREE')]
    delta=len(replacements)-1
    for row in rows:
        if row['target'] is not None and row['target']>at:row['target']+=delta
    rows[at:at+1]=replacements
    return recode(code,rows)


def mutate_keyword_state(code):
    if sys.version_info[1] not in (11,12):
        return None
    rows=decode(code)
    kw=next(i for i,r in enumerate(rows) if r['name']=='KW_NAMES')
    first=next(i for i,r in enumerate(rows) if r['name']=='LOAD_FAST' and r['arg']==3)
    order=list(range(len(rows)));order.remove(kw);order.insert(first,kw)
    positions={old:new for new,old in enumerate(order)}
    result=[dict(rows[i]) for i in order]
    for row in result:
        if row['target'] is not None:row['target']=positions[row['target']]
    return recode(code,result)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--explore', action='store_true')
    p.add_argument('--update-snapshots', action='store_true')
    args=p.parse_args(); args.work.mkdir(parents=True, exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]; reports=[]
    for fixture in sorted((HERE/'values/src').glob('*.py')):
        output, unit, checked=verify(args.driver,args.work,fixture.stem,module(fixture.read_bytes(),fixture.name))
        print(fixture.name,checked['status'],[(r['qualified_name'],r['reason']) for r in unit['code_objects'] if r['reason']],flush=True)
        reports.append(dict(name=fixture.name,unit=unit,comparison=checked))
        if not args.explore:
            assert checked['status']=='verified',(fixture,checked)
            snapshot=HERE/'values/expected'/tag/fixture.name
            if args.update_snapshots:
                snapshot.parent.mkdir(parents=True,exist_ok=True)
                assert not snapshot.exists() or snapshot.read_bytes()==output.read_bytes(), 'existing snapshots require regenerate_snapshots.py'
                snapshot.write_bytes(output.read_bytes())
            else:
                assert snapshot.read_bytes()==output.read_bytes(),snapshot
    shared=('def sample(first,second,choice,value):\n{decl}'
            ' if first:\n  result="aa" if choice else "bb"\n'
            ' elif second:\n  result="cc" if choice else "dd"\n'
            ' else:\n  result="long-one-%d" % value if choice else "long-two-%d" % value\n'
            ' return result\n')
    local=shared.format(decl='')
    global_store=shared.format(decl=' global result\n')
    closed=shared.format(decl=' nonlocal result\n')
    closure='def outer():\n result=None\n'+''.join(' '+line+'\n' for line in closed.splitlines())+' return sample\n'
    cases=[
        ('keyword_state','def sample(consume,a,b,c,d):\n return consume(a if c and d else b,key=1)\n',mutate_keyword_state),
        ('prefix_alias','def sample(factory,a,b,c,d,e):\n return factory()(a,b if c else d if e else b)\n',mutate_prefix_alias),
        ('shared_local_store',local,mutate_shared_store),
        ('shared_global_store',global_store,mutate_shared_store),
        ('shared_closure_store',closure,mutate_shared_store),
        ('tail_operand', 'def sample(consume,a,b,c,d,e):\n return consume((a if c else b if d else e)+d)\n', mutate_suffix),
        ('predicate_entry', 'def sample(consume,a,b,c,d):\n return consume(a if c and d else b)\n', mutate_predicate),
        ('boolean_copy', 'def sample(consume,a,b,c,e):\n return consume(a and (b if c else e))\n', mutate_copy),
        ('boolean_conversion', 'def sample(consume,a,b,c,d):\n return consume(a if c and d else b)\n', mutate_conversion),
        ('negated_test', 'def sample(consume,a,b,c,d,e):\n return consume(a if c else b if d else e)\n', mutate_negated_test),
        ('none_return_provenance', 'def sample(stop,consume,a,b,c):\n if stop:\n  return\n result=a if c else b\n consume(result)\n', mutate_none_return),
        ('statement_entry', 'def sample(stop,consume,a,b,c):\n if stop:\n  return 17\n result=a if c else b\n return consume(result)\n', mutate_entry),
    ]
    for name,text,change in cases:
        original=module(text)
        changed=[False]
        def apply(child):
            value=change(child)
            if value is not None: changed[0]=True; return value
            return child
        mutated=rebuild(original,'sample',apply)
        if not changed[0]:
            reports.append(dict(name=name,status='not applicable'));continue
        output,unit,checked=verify(args.driver,args.work,name,mutated)
        sample=next(r for r in unit['code_objects'] if r['qualified_name'].endswith('sample'))
        print(name,sample['outcome'],sample['reason'],flush=True)
        if not args.explore:
            if name=='none_return_provenance':
                assert sample['outcome']=='structured' and checked['status']=='verified',(name,unit,checked)
            else:
                assert sample['outcome']=='fallback',(name,unit)
        reports.append(dict(name=name,unit=unit,comparison=checked))
    # One nested return does not prove that the preceding arm is terminal.
    partial=module('def sample(stop,other,consume,a,b,c):\n if stop:\n  if other:\n   return 17\n consume(a if c else b)\n return a\n')
    _,unit,checked=verify(args.driver,args.work,'partial_terminal',partial)
    body=unit['code_objects'][1]
    print('partial_terminal',body['outcome'],body['reason'],flush=True)
    if not args.explore: assert body['outcome']=='structured' and checked['status']=='verified',(unit,checked)
    reports.append(dict(name='partial_terminal',unit=unit,comparison=checked))
    limit_code=module('def sample(consume,a,b,c,d,e):\n return consume(a if c else b if d else e)\n')
    limit_input=args.work/'limits.pyc';write_pyc(limit_input,limit_code)
    for budget in (1,16,64):
        output=args.work/('limit-%d.py'%budget)
        proc=subprocess.run([str(args.driver),str(limit_input),str(output),str(budget)],capture_output=True,timeout=60,
                            creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,1,2),(budget,proc.returncode,proc.stderr)
        if proc.returncode==1:
            assert b'limit' in proc.stderr.lower(),(budget,proc.stderr)
            reports.append(dict(name='instruction_limit',budget=budget,status='limit'))
        else:
            unit=json.loads(proc.stdout)
            checked=oracle.compare_paths(limit_input,output,unit=unit)
            assert checked['status'] in ('verified','incomplete'),(budget,checked)
            reports.append(dict(name='instruction_limit',budget=budget,status=checked['status']))
    for leaves in (2,8,64,65):
        expression='b'
        for index in reversed(range(leaves-1)):
            expression='a if flags[%d] else (%s)'%(index,expression)
        code=module('def sample(consume,a,b,flags):\n return consume('+expression+')\n')
        _,unit,checked=verify(args.driver,args.work,'leaf-boundary-%d'%leaves,code)
        if leaves==2: assert checked['status']=='verified',(leaves,unit,checked)
        reports.append(dict(name='leaf_boundary',leaves=leaves,unit=unit,comparison=checked))
    (args.work/'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),rows=reports),indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':main()
