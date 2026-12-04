# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import print_function
import argparse, io, json, os, opcode, sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
import test_i4fix_review as runner
p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--observe',action='store_true');a=p.parse_args()
if not os.path.isdir(a.work):os.makedirs(a.work)
SOURCES={
 'empty':'def f(xs):\n [] = xs\n for [] in xs:\n  use(xs)\n a,[] = xs\n return a\n',
 'private_underscores':'class ___:\n def __method(self):\n  return self\n',
 'private_decorator':'class C:\n @wrapper\n def __method(self):\n  return self\n',
 'private_methods':'class __C:\n def __method(self,x):\n  return x\n def __other(self):\n  return self.__method(1)\n',
 'private_class':'class _Outer:\n class __Inner:\n  def __method(self):\n   return self\n',
 'continue_or':'def f(xs):\n for x in xs:\n  if x or check(x):\n   continue\n  use(x)\n',
 'continue_negated_and':'def f(xs):\n for x in xs:\n  if not (x and check(x)):\n   continue\n  use(x)\n',
 'continue_while':'def f(x):\n while x:\n  if check(x) or other(x):\n   continue\n  use(x)\n',
 'manager_three':'def f(a,b,c,xs,obj):\n with a:\n  obj.x,obj.y = xs\n with b:\n  obj.x,obj.y = xs\n with c:\n  obj.x,obj.y = xs\n',
 'manager_nested':'def f(a,b,xs,obj):\n with a:\n  with b:\n   obj.x,obj.y = xs\n',
 'manager_post_tuple':'def f(a,b,xs,obj):\n with a:\n  obj.x,obj.y = xs\n with b:\n  pass\n return (0,1,2,3,4,5,6,7,8,9,10)\n',
 'nested':'def f(xs):\n (a,(b,c)),d = xs\n return a,b,c,d\n',
 'attributes':'def f(obj,xs):\n obj.a,(obj.b,obj.c) = xs\n return obj\n',
 'subscripts':'def f(obj,xs,key):\n obj[key()],(obj[key()],obj[key():]) = xs\n return obj\n',
 'address_calls':'def f(obj,key,xs):\n obj().a, obj()[key()] = xs\n',
 'cells':'def f(xs):\n a,(b,c) = xs\n def g():\n  return a,b,c\n return g\n',
 'loop':'def f(xs,obj):\n for a,(obj.x,b) in xs:\n  obj(a,b)\n return obj\n',
 'comprehension':'def f(xs,obj):\n return [a+b for a,(b,obj.x) in xs]\n',
 'protected':'def f(xs,obj):\n try:\n  obj.a,(b,c) = xs\n except E, (a,b):\n  obj(a,b)\n',
 'protected_manager':'def f(xs,obj,cm):\n with cm as (c,d):\n  obj.a,(obj.b,e) = xs\n  obj(d)\n',
 'manager_one_post_tuple':'def f(a,xs,obj):\n with a:\n  obj.x,obj.y = xs\n return (0,1,2,3,4,5,6,7,8,9,10)\n',
 'chain_unpack':'def f(xs,obj):\n a = (obj.b,(c,d)) = xs\n (obj.e,b) = c = xs\n return a,b,c,d\n',
 'cell_chain':'def f(xs):\n a = b = xs\n def g():\n  return a,b\n return g\n',
 'parallel2':'def f(obj,x,y):\n obj.a,obj.b = x(),y()\n',
 'parallel3':'def f(obj,x,y,z):\n obj.a,obj.b,obj.c = x(),y(),z()\n',
 'parallel_mixed':'def f(obj,x,y,z):\n a,obj.b,obj[y()] = x(),y(),z()\n return a\n',
 'parallel_cells':'def f(x,y):\n a,b = x(),y()\n def g():\n  return a,b\n return g\n',
 'augmented':'def f(obj,k,v):\n obj.a += v\n obj[k] += v\n obj[k:] += v\n',
 'simple':'def f(xs):\n a,b = xs\n return a,b\n',
}
def ops(code):
 out=[];pc=0
 while pc<len(code):
  op=ord(code[pc]);arg=ord(code[pc+1])|ord(code[pc+2])<<8 if op>=90 else None
  out.append((pc,op,arg));pc+=3 if op>=90 else 1
 return out
def change(source,name,nth=0,newop=None,arg=None,stack=None):
 def edit(co):
  raw=bytearray(co.co_code); hits=[x for x in ops(co.co_code) if x[1]==opcode.opmap[name]];pc=hits[nth][0]
  if newop is not None:raw[pc]=opcode.opmap[newop]
  if arg is not None:raw[pc+1]=arg&255;raw[pc+2]=(arg>>8)&255
  kw={'co_code':''.join(chr(x) for x in raw)}
  if stack is not None:kw['co_stacksize']=co.co_stacksize+stack
  return support.replace(co,**kw)
 return support.rebuild(support.module(source),'f',edit)
def entry_mutant():
 src='def f(flag,xs,obj):\n if flag:\n  obj.a,(b,c)=xs\n return obj\n'
 def edit(co):
  raw=bytearray(co.co_code);ins=ops(co.co_code);jump=next(x for x in ins if x[1]==opcode.opmap['POP_JUMP_IF_FALSE']);dest=next(x for x in ins if x[1]==opcode.opmap['STORE_ATTR'])[0]
  raw[jump[0]+1]=dest&255;raw[jump[0]+2]=dest>>8
  return support.replace(co,co_code=''.join(chr(x) for x in raw))
 return support.rebuild(support.module(src),'f',edit)
