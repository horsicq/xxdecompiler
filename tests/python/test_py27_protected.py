# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Python 2.7 exception, finally, manager and protected-exit probes.
Sources are compiled and strictly compared, never executed. Mutated bytecode
that fails a protocol or compiler-history proof must remain a fallback."""
import argparse, imp, io, json, marshal, opcode, os, struct, subprocess, sys, types
p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--harness',required=True)
args=p.parse_args();sys.path.insert(0,args.harness)
import compare_decompilers_portable_worker as worker
oracle=worker.load_oracle(os.path.join(args.harness,'compare_decompilers_portable_oracle.py'))
if not os.path.isdir(args.work): os.makedirs(args.work)
sources = {
 'except': 'def f(x):\n try:\n  x()\n except E, e:\n  x(e)\n except (A, B):\n  x(1)\n except:\n  x(2)\n else:\n  x(3)\n x(4)\n',
 'finally': 'def f(x):\n try:\n  x()\n finally:\n  x(1)\n x(2)\n',
 'combined': 'def f(x):\n try:\n  x()\n except E:\n  x(1)\n else:\n  x(2)\n finally:\n  x(3)\n',
 'with': 'def f(x):\n with x() as y:\n  x(y)\n x(1)\n',
 'withmulti': 'def f(x):\n with x() as y, x(y) as z:\n  x(z)\n',
 'returns': 'def f(x):\n try:\n  return x()\n except E, e:\n  return e\n finally:\n  x(3)\n',
 'loops': 'def f(xs):\n for x in xs:\n  try:\n   if x:\n    continue\n   break\n  except E:\n   continue\n  finally:\n   x(1)\n',
 'finalreturn': 'def f(x):\n try:\n  x()\n finally:\n  return x(1)\n',
 'withreturn': 'def f(x):\n with x() as y:\n  return y\n',
 'bareraise': 'def f(x):\n try:\n  x()\n except:\n  raise E, x, tb\n',
}
sources.update({
 'assert_exec_scope': 'def f(code,g,l,x):\n exec code in g,l\n try:\n  assert x\n except E:\n  return AssertionError\n return x\ndef explicit(code,g,l,x):\n global AssertionError\n exec code in g,l\n try:\n  assert x\n except E:\n  return AssertionError\n return x\n',
 'unoptimized_global': 'def f(code,g,l):\n global result\n try:\n  exec code in g,l\n except E:\n  pass\n return result\n',
 'nested': 'def f(x):\n try:\n  try:\n   x(0)\n  except A:\n   x(1)\n  finally:\n   x(2)\n except B, e:\n  x(e)\n else:\n  x(3)\n',
 'manager_exits': 'def f(xs,cm):\n for x in xs:\n  with cm() as y:\n   if x:\n    continue\n   if y:\n    break\n   return x\n else:\n  cm(1)\n',
 'except_continue': 'def f(xs):\n for x in xs:\n  try:\n   x(0)\n  except E:\n   if x:\n    continue\n   break\n',
 'finally_break': 'def f(xs):\n for x in xs:\n  try:\n   x(0)\n  finally:\n   if x:\n    break\n   return x\n',
 'tuple_binding': 'def f(cm):\n with cm() as (a,b):\n  cm(a,b)\n try:\n  cm()\n except E, (c,d):\n  cm(c,d)\n',
 'handler_order': 'def f(x):\n try:\n  x()\n except E:\n  if x:\n   return 1\n  x(2)\n except A, e:\n  return e\n else:\n  if x:\n   return 3\n  x(4)\n return 5\n',
 'unoptimized': 'def f(x):\n x(1)\n' + '\n'*300 + ' try:\n  if x:\n   x(2)\n except E, e:\n  x(e)\n finally:\n  with x() as y:\n   x(y)\n',
})

INCOMPLETE = {}
def emit(key, co):
    original=os.path.join(args.work,key+'.pyc');output=os.path.join(args.work,key+'.out.py')
    with open(original,'wb') as stream:stream.write(imp.get_magic()+struct.pack('<I',0)+marshal.dumps(co))
    run=subprocess.Popen([args.driver,original,output],stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    stdout,stderr=run.communicate()
    return run.returncode,stdout,stderr,original,output
rows=[]
for key,source in sorted(sources.items()):
    co=compile(source,key+'.py','exec',0,True)
    code,stdout,stderr,original,output=emit(key,co)
    if code not in (0,2): raise AssertionError((key,code,stderr))
    unit=json.loads(stdout);result=worker.score(oracle,original,output,unit)
    with io.open(os.path.join(args.work,key+'.json'),'w',encoding='utf-8') as stream:stream.write(unicode(json.dumps(dict(unit=unit,oracle=result),indent=2)))
    if result['status']=='does_not_compile' or result.get('verified_objects',0)!=unit['structured']:
        raise AssertionError((key,result))
    if key not in INCOMPLETE and not result['module_verified']: raise AssertionError((key,result,unit))
    if key in INCOMPLETE:
        minimum,why=INCOMPLETE[key]
        if unit['complete'] or unit['structured']<minimum: raise AssertionError((key,unit))
        if why and not any(why in o['reason'] for o in unit['code_objects']): raise AssertionError((key,unit))
    rows.append(dict(name=key,structured=unit['structured'],complete=unit['complete']))

# Counterexamples: one compiler-made function, one hand edit of its bytecode.
# Every edit keeps the code decodable; none is what the compiler emits for
# any source, so the function must stay a fallback.
OP=opcode.opmap
def instructions(code):
    out=[];i=0
    while i<len(code):
        op=ord(code[i])
        if op>=opcode.HAVE_ARGUMENT: out.append((i,op,ord(code[i+1])|ord(code[i+2])<<8));i+=3
        else: out.append((i,op,None));i+=1
    return out
def find(code, name, nth=0):
    hits=[(i,op,arg) for i,op,arg in instructions(code) if op==OP[name]]
    return hits[nth]
def setop(code, offset, name=None, arg=None):
    data=bytearray(code)
    if name is not None: data[offset]=OP[name]
    if arg is not None: data[offset+1]=arg&255;data[offset+2]=arg>>8
    return bytes(data)
def swap_first(a, b):
    def edit(code):
        offset,_,_=find(code,a);return setop(code,offset,b)
    return edit
def retarget(name, nth, delta):
    def edit(code):
        offset,_,arg=find(code,name,nth);return setop(code,offset,None,arg+delta)
    return edit
def rearg(name, nth, value):
    def edit(code):
        offset,_,_=find(code,name,nth);return setop(code,offset,None,value)
    return edit
def insert_not(code):
    # `if a:` rewritten as LOAD a; UNARY_NOT; POP_JUMP_IF_FALSE: optimized code never keeps this pair.
    offset,_,arg=find(code,'POP_JUMP_IF_FALSE')
    data=code[:offset]+chr(OP['UNARY_NOT'])+code[offset:]
    out=bytearray(data)
    for i,op,a in instructions(data):
        if op in opcode.hasjabs and a>offset: out[i+1]=(a+1)&255;out[i+2]=(a+1)>>8
    return bytes(out)
def swap_local_slots(code):
    out=code
    for at,op,arg in instructions(code):
        if op in [OP['LOAD_FAST'],OP['STORE_FAST'],OP['DELETE_FAST']] and arg in (1,2):
            out=setop(out,at,None,3-arg)
    return out
def continue_in_finally(code):
    at,unused,arg=find(code,'BREAK_LOOP')
    loop=find(code,'FOR_ITER')[0]
    out=code[:at]+struct.pack('<BH',OP['JUMP_ABSOLUTE'],loop)+code[at+1:]
    for pos,op,arg in instructions(code):
        if op not in opcode.hasjabs and op not in opcode.hasjrel:continue
        target=arg if op in opcode.hasjabs else pos+3+arg
        target+=2 if target>at else 0
        moved=pos+(2 if pos>at else 0)
        operand=target if op in opcode.hasjabs else target-moved-3
        out=setop(out,moved,None,operand)
    return out
counterexamples = [
 ('finally_continue_syntax', sources['finally_break'], continue_in_finally, 'a plain continue cannot escape a Python 2 finally suite'),
 ('assert_lookup', sources['assert_exec_scope'], swap_first('LOAD_GLOBAL','LOAD_NAME'), 'implicit assertion producer has the wrong lookup kind'),
 ('alias_slot_order', sources['tuple_binding'], swap_local_slots, 'fast slots are permuted against compiler first-use order'),
 ('except_target', sources['except'], retarget('SETUP_EXCEPT',0,1), 'setup enters the handler interior'),
 ('except_kind', sources['except'], swap_first('SETUP_EXCEPT','SETUP_FINALLY'), 'wrong protected block kind'),
 ('except_pop', sources['except'], swap_first('POP_BLOCK','NOP'), 'missing block unwind'),
 ('match_compare', sources['except'], rearg('COMPARE_OP',0,2), 'ordinary equality instead of exception matching'),
 ('match_sense', sources['except'], swap_first('POP_JUMP_IF_FALSE','POP_JUMP_IF_TRUE'), 'exception mismatch jump has wrong sense'),
 ('handler_discard', sources['except'], swap_first('POP_TOP','ROT_TWO'), 'body permutation changes stack state'),
 ('finally_target', sources['finally'], retarget('SETUP_FINALLY',0,1), 'setup skips a finally producer'),
 ('finally_sentinel', sources['finally'], rearg('LOAD_CONST',0,1), 'normal cleanup sentinel is not None'),
 ('finally_end', sources['finally'], swap_first('END_FINALLY','POP_TOP'), 'cleanup lacks END_FINALLY'),
 ('with_target', sources['with'], retarget('SETUP_WITH',0,1), 'setup skips WITH_CLEANUP'),
 ('with_cleanup', sources['with'], swap_first('WITH_CLEANUP','POP_TOP'), 'exit suppression protocol is absent'),
 ('with_end', sources['with'], swap_first('END_FINALLY','POP_TOP'), 'with cleanup lacks END_FINALLY'),
 ('continue_opcode', sources['loops'], swap_first('CONTINUE_LOOP','JUMP_ABSOLUTE'), 'continue fails to unwind the protected block'),
 ('continue_target', sources['loops'], retarget('CONTINUE_LOOP',0,3), 'continue targets the loop body'),
 ('raise_arity', sources['bareraise'], rearg('RAISE_VARARGS',0,4), 'invalid Python 2 raise operand count'),
 ('handler_target', sources['except'], retarget('POP_JUMP_IF_FALSE',0,1), 'mismatch enters the next handler expression'),
 ('with_sentinel', sources['with'], rearg('LOAD_CONST',0,1), 'with cleanup receives an arbitrary reason value'),
 ('handler_join', sources['except'], retarget('JUMP_FORWARD',1,3), 'one handler enters the middle of an else expression'),
 ('bare_discard', sources['bareraise'], lambda code: setop(code,find(code,'POP_TOP',2)[0],'ROT_TWO'), 'bare handler must discard three values'),
 ('typed_discard', sources['except'], lambda code: setop(code,find(code,'POP_TOP',2)[0],'ROT_TWO'), 'typed handler must discard its traceback'),

]
refused=[]
for name,source,edit,why in counterexamples:
    module=compile(source,name+'.py','exec',0,True)
    function=[c for c in module.co_consts if isinstance(c,types.CodeType)][0]
    changed=edit(function.co_code)
    if changed==function.co_code: raise AssertionError(('counterexample did not change the code',name))
    fake=types.CodeType(function.co_argcount,function.co_nlocals,function.co_stacksize,function.co_flags,changed,function.co_consts,
        function.co_names,function.co_varnames,function.co_filename,function.co_name,function.co_firstlineno,function.co_lnotab,
        function.co_freevars,function.co_cellvars)
    consts=tuple(fake if c is function else c for c in module.co_consts)
    whole=types.CodeType(module.co_argcount,module.co_nlocals,module.co_stacksize,module.co_flags,module.co_code,consts,module.co_names,
        module.co_varnames,module.co_filename,module.co_name,module.co_firstlineno,module.co_lnotab,module.co_freevars,module.co_cellvars)
    code,stdout,stderr,original,output=emit('counter_'+name,whole)
    if code not in (0,1,2): raise AssertionError(('counterexample crash',name,code,stderr))
    if code==1: refused.append(dict(name=name,why=why,outcome='input refused'));continue
    unit=json.loads(stdout)
    if unit['complete'] or unit['code_objects'][1]['outcome']=='structured':
        raise AssertionError(('counterexample accepted as source',name,why,unit))
    reasons=[o['reason'] for o in unit['code_objects'] if o['reason']]
    with open(output,'rb') as stream: compile(stream.read(),'<output>','exec',0,True)
    refused.append(dict(name=name,why=why,outcome=reasons[0] if reasons else ''))
print(json.dumps(dict(fixtures=rows,count=len(rows),counterexamples=refused,refused=len(refused),policy='compile and strict comparison only')))
