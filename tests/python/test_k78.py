# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K78 compiler controls and one-fact refusals. Compile/compare only."""
import argparse, importlib.util, json, subprocess, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import test_k40_legacy as support

def main():
    p=argparse.ArgumentParser();p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True);p.add_argument('--update-snapshots',action='store_true')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2];records=[]
    def check(label,code,refuse=None,complete=False):
        pyc=a.work/(label+'.pyc');output=a.work/(label+'.py')
        support.write_pyc(pyc,code);unit=support.run(a.driver,pyc,output)
        verdict=support.verdict(code,unit,output)
        row=dict(case=label,unit=unit,comparison=verdict);records.append(row)
        (a.work/'results.json').write_text(json.dumps(records,indent=2)+'\n')
        assert verdict['status'] in ('verified','incomplete'),row
        assert unit['structured']==sum(o['status']=='verified' for o in verdict['code_objects']),row
        if complete: assert unit['complete'] and verdict['status']=='verified',row
        if refuse: assert support.entry(unit,refuse)['outcome'] in ('fallback','failed'),row
        return output
    roots={}
    for source in sorted((HERE/'k78/sources').glob('*.py')):
        if source.stem=='bare_terminals' and sys.version_info>=(3,8): continue
        code=compile(source.read_bytes(),str(source),'exec',dont_inherit=True,optimize=0)
        roots[source.stem]=code
        output=check('fixture-'+source.stem,code,complete=True)
        snapshot=HERE/'k78/expected'/tag/source.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes()==output.read_bytes(),str(snapshot)
    def edit(label,source,name,change):
        root=roots[source];body=root if name=='<module>' else support.child(root,name)
        ops=support.decode(body);fields=change(ops,body)
        if fields is None: fields=dict(co_code=support.assemble(ops))
        body=support.changed(body,**fields)
        check(label,body if name=='<module>' else support.with_child(root,name,body),refuse=name)
    def nth(ops,name,n=0): return [i for i,r in enumerate(ops) if r[0]==name][n]
    def target(name,n,delta):
        def mutate(ops,body):
            i=nth(ops,name,n);ops[i][2]+=delta
        return mutate
    for name in ('poll','repeat'):
        edit(name+'-latch','loop_headers',name,target('JUMP_ABSOLUTE',-1,1))
        edit(name+'-dispatch','loop_headers',name,target('SETUP_EXCEPT' if sys.version_info<(3,8) else 'SETUP_FINALLY',0,1))
        edit(name+'-stack','loop_headers',name,lambda ops,b: dict(co_stacksize=b.co_stacksize+1))
        edit(name+'-unused','loop_headers',name,lambda ops,b: dict(co_consts=b.co_consts+('k78-unused',)))
    edit('bare-pop','loop_headers','repeat',lambda ops,b: ops[nth(ops,'POP_EXCEPT')].__setitem__(0,'NOP'))
    edit('bare-normal-exit','loop_headers','repeat',target('JUMP_ABSOLUTE',0,1))
    if sys.version_info<(3,8):
        edit('poll-loop-bound','loop_headers','poll',target('SETUP_LOOP',0,-1))
        edit('else-loop-bound','protected_else','exhaust',target('SETUP_LOOP',0,-1))
        edit('return-latch','bare_terminals','first_failure',target('JUMP_ABSOLUTE',-1,1))
        edit('return-for-exit','bare_terminals','first_failure',target('FOR_ITER',0,-1))
        edit('return-loop-exit','bare_terminals','first_failure',target('SETUP_LOOP',0,-1))
        edit('return-unwind','bare_terminals','first_failure',lambda ops,b: ops[nth(ops,'RETURN_VALUE')].__setitem__(0,'POP_TOP'))
        edit('continue-header','bare_terminals','skip_failure',target('CONTINUE_LOOP',0,1))
        edit('continue-kind','bare_terminals','skip_failure',lambda ops,b: ops[nth(ops,'CONTINUE_LOOP')].__setitem__(0,'JUMP_ABSOLUTE'))
    edit('else-iteration-exit','protected_else','exhaust',target('FOR_ITER',0,1))
    for source in ('cleanup_finally','cleanup_binding','cleanup_with'):
        root=roots[source]
        def bad_none(ops,body):
            slot=next(i for i,v in enumerate(body.co_consts) if type(v) is int)
            i=next(i for i,r in enumerate(ops) if r[0]=='LOAD_CONST' and body.co_consts[r[1]] is None)
            ops[i][1]=slot
        if source!='cleanup_finally' or sys.version_info<(3,8):
            edit(source+'-none',source,'<module>',bad_none)
        edit(source+'-unused',source,'<module>',lambda ops,b: dict(co_consts=b.co_consts+('k78-unused',)))
    # R6's wider bank found these facts missing from an intermediate K78
    # proof. Keep each as a required refusal as well as running the bank.
    spec=importlib.util.spec_from_file_location('k78_r6_edits',str(HERE/'r6/edits.py'))
    r6=importlib.util.module_from_spec(spec);spec.loader.exec_module(r6)
    def r6_case(label,source,name,mutation):
        root=roots[source];body=root if name=='<module>' else support.child(root,name)
        mutant=r6.apply(body,mutation)
        assert mutant is not None,mutation
        check(label,mutant if name=='<module>' else support.with_child(root,name,mutant),refuse=name)
    body=support.child(roots['loop_headers'],'repeat')
    ops=support.decode(body)
    r6_case('constant-while-test','loop_headers','repeat',('op',nth(ops,'LOAD_FAST'),'LOAD_CONST'))
    body=support.child(roots['loop_headers'],'existing');ops=support.decode(body)
    r6_case('deleted-for-latch','loop_headers','existing',('del',nth(ops,'JUMP_ABSOLUTE',-1)))
    body=support.child(roots['protected_else'],'exhaust');ops=support.decode(body)
    if sys.version_info<(3,8):
        match=next(i for i,row in enumerate(ops) if row[0]=='COMPARE_OP' and row[1]==10)
        for offset in (2,3,4):
            r6_case('deleted-handler-pop-%d'%offset,'protected_else','exhaust',('del',match+offset))
        root=roots['cleanup_finally'];ops=support.decode(root)
        r6_case('deleted-finally-end','cleanup_finally','<module>',('del',nth(ops,'END_FINALLY')))
        for name in ('first_failure','skip_failure'):
            body=support.child(roots['bare_terminals'],name);ops=support.decode(body)
            header=ops[nth(ops,'SETUP_EXCEPT')][2]
            for offset in range(3):
                r6_case('bare-header-%s-%d'%(name,offset),'bare_terminals',name,('del',header+offset))
    else:
        # A break that jumps forward still has JUMP_ABSOLUTE spelling.
        target=next(i for i,row in enumerate(ops) if row[0]=='JUMP_ABSOLUTE' and row[2]>i)
        r6_case('relative-protected-break','protected_else','exhaust',('jspell',target))
    # Source line spans are compiler facts too: collapsing a long call can
    # turn off the legacy peephole pass. Every boundary must refuse or verify.
    for count in (120,128,140,200):
        arguments=''.join('                flag,\n' for _ in range(count))
        text=('def wide(action, flag):\n    while True:\n        try:\n            action(\n'+arguments+
              '            )\n        except LookupError:\n            break\n    return 17\n')
        check('boundary-loop-%d'%count,support.module(text))
        text=('def wide(action, flag):\n    while flag:\n        try:\n            action(\n'+arguments+
              '            )\n        except:\n            flag = False\n    return 17\n')
        check('boundary-tested-loop-%d'%count,support.module(text))
        if sys.version_info<(3,8):
            text=('def wide(action, flag):\n    for item in flag:\n        try:\n            action(\n'+arguments+
                  '            )\n        except LookupError:\n            pass\n    else:\n        action(11)\n    return 17\n')
            check('boundary-for-else-%d'%count,support.module(text))
        arguments=''.join('        flag,\n' for _ in range(count))
        text='with context:\n    action(\n'+arguments+'    )\nafter = 17\n'
        check('boundary-cleanup-%d'%count,support.module(text))
    pyc=a.work/'fixture-loop_headers.pyc';output=a.work/'small-budget.py'
    proc=subprocess.run([str(a.driver),str(pyc),str(output),'8'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,
                        timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    unit=json.loads(proc.stdout.decode('utf-8')) if proc.stdout else None
    assert proc.returncode==1 or (unit and unit['structured']==0),(proc.returncode,unit,proc.stderr)
    records.append(dict(case='small-budget',returncode=proc.returncode,unit=unit,stderr=proc.stderr.decode('utf-8','replace')))
    (a.work/'results.json').write_text(json.dumps(records,indent=2)+'\n')
    print(json.dumps(dict(release=tag,cases=len(records),refusals=sum(not r['case'].startswith(('fixture-','boundary-')) for r in records))))
if __name__=='__main__': main()
