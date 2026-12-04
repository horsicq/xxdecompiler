# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Python 2.7 phase 3 probes: branches, short-circuits, loops and inline list
comprehensions. Sources are compiled and compared, never executed. Hand-built
bytecode that no compiler emits must be refused, not turned into source."""
import argparse, imp, io, json, marshal, opcode, os, struct, subprocess, sys, types
p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--harness',required=True)
args=p.parse_args();sys.path.insert(0,args.harness)
import compare_decompilers_portable_worker as worker
oracle=worker.load_oracle(os.path.join(args.harness,'compare_decompilers_portable_oracle.py'))
if not os.path.isdir(args.work): os.makedirs(args.work)
sources = {
 'deep_expression': 'def f(x):\n return ' + ' + '.join(['x'] * 61) + '\n',
 'redirected_print_flow': 'def f(xs,ys,out):\n for x in xs:\n  print >>out, x,\n  print >>out\n  for y in ys:\n   print >>out, x, y\n',
 'if_else': 'def f(a,b):\n if a:\n  b()\n else:\n  a()\n if b:\n  a()\n if not a:\n  b()\n elif b:\n  a(1)\n else:\n  a(2)\n return a\n',
 'if_return': 'def f(a,b):\n if a:\n  return b\n if b:\n  return a\n else:\n  a()\n return 3\n',
 'if_nested': 'def f(a,b,c):\n if a:\n  if b:\n   c()\n if a:\n  if b:\n   c(1)\n  else:\n   c(2)\n if a:\n  c(3)\n  if b:\n   return 4\n c(5)\n',
 'bool_tests': 'def f(a,b,c,d):\n if a and b:\n  d(1)\n if a or b:\n  d(2)\n if (a or b) and c:\n  d(3)\n if (a and b) or c:\n  d(4)\n if a and (b or c):\n  d(5)\n'
               ' if a or (b and c):\n  d(6)\n if not (a and b):\n  d(7)\n if not (a or b):\n  d(8)\n if not a and b:\n  d(9)\n if not a or b:\n  d(10)\n',
 'bool_values': 'def f(a,b,c,d):\n x = a and b\n x = a or b\n x = (a or b) and c\n x = (a and b) or c\n x = a and b and c\n x = ((a or b) and c) or d\n'
                ' x = (a and (b or c)) or d\n x = not (a and b)\n return a or b\n',
 'ifexp': 'def f(a,b,c,d):\n x = a if b else c\n y = (a and b) if c else d\n z = (a if b else c) if d else a\n d(a if b else c, x if y else z)\n return x\n',
 'chains': 'def f(a,b,c,d):\n x = a < b < c\n y = a < b <= c != d\n if a < b < c:\n  d()\n return 0 <= a < d\n',
 'asserts': 'def f(a,b,c):\n assert a\n assert a, b\n assert a and b\n assert a or b, c\n assert not a\n if a:\n  assert b\n return c\n',
 'module_assert': 'import x\nassert x.a, "message"\nAssertionError = 3\n',
 'while_loops': 'def f(a,b,c):\n while a:\n  b()\n while a and b:\n  c()\n while not a:\n  b()\n else:\n  c()\n while 1:\n  if a:\n   break\n  b()\n return c\n',
 'while_flow': 'def f(a,b,c):\n while a:\n  if b:\n   continue\n  if c:\n   break\n  c()\n while a:\n  if b:\n   c()\n while a:\n  if b:\n   c(1)\n  else:\n   c(2)\n while a:\n  b()\n  return c\n',
 'for_loops': 'def f(a,b,c):\n for x in a:\n  b(x)\n for x, y in a:\n  b(x, y)\n else:\n  c()\n for a.z in b:\n  pass\n for x in a:\n  for y in b:\n   if x:\n    continue\n   c(x, y)\n  if y:\n   break\n for x in a:\n  return x\n',
 'for_if': 'def f(a,b,c):\n for x in a:\n  if x and b:\n   c(x)\n for x in a:\n  if x:\n   c(1)\n  elif b:\n   c(2)\n for x in a:\n  if not x:\n   continue\n  c(x)\n return b\n',
 'listcomps': 'def f(a,b,c):\n x = [y for y in a]\n x = [y + 1 for y in a if y]\n x = [(y, z) for y in a for z in b if y if not z]\n x = [[z for z in y] for y in a]\n x = [y for y, z in a if y or z]\n return [y for y in a if y < b < c]\n',
 'module_flow': 'import a\nif a.b:\n x = 1\nelse:\n x = 2\nfor i in a.c:\n x += i\nwhile x:\n x -= 1\ny = [i for i in a.c if i]\n',
 'class_flow': 'class C:\n if X:\n  a = 1\n else:\n  a = 2\n b = [i for i in X]\n',
 'none_returns': 'def f(a,b):\n if a:\n  return\n if b:\n  return None\n for x in a:\n  if x:\n   return\n b()\n',
 'print_flow': 'def f(a,b):\n for x in a:\n  print x,\n print\n if b:\n  print >>b, a\n',
 # A 255-line gap skips the peephole pass: jumps stay as the compiler wrote them.
 'unoptimized_flow': 'def f(a,b,c):\n x = 1\n' + '\n' * 300 + ' if not a:\n  return b\n while a and b:\n  if c:\n   return c\n x = a and b or c\n return x\n',
 # (-1) ** x and -1 ** x differ; a negative literal needs its parentheses.
 'pow_literal': 'def f(x):\n if x:\n  return (-1) ** x\n return -1 ** x\n',
 # A jump removed after `return` survives only as a block start at its target.
 'else_returns': 'def f(a,b):\n if a:\n  return 1\n else:\n  return 2\ndef g(a,b):\n if a:\n  if b:\n   return 1\n  else:\n   return 2\n b()\n'
                 'def h(a,b,c):\n for x in a:\n  if b:\n   if c:\n    return 1\n   return 2\n',
 'comp_ifexp': 'def f(a,b):\n return [(x if x in b else 0) for x in a]\n',
 'mixed_tests': 'def f(a,b,c,d):\n if a or (b and c):\n  d()\n  return\n if a and b:\n  d(1)\n  if c:\n   return 1\n d(2)\n',
 # A return inside a pending short-circuit value (jump threaded to RETURN_VALUE): refused.
 'threaded_value': 'def f(x,y):\n return x or (x if x < y else y)\ndef g(a):\n return a\n',
 # Protected siblings now recover through the phase 4 protocol proof.
 'later_phases': 'def f(a):\n try:\n  a()\n except E:\n  pass\ndef g(a):\n with a:\n  pass\ndef h(a):\n if a:\n  return 1\n',
}
INCOMPLETE = {'threaded_value': (2, 'control flow')}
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
counterexamples = [
 # (name, source, function edit, what the proof must notice)
 ('exit_jump_target', 'def f(a,b):\n if a:\n  b(1)\n else:\n  b(2)\n b(3)\n', retarget('JUMP_FORWARD',0,-1), 'exit jump enters the else body'),
 ('test_jump_kind', 'def f(a,b,c):\n if a and b:\n  c()\n', swap_first('POP_JUMP_IF_FALSE','POP_JUMP_IF_TRUE'), 'first test jump has the wrong sense'),
 ('value_jump_kind', 'def f(a,b,c):\n return (a or b) and c\n', swap_first('POP_JUMP_IF_TRUE','POP_JUMP_IF_FALSE'), 'threaded operand jump has the wrong sense'),
 ('value_jump_pops', 'def f(a,b):\n x = a and b\n return x\n', swap_first('JUMP_IF_FALSE_OR_POP','POP_JUMP_IF_FALSE'), 'short-circuit jump loses its value'),
 ('unfolded_not', 'def f(a,b):\n if a:\n  b()\n', insert_not, 'UNARY_NOT before a test jump survives only without the peephole pass'),
 ('back_jump_target', 'def f(a,b):\n while a:\n  b()\n', retarget('JUMP_ABSOLUTE',0,3), 'back jump skips the loop test'),
 ('loop_end', 'def f(a,b):\n while a:\n  b()\n b(1)\n', retarget('SETUP_LOOP',0,3), 'SETUP_LOOP ends inside the next statement'),
 ('for_anchor', 'def f(a,b):\n for x in a:\n  b(x)\n', retarget('FOR_ITER',0,1), 'FOR_ITER leaves past POP_BLOCK'),
 ('break_as_block', 'def f(a,b):\n while a:\n  b()\n', swap_first('POP_BLOCK','BREAK_LOOP'), 'loop without its POP_BLOCK'),
 ('append_depth', 'def f(a):\n return [x for x in a]\n', rearg('LIST_APPEND',0,1), 'LIST_APPEND addresses the iterator'),
 ('append_depth_nested', 'def f(a,b):\n return [x for x in a for y in b]\n', rearg('LIST_APPEND',0,2), 'LIST_APPEND addresses an iterator'),
 ('comp_condition', 'def f(a):\n return [x for x in a if x]\n', swap_first('POP_JUMP_IF_FALSE','JUMP_IF_FALSE_OR_POP'), 'condition leaves its value on the stack'),
 ('chain_cleanup', 'def f(a,b,c):\n x = a < b < c\n return x\n', swap_first('ROT_TWO','ROT_THREE'), 'chain cleanup is not ROT_TWO POP_TOP'),
 ('chain_jump', 'def f(a,b,c):\n x = a < b < c\n return x\n', swap_first('JUMP_IF_FALSE_OR_POP','JUMP_IF_TRUE_OR_POP'), 'chain link jumps on true'),
 ('assert_jump', 'def f(a):\n assert a\n return a\n', swap_first('POP_JUMP_IF_TRUE','POP_JUMP_IF_FALSE'), 'assert jumps on false'),
 ('ifexp_exit', 'def f(a,b,c):\n x = a if b else c\n return x\n', retarget('JUMP_FORWARD',0,3), 'conditional expression exit skips the store'),
 ('continue_target', 'def f(a,b):\n for x in a:\n  if x:\n   continue\n  b()\n', retarget('JUMP_ABSOLUTE',0,-1), 'continue targets GET_ITER'),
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
    if unit['complete'] or unit['structured']!=1:
        raise AssertionError(('counterexample accepted as source',name,why,unit))
    reasons=[o['reason'] for o in unit['code_objects'] if o['reason']]
    with open(output,'rb') as stream: compile(stream.read(),'<output>','exec',0,True)
    refused.append(dict(name=name,why=why,outcome=reasons[0] if reasons else ''))
print(json.dumps(dict(fixtures=rows,count=len(rows),counterexamples=refused,refused=len(refused),policy='compile and strict comparison only')))
