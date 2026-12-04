# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only class metadata proof, including K48's hand-built sa2 witness."""
import argparse, dis, json, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import test_release_guards as support
import test_i4fix_review as runner

def changed_tuple(code, value):
    def change(c):
        ops=list(dis.get_instructions(c))
        i=next(i for i,o in enumerate(ops) if o.opname=='STORE_NAME' and o.argval=='__static_attributes__')
        assert ops[i-1].opname=='LOAD_CONST'
        values=list(c.co_consts);values[ops[i-1].arg]=value
        return support.replace(c,co_consts=tuple(values))
    return support.rebuild(code,'C',change)

def cases():
    simple=support.module('class C:\n def f(self):\n  self.a=1\n  self.z=2\n')
    yield 'normal_sorted',simple,'verified'
    for label,value in [('missing',('a',)),('extra',('a','q','z')),('empty',()),
                        ('wrong',('b','z')),('duplicate',('a','a','z')),('order',('z','a')),
                        ('nontext',('a',1)),('not_tuple',['a','z']),
                        ('cap',tuple('a%04d'%i for i in range(4097)))]:
        yield 'tuple_'+label,changed_tuple(simple,value),'refused'
    for label,text in {
        'private':'class C:\n def f(self):\n  self.__a=1\n',
        'duplicate_store':'class C:\n def f(self):\n  self.a=1\n  self.a=2\n',
        'augmented':'class C:\n def f(self):\n  self.a += 1\n',
        'nested':'class C:\n def f(self):\n  def g():\n   self.a=1\n  self.z=2\n  return g\n',
        'nested_class':'class C:\n def f(self):\n  class D:\n   def g(self):\n    self.inner=1\n  self.outer=2\n',
        'unpack':'class C:\n def f(self,x):\n  self.a,self.z=x\n',
        'chained':'class C:\n def f(self):\n  self.a=self.z=1\n',
        'loop':'class C:\n def f(self,x):\n  for self.a in x:\n   pass\n',
        'comprehension':'class C:\n def f(self,x):\n  return [1 for self.a in x]\n',
        'genexpr':'class C:\n def f(self,x):\n  return (1 for self.a in x)\n',
        'manager':'class C:\n def f(self,x):\n  with x as self.a:\n   pass\n',
        'annotation':'class C:\n def f(self):\n  self.a: int = 1\n  self.z: int\n',
        'dead':'class C:\n def f(self):\n  if False:\n   self.a=1\n',
        'class_store':'class C:\n self.direct=1\n def f(self):\n  self.a=1\n',
        'fallback':'class C:\n def f(self,x):\n  self.a=1\n  exec(x)\n',
    }.items():
        yield label,support.module(text),'verified' if label in ('private','duplicate_store','augmented','nested','nested_class',
            'unpack','chained','loop','genexpr','manager','annotation') else 'safe'
    # The original MIT fixture supplies K48's exact reproducer. Only the
    # first STORE_ATTR operand changes; the class tuple still says decoder.
    code=compile((Path(__file__).parent/'k48/src/value_tails.py').read_bytes(),
                 'k48/value_tails.py','exec',dont_inherit=True)
    yield 'sa2_control',code,'safe'
    def wrong_store(c):
        op=next(o for o in dis.get_instructions(c) if o.opname=='STORE_ATTR')
        raw=bytearray(c.co_code);raw[op.offset+1]=c.co_names.index('byteorder')
        return support.replace(c,co_code=bytes(raw))
    yield 'sa2_wrong_store',support.rebuild(code,'setstate',wrong_store),'refused'
    # Establish b before the forged store so both the original and the
    # changed method keep the same name-table first-use order. The extra
    # local makes the first-use ordering explicit in the printed method.
    direct=support.module('class C:\n def f(self):\n  value=self.b\n  self.a=0\n  return self.a+value\n')
    yield 'direct_store_control',direct,'verified'
    def direct_store(c):
        op=next(o for o in dis.get_instructions(c) if o.opname=='STORE_ATTR')
        raw=bytearray(c.co_code);raw[op.offset+1]=c.co_names.index('b')
        return support.replace(c,co_code=bytes(raw))
    yield 'direct_store_changed',support.rebuild(direct,'f',direct_store),'refused'
    nested=support.module('class C:\n def f(self):\n  class D:\n   marker=1000\n   def g(self):\n    self.inner=0\n  self.outer=0\n  return D\n')
    def opaque(c):
        assert 1000 in c.co_consts
        return support.replace(c,co_consts=tuple(float('nan') if type(x) is int and x==1000 else x for x in c.co_consts))
    yield 'opaque_nested_class',support.rebuild(nested,'D',opaque),'safe'
    lazy=support.module('class C:\n def f(self,values):\n  return lambda: ((0 for self.a in values),1000)\n')
    yield 'lambda_generator_control',lazy,'verified'
    def opaque_lambda(c):
        assert 1000 in c.co_consts
        return support.replace(c,co_consts=tuple(float('nan') if type(x) is int and x==1000 else x for x in c.co_consts))
    yield 'lambda_print_rollback',support.rebuild(lazy,'<lambda>',opaque_lambda),'refused'
    # Compiler scope boundaries: class expressions and function defaults
    # must follow the compiler's metadata rule, even for hand-built tuples.
    for label,text in {
        'class_genexpr':'class C:\n value=(17 for self.a in values)\n',
        'class_comprehension':'class C:\n value=[17 for self.a in values]\n',
        'default_genexpr':'class C:\n def f(self,value=(17 for self.a in values)):\n  return value\n',
        'default_comprehension':'class C:\n def f(self,value=[17 for self.a in values]):\n  return value\n',
        'class_lambda':'class C:\n value=lambda: (17 for self.a in values)\n',
    }.items():
        code=support.module(text)
        cls=next(c for c in code.co_consts if hasattr(c,'co_code') and c.co_name=='C')
        ops=list(dis.get_instructions(cls))
        at=next(i for i,o in enumerate(ops) if o.opname=='STORE_NAME' and o.argval=='__static_attributes__')
        assert ops[at-1].opname=='LOAD_CONST'
        actual=ops[at-1].argval
        yield label,code,'safe'
        yield label+'_metadata',changed_tuple(code,() if actual else ('a',)),'safe'

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',required=True)
    p.add_argument('--work',type=Path,required=True);p.add_argument('--observe',action='store_true');a=p.parse_args()
    a.work.mkdir(parents=True,exist_ok=True);rows=[];failures=[]
    for name,code,expect in cases():
        row=runner.run_case(str(Path(a.driver).resolve()),str(a.work),name,code);errors=runner.problems(row,expect)
        if expect=='refused' and name not in ('tuple_not_tuple',) and not (name.startswith('sa2') and sys.version_info[:2]==(3,14)):
            unit=row.get('unit',{})
            cls='Decoder' if name.startswith('sa2') else 'C'
            result=next((o for o in unit.get('code_objects',[]) if o['qualified_name']==cls),None)
            if result and (result['outcome']=='structured' or 'static' not in result['reason']):
                errors.append('class static-attribute refusal missing')
        if name=='opaque_nested_class':
            scopes={o['qualified_name']:o for o in row.get('unit',{}).get('code_objects',[])}
            if not scopes or scopes['C']['outcome']!='structured' or scopes['C.f.<locals>.D']['outcome']!='fallback':
                errors.append('opaque nested class contaminated enclosing attributes')
        if name=='comprehension':
            cls=next((o for o in row.get('unit',{}).get('code_objects',[]) if o['qualified_name']=='C'),None)
            if not cls or cls['outcome']!='structured':errors.append('printed comprehension/stub stores lost the class')
        row.update(expect=expect,errors=errors);rows.append(row)
        if errors:failures.append(name)
        print(name,row['status'],errors or 'PASS',flush=True)
    (a.work/'summary.json').write_text(json.dumps(dict(rows=rows,failures=failures),indent=2)+'\n')
    print('cases',len(rows),'failures',failures)
    return int(bool(failures) and not a.observe)
if __name__=='__main__':raise SystemExit(main())
