# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I3 review counterexamples, compiled/mutated as data and never executed."""
from __future__ import print_function
import argparse, dis, io, json, os, subprocess, sys, types
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
V = sys.version_info[:2]
rebuild, module = support.rebuild, support.module
def replace(c, **changes):
    if V >= (3,11) and 'co_code' in changes:
        left=len(changes['co_code'])//2
        marks=bytearray()
        while left:
            step=min(left,8);marks.append(0xf8+step-1);left-=step
        changes['co_linetable']=bytes(marks)
    return support.replace(c,**changes)

def rawops(rows):
    out = bytearray()
    for opname, arg in rows:
        op = dis.opmap[opname]
        if V == (2, 7):
            if op < dis.HAVE_ARGUMENT: out.append(op)
            else:
                if arg > 65535: out.extend((dis.opmap['EXTENDED_ARG'], (arg >> 16) & 255, (arg >> 24) & 255))
                out.extend((op, arg & 255, (arg >> 8) & 255))
        else:
            if arg > 255: out.extend((dis.opmap['EXTENDED_ARG'], (arg >> 8) & 255))
            out.extend((op, arg & 255))
    return bytes(out) if V[0] == 3 else str(out)

def hand(rows, consts, names=(), varnames=(), flags=0x40, function=False, cells=(), stack=2):
    code = module('def f():\n return None\n') if function else module('')
    def change(c):
        return replace(c, co_code=rawops(rows), co_consts=consts, co_names=names,
                       co_varnames=varnames, co_nlocals=len(varnames), co_argcount=0,
                       co_cellvars=cells, co_freevars=(), co_stacksize=stack, co_flags=flags, co_lnotab=b'')
    return rebuild(code, 'f', change) if function else change(code)

def mutate(source, name, opname, newop=None, newarg=None):
    def change(c):
        data = bytearray(c.co_code)
        row = next(i for i in dis.get_instructions(c) if i.opname == opname)
        if newop is not None: data[row.offset] = dis.opmap[newop]
        if newarg is not None: data[row.offset+1] = newarg
        return replace(c, co_code=bytes(data))
    return rebuild(module(source), name, change)

def tuple_width():
    consts = (None,) + tuple(range(131)) + (tuple(range(1,131)),)
    rows = [('LOAD_CONST',1),('STORE_FAST',0)] * 61
    rows += [('LOAD_CONST',132),('STORE_FAST',1),('LOAD_CONST',1),('STORE_FAST',0),('LOAD_FAST',1),('RETURN_VALUE',0)]
    return hand(rows, consts, varnames=('a','t'), flags=0x43, function=True, stack=130)

