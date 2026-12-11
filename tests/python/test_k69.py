# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K69 frame/label ownership controls and single-fact edits."""
import argparse, collections, json, subprocess, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from test_k40_legacy import changed,child,with_child,decode,assemble,write_pyc,run,verdict,entry
import compare_code as oracle
MINOR=sys.version_info[1]
BLOCKS=('SETUP_EXCEPT','SETUP_FINALLY','SETUP_WITH','SETUP_LOOP','POP_BLOCK','POP_EXCEPT','END_FINALLY','BEGIN_FINALLY','WITH_CLEANUP_START','WITH_CLEANUP_FINISH','RERAISE')

def mutations(root):
 c=child(root,'f');rows=decode(c)
 for i,row in enumerate(rows):
  edits=[]
  if row[0] in BLOCKS:
   edits.append(('erased','NOP',0,None,True))
   if row[0] in ('SETUP_EXCEPT','SETUP_FINALLY','SETUP_WITH'):
    for name in ('SETUP_EXCEPT','SETUP_FINALLY','SETUP_WITH'):
     if name in __import__('opcode').opmap and name!=row[0]:edits.append(('setup-'+name,name,row[1],row[2],False))
  if row[2] is not None:
   for delta in (-1,1):
    t=row[2]+delta
    if 0<=t<len(rows) and (row[0] not in ('JUMP_FORWARD','FOR_ITER') and not row[0].startswith('SETUP_') or t>i):
     edits.append(('target%+d'%delta,row[0],row[1],t,False))
   if row[0]=='JUMP_FORWARD':edits.append(('absolute','JUMP_ABSOLUTE',row[1],row[2],False))
   if row[0]=='JUMP_ABSOLUTE' and row[2]>i:edits.append(('relative','JUMP_FORWARD',row[1],row[2],True))
  if row[0]=='COMPARE_OP' and row[1]==10:edits.append(('match-operand',row[0],2,None,True))
  if row[0] in ('STORE_FAST','DELETE_FAST') and row[1]>0:edits.append(('name-operand',row[0],0,None,False))
  for label,name,arg,target,required in edits:
   fresh=[x[:] for x in rows];fresh[i]=[name,arg,target]
   yield '%03d-%s'%(i,label),with_child(root,'f',changed(c,co_code=assemble(fresh))),required
 for delta in (-1,1):yield 'stack%+d'%delta,with_child(root,'f',changed(c,co_stacksize=c.co_stacksize+delta)),True
 for flag in (1,2,0x20,0x80,0x200):
  required=flag!=0x80 or bool(c.co_flags&(0x20|0x200)) or any(row[0] in BLOCKS for row in rows)
  yield 'flag%x'%flag,with_child(root,'f',changed(c,co_flags=c.co_flags^flag)),required
 yield 'unused-constant',with_child(root,'f',changed(c,co_consts=c.co_consts+(9137,))),True

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',type=Path,required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--update-snapshots',action='store_true');p.add_argument('--explore',action='store_true');a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
 expected=HERE/'k69/expected'/('py3%d'%MINOR)
 if a.update_snapshots:expected.mkdir(parents=True,exist_ok=True)
 records=[];bad=[]
 def check(name,code,positive,required=False,publication=False):
  pyc=a.work/(name+'.pyc');out=a.work/(name+'.py');write_pyc(pyc,code)
  u=run(a.driver,pyc,out);v=verdict(code,u,out);f=entry(u,'f')
  rejected=v['status'] not in ('verified','incomplete') or any(x['status']=='mismatch' for x in v['code_objects'])
  failures=[]
  if rejected:failures.append('strict mismatch or compilation failure')
  if positive and (not u['complete'] or v['status']!='verified'):failures.append('control not complete')
  if required and f['outcome']=='structured':failures.append('required refusal accepted')
  records.append(dict(case=name,kind='control' if positive else 'required refusal' if required else 'single-fact edit',unit=u,comparison=v,failures=failures))
  if failures:bad.append(dict(case=name,failures=failures,unit=u,comparison=v));print('BAD',name,failures,flush=True)
  if (positive or publication) and not failures:
   report=a.work/(name+'.unit.json');report.write_text(json.dumps(u));cli=subprocess.run([sys.executable,'-I','-B',str(HERE/'compare_code.py'),'--original',str(pyc),'--source',str(out),'--unit-report',str(report),'--json'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
   assert not cli.returncode,(name,cli.stdout,cli.stderr)
   records[-1]['cli']=json.loads(cli.stdout)
  return out
 for fixture in sorted((HERE/'k69/sources').glob('*.py')):
  if MINOR==9 and fixture.stem!='bare_join':continue
  code=compile(fixture.read_bytes(),fixture.name,'exec',dont_inherit=True,optimize=0)
  if fixture.stem in ('opaque_children','opaque_module','opaque_continue'):
   # K89: on 3.6-3.8 the statement behind f's raise is source (the compiler keeps it): both fixtures are controls there.
   # I16: opaque_continue (compiled source, dead statement behind `continue`) keeps the opaque-parent publication
   # check on 3.6-3.8: f must refuse while both generator children are published structured.
   control=MINOR<=8 and fixture.stem!='opaque_continue'
   out=check(fixture.stem,code,control,not control,True)
   records[-1]['kind']='publication control'
   gens=[o for o in records[-1]['unit']['code_objects'] if o['qualified_name'].split('.')[-1]=='<genexpr>']
   assert len(gens)==2 and all(o['outcome']=='structured' for o in gens),records[-1]
   snapshot=expected/fixture.name
   if a.update_snapshots:snapshot.write_bytes(out.read_bytes())
   if snapshot.exists():assert snapshot.read_bytes()==out.read_bytes(),('snapshot',snapshot)
   elif not a.explore:raise AssertionError(('missing snapshot',snapshot))
   if fixture.stem=='opaque_continue':continue  # I16: no edited copies of the new compiled fixture
   c=child(code,'f');fresh=decode(c);make=next(i for i,row in enumerate(fresh) if row[0]=='MAKE_FUNCTION');assert fresh[make][1]&8
   fresh[make][1]^=8
   check(fixture.stem+'-closure-attribute',with_child(code,'f',changed(c,co_code=assemble(fresh))),False,True)
   assert all(o['outcome']!='structured' for o in records[-1]['unit']['code_objects'] if o['qualified_name'].split('.')[-1]=='<genexpr>'),records[-1]
   continue
  positive=True  # K70 proves 3.8 final-suite allocation for bare_finally too.
  out=check(fixture.stem,code,positive,not positive)
  if positive:
   snapshot=expected/fixture.name
   if a.update_snapshots:snapshot.write_bytes(out.read_bytes())
   if snapshot.exists():assert snapshot.read_bytes()==out.read_bytes(),('snapshot',snapshot)
   elif not a.explore:raise AssertionError(('missing snapshot',snapshot))
   for label,mutant,required in mutations(code):
    if label=='flag80' and not required:
     control=compile(fixture.read_bytes().replace(b'def f(',b'async def f(',1),fixture.name,'exec',dont_inherit=True,optimize=0)
     assert oracle.compare_objects(mutant,control)['status']=='verified'
     check(fixture.stem+'-'+label,mutant,True)
     records[-1]['kind']='coroutine metadata control'
    else:check(fixture.stem+'-'+label,mutant,False,required)
 code=compile((HERE/'k69/sources/bare_with.py').read_bytes(),'<k69-budget>','exec',dont_inherit=True,optimize=0)
 pyc=a.work/'budget-8.pyc';out=a.work/'budget-8.py';write_pyc(pyc,code)
 proc=subprocess.run([str(a.driver),str(pyc),str(out),'8'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
 assert proc.returncode==1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr,(proc.returncode,proc.stdout,proc.stderr)
 records.append(dict(case='budget-8',kind='resource refusal',exit=proc.returncode,diagnostic=proc.stderr.decode('utf-8'),failures=[]))
 (a.work/'summary.json').write_text(json.dumps(dict(release='py3%d'%MINOR,cases=len(records),counts=collections.Counter(r['kind'] for r in records),failures=bad,rows=records),indent=2)+'\n')
 print('py3%d K69 cases=%d failures=%d'%(MINOR,len(records),len(bad)),flush=True)
 assert a.explore or not bad,bad[:3]
if __name__=='__main__':main()
