# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only protected joins, finally graphs and manager-loop gap proofs."""
import argparse,collections,dis,importlib.util,json,marshal,subprocess,sys,types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle

def write(path,code):
    path.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))

def native(driver,pyc,out,budget=None):
    command=[str(driver.resolve()),str(pyc),str(out)]
    if budget is not None:command.append(str(budget))
    proc=subprocess.run(command,capture_output=True,timeout=30)
    assert proc.returncode in (0,1,2),('native exit',proc.returncode,proc.stderr)
    return json.loads(proc.stdout) if proc.stdout else None

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--update-snapshots',action='store_true')
    p.add_argument('--explore',action='store_true')
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]
    expected=HERE/'protected/expected'/tag
    rows=[];counts=collections.Counter();compiled={}
    for path in sorted((HERE/'protected/src').glob('*.py')):
        code=compile(path.read_bytes(),'protected/'+path.name,'exec',dont_inherit=True,optimize=0)
        compiled[path.stem]=code
        pyc=args.work/(path.stem+'.pyc');out=args.work/path.name;write(pyc,code)
        unit=native(args.driver,pyc,out)
        assert unit is not None,path.name
        result=oracle.compare_paths(pyc,out,unit=unit)
        assert result['status'] in ('verified','incomplete'),(path.name,result)
        outcomes=[r['outcome'] for r in unit['code_objects']]
        if not args.explore:
            # Mandatory positives for each newly proved cluster.
            if path.stem in ('handler_else','handler_else_branch','handler_else_loop',
                              'manager_loop_guard') or (path.stem=='finally_following' and tag!='py312') or (path.stem=='finally_return' and tag!='py310'):
                assert result['status']=='verified',(path.name,unit)
            if args.update_snapshots:
                expected.mkdir(parents=True,exist_ok=True)
                (expected/path.name).write_bytes(out.read_bytes())
                (expected/(path.stem+'.json')).write_text(json.dumps(outcomes)+'\n',encoding='utf-8')
            else:
                assert (expected/path.name).read_bytes()==out.read_bytes(),('snapshot',path.name)
                assert json.loads((expected/(path.stem+'.json')).read_text())==outcomes,('outcomes',path.name)
        rows.append(dict(name=path.name,unit=unit,comparison=result))
        counts[result['status']]+=1;counts['verified_objects']+=unit['structured'];counts['fallback_objects']+=unit['fallback']
        (args.work/(path.stem+'.unit.json')).write_text(json.dumps(unit,indent=2)+'\n',encoding='utf-8')
        print(path.name,result['status'],outcomes,flush=True)
    if not args.explore:
        positive='finally_return' if tag=='py312' else 'finally_following'
        module=compiled[positive];child=next(c for c in module.co_consts if type(c) is types.CodeType)
        ins=list(dis.get_instructions(child));copied=[i for i in ins if i.opname=='LOAD_GLOBAL' and i.argval=='cleanup']
        assert len(copied)==2
        raw=bytearray(child.co_code);op=copied[-1]
        raw[op.offset+1]=child.co_names.index('action')*(2 if sys.version_info>=(3,11) else 1)+(op.arg&1 if sys.version_info>=(3,11) else 0)
        mutations=[('different-exceptional-effect',child.replace(co_code=bytes(raw)))]
        raw=bytearray(child.co_code);tail=next(i for i in reversed(ins) if i.opname=='RERAISE')
        raw[tail.offset]=dis.opmap['NOP'];raw[tail.offset+1]=0
        mutations.append(('missing-reraise',child.replace(co_code=bytes(raw))))
        if sys.version_info>=(3,11):mutations.append(('truncated-table',child.replace(co_exceptiontable=b'\x80')))
        for name,changed in mutations:
            pyc=args.work/('bad-'+name+'.pyc');out=pyc.with_suffix('.py')
            write(pyc,module.replace(co_consts=tuple(changed if c is child else c for c in module.co_consts)))
            unit=native(args.driver,pyc,out)
            assert unit is None or all(r['outcome']!='structured' for r in unit['code_objects'] if r['qualified_name']=='choose'),(name,unit)
            counts['malformed_refusals']+=1
        for name in ('handler_else','finally_return' if tag=='py312' else 'finally_following','manager_loop_guard'):
            pyc=args.work/(name+'.pyc');out=args.work/(name+'-budget.py')
            unit=native(args.driver,pyc,out,1)
            assert unit is None or not unit['structured'],(name,unit)
            counts['budget_refusals']+=1
            for optimize in (1,2):
                source=HERE/'protected/src'/(name+'.py')
                code=compile(source.read_bytes(),source.name,'exec',dont_inherit=True,optimize=optimize)
                pyc=args.work/(name+'-opt%d.pyc'%optimize);out=pyc.with_suffix('.py');write(pyc,code)
                unit=native(args.driver,pyc,out)
                result=oracle.compare_paths(pyc,out,unit=unit,optimize=optimize)
                assert result['status']=='verified',(name,optimize,result,unit)
                counts['optimized_verified']+=1
        pyc=args.work/(positive+'.pyc');out=args.work/(positive+'.py')
        changed=args.work/'changed-effect.py';changed.write_text(out.read_text(encoding='utf-8').replace('cleanup(', 'other_cleanup('),encoding='utf-8')
        unit=json.loads((args.work/(positive+'.unit.json')).read_text())
        assert oracle.compare_paths(pyc,changed,unit=unit)['status']=='mismatch'
        counts['source_mutations_detected']+=1
    report=dict(interpreter=oracle.fingerprint(),counts=counts,rows=rows)
    (args.work/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(counts),flush=True)

if __name__=='__main__':main()