CASES=[(n,support.module(src),'verified') for n,src in sorted(SOURCES.items())]
def private_store_mutant():
 def edit(co):
  return support.replace(co,co_names=tuple('_D__method' if n=='_C__method' else n for n in co.co_names))
 return support.rebuild(support.module(SOURCES['private_methods']),'__C',edit)
manager_history_source = 'def f(a,b,xs,obj):\n with a:\n  obj.x,obj.y = xs\n with b:\n  obj.x,obj.y = xs\n'
CASES += [
 ('manager_one_lowered_stack',support.rebuild(support.module(SOURCES['manager_one_post_tuple']),'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize-1)),'refused'),
 ('manager_mixed_regions_control',support.module('def f(xs,obj,cm):\n try:\n  obj.a,(b,c) = xs\n except E, (a,b):\n  obj(a,b)\n with cm as (c,d):\n  obj.a,(obj.b,e) = xs\n  obj(d)\n'),'refused'),
 ('manager_post_tuple_stack',support.rebuild(support.module(SOURCES['manager_post_tuple']),'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize-2)),'refused'),
 ('manager_nested_stack',support.rebuild(support.module(SOURCES['manager_nested']),'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize+1)),'refused'),
 ('manager_cleanup_role',change(manager_history_source,'WITH_CLEANUP',newop='POP_TOP'),'refused'),
 ('manager_nonlinear_control',support.module('def f(a,b,xs,obj,flag):\n with a:\n  obj.x,obj.y = xs\n if flag:\n  use(obj)\n with b:\n  pass\n'),'refused'),
 ('multiple_manager_control',support.module(manager_history_source),'verified'),
 ('multiple_manager_lowered_stack',support.rebuild(support.module(manager_history_source),'f',lambda c:support.replace(c,co_stacksize=c.co_stacksize-1)),'refused'),
 ('continue_wrong_sense',change(SOURCES['continue_or'],'POP_JUMP_IF_TRUE',newop='POP_JUMP_IF_FALSE'),'refused'),
 ('continue_wrong_target',change(SOURCES['continue_or'],'JUMP_ABSOLUTE',arg=10),'refused'),
 ('continue_wrong_unwind',change(SOURCES['continue_or'],'JUMP_ABSOLUTE',newop='CONTINUE_LOOP'),'refused'),
 ('private_wrong_class_prefix',private_store_mutant(),'refused'),
 ('private_code_name',support.rebuild(support.module(SOURCES['private_methods']),'__method',lambda co:support.replace(co,co_name='__renamed')),'refused'),
 ('empty_arity',change(SOURCES['empty'],'UNPACK_SEQUENCE',arg=1),'refused'),
 ('unpack_arity',change(SOURCES['nested'],'UNPACK_SEQUENCE',arg=3),'refused'),
 ('unpack_empty_wrong',change(SOURCES['nested'],'UNPACK_SEQUENCE',arg=0),'refused'),
 ('leaf_as_expression',change(SOURCES['attributes'],'STORE_ATTR',newop='LOAD_ATTR'),'refused'),
 ('store_consumes_sibling',change(SOURCES['attributes'],'LOAD_FAST',nth=1,newop='STORE_FAST'),'refused'),
 ('nested_reads_expression',change(SOURCES['attributes'],'LOAD_FAST',nth=1,newop='UNPACK_SEQUENCE',arg=2),'refused'),
 ('target_dup',change(SOURCES['attributes'],'LOAD_FAST',nth=1,newop='DUP_TOP'),'refused'),
 ('stack_understated',change(SOURCES['nested'],'UNPACK_SEQUENCE',stack=-1),'refused'),
 ('stack_overstated',change(SOURCES['nested'],'UNPACK_SEQUENCE',stack=1),'refused'),
 ('rotation_kind',change(SOURCES['parallel2'],'ROT_TWO',newop='ROT_THREE'),'refused'),
 ('rotation_target_reads_leaf',change(SOURCES['parallel2'],'LOAD_FAST',nth=2,newop='LOAD_ATTR'),'refused'),
 ('cell_as_free',change(SOURCES['cells'],'STORE_DEREF',arg=3),'refused'),
 ('target_interior_entry',entry_mutant(),'refused'),
]
rows=[];fail=[]
for name,co,expect in CASES:
 row=runner.run_case(a.driver,a.work,name,co);unit=row.get('unit',{});comp=row.get('comparison',{});structured=[o for o in comp.get('code_objects',[]) if o.get('outcome')=='structured']
 safe=row['status'] not in ('crash','does_not_compile','mismatch','failure') and all(o['status']=='verified' for o in structured)
 if unit.get('structured'):safe=safe and sum(o['status']=='verified' for o in comp.get('code_objects',[]))==unit['structured']
 ok=safe and (row['status']=='verified' and unit.get('complete') if expect=='verified' else not unit.get('complete') and (not unit or any(o['outcome']!='structured' and o['reason'] for o in unit['code_objects'])))
 row.update(expectation=expect,ok=bool(ok));rows.append(row)
 if not ok:fail.append(name)
 print(name,row['status'],'PASS' if ok else 'FAIL');sys.stdout.flush()
with io.open(os.path.join(a.work,'summary.json'),'w',encoding='utf-8') as f:f.write(unicode(json.dumps(dict(rows=rows,failures=fail),indent=2)))
print('cases',len(rows),'failures',fail)
sys.exit(int(bool(fail) and not a.observe))
