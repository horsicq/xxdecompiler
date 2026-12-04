# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import print_function
import argparse,dis,io,json,os,sys,types
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE)
import test_release_guards as support
import test_i4fix_review as runner
V=sys.version_info[:2]
SOURCES={
 'scalar_default_pool':'def increment(x=7):\n return x+1\n',
 'defaults_payload':'def f(a=1,b=2,c=3,d=4,e=5,f=6,g=7,h=8,i=9,j=10,*,k=make()):\n return a,k\n',
 'terminal_try_else':'def f(x):\n try:\n  use(x)\n except E:\n  return False\n else:\n  return True\n',
 'comprehension_not_and':'def f(xs):\n return [x for x in xs if not check(x) and other(x)]\n',
 'membership_frozen':'def f(x):\n try:\n  return x in {11,23,37}\n except E:\n  return False\n',
 'wide_literal_line':'def f(x):\n try:\n  y = call(\n'+''.join('   x,\n' for _ in range(127))+'   ((1,2),(3,4)))\n except E:\n  return x\n return y\n',
 'raise_suffix':'def f(x):\n raise E(x)\n x = work(x)\n return x\n',
 'raise_module':'raise E\nx = 3\ndef f(x):\n return x\n',
 'raise_nested':'def f(flag,x):\n if flag:\n  raise E\n  use(x)\n else:\n  use(flag)\n return x\n',
 'handler_loop':'def f(xs):\n try:\n  use(xs)\n except E:\n  for x in xs:\n   use(x)\n return xs\n',
 'manager_loop':'def f(cm,xs):\n with cm:\n  for x in xs:\n   use(x)\n return xs\n',
 'nested_tuple':'def f(x):\n try:\n  return ((1,2),(3,4,5))\n except E:\n  return x\n',
 'large_tuple_body':'def f(x):\n'+''.join(' x = use(x)\n' for _ in range(40))+' try:\n  return (1,2,3,4,5)\n except E:\n  return x\n',
 'siblings_not_filters':'def f(xs):\n a = sum(x for x in xs)\n b = sum(x for x in xs if not check(x) and other(x))\n return a,b\n',
 'siblings':'def f(xs):\n a = sum(x for x in xs)\n b = sum(x for x in xs)\n return a,b\n',
 'siblings_call':'def f(xs):\n return call((x for x in xs),\n             (x for x in xs))\n',
 'siblings_same_line':'def f(xs):\n return call((x for x in xs),(x for x in xs))\n',
}
SOURCES['wide_defaults']='def f(\n'+''.join(' a%d=%d,\n'%(i,i) for i in range(128))+' *, k=make()):\n return a0,k\nafter=1\n'
SOURCES['wide_frozen_line']=SOURCES['wide_literal_line'].replace('((1,2),(3,4))','x').replace('return y\n','return y in {11,23,37}\n')

def mutate_op(co,opname,newop=None,delta=0):
 raw=bytearray(co.co_code);pc=0
 while pc<len(raw):
  op=raw[pc]
  if op==dis.opmap[opname]:
   if newop is not None:raw[pc]=dis.opmap[newop]
   if delta:
    arg=raw[pc+1] if V[0]>=3 else raw[pc+1]|raw[pc+2]<<8
    arg+=delta;raw[pc+1]=arg&255
    if V[0]<3:raw[pc+2]=(arg>>8)&255
   break
  pc+=2 if V[0]>=3 else 3 if op>=dis.HAVE_ARGUMENT else 1
 else:raise AssertionError(opname)
 return support.replace(co,co_code=bytes(raw) if V[0]>=3 else ''.join(chr(x) for x in raw))
def mutation(name,fn):return support.rebuild(support.module(SOURCES[name]),'f',fn)
def same_lines(c):
 children=[x for x in c.co_consts if isinstance(x,types.CodeType) and x.co_name=='<genexpr>'];assert len(children)==2
 return support.replace(c,co_consts=tuple(support.replace(x,co_firstlineno=children[0].co_firstlineno) if x is children[1] else x for x in c.co_consts))
