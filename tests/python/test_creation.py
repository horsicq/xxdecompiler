# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only opaque binding, sibling identity and implicit child proofs."""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from test_source import write_pyc

def tree(c):
    yield c
    for v in c.co_consts:
        if type(v) is types.CodeType:
            yield from tree(v)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True,type=Path)
    p.add_argument('--selection',type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--update-snapshots',action='store_true')
    a=p.parse_args()
    a.work.mkdir(parents=True,exist_ok=True)
    root=HERE/'creation'
    tag='py%d%d'%sys.version_info[:2]
    counts=collections.Counter(); rows=[]
    def check(name,text,snapshot=False):
        original=compile(text,name,'exec',dont_inherit=True,optimize=0)
        pyc=a.work/(name+'.pyc'); output=a.work/(name+'.py')
        write_pyc(pyc,original)
        proc=subprocess.run([str(a.driver),str(pyc),str(output)],capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
        unit=json.loads(proc.stdout)
        result=oracle.compare_paths(pyc,output,unit=unit)
        assert result['status'] in ('verified','incomplete'),(name,result)
        assert unit['failed']==0 and unit['structured']==sum(r['status']=='verified' for r in result['code_objects']),(name,unit,result)
        printed=output.read_text(encoding='utf-8')
        if snapshot:
            expected=root/'expected'/tag/(name+'.py')
            if a.update_snapshots:
                expected.parent.mkdir(parents=True,exist_ok=True)
                expected.write_text(printed,encoding='utf-8',newline='\n')
            else:
                assert expected.read_text(encoding='utf-8')==printed,('snapshot',name)
        codes=list(tree(original))
        by_name=collections.defaultdict(list)
        for i,(c,item) in enumerate(zip(codes,unit['code_objects'])):
            by_name[c.co_name].append(item)
        counts['cases']+=1; counts['verified_objects']+=unit['structured']
        rows.append(dict(name=name,unit=unit,comparison=result))
        if unit['code_objects'][0]['outcome']=='fallback':
            wrong=compile(printed+'\nparent_only_unknown = 97\n','opaque','exec',dont_inherit=True)
            r=oracle.compare_objects(original,wrong,oracle.comparison_outcomes(original,unit))
            assert r['status']=='incomplete' and r['code_objects'][0]['status']=='fallback',r
            counts['parent_noncredit']+=1
        if 'value + 1' in printed:
            wrong=compile(printed.replace('value + 1','value - 1',1),'mutation','exec',dont_inherit=True)
            r=oracle.compare_objects(original,wrong,oracle.comparison_outcomes(original,unit))
            assert r['status']=='mismatch' and not any(x['status']=='verified' for x in r['code_objects']),r
            counts['mutations']+=1
        return original,unit,printed,by_name,pyc,codes

    for fixture in sorted((root/'src').glob('*.py')):
        original,unit,printed,names,pyc,codes=check(fixture.stem,fixture.read_bytes(),True)
        if fixture.stem=='imports':
            assert all(names[n][0]['outcome']=='structured' for n in ('imported','conditional','protected','documented','safe')),names
            if sys.version_info.minor in (11,12):
                assert 'import _ as backend' in printed,printed
                removed=printed.replace('import _ as backend','pass')
                r=oracle.compare_objects(original,compile(removed,'mutation','exec',dont_inherit=True),oracle.comparison_outcomes(original,unit))
                assert r['status']=='mismatch',r
                counts['binding_mutations']+=1
        if fixture.stem=='import_protected':
            assert names['imported'][0]['outcome']=='structured',names
        if fixture.stem=='cells':
            assert all(names[n][0]['outcome']=='structured' for n in ('inner','mutator','<lambda>','class_cell','super_cell')),names
            expected_outer='fallback' if sys.version_info.minor==12 else 'structured'
            assert names['outer'][0]['outcome']==expected_outer,names
            binding='captured = None' if expected_outer=='fallback' else 'captured = seed'
            assert binding in printed,printed
            removed=printed.replace(binding,'pass',1)
            # A nonlocal declaration also makes the missing binding a syntax
            # error. Either compile refusal or a strict freevars mismatch is
            # required; never run the generated function.
            try: changed=compile(removed,'mutation','exec',dont_inherit=True)
            except SyntaxError: counts['cell_mutations']+=1
            else:
                r=oracle.compare_objects(original,changed,oracle.comparison_outcomes(original,unit))
                assert r['status']=='mismatch',r
                counts['cell_mutations']+=1
        if fixture.stem=='siblings':
            assert len(names['repeated'])==2 and all(x['outcome']=='structured' for x in names['repeated']),names
            assert len(names['<lambda>'])==2 and all(x['outcome']=='structured' for x in names['<lambda>']),names
            # The protected first sibling is recovered (and strictly verified
            # by check above) on every release except 3.12, where it remains
            # the opaque member of the equal-name group.
            first='fallback' if sys.version_info.minor==12 else 'structured'
            assert [x['outcome'] for x in names['partly_opaque']]==[first,'structured'],names
        if fixture.stem=='implicit':
            assert len(names['<genexpr>'])==3 and all(x['outcome']=='structured' for x in names['<genexpr>']),names
            assert 'outer iterable is unknown' in printed,printed
        if fixture.stem=='implicit_refusal':
            assert len(names['<genexpr>'])==2 and all(x['outcome']=='structured' for x in names['<genexpr>']),names
        if fixture.stem=='implicit_calls':
            assert names['<genexpr>'][0]['outcome']=='structured',names
        if a.selection:
            for index,c in enumerate(codes):
                if index==0 or unit['code_objects'][index]['outcome']!='structured': continue
                out=a.work/(fixture.stem+'-selection-%d.py'%index)
                proc=subprocess.run([str(a.selection),str(pyc),str(out),str(index)],capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                assert proc.returncode in (0,2),(fixture.stem,index,proc.stderr)
                report=json.loads(proc.stdout)
                result=oracle.compare_paths(pyc,out,unit=report)
                assert result['status'] in ('verified','incomplete'),(fixture.stem,index,result)
                assert report['code_objects'][index]['outcome']=='structured',(fixture.stem,index,report)
                counts['selections']+=1

    # Raw malformed operands cannot become trusted binding facts.
    original=compile('import imaginary as backend\ndef child(x): return backend.transform(x)\n','bad','exec',dont_inherit=True)
    import dis
    raw=bytearray(original.co_code)
    store=next(i for i in dis.get_instructions(original) if i.opname=='STORE_NAME')
    raw[store.offset+1]=255
    bad=a.work/'malformed.pyc'; out=a.work/'malformed.py'
    write_pyc(bad,original.replace(co_code=bytes(raw)))
    proc=subprocess.run([str(a.driver),str(bad),str(out)],capture_output=True,timeout=60)
    assert proc.returncode in (1,2),(proc.returncode,proc.stdout,proc.stderr)
    malformed=json.loads(proc.stdout)
    assert malformed['failed']==1 and malformed['structured']==0,malformed
    assert 'operand index outside its code table' in malformed['code_objects'][0]['reason'],malformed
    counts['malformed']+=1
    # A rejected earlier lexical interface must not let a later equal-name
    # child inherit its identity. CO_NESTED is serialized metadata here.
    ambiguous=compile((root/'src/siblings.py').read_bytes(),'ambiguous-flags','exec',dont_inherit=True)
    constants=list(ambiguous.co_consts)
    slot=next(i for i,v in enumerate(constants) if type(v) is types.CodeType and v.co_name=='repeated')
    constants[slot]=constants[slot].replace(co_flags=constants[slot].co_flags ^ 0x10)
    bad=a.work/'ambiguous-flags.pyc'; out=a.work/'ambiguous-flags.py'
    write_pyc(bad,ambiguous.replace(co_consts=tuple(constants)))
    proc=subprocess.run([str(a.driver),str(bad),str(out)],capture_output=True,timeout=60)
    assert proc.returncode==2,(proc.returncode,proc.stdout,proc.stderr)
    report=json.loads(proc.stdout)
    assert report['failed']==0 and all(x['outcome']=='fallback' for x in report['code_objects'] if x['qualified_name']=='repeated'),report
    result=oracle.compare_paths(bad,out,unit=report)
    assert result['status']=='incomplete',result
    assert report['structured']==sum(r['status']=='verified' for r in result['code_objects']),result
    counts['sibling_interface_refusals']+=1
    for limit in (1,32,128,512):
        limited=a.work/('budget-%d.py'%limit)
        proc=subprocess.run([str(a.driver),str(pyc),str(limited),str(limit)],capture_output=True,timeout=60)
        assert proc.returncode in (1,2),(limit,proc.returncode)
        if limited.exists(): compile(limited.read_bytes(),'budget','exec',dont_inherit=True)
        counts['budget_refusals']+=1
    (a.work/'results.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),counts=counts,rows=rows),indent=2)+'\n',encoding='utf-8')
    print(json.dumps(counts,sort_keys=True))
    return 0

if __name__=='__main__':
    raise SystemExit(main())
