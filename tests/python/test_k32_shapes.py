# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only allocation/filter fixtures and hand-built refusal counterexamples."""
import argparse, collections, json, sys, types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--explore',action='store_true')
    p.add_argument('--update-snapshots',action='store_true')
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    rows={};tag='py%d%d'%sys.version_info[:2]
    def check(name,code,refused=()):
        pyc=args.work/(name+'.pyc');output=args.work/(name+'.py')
        bytecode.write_pyc(pyc,code)
        unit=bytecode.run(args.driver.resolve(),pyc,output)
        result=oracle.compare_paths(pyc,output,unit=unit)
        assert result['status'] in ('verified','incomplete'),(name,result)
        assert sum(o['status']=='verified' for o in result['code_objects'])==unit['structured'],(name,result,unit)
        for original,outcome in zip(bytecode.tree(code),unit['code_objects']):
            if original.co_name in refused: assert outcome['outcome']!='structured',(name,outcome)
        rows[name]=dict(unit=unit,comparison=result)
        print(name,result['status'],[(o['qualified_name'],o['outcome'],o['reason']) for o in unit['code_objects'] if o['reason']],flush=True)
        return output,unit,result
    for fixture in sorted((HERE/'k32/src').glob('*.py')):
        code=compile(fixture.read_bytes(),'k32/'+fixture.name,'exec',dont_inherit=True,optimize=0)
        output,unit,result=check(fixture.stem,code)
        if not args.explore:
            required={'terminal_allocation':('terminal','guarded'),'comprehension_filters':('truth_filter','none_filter','combined_filter','unpack_filter','chained_filters'),'literal_assertion':('constant_failure','branch_failure','no_message')}[fixture.stem]
            for name in required:
                # 3.10/3.11 preserve existing comprehension bodies; 3.12+ inline them.
                o=next(o for o in unit['code_objects'] if o['qualified_name']==name)
                assert o['outcome']=='structured',(name,o)
            snap=HERE/'k32/expected'/tag/fixture.name
            if args.update_snapshots:
                snap.parent.mkdir(parents=True,exist_ok=True);snap.write_bytes(output.read_bytes())
                snap.with_suffix('.json').write_text(json.dumps([o['outcome'] for o in unit['code_objects']])+'\n')
            else:
                assert snap.read_bytes()==output.read_bytes(),('snapshot',fixture.name)
                assert json.loads(snap.with_suffix('.json').read_bytes())==[o['outcome'] for o in unit['code_objects']]
    # A latch filter must not skip the next iteration's target binding.
    src=(HERE/'k32/src/comprehension_filters.py').read_bytes()
    base=compile(src,'<filter-counterexample>','exec',dont_inherit=True,optimize=0)
    name='<listcomp>' if sys.version_info[1]<12 else 'truth_filter'
    def wrong_target(c):
        ins=bytecode.decode(c)
        head=next(i for i,x in enumerate(ins) if x['name']=='FOR_ITER')
        branches=[i for i,x in enumerate(ins) if x['name'].startswith('POP_JUMP')]
        if not branches:return c
        branch=ins[branches[0]]
        branch['target']=next(i for i,x in enumerate(ins) if x['name']=='LIST_APPEND')
        branch['name']=branch['name'].replace('BACKWARD','FORWARD')
        return bytecode.recode(c,ins)
    check('filter_wrong_target',bytecode.rebuild(base,name,wrong_target),(name,))
    if sys.version_info[1]>=11:
        def wrong_kind(c):
            ins=bytecode.decode(c)
            for x in ins:
                if x['name']=='JUMP_BACKWARD': x['name']='JUMP_BACKWARD_NO_INTERRUPT'
            return bytecode.recode(c,ins)
        check('filter_wrong_latch_kind',bytecode.rebuild(base,name,wrong_kind),(name,))
    if sys.version_info[1]==13:
        def covered_test(c):
            ins=bytecode.decode(c)
            branch=next(x for x in ins if x['name'].startswith('POP_JUMP'))
            entries=bytecode.table_parse(c.co_exceptiontable)
            owner=next(x for x in entries if x[0]<branch['offset'] and x[1]<=branch['offset'])
            extra=[branch['offset'],branch['end'],owner[2],owner[3],owner[4]]
            entries.append(extra);entries.sort()
            return c.replace(co_exceptiontable=bytecode.table_build(entries))
        check('filter_extra_test_coverage',bytecode.rebuild(base,'none_filter',covered_test),('none_filter',))
    base=compile((HERE/'k32/src/terminal_allocation.py').read_bytes(),'<allocation-counterexample>','exec',dont_inherit=True,optimize=0)
    def constant_branch(c):
        ins=bytecode.decode(c)
        load=next(x for x in ins if x['name']=='LOAD_FAST')
        load['name']='LOAD_CONST';load['arg']=c.co_consts.index(None)
        return bytecode.recode(c,ins)
    check('allocation_constant_branch',bytecode.rebuild(base,'guarded',constant_branch),('guarded',))
    # A duplicate retained constant has no faithful compiler allocation.
    def duplicate(c):return c.replace(co_consts=c.co_consts+(99991,99991))
    check('allocation_duplicate_slot',bytecode.rebuild(base,'guarded',duplicate),('guarded',))
    def duplicate_live(c):return c.replace(co_consts=c.co_consts+(c.co_consts[1],))
    check('allocation_duplicate_live_slot',bytecode.rebuild(base,'guarded',duplicate_live),('guarded',))
    distinct=compile('def target(flag, sink):\n "doc"\n if flag:\n  sink(1001)\n else:\n  sink(1001)\n','<distinct-pool-slots>','exec',dont_inherit=True,optimize=0)
    def distinct_duplicate(c):
        assert c.co_consts==('doc',1001,None),c.co_consts
        ins=bytecode.decode(c);seen=0
        for x in ins:
            if x['name'] in ('LOAD_CONST','RETURN_CONST'):
                if x['arg']==2:x['arg']=3
                elif x['arg']==1:
                    seen+=1
                    if seen==2:x['arg']=2
        return bytecode.recode(c,ins,co_consts=('doc',c.co_consts[1],int('1001'),None))
    check('allocation_duplicate_distinct_slots',bytecode.rebuild(distinct,'target',distinct_duplicate),('target',))
    if sys.version_info[1]>=12:
        def raw_return(c):
            ins=bytecode.decode(c);out=[]
            # This fixture has no explicit jumps across the replaced return.
            mapping={}
            for i,x in enumerate(ins):
                mapping[i]=len(out)
                if x['name']=='RETURN_CONST' and c.co_consts[x['arg']] is None:
                    out.extend([bytecode.ins('LOAD_CONST',x['arg']),bytecode.ins('RETURN_VALUE')])
                else:out.append(dict(x))
            for x in out:
                if x['target'] is not None:x['target']=mapping[x['target']]
            return bytecode.recode(c,out)
        check('allocation_raw_return',bytecode.rebuild(base,'guarded',raw_return),('guarded',))
    if sys.version_info[1]>=10:
        base=compile((HERE/'k32/src/literal_assertion.py').read_bytes(),'<assert-counterexample>','exec',dont_inherit=True,optimize=0)
        def wrong_cause(c):
            ins=bytecode.decode(c)
            pos=next(i for i,x in enumerate(ins) if x['name']=='RAISE_VARARGS')
            ins.insert(pos,bytecode.ins('LOAD_CONST',0))
            ins[pos+1]['arg']=2
            return bytecode.recode(c,ins)
        check('assert_explicit_cause',bytecode.rebuild(base,'constant_failure',wrong_cause),('constant_failure',))
    # Module/class terminal Boolean arms have different implicit exit history.
    # The new assertion factory proof is limited to optimized function scopes.
    scope=compile('assert False, message\n','<module-assert-scope>','exec',dont_inherit=True,optimize=0)
    check('assert_module_scope',scope,('<module>',))
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),rows=rows),indent=2)+'\n')
    return 0
if __name__=='__main__':raise SystemExit(main())