def filter_mutant():
 def edit(parent):
  children=[x for x in parent.co_consts if isinstance(x,types.CodeType) and x.co_name=='<genexpr>']
  target=children[-1]
  return support.replace(parent,co_consts=tuple(mutate_op(x,'POP_JUMP_IF_FALSE','POP_JUMP_IF_TRUE') if x is target else x for x in parent.co_consts))
 return support.rebuild(support.module(SOURCES['siblings_not_filters']),'f',edit)
def oversized_tuple_unit(count=510):
 co=support.module('def f(x):\n y=('+','.join(str(i) for i in range(32))+')\n return y\n')
 def edit(c):
  assert len(c.co_code)==8
  return support.replace(c,co_code=c.co_code[:4]*count+c.co_code[4:],co_lnotab=bytes(bytearray([4,1]*(count-1))))
 return support.rebuild(co,'f',edit)

def distinct_tuple_unit(count):
 co=support.module('def f(x):\n y=('+','.join('1' for i in range(120))+')\n return y\n')
 def edit(c):
  assert len(c.co_code)==8 and len(c.co_consts)==3
  raw=b''.join(bytes(bytearray([dis.opmap['LOAD_CONST'],i+2,dis.opmap['STORE_FAST'],1])) for i in range(count))+c.co_code[4:]
  return support.replace(c,co_code=raw,co_consts=c.co_consts[:2]+tuple(tuple([1]*120) for i in range(count)),co_lnotab=bytes(bytearray([4,1]*(count-1))))
 return support.rebuild(co,'f',edit)

def tuple_alias_code(scalar=False):
 values=','.join(str(1000000+i) for i in range(120)) if scalar else ','.join('1' for i in range(32))
 src='def f(x):\n y=('+values+')\n'+(' return y[0] is 1000000\n' if scalar else ' z=('+values+')\n return y is z\n')
 co=support.module(src)
 def edit(c):
  values=list(c.co_consts);roots=[i for i,v in enumerate(values) if isinstance(v,tuple)]
  if scalar:
   data=list(values[roots[0]]);data[0]=int(str(data[0]));values[roots[0]]=tuple(data)
  else:
   assert len(roots)==2;values[roots[1]]=values[roots[0]]
  return support.replace(c,co_consts=tuple(values))
 return support.rebuild(co,'f',edit)

def defaults_alias_code():
 src=''
 for name in ['f','g']:
  src+='def '+name+'('+','.join('a%d=%d'%(i,i) for i in range(10))+',*,k=make()):\n return a0,k\n'
 co=support.module(src);values=list(co.co_consts);roots=[i for i,v in enumerate(values) if isinstance(v,tuple) and len(v)==10];assert len(roots)==2
 values[roots[1]]=values[roots[0]];return support.replace(co,co_consts=tuple(values))

def nested_alias_code(scalar=False):
 co=support.module('def f(x):\n try:\n  return ((1000000,),(2000000,))\n except E:\n  return x\n')
 def edit(c):
  values=list(c.co_consts);slot=next(i for i,v in enumerate(values) if isinstance(v,tuple));first=values[slot][0]
  values[slot]=(first,(first[0],)) if scalar else (first,first)
  return support.replace(c,co_consts=tuple(values))
 return support.rebuild(co,'f',edit)

