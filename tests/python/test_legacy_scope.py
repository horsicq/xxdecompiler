# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only original legacy scope and protected-handler regression gate."""
import argparse
import json
from pathlib import Path
import py_compile
import subprocess
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'k23'))
import compare_decompilers_portable_worker as scorer
from compare_decompilers_legacy import load_oracle

def main():
 p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--update-snapshots',action='store_true');a=p.parse_args()
 a.work.mkdir(parents=True,exist_ok=True);root=Path(__file__).resolve().parent
 oracle=load_oracle(root/'compare_code.py');tag='py%d%d'%sys.version_info[:2];rows=[]
 expected=root/'k23/expected'/tag
 for fixture in sorted((root/'k23/fixtures').glob('*.py')):
  if fixture.stem=='annotation_branch' and sys.version_info[:2]!=(3,6):continue
  # LIST_TO_TUPLE is a 3.9 row. Earlier tuple-unpack rejection belongs to K18;
  # parenthesized starred-return spelling on 3.6/3.7 belongs to K17.
  if fixture.stem=='tuple_display' and sys.version_info[:2]<(3,9):continue
  # K44 proves the threaded try-else layout on all four legacy releases.
  pyc=a.work/(fixture.stem+'.pyc');source=a.work/fixture.name
  py_compile.compile(str(fixture),cfile=str(pyc),doraise=True,optimize=0)
  proc=subprocess.run([a.driver,str(pyc),str(source)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
  source.with_suffix('.stderr').write_bytes(proc.stderr)
  assert proc.returncode in (0,2),(fixture.name,proc.stderr)
  unit=json.loads(proc.stdout.decode('utf-8'));result=scorer.score(oracle,str(pyc),str(source),unit)
  assert result['status'] in ('verified','incomplete'),(fixture.name,result)
  bad=[(native['qualified_name'],checked['reason']) for native,checked in zip(unit['code_objects'],result['objects']) if native['outcome']=='structured' and not checked['verified']]
  assert not bad,(fixture.name,bad)
  if fixture.stem in ('closures','import_star','qualnames','annotations','annotation_branch','tuple_display'):assert result['module_verified'],(fixture.name,unit)
  if fixture.stem=='protected_loops' and sys.version_info[:2]==(3,6):
   # The 3.6 compile-time stack-depth replay admits sequential handlers.
   assert any(n['qualified_name']=='sequential' and n['outcome']=='structured' for n in unit['code_objects']),unit
  if fixture.stem=='protected_threaded':
   # K44 proves the handler's threaded jump and places the normal try-else suite.
   assert result['module_verified'] and all(n['outcome']=='structured' for n in unit['code_objects']),unit
  if fixture.stem=='protected':
   for name in ('guarded',):
    assert any(n['qualified_name']==name and n['outcome']=='structured' for n in unit['code_objects']),(name,unit)
  if a.update_snapshots:
   expected.mkdir(parents=True,exist_ok=True);(expected/fixture.name).write_bytes(source.read_bytes())
  else:assert (expected/fixture.name).read_bytes()==source.read_bytes(),fixture.name
  rows.append(dict(input=fixture.name,unit=unit,score=result))
 # Corrupt only original, locally compiled marshal objects. They are data.
 import dis
 import marshal
 import types
 def changed(code, consts=None, raw=None, stack=None):
  stack=code.co_stacksize if stack is None else stack
  consts=code.co_consts if consts is None else consts
  raw=code.co_code if raw is None else raw
  if hasattr(code,'replace'):return code.replace(co_consts=consts,co_code=raw,co_stacksize=stack)
  return types.CodeType(code.co_argcount,code.co_kwonlyargcount,code.co_nlocals,
   stack,code.co_flags,raw,consts,code.co_names,code.co_varnames,
   code.co_filename,code.co_name,code.co_firstlineno,code.co_lnotab,
   code.co_freevars,code.co_cellvars)
 original=a.work/'closures.pyc';code=oracle.load_pyc(original)
 consts=list(code.co_consts);slot=consts.index('parameter_cell');consts[slot]='unproven.parameter_cell'
 header=original.read_bytes()[:12 if sys.version_info[:2]<(3,7) else 16]
 bad=a.work/'bad-qualname.pyc';bad.write_bytes(header+marshal.dumps(changed(code,tuple(consts))))
 proc=subprocess.run([a.driver,str(bad),str(a.work/'bad-qualname.py')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
 bad_unit=json.loads(proc.stdout.decode('utf-8'));assert bad_unit['code_objects'][0]['outcome']!='structured',bad_unit
 # A deref operand outside the declared cell/free table must be rejected.
 def corrupt(value):
  consts=[]
  for item in value.co_consts:consts.append(corrupt(item) if type(item)is types.CodeType else item)
  raw=bytearray(value.co_code)
  for ins in dis.get_instructions(value):
   if ins.opname=='LOAD_DEREF':raw[ins.offset+1]=255;break
  return changed(value,tuple(consts),bytes(raw))
 bad=a.work/'bad-cell.pyc';bad.write_bytes(header+marshal.dumps(corrupt(code)))
 proc=subprocess.run([a.driver,str(bad),str(a.work/'bad-cell.py')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert proc.returncode in (0,1,2),(proc.returncode,proc.stderr)
 if proc.stdout:
  bad_unit=json.loads(proc.stdout.decode('utf-8'));assert not bad_unit['complete'],bad_unit
 else:assert proc.returncode==1 and proc.stderr
 proc=subprocess.run([a.driver,str(original),str(a.work/'budget.py'),'1'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert proc.returncode in (0,1,2),(proc.returncode,proc.stderr)
 if proc.stdout:assert json.loads(proc.stdout.decode('utf-8'))['structured']==0
 # Enlarging co_stacksize is not a license to relax the compiler proof.
 protected=oracle.load_pyc(a.work/'protected.pyc')
 def alter_guarded(container, literal=False):
  children=[]
  for item in container.co_consts:
   if type(item)is types.CodeType and item.co_name=='guarded':
    if literal:
     values=list(item.co_consts);values[values.index(5)]=tuple(range(17));item=changed(item,tuple(values))
    else:item=changed(item,stack=item.co_stacksize+1)
   children.append(item)
  return changed(container,tuple(children))
 for label,mutant in [('stacksize',alter_guarded(protected))]+([('literal',alter_guarded(protected,True))]if sys.version_info[:2]<=(3,7)else[]):
  bad=a.work/('bad-'+label+'.pyc');bad.write_bytes(header+marshal.dumps(mutant))
  proc=subprocess.run([a.driver,str(bad),str(a.work/('bad-'+label+'.py'))],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
  assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
  bad_unit=json.loads(proc.stdout.decode('utf-8'))
  if label=='literal' and sys.version_info[:2]==(3,7):
   # AST tuple folding precedes stack sizing on 3.7. This mutation is another
   # legal program; require its recovered tuple to verify, including stacksize.
   checked=scorer.score(oracle,str(bad),str(a.work/('bad-'+label+'.py')),bad_unit)
   assert checked['status'] in ('verified','incomplete'),checked
   assert all(n['outcome']!='structured' or q['verified'] for n,q in zip(bad_unit['code_objects'],checked['objects'])),checked
   assert any(n['qualified_name']=='guarded'and n['outcome']=='structured'and q['verified'] for n,q in zip(bad_unit['code_objects'],checked['objects'])),checked
  else:assert any(n['qualified_name']=='guarded'and n['outcome']!='structured'for n in bad_unit['code_objects']),bad_unit
 # LOAD_CLASSDEREF has a class-namespace lookup, unlike LOAD_DEREF.
 targets={id(row['code']):i for i,row in enumerate(scorer.walk(code))};swapped=[None]
 def bad_namespace(value):
  children=tuple(bad_namespace(item)if type(item)is types.CodeType else item for item in value.co_consts)
  raw=bytearray(value.co_code)
  if swapped[0]is None and value.co_flags&1:
   for ins in dis.get_instructions(value):
    if ins.opname=='LOAD_DEREF':raw[ins.offset]=dis.opmap['LOAD_CLASSDEREF'];swapped[0]=targets[id(value)];break
  return changed(value,children,bytes(raw))
 mutant=bad_namespace(code);assert swapped[0]is not None
 bad=a.work/'bad-namespace.pyc';bad.write_bytes(header+marshal.dumps(mutant))
 proc=subprocess.run([a.driver,str(bad),str(a.work/'bad-namespace.py')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
 bad_unit=json.loads(proc.stdout.decode('utf-8'));assert bad_unit['code_objects'][swapped[0]]['outcome']!='structured',bad_unit
 # A forged initial class qualifier must never become a proved class body.
 children=[]
 for child in code.co_consts:
  if type(child)is types.CodeType and child.co_name=='Child':
   values=list(child.co_consts);assert values[0]=='Child';values[0]='forged.Child';child=changed(child,tuple(values))
  children.append(child)
 bad=a.work/'bad-class-qualifier.pyc';bad.write_bytes(header+marshal.dumps(changed(code,tuple(children))))
 proc=subprocess.run([a.driver,str(bad),str(a.work/'bad-class-qualifier.py')],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
 bad_unit=json.loads(proc.stdout.decode('utf-8'));assert any(n['qualified_name']=='Child'and n['outcome']!='structured'for n in bad_unit['code_objects']),bad_unit
 print('negative qualifiers, cells, namespace, class prologue, budget, stacksize and applicable literal peaks checked')
 (a.work/'summary.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
 print(tag,len(rows),'fixtures verified; all structured bodies checked')
if __name__=='__main__':main()
