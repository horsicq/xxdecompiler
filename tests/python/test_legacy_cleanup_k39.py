# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K39 shared cleanup and handler proofs: compile/mutate/compare only."""
import argparse
import dis
import json
from pathlib import Path
import subprocess
import sys
import types

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
sys.path.insert(0,str(HERE/'k23'))
import test_release_guards as support
from compare_decompilers_legacy import load_oracle
oracle=load_oracle(HERE/'compare_code.py')
V=sys.version_info[:2]
TAG='py%d%d'%V
NO_WINDOW=getattr(subprocess,'CREATE_NO_WINDOW',0x08000000)


def change_byte(code,offset,op=None,arg=None):
    data=bytearray(code.co_code)
    if op is not None:data[offset]=dis.opmap[op]
    if arg is not None:
        assert 0<=arg<256,(offset,arg)
        data[offset+1]=arg
    return support.replace(code,co_code=bytes(data))


def child(code):
    return next(c for c in code.co_consts if type(c) is types.CodeType)


def constant_at(code,offset,value):
    index=len(code.co_consts)
    code=support.replace(code,co_consts=code.co_consts+(value,))
    return change_byte(code,offset,arg=index)


def splice(code,offset,insert):
    rows=list(dis.get_instructions(code));raw=bytearray(code.co_code[:offset]+insert+code.co_code[offset:])
    for p in rows:
        if p.opcode not in dis.hasjabs+dis.hasjrel:continue
        target=p.argval+(len(insert) if p.argval>=offset else 0)
        position=p.offset+(len(insert) if p.offset>=offset else 0)
        arg=target if p.opcode in dis.hasjabs else target-position-2
        assert 0<=arg<256,(p,arg)
        raw[position+1]=arg
    return support.replace(code,co_code=bytes(raw))


