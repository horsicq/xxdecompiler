# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only protected 3.14 loop controls and one-fact refusals."""
import argparse, dis, hashlib, json, opcode, subprocess, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from test_k68 import preserved_payload, change_word
from test_proof_gaps import rebuild, table_parse, table_build, decode, assemble, caches, no_lines

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--update-snapshots',action='store_true')
    p.add_argument('--diagnostic',action='store_true')
    a=p.parse_args(); assert sys.version_info[:2]==(3,14)
    a.work.mkdir(parents=True,exist_ok=True); rows=[]
    def check(name,code,original,target=None,snapshot=None):
        pyc=a.work/(name+'.pyc'); source=a.work/(name+'.py'); unitfile=a.work/(name+'.unit.json')
        pyc.write_bytes(preserved_payload(code,original))
        proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(source)],capture_output=True,timeout=60,
                            creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
        unit=json.loads(proc.stdout);unitfile.write_text(json.dumps(unit,indent=2)+'\n')
        cmd=[sys.executable,'-I','-B',str(HERE/'compare_code.py'),'--original',str(pyc),'--source',str(source),
             '--unit-report',str(unitfile),'--flags',hex(code.co_flags&0x1fe0000),'--json']
        compared=subprocess.run(cmd,capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        result=json.loads(compared.stdout)
        compile(source.read_bytes(),name,'exec',dont_inherit=True,optimize=0)
        assert result['status']!='does_not_compile',(name,result)
        if unit['structured']:
            assert compared.returncode==0 and unit['structured']==sum(o['status']=='verified' for o in result['code_objects']),(name,unit,result)
        if target:
            found=[o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1]==target]
            refused=bool(found) and all(o['outcome']!='structured' and o['reason'] for o in found)
            if not a.diagnostic: assert refused,(name,unit,result)
        else:
            refused=False
            if not a.diagnostic: assert unit['complete'] and result['status']=='verified',(name,unit,result)
        if snapshot and unit['complete'] and result['status']=='verified':
            if a.update_snapshots: snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(source.read_bytes())
            if not a.diagnostic: assert snapshot.read_bytes()==source.read_bytes(),(name,'snapshot')
        rows.append(dict(name=name,target=target,refused=refused,input_sha256=hashlib.sha256(pyc.read_bytes()).hexdigest(),
                         command=cmd,unit=unit,comparison=result))
        (a.work/'summary.json').write_text(json.dumps(dict(rows=rows),indent=2)+'\n')
        print(name,result['status'],unit['structured'], 'refused' if refused else '',flush=True)
    fixtures={}
    for path in sorted((HERE/'k72/fixtures').glob('*.py')):
        c=compile(path.read_bytes(),'k72/'+path.name,'exec',dont_inherit=True,optimize=0);fixtures[path.stem]=c
        check(path.stem,c,c,snapshot=HERE/'k72/expected'/path.name)
    boundary=compile((HERE/'k72/controls/protected_boundaries.py').read_bytes(),'k72/protected_boundaries.py','exec',dont_inherit=True,optimize=0)
    for target in ('guarded_break','managed_loop'): check('boundary_'+target,boundary,boundary,target)
    c=fixtures['protected_loops'];target='guarded_loop'
    for name,op,arg,replacement in [
        ('truth_operand','TO_BOOL',1,None),('marker_operand','NOT_TAKEN',1,None),
        ('borrow_kind','LOAD_FAST_BORROW',None,'LOAD_FAST'),
        ('checked_kind','LOAD_FAST_BORROW',None,'LOAD_FAST_CHECK'),
        ('latch_target','JUMP_BACKWARD',1,None)]:
        check(name,rebuild(c,target,lambda f,o=op,v=arg,r=replacement:change_word(f,o,v,r)),c,target)
    check('end_marker_operand',rebuild(c,target,lambda f:change_word(f,'NOP',1,last=True)),c,target)
    check('marker_kind',rebuild(c,target,lambda f:change_word(f,'NOT_TAKEN',0,'NOP')),c,target)
    def latch_kind(f):
        rows=decode(f); old=[r['offset'] for r in rows]+[len(f.co_code)]
        next(r for r in rows if r['name']=='JUMP_BACKWARD')['name']='JUMP_BACKWARD_NO_INTERRUPT'
        raw=assemble(rows);fresh=[i.offset for i in dis.get_instructions(f.replace(co_code=raw))]+[len(raw)]
        assert len(old)==len(fresh)
        mapping=dict(zip(old,fresh));entries=table_parse(f.co_exceptiontable)
        entries=[(mapping[x],mapping[y],mapping[z],d,l) for x,y,z,d,l in entries]
        return f.replace(co_code=raw,co_exceptiontable=table_build(entries),co_linetable=no_lines(len(raw)))
    check('latch_kind_valid_layout',rebuild(c,target,latch_kind),c,target)
    check('stack',rebuild(c,target,lambda f:f.replace(co_stacksize=f.co_stacksize+1)),c,target)
    check('unused_constant',rebuild(c,target,lambda f:f.replace(co_consts=f.co_consts+('unreferenced',))),c,target)
    def table(f,field):
        entries=table_parse(f.co_exceptiontable);e=list(entries[0]);e[field]+=2 if field<3 else 1;entries[0]=tuple(e)
        return f.replace(co_exceptiontable=table_build(entries))
    for field,name in [(1,'table_end'),(3,'table_depth')]:
        check(name,rebuild(c,target,lambda f,i=field:table(f,i)),c,target)
    def lasti(f):
        entries=table_parse(f.co_exceptiontable);entries[0][-1]^=1
        return f.replace(co_exceptiontable=table_build(entries))
    check('table_lasti',rebuild(c,target,lasti),c,target)
    target='guarded_comparison'
    check('comparison_boolean',rebuild(c,target,lambda f:change_word(f,'COMPARE_OP',next(i.arg for i in dis.get_instructions(f) if i.opname=='COMPARE_OP')^16)),c,target)
    for target in ('guarded_disjunction','guarded_negative'):
        check(target+'_truth',rebuild(c,target,lambda f:change_word(f,'TO_BOOL',1)),c,target)
        check(target+'_borrow',rebuild(c,target,lambda f:change_word(f,'LOAD_FAST_BORROW',replacement='LOAD_FAST')),c,target)
    target='guarded_continue'
    def extra_exit(f):
        tests=[i for i in dis.get_instructions(f) if i.opname.startswith('POP_JUMP')]
        dest=tests[0].argval; current=tests[1]; raw=bytearray(f.co_code)
        value=(dest-current.offset-4)//2;assert 0<=value<256
        raw[current.offset+1]=value
        return f.replace(co_code=bytes(raw))
    check('marker_multiple_incoming',rebuild(c,target,extra_exit),c,target)
    outside=fixtures['outside_predicates']
    for target in ('before_loop','after_loop'):
        check(target+'_comparison_boolean',rebuild(outside,target,lambda f:change_word(f,'COMPARE_OP',next(i.arg for i in dis.get_instructions(f) if i.opname=='COMPARE_OP')^16)),outside,target)
    for kind in range(6):
        def mask(f,kind=kind):
            ins=next(i for i in dis.get_instructions(f) if i.opname=='COMPARE_OP' and i.arg>>5==kind)
            raw=bytearray(f.co_code);raw[ins.offset+1]^=1
            return f.replace(co_code=bytes(raw))
        check('outside_mask_%d'%kind,rebuild(outside,'value_tests',mask),outside,'value_tests')
    check('outside_value_boolean',rebuild(outside,'value_tests',lambda f:change_word(f,'COMPARE_OP',next(i.arg for i in dis.get_instructions(f) if i.opname=='COMPARE_OP')^16)),outside,'value_tests')
    check('outside_truth_operand',rebuild(outside,'before_truth',lambda f:change_word(f,'TO_BOOL',1)),outside,'before_truth')
    check('outside_checked_read',rebuild(outside,'before_truth',lambda f:change_word(f,'LOAD_FAST_BORROW',replacement='LOAD_FAST_CHECK')),outside,'before_truth')
    def negation(f):
        rows=decode(f);old=[r['offset'] for r in rows]+[len(f.co_code)]
        next(r for r in rows if r['name']=='TO_BOOL')['name']='UNARY_NOT'
        raw=assemble(rows);fresh=[i.offset for i in dis.get_instructions(f.replace(co_code=raw))]+[len(raw)]
        mapping=dict(zip(old,fresh));entries=table_parse(f.co_exceptiontable)
        entries=[(mapping[x],mapping[y],mapping[z],d,l) for x,y,z,d,l in entries]
        return f.replace(co_code=raw,co_exceptiontable=table_build(entries),co_linetable=no_lines(len(raw)))
    check('outside_negation_valid_layout',rebuild(outside,'before_truth',negation),outside,'before_truth')
    check('outside_compare_kind',rebuild(outside,'value_tests',lambda f:change_word(f,'COMPARE_OP',6<<5)),outside,'value_tests')
    check('constant_test',rebuild(outside,'direct_test',lambda f:change_word(f,'LOAD_FAST_BORROW',1,'LOAD_SMALL_INT')),outside,'direct_test')
    return 0
if __name__=='__main__':raise SystemExit(main())
