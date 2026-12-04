# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only plain control flow with explicit native unit outcomes."""
import argparse
import collections
import dis
import json
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from test_branches import write, invoke, compare

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver',type=Path,required=True)
    parser.add_argument('--work',type=Path,required=True)
    parser.add_argument('--update-snapshots',action='store_true')
    args=parser.parse_args()
    args.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]
    counts=collections.Counter(); rows=[]
    def check(name,code,required=True):
        pyc=args.work/(name+'.pyc'); output=args.work/(name+'.py')
        write(pyc,code)
        rc,unit=invoke(args.driver,pyc,output)
        assert unit is not None and not unit['failed'],(name,rc,unit)
        result=compare(pyc,output,unit,args.work,name)
        if required:
            assert rc==0 and unit['complete'] and result['status']=='verified',(name,unit,result)
        counts['verified_objects']+=sum(o['status']=='verified' for o in result['code_objects'])
        counts['fallback_objects']+=unit['fallback']
        rows.append(dict(name=name,unit=unit,comparison=result))
        return output
    for path in sorted((HERE/'plain/src').glob('*.py')):
        code=compile(path.read_bytes(),'plain/'+path.name,'exec',dont_inherit=True,optimize=0)
        output=check(path.stem,code)
        expected=HERE/'plain/expected'/tag/path.name
        if args.update_snapshots:
            expected.parent.mkdir(parents=True,exist_ok=True)
            expected.write_bytes(output.read_bytes())
        else:
            assert expected.read_bytes()==output.read_bytes(),('snapshot differs',tag,path.name)
        counts['fixtures']+=1
    for n in range(2,9):
        names=list('abcdefgh')[:n]
        atoms=['probe('+v+')' for v in names]
        for op in ('and','or'):
            text='def f(probe,'+','.join(names)+'):\n while '+(' '+op+' ').join(atoms)+':\n  probe(a)\n return b\n'
            check('while_%s_%d'%(op,n),compile(text,'<plain-property>','exec',dont_inherit=True))
            counts['while_properties']+=1
        text='def f(probe,'+','.join(names)+'):\n if '+' or '.join(atoms)+':\n  if probe(a):\n   return b\n return a\n'
        check('decision_%d'%n,compile(text,'<plain-property>','exec',dont_inherit=True))
        counts['decision_properties']+=1
    for n in (32,64,65):
        text='def f(probe):\n while '+' and '.join('probe(%d)'%i for i in range(n))+':\n  probe(0)\n return probe\n'
        check('bound_%d'%n,compile(text,'<plain-bound>','exec',dont_inherit=True),required=n==32)
        if n==65:
            assert rows[-1]['unit']['fallback']==1,('test-count cap',rows[-1])
        counts['bounds']+=1
    seed=compile('def f(a,b,c,emit):\n return emit(b if a else c)\n','<plain-invalid>','exec',dont_inherit=True)
    child=seed.co_consts[0]
    data=bytearray(child.co_code)
    branch=next(i for i in dis.get_instructions(child) if 'JUMP' in i.opname)
    data[branch.offset+1]=255
    malformed=seed.replace(co_consts=(child.replace(co_code=bytes(data)),)+seed.co_consts[1:])
    pyc=args.work/'bad-target.pyc';write(pyc,malformed)
    rc,unit=invoke(args.driver,pyc,pyc.with_suffix('.py'))
    assert rc!=0 and (unit is None or unit['code_objects'][1]['outcome']!='structured'),unit
    counts['malformed_refusals']+=1
    pyc=args.work/'budget.pyc';write(pyc,seed)
    rc,unit=invoke(args.driver,pyc,pyc.with_suffix('.py'),1)
    assert rc!=0 and (unit is None or not unit['structured']),unit
    counts['budget_refusals']+=1
    (args.work/'report.json').write_text(json.dumps(dict(release=tag,counts=counts,rows=rows),indent=2)+'\n')
    print(tag,json.dumps(counts,sort_keys=True))

if __name__=='__main__':
    main()
