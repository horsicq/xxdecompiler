# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""CPython 3.6 membership-set fold proofs. Inputs/outputs are never executed."""
import argparse,dis,io,json,os,sys,types
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
import test_i4fix_review as runner
SOURCE='def f(x):\n try:\n  return x in {11,23,37}\n except E:\n  return False\n'
STRINGS=SOURCE.replace('{11,23,37}','{"alpha-value","bravo-value","charlie-value"}')
def changed(source,fn):return support.rebuild(support.module(source),'f',fn)
def operand(c,name,delta=0,newop=None):
    raw=bytearray(c.co_code)
    for pc in range(0,len(raw),2):
        if raw[pc]==dis.opmap[name]:
            if newop is not None:raw[pc]=dis.opmap[newop]
            if delta:raw[pc+1]+=delta
            return support.replace(c,co_code=bytes(raw))
    raise AssertionError(name)
def missing(c):
    values=list(c.co_consts);values[values.index(11)]=12
    return support.replace(c,co_consts=tuple(values))
def scalar_alias(c):
    values=list(c.co_consts);at=next(i for i,v in enumerate(values) if isinstance(v,frozenset))
    values[at]=frozenset(''.join(list(v)) for v in values[at])
    assert all(next(x for x in c.co_consts if x==v) is not v for v in values[at])
    result=support.replace(c,co_consts=tuple(values))
    assert all(next(x for x in result.co_consts if x==v) is not v for v in result.co_consts[at])
    return result
def repeat_slot(c,alias=False):
    values=list(c.co_consts);roots=[i for i,v in enumerate(values) if isinstance(v,frozenset)];assert len(roots)==2
    if alias:values[roots[1]]=values[roots[0]];return support.replace(c,co_consts=tuple(values))
    raw=bytearray(c.co_code)
    for pc in range(0,len(raw),2):
        if raw[pc]==dis.opmap['LOAD_CONST'] and raw[pc+1]==roots[1]:raw[pc+1]=roots[0]
    return support.replace(c,co_code=bytes(raw))
def forward_absolute(c):
    raw=bytearray(c.co_code)
    for pc in range(0,len(raw),2):
        if raw[pc]==dis.opmap['JUMP_FORWARD']:
            target=pc+2+raw[pc+1];assert target<256
            raw[pc]=dis.opmap['JUMP_ABSOLUTE'];raw[pc+1]=target
            return support.replace(c,co_code=bytes(raw))
    raise AssertionError('forward exit')
def reverse_results(c):
    roots=[i for i,v in enumerate(c.co_consts) if isinstance(v,frozenset)];assert len(roots)==2
    raw=bytearray(c.co_code)
    for pc in range(0,len(raw),2):
        if raw[pc]==dis.opmap['LOAD_CONST'] and raw[pc+1] in roots:
            raw[pc+1]=roots[1] if raw[pc+1]==roots[0] else roots[0]
    return support.replace(c,co_code=bytes(raw))
def cases():
    for name,src in [('integers',SOURCE),('strings',STRINGS),('plain',SOURCE.replace(' try:\n  return',' return').split(' except E:')[0])]:
        yield name,support.module(src),'verified'
        for n in (-1,1):yield name+'_stack_%d'%n,changed(src,lambda c:support.replace(c,co_stacksize=c.co_stacksize+n)),'refused'
    for name,literal in [('singletons','{None,False,True}'),('bytes','{b"alpha-value",b"bravo-value"}'),('uncached_integers','{1001,1003,1007}')]:
        yield name,support.module(SOURCE.replace('{11,23,37}',literal)),'verified'
    yield 'missing_scalar',changed(SOURCE,missing),'refused'
    yield 'detached_string',changed(STRINGS,scalar_alias),'refused'
    yield 'wrong_comparison',changed(SOURCE,lambda c:operand(c,'COMPARE_OP',delta=-4)),'refused'
    yield 'not_in',changed(SOURCE,lambda c:operand(c,'COMPARE_OP',delta=1)),'verified'
    yield 'disabled_peephole',changed(SOURCE,lambda c:support.replace(c,co_lnotab=b'\xff\x00')),'refused'
    yield 'unused_scalar',changed(SOURCE,lambda c:support.replace(c,co_consts=c.co_consts+(9999,))),'refused'
    yield 'code_flag',changed(SOURCE,lambda c:support.replace(c,co_flags=c.co_flags|0x80)),'refused'
    repeated='def f(x):\n try:\n  a=x in {11,23,37}\n  b=x in {11,23,37}\n  return a,b\n except E:\n  return False\n'
    yield 'two_sets',support.module(repeated),'verified'
    yield 'shared_load_slot',changed(repeated,repeat_slot),'refused'
    yield 'shared_pool_object',changed(repeated,lambda c:repeat_slot(c,True)),'refused'
    yield 'reversed_append_results',changed(repeated,reverse_results),'refused'
    yield 'empty_frozen',changed(SOURCE,lambda c:support.replace(c,co_consts=tuple(frozenset() if isinstance(v,frozenset) else v for v in c.co_consts))),'refused'
    for n in (1,64,65):
        src=SOURCE.replace('{11,23,37}','{'+','.join(str(i) for i in range(n))+'}')
        yield 'width_%d'%n,support.module(src),'verified' if n<=64 else 'refused'
    long=SOURCE.replace(' try:\n',' call('+','.join('x' for _ in range(130))+')\n try:\n')
    yield 'wide_line',support.module(long),'refused'
    nested='def outer(z):\n'+''.join(' '+x+'\n' for x in SOURCE.replace('x in','(x+z) in').splitlines())+' return f\n'
    yield 'nested_child',support.module(nested),'verified'
    assigned='def f(x):\n try:\n  result=x in {11,23,37}\n except E:\n  result=False\n return result\n'
    yield 'normal_exit_control',support.module(assigned),'verified'
    yield 'normal_exit_absolute',changed(assigned,forward_absolute),'refused'
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--observe',action='store_true');p.add_argument('--snapshots',action='store_true');a=p.parse_args();os.makedirs(a.work,exist_ok=True)
    rows=[]
    for name,co,expect in cases():
        row=runner.run_case(a.driver,a.work,name,co);row['expect']=expect;row['errors']=runner.problems(row,expect)
        if name=='reversed_append_results' and not any('peephole append order' in c['reason'] for c in row.get('unit',{}).get('code_objects',[])):
            row['errors'].append('missing append-order refusal')
        rows.append(row);print(name,row['status'],row['errors'],flush=True)
    if a.snapshots:
        root=os.path.join(os.path.dirname(os.path.abspath(__file__)),'k62_history')
        for name in sorted(os.listdir(os.path.join(root,'src'))):
            if not name.endswith('.py'):continue
            with open(os.path.join(root,'src',name),'rb') as f:co=compile(f.read(),name,'exec',dont_inherit=True)
            row=runner.run_case(a.driver,a.work,'fixture_'+name[:-3],co);row['expect']='verified';row['errors']=runner.problems(row,'verified')
            with open(os.path.join(a.work,'fixture_'+name),'rb') as f:actual=f.read()
            with open(os.path.join(root,'expected/py36',name),'rb') as f:expected=f.read()
            if actual!=expected:row['errors'].append('snapshot differs')
            rows.append(row)
    with io.open(os.path.join(a.work,'summary.json'),'w',encoding='utf-8') as f:json.dump(dict(cases=rows),f,indent=2)
    if not a.observe:assert not [(r['name'],r['errors']) for r in rows if r['errors']]
if __name__=='__main__':main()
