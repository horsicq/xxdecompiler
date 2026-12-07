# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only detached import symbols, plain calls and nonlocal metadata."""
import argparse, collections, dis, json, subprocess, sys, types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from test_source import write_pyc

def tree(c):
    yield c
    for k in c.co_consts:
        if type(k) is types.CodeType: yield from tree(k)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--update-snapshots',action='store_true')
    a=p.parse_args(); a.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]
    root=HERE/'binding_tail'
    counts=collections.Counter(); rows=[]
    def check(name,text):
        code=compile(text,name,'exec',dont_inherit=True,optimize=0)
        pyc=a.work/(name+'.pyc'); out=a.work/(name+'.py')
        write_pyc(pyc,code)
        command=[str(a.driver.resolve()),str(pyc),str(out)]
        proc=subprocess.run(command,capture_output=True,timeout=30,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.stdout,proc.stderr)
        unit=json.loads(proc.stdout)
        result=oracle.compare_paths(pyc,out,unit=unit)
        assert result['status'] in ('verified','incomplete'),(name,result)
        assert unit['failed']==0 and unit['structured']==sum(r['status']=='verified' for r in result['code_objects']),(name,unit,result)
        counts['verified_objects']+=unit['structured']
        rows.append(dict(name=name,command=command,unit=unit,comparison=result))
        return code,pyc,out,unit
    for src in sorted((root/'src').glob('*.py')):
        if src.stem=='protected_returns' and sys.version_info.minor != 11: continue
        if src.stem=='shared_returns' and sys.version_info.minor != 12: continue
        code,pyc,out,unit=check(src.stem,src.read_bytes())
        entries={c.co_name:r for c,r in zip(tree(code),unit['code_objects'])}
        required={
            'imports':('imported','protected','Collision','backend','global_receiver','safe'),
            'classes':('Documented','Undocumented','Keywords','safe'),
            'super_calls':('Forward','explicit','implicit','safe'),
            'expanded_super':('Forward','expanded','explicit','safe'),
            'nonlocals':('outer','directive_only','mixed','middle','inner'),
            'protected_returns':('safe',),
            'shared_returns':('safe',),
        }[src.stem]
        for name in required:
            assert entries[name]['outcome']=='structured',(src.stem,name,entries[name])
        if src.stem=='protected_returns':
            assert entries['protected_arm']['outcome']=='fallback',entries
            assert 'implicit None copies' in entries['protected_arm']['reason'],entries
            counts['protected_history_refusals']+=1
        if src.stem=='shared_returns':
            assert entries['shared_arm']['outcome']=='fallback',entries
            # R9: the 3.10/3.12 shared constant assignment fact refuses first.
            assert ('shared effectful tail' in entries['shared_arm']['reason']
                    or 'shared constant assignment before adjacent implicit returns' in entries['shared_arm']['reason']),entries
            counts['shared_history_refusals']+=1
        complete = src.stem=='nonlocals' or (sys.version_info.minor != 12 and src.stem in ('classes','imports'))
        assert unit['complete']==complete,unit
        root_outcome='structured' if complete or src.stem=='protected_returns' else 'fallback'
        assert unit['code_objects'][0]['outcome']==root_outcome,unit
        expected=root/'expected'/tag/src.name
        compiled=root/'compiled'/tag/(src.stem+'.pyc')
        printed=out.read_text(encoding='utf-8')
        if a.update_snapshots:
            expected.parent.mkdir(parents=True,exist_ok=True)
            compiled.parent.mkdir(parents=True,exist_ok=True)
            expected.write_text(printed,encoding='utf-8',newline='\n'); compiled.write_bytes(pyc.read_bytes())
        else:
            assert expected.read_text(encoding='utf-8')==printed,('snapshot',src.stem,tag)
            assert oracle.compare_objects(code,oracle.load_pyc(compiled))['status']=='verified'
        counts['fixtures']+=1
        if 'value + 1' in printed:
            wrong=compile(printed.replace('value + 1','value - 1',1),'mutation','exec',dont_inherit=True)
            result=oracle.compare_objects(code,wrong,oracle.comparison_outcomes(code,unit))
            assert result['status']=='mismatch',(src.stem,result)
            counts['effect_mutations_detected']+=1
        if src.stem=='imports' and sys.version_info.minor in (11,12):
            # An opaque root carries the dead compiler-symbol import; a fully
            # recovered root (3.11 after integration) carries the real import.
            if unit['code_objects'][0]['outcome']=='fallback':
                assert 'if False:\n' in printed and '\n    import _ as backend\n' in printed,printed
                wrong=compile(printed.replace('\n    import _ as backend\n','\n    pass\n',1),'mutation','exec',dont_inherit=True)
            else:
                assert 'if False:' not in printed and printed.startswith('import invented_primary as backend\n'),printed
                wrong=compile(printed.replace('import invented_primary as backend\n','backend = None\n',1),'mutation','exec',dont_inherit=True)
            result=oracle.compare_objects(code,wrong,oracle.comparison_outcomes(code,unit))
            assert result['status']=='mismatch',result
            counts['import_flag_mutations_detected']+=1
        if src.stem=='nonlocals':
            assert 'nonlocal captured' in printed,printed
            wrong=compile(printed.replace('nonlocal captured','pass'),'mutation','exec',dont_inherit=True)
            assert oracle.compare_objects(code,wrong)['status']=='mismatch'
            counts['closure_mutations_detected']+=1
    # Missing enclosing cells cannot be invented from freevar metadata.
    code=compile('def orphan(): return None\n','malformed','exec',dont_inherit=True)
    child=next(k for k in code.co_consts if type(k) is types.CodeType)
    bad=child.replace(co_freevars=('absent',))
    code=code.replace(co_consts=tuple(bad if k is child else k for k in code.co_consts))
    pyc=a.work/'orphan.pyc'; write_pyc(pyc,code)
    proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(a.work/'orphan.py')],capture_output=True,timeout=30,
                        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    assert proc.returncode in (1,2),(proc.stdout,proc.stderr)
    if proc.stdout:
        unit=json.loads(proc.stdout)
        assert unit['fallback'] or unit['failed'],unit
        assert all(r['outcome']!='structured' for r in unit['code_objects'][1:]),unit
    counts['orphan_refusals']+=1
    for budget in (1,50,250,1000):
        proc=subprocess.run([str(a.driver.resolve()),str(a.work/'imports.pyc'),str(a.work/('limited-%d.py'%budget)),str(budget)],
                            capture_output=True,timeout=30,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (1,2),(budget,proc.stdout,proc.stderr)
        counts['budget_refusals']+=1
    (a.work/'results.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),counts=counts,rows=rows),indent=2)+'\n')
    print(json.dumps(dict(counts),sort_keys=True))
    return 0
if __name__=='__main__': raise SystemExit(main())
