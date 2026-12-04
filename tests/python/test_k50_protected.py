# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only bare-handler ownership and out-of-line else proofs."""
import argparse,json,sys,subprocess
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from test_k40_legacy import changed,child,with_child,decode,recode,write_pyc,run,verdict,entry
MINOR=sys.version_info[1]
def mutate(root,kind):
 c=child(root,'f');rows=decode(c)
 if kind=='dead-normal-restore':
  at=next(i for i,p in enumerate(rows) if p[0]=='POP_EXCEPT' and rows[i-1][0]=='RETURN_VALUE');rows[at]=['POP_TOP',0,None]
 elif kind=='dead-normal-jump':
  at=next(i for i,p in enumerate(rows) if p[0]=='POP_EXCEPT' and rows[i-1][0]=='RETURN_VALUE');rows[at+1][2]+=1
 elif kind=='foreign-dead-entry':
  at=next(i for i,p in enumerate(rows) if p[0]=='POP_EXCEPT' and rows[i-1][0]=='RETURN_VALUE');jump=next(i for i,p in enumerate(rows) if p[0]=='JUMP_FORWARD');rows[jump][2]=at
 elif kind=='terminal-false-entry':
  at=max(i for i,p in enumerate(rows) if p[0]=='POP_JUMP_IF_FALSE');rows[at][2]+=1
 elif kind=='header-pop':
  setup=next(p for p in rows if p[0] in ('SETUP_EXCEPT','SETUP_FINALLY'))
  rows[setup[2]+1]=['POP_EXCEPT',0,None]
 elif kind=='restore-pop':
  at=next(i for i,p in enumerate(rows) if p[0]=='POP_EXCEPT');rows[at]=['POP_TOP',0,None]
 elif kind=='dead-cleanup':
  at=next(i for i,p in enumerate(rows) if p[0] in ('END_FINALLY','RERAISE'));rows[at]=['POP_TOP',0,None]
 elif kind=='foreign-cleanup-entry':
  at=next(i for i,p in enumerate(rows) if p[0] in ('END_FINALLY','RERAISE'))
  jump=next(i for i,p in enumerate(rows) if p[0]=='JUMP_FORWARD');rows[jump][2]=at
 elif kind=='handler-jump-kind':
  at=next(i for i,p in enumerate(rows) if p[0]=='POP_EXCEPT');rows[at+1][0]='POP_JUMP_IF_FALSE'
 elif kind=='typed-next-header':
  at=next(i for i,p in enumerate(rows) if p[0] in ('POP_JUMP_IF_FALSE','JUMP_IF_NOT_EXC_MATCH'));rows[at][2]+=1
 elif kind=='typed-match':
  at=next(i for i,p in enumerate(rows) if p[0]=='COMPARE_OP' and p[1]==10);rows[at][1]=2
 elif kind=='return-permutation':
  at=next(i for i,p in enumerate(rows) if p[0]=='ROT_FOUR');rows[at][0]='ROT_THREE'
 elif kind=='implicit-value':
  assert rows[-2][0]=='LOAD_CONST';rows[-2][1]=len(c.co_consts)
  return with_child(root,'f',recode(c,rows,co_consts=c.co_consts+(917,)))
 elif kind in ('stack-high','stack-low'):
  return with_child(root,'f',changed(c,co_stacksize=c.co_stacksize+(1 if kind=='stack-high' else -1)))
 else:raise AssertionError(kind)
 return with_child(root,'f',recode(c,rows))
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',required=True,type=Path);p.add_argument('--work',required=True,type=Path);p.add_argument('--update-snapshots',action='store_true');a=p.parse_args()
 a.work.mkdir(parents=True,exist_ok=True);expected=HERE/'k50/expected'/('py3%d'%MINOR)
 if a.update_snapshots:expected.mkdir(parents=True,exist_ok=True)
 codes={};records=[]
 def check(name,c,positive):
  pyc=a.work/(name+'.pyc');out=a.work/(name+'.py');write_pyc(pyc,c);u=run(a.driver,pyc,out);v=verdict(c,u,out)
  assert v['status'] in ('verified','incomplete'),(name,u,v)
  assert not any(x['status']=='mismatch' for x in v['code_objects']),(name,u,v)
  if positive:assert u['complete'] and v['status']=='verified',(name,u,v)
  else:assert entry(u,'f')['outcome']=='fallback' and entry(u,'f')['reason'],(name,u,v)
  records.append(dict(case=name,kind='compiler control' if positive else 'hand-built bytecode',unit=u,comparison=v))
  return out
 for f in sorted((HERE/'k50/sources').glob('*.py')):
  c=compile(f.read_bytes(),f.name,'exec',dont_inherit=True,optimize=0);codes[f.stem]=c;out=check(f.stem,c,True);snap=expected/f.name
  if a.update_snapshots:snap.write_bytes(out.read_bytes())
  assert snap.read_bytes()==out.read_bytes(),('snapshot',f)
 mutations=[('bare_else',x) for x in ('header-pop','restore-pop','dead-cleanup','foreign-cleanup-entry','handler-jump-kind','stack-high','stack-low')]
 mutations += [('mixed_else','typed-next-header')]
 if MINOR<=8:mutations += [('mixed_else','typed-match')]
 mutations += [('bare_returns','implicit-value')]
 mutations += [('typed_returns',x) for x in ('dead-normal-restore','dead-normal-jump','foreign-dead-entry','terminal-false-entry')]
 mutations += [('typed_literal_returns','dead-normal-restore')]
 if MINOR>=8:mutations += [('mixed_returns','return-permutation'),('bare_literal_returns','restore-pop')]
 for fixture,kind in mutations:check(fixture+'-'+kind,mutate(codes[fixture],kind),False)
 pyc=a.work/'budget.pyc';out=a.work/'budget.py';write_pyc(pyc,codes['bare_else'])
 command=[str(a.driver),str(pyc),str(out),'8']
 proc=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
 assert proc.returncode==1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr,(proc.returncode,proc.stdout,proc.stderr)
 records.append(dict(case='budget-8',kind='resource bound',exit=proc.returncode,diagnostic=proc.stderr.decode('utf-8')))
 (a.work/'summary.json').write_text(json.dumps(dict(release='py3%d'%MINOR,cases=records),indent=2)+'\n')
 print('py3%d %d/%d compile-only K50 cases'%(MINOR,len(records),len(records)))
if __name__=='__main__':main()