def set_source(multiline=True):
    def expr(n):
        if n == 1: return 'x'
        return '(' + expr(n//2) + ('\n + ' if multiline else ' + ') + expr(n-n//2) + ')'
    return ('def configured(value=True):\n return value\npoints = {\n' + ',\n'.join([expr(128)]+['x']*63) + '\n}\nanswer=1\n')

PROTECTED = 'def f(y):\n for x in y:\n  try:\n   a()\n  except E:\n   b()\n  c()\n else:\n  z()\n'
CLASS = 'def outer(x, meta):\n class C(metaclass=meta):\n  y=x\n return C\n'
HANDLER = 'def f(x):\n try:\n  action()\n except ValueError:\n  return x\n return x\n'
GEN = 'def f(action):\n yield 1\n action()\n'
PENDING = 'def accept(action, flag, value):\n try:\n  action(1)\n  return value\n finally:\n  if flag:\n   action(2)\n  else:\n   action(3)\n'

def cases():
    if (3,6) <= V <= (3,9):
        yield 'star_ex0', module('def f(target):\n seen=23\n return target(*(23,))\n')
        yield 'star_ex1', module('def f(target, kw):\n seen=23\n return target(23, **kw)\n')
        yield 'cell_unbound', hand([('LOAD_DEREF',0),('RETURN_VALUE',0)], (None,), flags=3, function=True, cells=('x',),stack=1)
        yield 'cell_uncaptured_bound', hand([('LOAD_CONST',1),('STORE_DEREF',0),('LOAD_DEREF',0),('RETURN_VALUE',0)], (None,1), flags=3, function=True, cells=('x',),stack=1)
        yield 'cell_control', module('def f(x):\n def g():\n  return x\n return g\n')
        yield 'cell_class_control', module('def f():\n def helper():\n  return 1\n class C:\n  value=helper()\n return C\n')
        yield 'cell_comp_control', module('def f(values):\n helper=configure()\n return [helper(x) for x in values]\n')
        yield 'class_direct_deref', mutate(CLASS, 'C', 'LOAD_CLASSDEREF', 'LOAD_DEREF')
        yield 'class_control', module(CLASS)
        yield 'dead_none_tail', hand([('LOAD_CONST',1),('RETURN_VALUE',0),('LOAD_CONST',0),('RETURN_VALUE',0)], (None,1),flags=0x43,function=True,stack=1)
        yield 'dead_else_control', module('def f(c):\n if c:\n  return 1\n else:\n  return 2\n')
        yield 'handler_nonconst_return', module(HANDLER)
        yield 'handler_pass_nonconst', module(HANDLER.replace('action()', 'pass'))
        yield 'handler_attr_return', module(HANDLER.replace('return x', 'return x.value'))
        yield 'explicit_assert_store', module('def f(x,m):\n if not x:\n  y=1\n  raise AssertionError(m)\n return x\n')
        yield 'protected_loop_else', module(PROTECTED)
        yield 'protected_while_else', module(PROTECTED.replace('for x in y:', 'while y:'))
        yield 'constant_duplicate', hand([('LOAD_CONST',1),('STORE_NAME',0),('LOAD_CONST',2),('STORE_NAME',1),('LOAD_CONST',0),('RETURN_VALUE',0)], (None,1,1), ('x','y'), stack=1)
        if V == (3,6):
            yield 'tuple_duplicate_pool', hand([('LOAD_CONST',1),('STORE_FAST',0),('LOAD_CONST',2),('STORE_FAST',1),('LOAD_CONST',4),('RETURN_VALUE',0)],(None,1,1,2,(1,2)),varnames=('a','b'),flags=0x43,function=True,stack=2)
            yield 'literal_negative_control', module('def f():\n p=1\n q=1.25\n a=-1\n b=-1\n x=-1.25\n y=-1.25\n return a,b,x,y\n')
        yield 'set_long_item', module(set_source())
        if V == (3,6):
            yield 'tuple_late_width', tuple_width()
            yield 'generator_future_child', rebuild(module(GEN),'f',lambda c: replace(c,co_flags=c.co_flags | 0x80000))
            nested='def outer():\n def f(action):\n  yield 1\n  action()\n return f\ndef other():\n return 1\n'
            yield 'generator_future_nested', rebuild(module(nested),'f',lambda c: replace(c,co_flags=c.co_flags | 0x80000))
            yield 'generator_future_unknown_bit', rebuild(module(GEN),'f',lambda c: replace(c,co_flags=c.co_flags | 0x800000))
            yield 'generator_future_root', replace(rebuild(module(GEN),'f',lambda c: replace(c,co_flags=c.co_flags | 0x80000)),co_flags=0x80040)
            yield 'generator_control', module(GEN)
            yield 'generator_future_control', module('from __future__ import generator_stop\n'+GEN)
    elif V == (2,7):
        ret=[('LOAD_CONST',1),('RETURN_VALUE',0)]
        yield 'order_pending_call', hand([('LOAD_NAME',0),('CALL_FUNCTION',0),('LOAD_CONST',0),('STORE_NAME',1),('POP_TOP',0)]+ret,(1,None),('f','x'))
        yield 'order_pending_name', hand([('LOAD_NAME',0),('LOAD_CONST',0),('STORE_NAME',0),('STORE_NAME',1)]+ret,(1,None),('x','out'))
        yield 'power_negative', hand([('LOAD_CONST',0),('LOAD_NAME',0),('BINARY_POWER',0),('STORE_NAME',1)]+ret,(-2,None),('e','out'))
        yield 'scope_name_global', hand([('LOAD_NAME',0),('STORE_NAME',1),('LOAD_CONST',0),('STORE_GLOBAL',0)]+ret,(1,None),('x','out'),stack=1)
        for operation, prefix, suffix, names, size in [
                ('load',[],[('BINARY_SUBSCR',0),('STORE_NAME',3)],('a','lo','hi','out'),3),
                ('store',[('LOAD_CONST',0)],[('STORE_SUBSCR',0)],('a','lo','hi'),4),
                ('delete',[],[('DELETE_SUBSCR',0)],('a','lo','hi'),3)]:
            rows=prefix+[('LOAD_NAME',0),('LOAD_NAME',1),('LOAD_NAME',2),('BUILD_SLICE',2)]+suffix+[('LOAD_CONST',0),('RETURN_VALUE',0)]
            yield 'slice2_'+operation, hand(rows,(None,),names,stack=size)
        yield 'slice_control', module('out=a[lo:hi]\na[lo:hi]=out\ndel a[lo:hi]\nout=a[lo:hi:step]\n')
        yield 'slice_extended_control', module('out=a[lo:hi,j]\na[lo:hi,j]=out\ndel a[lo:hi,j]\n')
        yield 'import_absolute_operand', hand([('LOAD_CONST',0),('LOAD_CONST',1),('IMPORT_NAME',0),('STORE_NAME',0)]+ret,(0,None),('pkg',))
        yield 'import_star_fromlist', hand([('LOAD_CONST',0),('LOAD_CONST',1),('IMPORT_NAME',0),('IMPORT_STAR',0),('LOAD_CONST',2),('RETURN_VALUE',0)],(-1,('x',),None),('m',))
        yield 'import_attr_target', hand([('LOAD_CONST',0),('LOAD_CONST',1),('IMPORT_NAME',0),('IMPORT_FROM',1),('LOAD_NAME',2),('STORE_ATTR',3),('POP_TOP',0),('LOAD_CONST',2),('RETURN_VALUE',0)],(-1,('x',),None),('m','x','obj','attr'),stack=3)
        yield 'import_control', module('import pkg\nfrom m import x as z\nfrom m import *\n')
        yield 'future_global', module('from __future__ import division\nglobal g\ng=1\n')
        yield 'future_doc_global', module('"doc"\nfrom __future__ import division\nglobal g\ng=1\n')
        yield 'future_child', rebuild(module('def f(a,b):\n return a / b\n'),'f',lambda c: replace(c,co_flags=c.co_flags|0x2000,co_code=c.co_code.replace(chr(dis.opmap['BINARY_DIVIDE']),chr(dis.opmap['BINARY_TRUE_DIVIDE']))))
        nested='def outer():\n def f(a,b):\n  return a/b\n return f\ndef other():\n return 1\n'
        yield 'future_nested', rebuild(module(nested),'f',lambda c: replace(c,co_flags=c.co_flags|0x2000,co_code=c.co_code.replace(chr(dis.opmap['BINARY_DIVIDE']),chr(dis.opmap['BINARY_TRUE_DIVIDE']))))
        yield 'future_root_flag', replace(module('out=a / b\n'),co_flags=0x2040,co_code=module('out=a / b\n').co_code.replace(chr(dis.opmap['BINARY_DIVIDE']),chr(dis.opmap['BINARY_TRUE_DIVIDE'])))
        yield 'future_control', module('from __future__ import division\ndef f(a,b):\n return a / b\n')
        yield 'class_mangle', rebuild(module('class C(object):\n x=1\n'),'C',lambda c: replace(c,co_names=tuple('__x' if n=='x' else n for n in c.co_names)))
        yield 'class_missing_prologue', rebuild(module('class C(object):\n x=1\n'),'C',lambda c: replace(c,co_code=rawops([('LOAD_CONST',1),('STORE_NAME',0),('LOAD_LOCALS',0),('RETURN_VALUE',0)]),co_names=('x',),co_consts=(None,1),co_flags=0x43,co_lnotab=b''))
        yield 'class_name_mismatch', rebuild(module('class C(object):\n x=1\n'),'C',lambda c: replace(c,co_name='D'))
        yield 'class_control', module('class C(object):\n x=1\n def method(self):\n  return self.__x\n')
        yield 'class_empty_bases_control', module('class C:\n pass\nclass D:\n pass\n')
        yield 'class_parameter_mangle', rebuild(module('class C(object):\n def method(self,x):\n  return x\n'),'method',lambda c: replace(c,co_varnames=('self','__x')))
        yield 'extended_constant_pool', hand([('LOAD_CONST',65536),('STORE_NAME',0),('LOAD_CONST',0),('RETURN_VALUE',0)],(None,)+tuple(range(65536)),('out',),stack=1)
        rows=[('LOAD_CONST',3),('STORE_FAST',0),('LOAD_FAST',0),('STORE_FAST',1)]
        rows += [('LOAD_CONST',3),('STORE_FAST',0)] * 2999
        rows += [('LOAD_FAST',1),('LOAD_FAST',0),('COMPARE_OP',8),('RETURN_VALUE',0)]
        yield 'peephole_size', hand(rows,(None,1,2,(1,2)),varnames=('x','saved'),flags=0x43,function=True,stack=2)
        tuples=tuple(tuple(list(range(1,37))) for _ in range(300))
        rows=[('LOAD_CONST',37),('STORE_FAST',0),('LOAD_FAST',0),('STORE_FAST',1)]
        for i in range(1,300): rows += [('LOAD_CONST',37+i),('STORE_FAST',0)]
        rows += [('LOAD_FAST',1),('LOAD_FAST',0),('COMPARE_OP',8),('RETURN_VALUE',0)]
        yield 'peephole_size_distinct', hand(rows,(None,)+tuple(range(1,37))+tuples,varnames=('x','saved'),flags=0x43,function=True,stack=36)
        yield 'peephole_size_control', module('def f():\n'+(' x=('+','.join(str(i) for i in range(1,37))+')\n')*300+' return x\n')
        yield 'parameter_duplicate', support.duplicate_parameters()
        yield 'pool_order', hand([('LOAD_CONST',1),('STORE_NAME',0),('LOAD_CONST',0),('STORE_NAME',1),('LOAD_CONST',2),('RETURN_VALUE',0)],(2,1,None),('x','y'),stack=1)
        yield 'pool_control', module('x=1\ny=2\n')
    elif V == (3,14):
        def private_arg(c):
            at=next(i.offset for i in dis.get_instructions(c) if i.opname=='LOAD_GLOBAL')
            return replace(c,co_code=c.co_code[:at]+rawops([('LOAD_FAST',0),('BUILD_MAP',1),('RETURN_VALUE',0)]),co_names=())
        yield 'annotation_private_arg', rebuild(module('def f() -> answer:\n return None\n'),'__annotate__',private_arg)
        yield 'annotation_control', module('def f() -> answer:\n return None\n')
        yield 'annotation_future_context', module('from __future__ import annotations\ndef f() -> answer:\n return None\n')
        yield 'annotation_future_class', module('from __future__ import annotations\nclass C:\n x: T\n def f(self) -> answer:\n  return None\n')
        yield 'annotation_future_generic', module('from __future__ import annotations\nclass C:\n def f[T](self, x: T) -> T:\n  return x\n')
        yield 'annotation_class_control', module('class C:\n def f(self) -> answer:\n  return None\n')
        yield 'annotation_class_literal_control', module('class C:\n def f(self) -> "C":\n  return None\n')
        yield 'annotation_generic_class', module('class C:\n def method[T](self, value: T) -> T:\n  return value\n')
        yield 'annotation_parameter_name', rebuild(module('def f() -> answer:\n return None\n'),'__annotate__',lambda c: replace(c,co_varnames=('fmt',)))
        yield 'annotation_guard_constant', rebuild(module('def f() -> answer:\n return None\n'),'__annotate__',lambda c: replace(c,co_consts=(3,)+c.co_consts[1:]))
        yield 'annotation_format_cell', rebuild(module('def f() -> answer:\n return None\n'),'__annotate__',lambda c: replace(c,co_cellvars=('format',)))
        for label,flag in [('doc',0x4000000),('nested',0x10),('nofree',0x40),('future',0x800000),('method',0x8000000)]:
            yield 'annotation_flags_'+label, rebuild(module('def f() -> answer:\n return None\n'),'__annotate__',lambda c,flag=flag: replace(c,co_flags=c.co_flags|flag))
        source='def outer(__classdict__):\n def f():\n  return __classdict__\n return f\n'
        def dictionary(c):
            rows=[('COPY_FREE_VARS',1),('RESUME',0),('LOAD_DEREF',0),('LOAD_FROM_DICT_OR_GLOBALS',0)]
            rows += [('CACHE',0)] * dis._inline_cache_entries.get('LOAD_FROM_DICT_OR_GLOBALS',0)
            rows += [('RETURN_VALUE',0)]
            return replace(c,co_code=rawops(rows),co_names=('x',),co_consts=(None,),co_stacksize=1)
        yield 'ordinary_classdict', rebuild(module(source),'f',dictionary)
        plain=module('def f():\n return 1\n')
        yield 'not_taken_orphan', rebuild(plain,'f',lambda c: replace(c,co_code=c.co_code[:2]+rawops([('NOT_TAKEN',0)])+c.co_code[2:]))
        def marker(c):
            import test_proof_gaps as build
            rows=build.decode(c)
            at=next(i for i,r in enumerate(rows) if r['name']=='NOT_TAKEN')
            del rows[at]
            for r in rows:
                if r['target'] is not None and r['target']>at: r['target']-=1
            return replace(c,co_code=build.assemble(rows))
        yield 'not_taken_missing', rebuild(module('def f(x):\n if x:\n  return 1\n return 2\n'),'f',marker)
        yield 'not_taken_control', module('def f(x):\n if x:\n  return 1\n return 2\n')
        async_source='async def f(values):\n async for item in values:\n  consume(item)\n'
        await_source='async def f(value):\n return await value\n'
        yield 'not_taken_async_control', module(async_source)
        yield 'not_taken_await_control', module(await_source)
        def suspension_marker(c, insert):
            import test_proof_gaps as build
            decoded=list(dis.get_instructions(c))
            starts={i.offset:n for n,i in enumerate(decoded)}
            rows=[dict(name=i.opname,arg=i.arg or 0,target=None,offset=i.offset) for i in decoded]
            for instruction,row in zip(decoded,rows):
                # END_ASYNC_FOR carries a backward exception reference,
                # rather than the forward relative jump used by SEND.
                if instruction.opcode in build.JUMPS and instruction.opname!='END_ASYNC_FOR':
                    row['target']=starts[instruction.argval]
            at=next(i for i,r in enumerate(rows) if r['name']=='END_SEND')+1
            point=rows[at]['offset']
            delta=2 if insert else -2
            if insert: rows.insert(at,build.ins('NOT_TAKEN'))
            else:
                assert rows[at]['name']=='NOT_TAKEN'
                del rows[at]
            for r in rows:
                if r['name']=='END_ASYNC_FOR' and r['offset']>=point: r['arg']+=delta//2
                if r['target'] is not None and r['target']>=at: r['target']+=1 if insert else -1
            table=build.table_parse(c.co_exceptiontable)
            for entry in table:
                entry[0]+=delta if entry[0]>point or (insert and entry[0]==point) else 0
                entry[1]+=delta if entry[1]>point else 0
                entry[2]+=delta if entry[2]>point or (insert and entry[2]==point) else 0
            return replace(c,co_code=build.assemble(rows),co_exceptiontable=build.table_build(table))
        yield 'not_taken_async_missing', rebuild(module(async_source),'f',lambda c:suspension_marker(c,False))
        yield 'not_taken_await_extra', rebuild(module(await_source),'f',lambda c:suspension_marker(c,True))
    elif V == (3,11):
        yield 'pending_finally_gap', rebuild(module(PENDING),'accept',lambda c: replace(c,co_exceptiontable=bytes.fromhex('820528008d012800a81b410303')))
        yield 'pending_finally_control', module(PENDING)
        yield 'cell_generator_control', module('def f(values):\n count=len(values)\n left,right=sum(values)/count,sum(values)/count\n return sum((diff:=x-left)*diff for x in values),sum((diff:=x-right)*diff for x in values)\n')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--observe',action='store_true')
    a=p.parse_args()
    if not os.path.isdir(a.work): os.makedirs(a.work)
    rows=[]
    for name,code in cases():
        stem=os.path.join(a.work,name)
        support.write_pyc(stem+'.pyc',code)
        proc=subprocess.Popen([a.driver,stem+'.pyc',stem+'.py'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        out,err=proc.communicate()
        row=dict(name=name,exit=proc.returncode)
        if not out:
            row.update(status='input rejected',stderr=err.decode('utf-8','replace'))
        else:
            unit=json.loads(out.decode('utf-8'))
            with io.open(stem+'.unit.json','w',encoding='utf-8') as stream:
                stream.write(type(u'')(json.dumps(unit)))
            result=support.compare(stem+'.pyc',stem+'.py',stem+'.unit.json')
            row.update(status=result['status'],reason=result.get('reason'),unit=unit,comparison=result)
        rows.append(row)
        print(name,row['status'],flush=True) if V[0]==3 else sys.stdout.write(name+' '+row['status']+'\n')
    with io.open(os.path.join(a.work,'summary.json'),'w',encoding='utf-8') as stream:
        stream.write(type(u'')(json.dumps(dict(release=list(V),cases=rows),indent=2)))
    bad=[r for r in rows if r['status'] not in ('verified','incomplete','input rejected')]
    if not a.observe: assert not bad, [(r['name'],r.get('reason'),r['status']) for r in bad]
    if not a.observe:
        for r in rows:
            if r['name'].endswith('_control'): assert r['status']=='verified',r
            future_credit={'annotation_future_context':1,'annotation_future_class':2,'annotation_future_generic':1}
            if r['name'] in future_credit: assert r['unit']['structured']>=future_credit[r['name']],r
            if 'unit' in r:
                verified=sum(1 for c in r['comparison'].get('code_objects',()) if c['status']=='verified')
                assert verified==r['unit']['structured'],r
                assert all(c['reason'] for c in r['unit']['code_objects'] if c['outcome']!='structured'),r
            if r['name']=='peephole_size_distinct':
                assert any('code size' in c['reason'] for c in r['unit']['code_objects']),r
            if r['name'] in ('not_taken_async_missing','not_taken_await_extra'):
                assert any('suspension NOT_TAKEN' in c['reason'] for c in r['unit']['code_objects']),r
    return 0
if __name__=='__main__': sys.exit(main())
