# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only container-layout proof and one-fact refusals for CPython 2.7."""
from __future__ import print_function
import argparse, dis, io, json, os, sys, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
import test_i4fix_review as runner

def container(kind='list', width=90):
    if kind=='dict':
        return 'table = {\n'+''.join(' %d:%d,\n'%(i,i+500) for i in range(width))+'}\nafter=None\n'
    return 'table = [\n'+''.join(' (%d,%d,%d),\n'%(i,i+500,i+900) for i in range(width))+']\nafter=1\n'

def opcode(code, old, new=None, delta=0):
    raw=bytearray(code.co_code);pc=0
    while pc<len(raw):
        op=raw[pc]
        if op==dis.opmap[old]:
            if new is not None:raw[pc]=dis.opmap[new]
            if delta:
                arg=raw[pc+1]+(raw[pc+2]<<8)+delta
                assert 0<=arg<=65535
                raw[pc+1]=arg&255;raw[pc+2]=arg>>8
            return support.replace(code,co_code=''.join(chr(x) for x in raw))
        pc+=3 if op>=dis.HAVE_ARGUMENT else 1
    raise AssertionError(old)

def cases():
    for label,source in [('division','answer=1.0/3.0\n'),('addition','answer=0.1+0.2\n'),
        ('subtraction','answer=0.3-0.1\n'),('multiplication','answer=0.25*0.75\n'),
        ('negative_zero','answer=-0.0*3.0\n'),('future_division','from __future__ import division\nanswer=1/3\n'),
        ('repeated','first=1.0/3.0\nsecond=1.0/3.0\n')]:
        co=support.module(source)
        yield 'float_'+label,co,'refused' if label=='negative_zero' else 'verified'
        for n in (-1,1):yield 'float_'+label+'_stack_%d'%n,support.replace(co,co_stacksize=co.co_stacksize+n),'refused'
    co=support.module('answer=0.1+0.2\n')
    vals=list(co.co_consts);positions=[i for i,v in enumerate(vals) if type(v) is float];assert len(positions)==3;at=positions[-1]
    bits=struct.unpack('<Q',struct.pack('<d',vals[at]))[0];vals[at]=struct.unpack('<d',struct.pack('<Q',bits+1))[0]
    yield 'float_result_one_bit',support.replace(co,co_consts=tuple(vals)),'refused'
    co=support.module('from __future__ import division\nanswer=1.0/3.0\n')
    yield 'float_classic_division_mutant',support.replace(co,co_flags=co.co_flags&~0x2000),'refused'
    yield 'float_inexact_integer',support.module('answer=9007199254740993+0.5\n'),'refused'
    yield 'float_zero_division_unfolded',support.module('answer=1.0/0.0\n'),'verified'
    classic=support.module('answer=1.0/3.0\n');raw=classic.co_code
    assert ord(raw[0])==dis.opmap['LOAD_CONST'] and ord(raw[3])==dis.opmap['LOAD_CONST'] and ord(raw[6])==dis.opmap['BINARY_DIVIDE']
    result_slot=len(classic.co_consts);assert result_slot<256
    fake=raw[:1]+chr(result_slot)+'\x00'+raw[7:]
    yield 'float_classic_fold_mutant',support.replace(classic,co_code=fake,co_consts=classic.co_consts+(0.3333333333333333,),co_lnotab=''),'refused'
    loop='def f(xs):\n for x in xs:\n  try:\n   use(x)\n  except E:\n   other(x)\n  else:\n   final(x)\n'
    loop_co=support.module(loop)
    yield 'handler_latch_control',loop_co,'verified'
    continued='def f(xs):\n for x in xs:\n  try:\n   use(x)\n  except E:\n   continue\n  after(x)\n'
    yield 'handler_user_continue_control',support.module(continued),'verified'
    yield 'handler_user_continue_else',support.module(continued.replace('  after(x)','  else:\n   final(x)\n  after(x)')),'verified'
    yield 'handler_latch_bare',support.module(loop.replace('except E:','except:')),'verified'
    yield 'handler_latch_while',support.module(loop.replace('for x in xs:','while xs:').replace('use(x)','use(xs)').replace('other(x)','other(xs)').replace('final(x)','final(xs)')),'verified'
    for n in (-1,1):yield 'handler_latch_stack_%d'%n,support.rebuild(loop_co,'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize+n)),'refused'
    yield 'handler_latch_kind',support.rebuild(loop_co,'f',lambda c:opcode(c,'JUMP_ABSOLUTE',new='CONTINUE_LOOP')),'refused'
    yield 'handler_latch_target',support.rebuild(loop_co,'f',lambda c:opcode(c,'JUMP_ABSOLUTE',delta=6)),'refused'
    yield 'handler_loop_target',support.rebuild(loop_co,'f',lambda c:opcode(c,'SETUP_LOOP',delta=3)),'refused'
    yield 'handler_match_operand',support.rebuild(loop_co,'f',lambda c:opcode(c,'COMPARE_OP',delta=-1)),'refused'
    yield 'handler_disabled_optimizer',support.rebuild(loop_co,'f',lambda c:support.replace(c,co_lnotab='\xff\x00')),'refused'
    for kind in ('list','dict'):
        code=support.module(container(kind))
        yield kind+'_control',code,'verified'
        for delta in (-1,1):
            yield kind+'_stack_%d'%delta,support.replace(code,co_stacksize=code.co_stacksize+delta),'refused'
        yield kind+'_unused_const',support.replace(code,co_consts=code.co_consts+(123456789,)),'refused'
        yield kind+'_unused_name',support.replace(code,co_names=code.co_names+('unused',)),'refused'
        yield kind+'_flags',support.replace(code,co_flags=code.co_flags|128),'refused'
        yield kind+'_first_line',support.replace(code,co_firstlineno=code.co_firstlineno+19),'verified'
        yield kind+'_build_count',opcode(code,'BUILD_MAP' if kind=='dict' else 'BUILD_LIST',delta=1),'refused'
    code=support.module(container())
    yield 'list_disabled_fold',support.replace(code,co_lnotab='\xff\x00'),'refused'
    assert ord(code.co_code[0])==dis.opmap['LOAD_CONST']
    yield 'list_extended_load',support.replace(code,co_code=chr(dis.opmap['EXTENDED_ARG'])+'\x00\x00'+code.co_code,co_lnotab=''),'refused'
    source='def f(flag):\n if flag:\n'+''.join('  '+line+'\n' for line in container('dict').splitlines())+' return table\n'
    fn=support.module(source)
    yield 'branch_control',fn,'verified'
    yield 'branch_stack',support.rebuild(fn,'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1)),'refused'
    yield 'call_control',support.module(container('dict').replace('table = {','table = process({').replace('}\nafter','})\nafter')),'verified'
    yield 'nested_control',support.module(container().replace(' (',' [').replace('),','],')),'verified'
    for width in (80,86):
        source='table = [\n (\n'+''.join('  %d,\n'%i for i in range(width))+'),\n (501,502,503)\n]\nafter=None\n'
        yield 'tuple_span_%d'%width,support.module(source),'verified' if width==80 else 'refused'

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--observe',action='store_true');a=p.parse_args()
    if not os.path.isdir(a.work):os.makedirs(a.work)
    rows=[]
    for name,code,expect in cases():
        row=runner.run_case(a.driver,a.work,name,code);row['expect']=expect;row['errors']=runner.problems(row,expect);rows.append(row)
        print(name,row['status'],row['errors']);sys.stdout.flush()
    with io.open(os.path.join(a.work,'summary.json'),'w',encoding='utf-8') as f:f.write(type(u'')(json.dumps(dict(cases=rows),indent=2)))
    bad=[(r['name'],r['errors']) for r in rows if r['errors']]
    if not a.observe:assert not bad,bad
if __name__=='__main__':main()