def cases():
 yield 'scalar_default_pool_control',support.module(SOURCES['scalar_default_pool']),'verified_inline'
 if V==(2,7):
  for n in ('raise_suffix','raise_module','raise_nested','terminal_try_else','comprehension_not_and'):yield n,support.module(SOURCES[n]),'verified'
  yield 'comprehension_negated_operand_control',mutation('comprehension_not_and',lambda c:mutate_op(c,'POP_JUMP_IF_FALSE','POP_JUMP_IF_TRUE')),'verified'
  yield 'comprehension_rejection_target_mutant',mutation('comprehension_not_and',lambda c:mutate_op(c,'POP_JUMP_IF_FALSE',delta=1)),'refused'
  yield 'raise_pending_value_mutant',mutation('raise_suffix',lambda c:mutate_op(c,'RAISE_VARARGS',delta=-1)),'refused'
  yield 'try_handler_fallthrough_mutant',mutation('terminal_try_else',lambda c:mutate_op(c,'RETURN_VALUE','POP_TOP')),'refused'
  yield 'try_join_stack_mutant',mutation('terminal_try_else',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1)),'refused'
  yield 'return_suffix_mutant',mutation('raise_suffix',lambda c:mutate_op(c,'RAISE_VARARGS','RETURN_VALUE')),'refused'
  yield 'raise_wrong_stack',mutation('raise_suffix',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1)),'refused'
 else:
  for width in (10,120):
   source='def f('+','.join('a%d=%d'%(i,i) for i in range(width))+',\n *,p=lambda x:x,\n q=lambda x:x):\n return a0,p,q\n'
   yield 'default_factory_lines_%d'%width,support.module(source),'refused'
  for n in ('handler_loop','manager_loop','nested_tuple','large_tuple_body','siblings','siblings_call','defaults_payload','siblings_not_filters'):yield n,support.module(SOURCES[n]),'verified'
  if V==(3,6):yield 'tuple_pool_alias_mutant',tuple_alias_code(),'refused'
  if V==(3,6):yield 'tuple_scalar_alias_mutant',tuple_alias_code(True),'refused'
  if V==(3,6):yield 'repeated_tuple_slot_mutant',oversized_tuple_unit(480),'refused'
  if V==(3,6):yield 'unfolded_unit_size_control',distinct_tuple_unit(134),'verified_inline'
  if V==(3,6):yield 'unfolded_unit_size_limit',distinct_tuple_unit(135),'refused'
  if V==(3,6):yield 'unfolded_unit_size_mutant',oversized_tuple_unit(),'refused'
  if V==(3,6):yield 'not_filter_jump_sense_mutant',filter_mutant(),'refused'
  if V>=(3,7):yield 'defaults_tuple_alias_mutant',defaults_alias_code(),'refused'
  if V==(3,7):yield 'nested_tuple_alias_mutant',nested_alias_code(),'refused'
  if V==(3,7):yield 'nested_scalar_alias_mutant',nested_alias_code(True),'refused'
  if V>=(3,7):yield 'wide_defaults_line_control',support.module(SOURCES['wide_defaults']),'refused'
  yield 'empty_default_group_mutant',support.replace(support.module(SOURCES['scalar_default_pool']),co_consts=tuple(() if isinstance(v,tuple) and v==(7,) else v for v in support.module(SOURCES['scalar_default_pool']).co_consts)),'refused'
  yield 'defaults_wrong_stack',support.replace(support.module(SOURCES['defaults_payload']),co_stacksize=support.module(SOURCES['defaults_payload']).co_stacksize+1),'refused'
  if V==(3,6):yield 'membership_fold36_control',support.module(SOURCES['membership_frozen']),'verified_inline'
  if V>=(3,7):yield 'membership_frozen',support.module(SOURCES['membership_frozen']),'verified'
  if V==(3,7):
   yield 'membership_frozen_strings_control',support.module('def f(x):\n try:\n  return x in {\"alpha\",\"beta\",\"gamma\"}\n except E:\n  return False\n'),'verified_inline'
   for width in (256,257):
    src='def f(x):\n try:\n  return x in {'+','.join(str(i) for i in range(width))+'}\n except E:\n  return False\n'
    yield 'frozen_width_%d'%width,support.module(src),'verified_inline' if width==256 else 'refused'
   yield 'frozen_wrong_context_mutant',mutation('membership_frozen',lambda c:mutate_op(c,'COMPARE_OP',delta=-6)),'refused'
   yield 'frozen_empty_mutant',mutation('membership_frozen',lambda c:support.replace(c,co_consts=tuple(frozenset() if isinstance(x,frozenset) else x for x in c.co_consts))),'refused'
  for count in (64,65):
   source='def f(xs):\n'+''.join(' a%d = (x for x in xs)\n'%i for i in range(count))+' return xs\n'
   yield 'siblings_boundary_%d'%count,support.module(source),'verified_inline' if count==64 else 'refused'
  if V<(3,8):
   yield 'tuple_depth_33_limit',support.module('def f(x):\n try:\n  return '+('('*33)+'1'+(',)'*33)+'\n except E:\n  return x\n'),'refused'
   yield 'tuple_width_257_limit',support.module('def f(x):\n try:\n  return ('+','.join(str(i) for i in range(257))+')\n except E:\n  return x\n'),'refused'
   yield 'tuple_body_4096_limit',support.module('def f(x):\n'+''.join(' x=use(x)\n' for _ in range(1200))+' try:\n  return ((1,2),(3,4))\n except E:\n  return x\n'),'refused'
  yield 'siblings_common_line_control',support.module(SOURCES['siblings_same_line']),'refused'
  yield 'sibling_identity_mutant',mutation('siblings_call',same_lines),'refused'
  yield 'tuple_stack_mutant',mutation('nested_tuple',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1)),'refused'
  yield 'tuple_understated_stack',mutation('nested_tuple',lambda c:support.replace(c,co_stacksize=max(1,c.co_stacksize-1))),'refused'
  if V<(3,8):
   yield 'wide_literal_line_control',support.module(SOURCES['wide_literal_line']),'refused'
   yield 'wide_frozen_line_control',support.module(SOURCES['wide_frozen_line']),'refused'
   yield 'literal_line_history_mutant',mutation('wide_literal_line',lambda c:support.replace(c,co_lnotab=b'\x00\x00\xff\x00\x01\x01')),'refused'
   yield 'handler_incomplete_saved_triple',mutation('handler_loop',lambda c:mutate_op(c,'POP_TOP','NOP')),'refused'
   yield 'loop_wrong_boundary',mutation('manager_loop',lambda c:mutate_op(c,'SETUP_LOOP',delta=-2)),'refused'
   yield 'manager_wrong_cleanup',mutation('manager_loop',lambda c:mutate_op(c,'WITH_CLEANUP_START','POP_TOP')),'refused'