def named_instruction(code,name,last=False):
    rows=[p for p in dis.get_instructions(code) if p.opname==name]
    return rows[-1] if last else rows[0]


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--write-expected',action='store_true')
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    root=HERE/'legacy_cleanup_k39';expected=root/'expected'/TAG
    if args.write_expected:expected.mkdir(parents=True,exist_ok=True)
    records=[];compiled={}
    # These are explicit retained limitations, rather than required gains.
    gaps={
        6:{'assignment_context','comparison_assert'},
        7:{'handler_tuple','handler_tuple_8','handler_tuple_64','assignment_context','comparison_assert'},
        8:{'finally_branch','finally_return','finally_except','with_return','with_branch','with_nested','binding_return','finally_nested','finally_cleanup_return','cloned_finally_constant','assignment_context','comparison_assert'},
        9:{'finally_loop','binding_normal','binding_return','finally_cleanup_return','finally_condition','with_nested','cloned_finally_constant','finally_return','assignment_context','comparison_assert'},
    }[V[1]]

    def run(name,code,refuse=False,required=False,snapshot=False,limit=None):
        pyc=args.work/(name+'.pyc');output=args.work/(name+'.py')
        support.write_pyc(str(pyc),code)
        command=[str(args.driver.resolve()),str(pyc),str(output)]
        if limit is not None:command.append(str(limit))
        proc=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,creationflags=NO_WINDOW)
        assert proc.returncode in (0,1,2),(name,proc.returncode,proc.stderr)
        if proc.returncode==1:
            assert limit is not None and b'limit' in proc.stderr,(name,proc.stderr)
            row=dict(name=name,resource_refused=True,stderr=proc.stderr.decode('utf-8','replace'))
            records.append(row);return
        unit=json.loads(proc.stdout.decode('utf-8'))
        result=oracle.compare_paths(pyc,output,unit=unit,flags=code.co_flags & 0x1fe0000)
        assert result['status'] in ('verified','incomplete'),(name,result,output.read_text())
        verified=sum(o['status']=='verified' for o in result['code_objects'])
        assert verified==unit['structured'],(name,unit,result)
        target=next((o for o in unit['code_objects'] if o['qualified_name']=='f'),unit['code_objects'][0])
        if refuse:assert target['outcome']!='structured' and target['reason'],(name,unit)
        if required:assert result['status']=='verified',(name,unit,result)
        if name=='assignment_context':
            keep=next(o for o in unit['code_objects'] if o['qualified_name']=='keep')
            assert keep['outcome']=='structured',(name,unit)
            if V[1]<8:assert target['outcome']=='fallback' and target['reason'],(name,unit)
        if name=='comparison_assert' and V[1]==8:
            assert target['outcome']=='fallback' and target['reason'],(name,unit)
        if snapshot:
            dest=expected/(name+'.py')
            if args.write_expected:dest.write_bytes(output.read_bytes())
            else:assert dest.read_bytes()==output.read_bytes(),(name,'snapshot changed')
        row=dict(name=name,command=command,unit=unit,comparison=result)
        (args.work/(name+'.unit.json')).write_text(json.dumps(unit,indent=2))
        (args.work/(name+'.compare.json')).write_text(json.dumps(result,indent=2))
        records.append(row)
        print(TAG,name,result['status'],verified,flush=True)

    for path in sorted((root/'src').glob('*.py')):
        code=compile(path.read_bytes(),path.name,'exec',dont_inherit=True,optimize=0)
        compiled[path.stem]=code
        run(path.stem,code,required=path.stem not in gaps,snapshot=True)

    def mutation(name,source,change):
        run(name,support.rebuild(compiled[source],'f',change),refuse=True)

    if V[1]<=8:
        def marker(c):
            setup=named_instruction(c,'SETUP_FINALLY');h=setup.argval
            return constant_at(c,h-2,1) if V[1]<8 else change_byte(c,h-2,op='NOP')
        mutation('bad_finally_marker','finally_normal',marker)
        mutation('bad_finally_end','finally_normal',lambda c:change_byte(c,named_instruction(c,'END_FINALLY').offset,op='NOP'))
        mutation('bad_with_suppression','with_normal',lambda c:change_byte(c,named_instruction(c,'WITH_CLEANUP_FINISH').offset,op='POP_TOP'))
        mutation('bad_with_exit_slot','with_normal',lambda c:change_byte(c,[p for p in dis.get_instructions(c) if p.opname=='POP_TOP'][1].offset,op='NOP'))
        mutation('bad_finally_pending_value','finally_normal',lambda c:change_byte(c,named_instruction(c,'POP_TOP').offset,op='NOP'))
        mutation('bad_finally_low_stack','finally_normal',lambda c:support.replace(c,co_stacksize=2))
        mutation('bad_finally_high_stack','finally_normal',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1))
        mutation('bad_with_low_stack','with_normal',lambda c:support.replace(c,co_stacksize=2))
        mutation('bad_with_high_stack','with_normal',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1))
        def escape(c):
            setup=named_instruction(c,'SETUP_FINALLY')
            branch=next(p for p in dis.get_instructions(c) if p.offset>=setup.argval and p.opname=='POP_JUMP_IF_FALSE')
            return change_byte(c,branch.offset,arg=setup.offset+2)
        mutation('bad_cleanup_escape','finally_condition',escape)
        if V[1]<8:
            def entry(c):
                setup=named_instruction(c,'SETUP_FINALLY')
                return change_byte(c,named_instruction(c,'POP_JUMP_IF_FALSE').offset,arg=setup.argval+2)
            mutation('bad_cleanup_entry','finally_branch',entry)
        def binding_delete(c):
            return change_byte(c,named_instruction(c,'DELETE_FAST').offset,arg=0)
        mutation('bad_binding_delete','binding_normal',binding_delete)
        def binding_value(c):
            setup=[p for p in dis.get_instructions(c) if p.opname=='SETUP_FINALLY'][-1]
            return constant_at(c,setup.argval,1)
        mutation('bad_binding_clear_value','binding_normal',binding_value)
        many='def f(x):\n'+''.join('    with x:\n        x()\n' for _ in range(65))
        run('cleanup_region_limit',compile(many,'region-limit.py','exec',dont_inherit=True),refuse=True)
    if V[1]<8:
        for fixture in ('finally_normal','finally_cleanup_return','except_return','keyword_handler','handler_tuple'):
            if fixture=='handler_tuple' and V[1]!=6:continue
            for unary in (False,True):
                def erased(c,fixture=fixture,unary=unary):
                    if fixture.startswith('finally'):
                        at=named_instruction(c,'SETUP_FINALLY').argval
                    else:
                        at=next(p.offset for p in dis.get_instructions(c) if p.opname=='COMPARE_OP' and p.arg==10)+10
                    insert=bytes((dis.opmap['LOAD_CONST'],0))
                    if unary:insert+=bytes((dis.opmap['UNARY_POSITIVE'],0))
                    insert+=bytes((dis.opmap['POP_TOP'],0))
                    return splice(c,at,insert)
                mutation('bad_erased_'+fixture+('_unary' if unary else ''),fixture,erased)
        mutation('bad_terminal_cleanup_return','finally_cleanup_return',lambda c:change_byte(c,named_instruction(c,'RETURN_VALUE',last=True).offset,op='POP_TOP'))
        def saved(c):
            ret=named_instruction(c,'RETURN_VALUE',last=True)
            load=[p for p in dis.get_instructions(c) if p.opname=='LOAD_FAST' and p.offset<ret.offset][-1]
            return change_byte(c,load.offset,op='DUP_TOP',arg=0)
        mutation('bad_saved_handler_value','except_return',saved)
        def keyword(c):
            consts=list(c.co_consts)
            index=next(i for i,v in enumerate(consts) if type(v) is tuple and v==('key',))
            consts[index]=(1,)
            return support.replace(c,co_consts=tuple(consts))
        mutation('bad_keyword_name_tuple','keyword_handler',keyword)
    if V[1]<8:
        pair=compile('def f(x):\n    try:\n        return x(left=1,right=2)\n    except ValueError:\n        return x\n','keyword-pair.py','exec',dont_inherit=True)
        run('keyword_pair_control',pair,required=True)
        def duplicate(c):
            consts=list(c.co_consts)
            index=next(i for i,v in enumerate(consts) if type(v) is tuple and v==('left','right'))
            consts[index]=('left','left')
            return support.replace(c,co_consts=tuple(consts))
        run('bad_duplicate_keyword_tuple',support.rebuild(pair,'f',duplicate),refuse=True)
    if V[1]==6:
        mutation('bad_handler_tuple_stack','handler_tuple',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1))
        mutation('bad_handler_wide_tuple_stack','handler_tuple_8',lambda c:support.replace(c,co_stacksize=c.co_stacksize-1))
        mutation('bad_handler_header_copy','handler_tuple',lambda c:change_byte(c,named_instruction(c,'DUP_TOP').offset,op='DUP_TOP_TWO'))
        def missing_scalar(c):
            consts=list(c.co_consts)
            index=next(i for i,v in enumerate(consts) if type(v) is tuple and v==(1,2,3))
            consts[index]=(1,2,4)
            return support.replace(c,co_consts=tuple(consts))
        mutation('bad_handler_tuple_pool','handler_tuple',missing_scalar)
    mutation('bad_dead_handler_pop','typed_raise',lambda c:change_byte(c,named_instruction(c,'POP_EXCEPT').offset,op='NOP'))
    mutation('bad_dead_handler_jump_kind','typed_raise',lambda c:change_byte(c,[p for p in dis.get_instructions(c) if p.opname=='JUMP_FORWARD'][-1].offset,op='JUMP_ABSOLUTE'))
    mutation('bad_dead_handler_raise_depth','typed_raise',lambda c:change_byte(c,named_instruction(c,'RAISE_VARARGS').offset,arg=1))
    mutation('bad_bare_handler_unwind','bare_raise',lambda c:change_byte(c,named_instruction(c,'END_FINALLY' if V[1]<=8 else 'RERAISE').offset,op='NOP'))
    def enter_dead(c):
        jump=named_instruction(c,'JUMP_FORWARD');pop=named_instruction(c,'POP_EXCEPT')
        return change_byte(c,jump.offset,arg=pop.offset-jump.offset-2)
    mutation('bad_dead_handler_foreign_entry','typed_raise',enter_dead)
    for unary in (False,True):
        def erased_raise(c,unary=unary):
            at=named_instruction(c,'RAISE_VARARGS').offset
            insert=bytes((dis.opmap['LOAD_CONST'],0))
            if unary:insert+=bytes((dis.opmap['UNARY_POSITIVE'],0))
            insert+=bytes((dis.opmap['POP_TOP'],0))
            return splice(c,at,insert)
        mutation('bad_dead_handler_constant'+('_unary' if unary else ''),'typed_raise',erased_raise)
    def tail(c):
        rows=list(dis.get_instructions(c))
        assert rows[-2].opname=='LOAD_CONST' and c.co_consts[rows[-2].arg] is None
        return constant_at(c,rows[-2].offset,1)
    mutation('bad_handler_implicit_tail','except_return',tail)
    run('cleanup_work_limit',compiled['finally_normal'],limit=8,refuse=True)
    (args.work/'summary.json').write_text(json.dumps(dict(release=TAG,cases=len(records),records=records),indent=2))
    print(TAG,'cases',len(records),'pass',flush=True)
    return 0

if __name__=='__main__':raise SystemExit(main())
