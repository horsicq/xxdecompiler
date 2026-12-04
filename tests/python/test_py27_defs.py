# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only phase-5 proofs and hand-built counterexamples."""
import argparse, imp, io, json, marshal, opcode, os, struct, subprocess, sys, types
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE)
import compare_code as oracle
import test_release_guards as proof_support
p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True)
args=p.parse_args()
args.driver=os.path.abspath(args.driver)
if not os.path.isdir(args.work):os.makedirs(args.work)
def emit(key,co):
 original=os.path.join(args.work,key+'.pyc');output=os.path.join(args.work,key+'.out.py')
 with open(original,'wb') as f:f.write(imp.get_magic()+struct.pack('<I',0)+marshal.dumps(co))
 proc=subprocess.Popen([args.driver,original,output],stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
 stdout,stderr=proc.communicate()
 if proc.returncode not in (0,1,2):raise AssertionError((key,proc.returncode,stderr))
 if proc.returncode==1:return None,None
 unit=json.loads(stdout);result=oracle.compare_paths(original,output,unit=unit)
 with io.open(os.path.join(args.work,key+'.json'),'w',encoding='utf-8') as f:f.write(unicode(json.dumps(dict(unit=unit,oracle=result),indent=2)))
 if result['status'] not in ('verified','incomplete'):raise AssertionError((key,result))
 if sum(o['status']=='verified' for o in result['code_objects'])!=unit['structured']:raise AssertionError((key,'unverified structured credit',unit,result))
 return unit,result
fixtures=[]
for filename in sorted(os.listdir(os.path.join(HERE,'py27defs','src'))):
 if not filename.endswith('.py'):continue
 with open(os.path.join(HERE,'py27defs','src',filename),'rb') as f:co=compile(f.read(),filename,'exec',0,True)
 unit,result=emit(filename,co)
 if not unit or not unit['complete'] or result['status']!='verified':raise AssertionError((filename,unit,result))
 fixtures.append(dict(name=filename,objects=unit['structured']))
partial='class Shell:\n def opaque(a):\n'+('  touch(a)\n'*90)+'  try:\n   touch(a)\n  except:\n   pass\n  def closed():\n   return a\n  return closed\n def good(self):\n  return 2\ndef sibling(x):\n return x\n'
protected_unit,protected_result=emit('protected_capture_layout',compile(partial,'protected_capture_layout.py','exec',0,True))
if not protected_unit or not protected_unit['complete'] or protected_result['status']!='verified':
 raise AssertionError(('lost protected capture layout',protected_unit,protected_result))
# K36 now recovers the former protected fallback. Keep a separate opaque
# ancestor with an unprintable constant so capture withdrawal is still tested.
opaque=compile(partial.replace('  try:\n','  marker = 23\n  try:\n',1),'opaque_capture_layout.py','exec',0,True)
opaque=proof_support.rebuild(opaque,'opaque',lambda c:proof_support.replace(c,co_consts=tuple(
 float('nan') if type(k) is int and k==23 else k for k in c.co_consts)))
partial_unit,partial_result=emit('opaque_capture_layout',opaque)
if not partial_unit or partial_unit['complete'] or partial_unit['structured']<4:
 raise AssertionError(('lost opaque-context siblings',partial_unit,partial_result))
if any(o['qualified_name']=='closed' and o['outcome']=='structured' for o in partial_unit['code_objects']):
 raise AssertionError(('opaque ancestor retained capture credit',partial_unit))
def clone(co,**kw):
 fields=['argcount','nlocals','stacksize','flags','code','consts','names','varnames','filename','name','firstlineno','lnotab','freevars','cellvars']
 return types.CodeType(*[kw.get(n,getattr(co,'co_'+n)) for n in fields])
def instructions(code):
 i=0
 while i<len(code):
  op=ord(code[i]);arg=(ord(code[i+1])|ord(code[i+2])<<8) if op>=90 else None
  yield i,op,arg;i+=3 if op>=90 else 1
def editop(co,name,new=None,arg=None,nth=0):
 hits=[r for r in instructions(co.co_code) if r[1]==opcode.opmap[name]]
 offset,op,old=hits[nth];data=bytearray(co.co_code)
 if new:data[offset]=opcode.opmap[new]
 if arg is not None:data[offset+1]=arg&255;data[offset+2]=arg>>8
 return clone(co,code=str(data))
def child(co,index=0):return [c for c in co.co_consts if isinstance(c,types.CodeType)][index]
def replace(co,old,new):
 if co is old:return new
 return clone(co,consts=tuple(replace(c,old,new) if isinstance(c,types.CodeType) else c for c in co.co_consts))
def varname(co):return clone(co,varnames=tuple('.9' if n.startswith('.') else n for n in co.co_varnames))
def inneredit(co,name,new=None,arg=None):
 target=child(co);return replace(co,target,editop(target,name,new,arg))
def unprintable_child(co):
 target=child(co);changed=clone(target,consts=tuple(float('nan') if type(c) is int and c==7 else c for c in target.co_consts))
 return replace(co,target,changed)
def duplicate_decorator(co):
 hits=[r for r in instructions(co.co_code) if r[1]==opcode.opmap['LOAD_GLOBAL']]
 offset=hits[1][0]
 return clone(co,code=co.co_code[:offset]+chr(opcode.opmap['DUP_TOP'])+co.co_code[offset+3:],lnotab='')
def unfold_tuple(co):
 offset,op,slot=next(r for r in instructions(co.co_code) if r[1]==opcode.opmap['LOAD_CONST'] and type(co.co_consts[r[2]]) is tuple)
 assert slot==len(co.co_consts)-1 and co.co_consts[slot]==(1,2)
 prefix=chr(opcode.opmap['LOAD_CONST'])+struct.pack('<H',co.co_consts.index(1))+chr(opcode.opmap['LOAD_CONST'])+struct.pack('<H',co.co_consts.index(2))+chr(opcode.opmap['BUILD_TUPLE'])+struct.pack('<H',2)
 return clone(co,code=co.co_code[:offset]+prefix+co.co_code[offset+3:],consts=co.co_consts[:-1],lnotab='')
def reorder_locals(co):
 assert co.co_varnames==('a','b')
 data=bytearray(co.co_code)
 for offset,op,arg in instructions(co.co_code):
  if op in (opcode.opmap['LOAD_FAST'],opcode.opmap['STORE_FAST'],opcode.opmap['DELETE_FAST']):data[offset+1]=1-arg;data[offset+2]=0
 return clone(co,varnames=('b','a'),code=str(data))
def unfold_binary(co):
 offset,op,slot=next(r for r in instructions(co.co_code) if r[1]==opcode.opmap['LOAD_CONST'] and co.co_consts[r[2]]==3)
 assert slot==len(co.co_consts)-1
 prefix=chr(opcode.opmap['LOAD_CONST'])+struct.pack('<H',co.co_consts.index(1))+chr(opcode.opmap['LOAD_CONST'])+struct.pack('<H',co.co_consts.index(2))+chr(opcode.opmap['BINARY_ADD'])
 return clone(co,code=co.co_code[:offset]+prefix+co.co_code[offset+3:],consts=co.co_consts[:-1],lnotab='')

def repeat_class(co):
 end=next(offset+3 for offset,op,arg in instructions(co.co_code) if op==opcode.opmap['STORE_FAST'])
 return clone(co,code=co.co_code[:end]+co.co_code,lnotab='')
cases=[
 ('closure_order','def f(a,b):\n def g():\n  return a+b\n return g\n',lambda c:editop(c,'LOAD_CLOSURE',arg=1)),
 ('closure_not_cell','def f(a):\n def g():\n  return a\n return g\n',lambda c:editop(c,'LOAD_CLOSURE','LOAD_CONST',0)),
 ('closure_wrong_make','def f(a):\n def g():\n  return a\n return g\n',lambda c:editop(c,'MAKE_CLOSURE','MAKE_FUNCTION')),
 ('closure_nofree','def f(a):\n return lambda: a\n',lambda c:clone(c,flags=c.co_flags|64)),
 ('closure_nested_flag','def f(a):\n return lambda: a\n',lambda c:clone(c,flags=c.co_flags^16)),
 ('lambda_return_shape','f=lambda a: a\n',lambda c:editop(c,'RETURN_VALUE','POP_TOP')),
 ('uncaptured_cell','def f(a):\n return a\n',lambda c:clone(c,cellvars=('ghost',),flags=c.co_flags&~64)),
 ('free_store','def f(a):\n return a\n',lambda c:clone(editop(c,'LOAD_FAST','STORE_DEREF',0),freevars=('missing',),flags=c.co_flags&~64)),
 ('generator_flag','def f():\n yield 7\n',lambda c:clone(c,flags=c.co_flags&~32)),
 ('missing_yield','def f():\n yield 7\n',lambda c:editop(c,'YIELD_VALUE','POP_TOP')),
 ('generator_return_value','def f():\n yield 7\n',lambda c:editop(c,'LOAD_CONST',arg=1,nth=1)),
 ('tuple_name','def f((a,b)):\n return a+b\n',varname),
 ('tuple_arity','def f((a,b)):\n return a+b\n',lambda c:editop(c,'UNPACK_SEQUENCE',arg=3)),
 ('tuple_duplicate','def f((a,b)):\n return a+b\n',lambda c:editop(c,'STORE_FAST',arg=1,nth=1)),
 ('swap_width','def f(a,b):\n a,b=b,a\n return a\n',lambda c:editop(c,'ROT_TWO','ROT_THREE')),
 ('swap_store','def f(a,b,c):\n a,b,c=c,a,b\n sink(a)\n return a\n',lambda c:editop(c,'STORE_FAST','STORE_NAME',0,nth=1)),
 ('class_prologue','class C:\n x=1\n',lambda c:editop(c,'STORE_NAME','STORE_GLOBAL',0)),
 ('decorator_arity','def f():\n @dec\n def g():\n  pass\n return g\n',lambda c:editop(c,'CALL_FUNCTION',arg=2)),
 ('set_append_depth','def f(xs):\n return {x for x in xs}\n',lambda c:inneredit(c,'SET_ADD',arg=1)),
 ('dict_append_depth','def f(xs):\n return {x:x+1 for x in xs}\n',lambda c:inneredit(c,'MAP_ADD',arg=3)),
 ('gen_resume_pop','def f(xs):\n return (x for x in xs)\n',lambda c:inneredit(c,'POP_TOP','ROT_TWO')),
 ('comp_call_arity','def f(xs):\n return {x for x in xs}\n',lambda c:editop(c,'CALL_FUNCTION',arg=0)),
 ('comp_get_iter','def f(xs):\n return {x for x in xs}\n',lambda c:editop(c,'GET_ITER','UNARY_NOT')),
 ('anonymous_reuse','def f():\n return [lambda a:a,\n         lambda a:a+1]\n',lambda c:editop(c,'LOAD_CONST',arg=1,nth=1)),
 ('comp_parameter','def f(xs):\n return {x for x in xs}\n',lambda c:replace(c,child(c),clone(child(c),varnames=('first',)+child(c).co_varnames[1:]))),
 ('capture_print_refusal','def f(a):\n def g():\n  return a+7\n return g\n',unprintable_child),
 ('tuple_cell_duplicate','def f((a,b)):\n return lambda: a+b\n',lambda c:editop(c,'STORE_DEREF',arg=0,nth=1)),
 ('cell_fast_access','def f(a):\n a=1\n return lambda: a\n',lambda c:editop(c,'STORE_DEREF','STORE_FAST',0)),
 ('unused_free_slot','def f(a,b):\n return lambda: a+b\n',lambda c:replace(c,child(c),editop(child(c),'LOAD_DEREF',arg=0,nth=1))),
 ('closure_unoptimized','def f(a):\n return lambda: a\n',lambda c:clone(c,flags=c.co_flags&~1)),
 ('decorator_identity','def f():\n @dec\n @dec\n def g():\n  return 1\n return g\n',duplicate_decorator),
 ('lambda_implicit_none','def f():\n pass\n',lambda c:clone(c,name='<lambda>')),
 ('lambda_unoptimized','f=lambda a: a+1\n',lambda c:clone(c,lnotab='\x00\xff')),
 ('closure_unqualified_exec','def f(a,s,ns):\n exec s in ns\n return lambda: a\n',lambda c:editop(c,'LOAD_FAST','LOAD_CONST',0,nth=1)),
 ('generator_exec_scope','def f(s,ns):\n exec s in ns\n yield 1\n',lambda c:clone(c,flags=c.co_flags|1)),
 ('generator_star_scope','def f():\n from math import *\n yield 1\n',lambda c:clone(c,flags=c.co_flags|1)),
 ('lambda_stack_history','f=lambda a: a\n',lambda c:clone(c,stacksize=65535)),
 ('swap_unfolded_tuple','def f(a,b):\n a,b=(1,2),a\n return b\n',unfold_tuple),
 ('swap_local_order','def f():\n a,b=x,y\n return a,b\n',reorder_locals),
 ('swap_duplicate_local','def f():\n a,b=x,y\n return a,b\n',lambda c:clone(c,varnames=('a','a'))),
 ('generator_unfolded_binary','def f():\n yield 1+2\n',unfold_binary),
 ('lambda_unfolded_tuple','f=lambda: (1,2)\n',unfold_tuple),
 ('generator_duplicate_name','def f():\n yield x\n yield y\n',lambda c:clone(c,names=('x','x'))),
 ('class_code_reuse','def f():\n class C(Base):\n  pass\n',repeat_class),
]
refused=[]
for key,source,edit in cases:
 whole=compile(source,key+'.py','exec',0,True);original=child(whole);changed=edit(original)
 unit,result=emit('counter_'+key,replace(whole,original,changed))
 if unit and unit['code_objects'][1]['outcome']=='structured':raise AssertionError(('counterexample accepted',key,unit))
 refused.append(dict(name=key,reason=unit['code_objects'][1]['reason'] if unit else 'input admission'))
print(json.dumps(dict(fixtures=fixtures,protected_controls=1,partial_controls=1,counterexamples=refused,policy='compile and strict comparison only')))