def main():
 p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--observe',action='store_true');p.add_argument('--snapshots',action='store_true');a=p.parse_args()
 if not os.path.isdir(a.work):os.makedirs(a.work)
 rows=[];fail=[]
 for name,co,expect in cases():
  r=runner.run_case(a.driver,a.work,name,co);unit=r.get('unit',{});comp=r.get('comparison',{});claims=[o for o in comp.get('code_objects',[]) if o.get('outcome')=='structured']
  safe=r['status'] not in ('crash','does_not_compile','mismatch','failure') and all(o['status']=='verified' for o in claims)
  if unit.get('structured'):safe=safe and sum(o['status']=='verified' for o in comp.get('code_objects',[]))==unit['structured']
  ok=safe and (r['status']=='verified' and unit.get('complete') if expect.startswith('verified') else not unit.get('complete'))
  if a.snapshots and expect=='verified':
   snapshot=os.path.join(HERE,'k55_history','expected','py%d%d'%V,name+'.py')
   with open(snapshot,'rb') as f: expected=f.read()
   with open(os.path.join(a.work,name+'.py'),'rb') as f: actual=f.read()
   ok=ok and expected==actual
  if expect=='refused':
   refused=[o for o in unit.get('code_objects',[]) if o['outcome']!='structured']
   ok=ok and (bool(refused) and all(o.get('reason') for o in refused) if unit else bool(r.get('stderr')))
  r.update(expectation=expect,ok=bool(ok));rows.append(r)
  if not ok:fail.append(name)
  print(name,r['status'],expect,ok,[(o['qualified_name'],o['reason']) for o in unit.get('code_objects',[]) if o['outcome']!='structured']);sys.stdout.flush()
 with io.open(os.path.join(a.work,'summary.json'),'w',encoding='utf-8') as f:f.write(u'%s\n'%json.dumps(dict(rows=rows,failures=fail),indent=2))
 print('cases',len(rows),'failures',fail);return int(bool(fail) and not a.observe)
if __name__=='__main__':sys.exit(main())
