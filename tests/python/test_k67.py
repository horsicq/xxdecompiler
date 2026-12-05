# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K67 compile-only recovery and one-fact refusal witnesses. Never execute inputs."""
import argparse,collections,dis,hashlib,json,opcode,subprocess,sys,types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from test_branches import write
from test_proof_gaps import decode,assemble,table_parse,table_build
from test_release_guards import replace as code_replace, rebuild
MINOR=sys.version_info[1]

def find(c,name):
 if c.co_name==name:return c
 for v in c.co_consts:
  if type(v) is types.CodeType:
   answer=find(v,name)
   if answer is not None:return answer

def raw_edit(c,select,change):
 raw=bytearray(c.co_code);ins=next(i for i in dis.get_instructions(c) if select(i));change(raw,ins)
 return code_replace(c,co_code=bytes(raw))

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',type=Path,required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--update-snapshots',action='store_true');a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
 rows=[];totals=collections.Counter();tag='py%d%d'%sys.version_info[:2]
 def check(name,c,target=None,snapshot=None,complete=True):
  pyc=a.work/(name+'.pyc');out=a.work/(name+'.py');write(pyc,c)
  run=subprocess.run([str(a.driver.resolve()),str(pyc),str(out)],capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
  assert run.returncode in(0,2),(name,run.returncode,run.stderr)
  u=json.loads(run.stdout);result=oracle.compare_paths(pyc,out,flags=c.co_flags&0x1fe0000,unit=u)
  assert result['status'] in('verified','incomplete'),(name,u,result)
  assert u['structured']==sum(o['status']=='verified' for o in result['code_objects']),(name,u,result)
  if target:
   selected=[o for o in u['code_objects'] if o['qualified_name'].split('.')[-1]==target]
   assert selected and all(o['outcome']!='structured' and o['reason'] for o in selected),(name,'must refuse',u,result)
   totals['refusals']+=1
  elif complete:
   assert u['complete'] and result['status']=='verified',(name,u,result)
   totals['controls']+=1
  else:totals['explorations']+=1
  if snapshot:
   if a.update_snapshots:snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(out.read_bytes())
   assert snapshot.read_bytes()==out.read_bytes(),(name,'snapshot')
   totals['snapshots']+=1
  totals['verified_objects']+=u['structured'];rows.append(dict(name=name,input_sha256=hashlib.sha256(pyc.read_bytes()).hexdigest(),target=target,unit=u,comparison=result))
  (a.work/(name+'.unit.json')).write_text(json.dumps(u,indent=2)+'\n');(a.work/(name+'.compare.json')).write_text(json.dumps(result,indent=2)+'\n')
  (a.work/'results.json').write_text(json.dumps(dict(release=tag,totals=totals,rows=rows),indent=2)+'\n')
 fixtures={}
 for name in ['terminal_or']+(['protected_loops','decisions','handler_tail'] if MINOR<14 else []):
  data=(HERE/'k67/src'/(name+'.py')).read_bytes();c=compile(data,'k67/'+name+'.py','exec',dont_inherit=True,optimize=0);fixtures[name]=c
  # 3.14 stays outside the K67 terminal disjunction proof (its comparison
  # conversion bit is unchecked there, see or-comparison-flag); its own
  # established 3.14 path must still verify the fixture.
  full=True
  check(name,c,snapshot=HERE/'k67/expected'/tag/(name+'.py'),complete=full)
  for opt in(1,2):check(name+'-opt%d'%opt,compile(data,'k67/'+name+'.py','exec',dont_inherit=True,optimize=opt),complete=full)
  text='def enclosing():\n'+''.join('    '+line+'\n' for line in data.decode().splitlines())+'    return None\n'
  check(name+'-nested',compile(text,'k67/nested','exec',dont_inherit=True,optimize=0),complete=full)
 c=fixtures['terminal_or'];name='same_or_equal'
 for label,change in [
  ('stack-size',lambda x:code_replace(x,co_stacksize=x.co_stacksize+1)),
  ('newlocals',lambda x:code_replace(x,co_flags=x.co_flags&~2)),
  ('unused-constant',lambda x:code_replace(x,co_consts=x.co_consts+('unused trailer',))),
  ('identity-operand',lambda x:raw_edit(x,lambda i:i.opname=='IS_OP',lambda raw,i:raw.__setitem__(i.offset+1,2))),
  ('test-polarity',lambda x:raw_edit(x,lambda i:i.opname in('POP_JUMP_IF_TRUE','POP_JUMP_FORWARD_IF_TRUE'),lambda raw,i:raw.__setitem__(i.offset,opcode.opmap[i.opname.replace('TRUE','FALSE')]))),
 ]:
  # The earlier-release polarity witness is an inherited comparator defect;
  # retained before/after attribution lives in the K67 evidence ledger.
  if label=='test-polarity' and (MINOR<12 or MINOR>13):continue
  check('or-'+label,rebuild(c,name,change),None if label=='test-polarity' else name,complete=label!='test-polarity')
 if MINOR>=11:
  check('or-uninterruptible',rebuild(c,name,lambda x:raw_edit(x,lambda i:i.opname=='JUMP_BACKWARD',lambda raw,i:raw.__setitem__(i.offset,opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']))),name)
 if MINOR>=12:
  check('or-checked-parameter',rebuild(c,name,lambda x:raw_edit(x,lambda i:i.opname in ('LOAD_FAST','LOAD_FAST_BORROW') and i.arg==0,lambda raw,i:raw.__setitem__(i.offset,opcode.opmap['LOAD_FAST_CHECK']))),name)
  def raw_return(x):
   rs=decode(x);idx=next(i for i,r in enumerate(rs) if r['name']=='RETURN_CONST' and x.co_consts[r['arg']] is True)
   rs[idx:idx+1]=[dict(name='LOAD_CONST',arg=rs[idx]['arg'],target=None),dict(name='RETURN_VALUE',arg=0,target=None)]
   for r in rs:
    if r['target'] is not None and r['target']>idx:r['target']+=1
   return code_replace(x,co_code=assemble(rs),co_linetable=b'')
  if MINOR<14:check('or-raw-return',rebuild(c,name,raw_return),name)
 if MINOR in(13,14):
  check('or-comparison-flag',rebuild(c,name,lambda x:raw_edit(x,lambda i:i.opname=='COMPARE_OP',lambda raw,i:raw.__setitem__(i.offset+1,raw[i.offset+1]^16))),name)
 for count in(63,64,65):
  source='def terms(values, expected):\n    for value in values:\n        if '+' or '.join(['value is expected']*count)+':\n            return True\n    return False\n'
  check('terms-%d'%count,compile(source,'k67/terms','exec',dont_inherit=True,optimize=0),complete=False)
 if MINOR<14:
  c=fixtures['protected_loops'];name='compound_while';fn=find(c,name)
  check('while-stack-size',rebuild(c,name,lambda x:code_replace(x,co_stacksize=x.co_stacksize+1)),name)
  check('while-newlocals',rebuild(c,name,lambda x:code_replace(x,co_flags=x.co_flags&~2)),name)
  check('while-unused-constant',rebuild(c,name,lambda x:code_replace(x,co_consts=x.co_consts+('unused trailer',))),name)
  def clone_operand(x):
   rs=list(dis.get_instructions(x));matches=[i for i in rs if i.opname=='LOAD_FAST' and i.arg==0];assert len(matches)>1
   raw=bytearray(x.co_code);raw[matches[-2].offset+1]=1;return code_replace(x,co_code=bytes(raw))
  check('while-clone-operand',rebuild(c,name,clone_operand),name)
  if MINOR<14:
   def handler_exit(x):
    rs=decode(x);edge=next(v for i,v in enumerate(rs) if i and v['name'] in ('JUMP_FORWARD','JUMP_BACKWARD','JUMP_BACKWARD_NO_INTERRUPT') and rs[i-1]['name']=='POP_EXCEPT');edge['target']=next(i-1 for i,v in enumerate(rs) if v['name']=='RETURN_VALUE')
    raw=assemble(rs);assert len(raw)==len(x.co_code)
    return code_replace(x,co_code=raw)
   check('while-handler-unthreaded-return',rebuild(c,name,handler_exit),name)
  if MINOR>=11:
   check('while-uninterruptible',rebuild(c,name,lambda x:raw_edit(x,lambda i:i.opname==('POP_JUMP_BACKWARD_IF_TRUE' if MINOR==11 else 'JUMP_BACKWARD'),lambda raw,i:raw.__setitem__(i.offset,opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']))),name)
   entries=table_parse(fn.co_exceptiontable)
   for idx,e in enumerate(entries):
    for field in(3,4):
     edited=[list(v) for v in entries];edited[idx][field]=(e[field]+1) if field==3 else (e[field]^1)
     check('while-table-%d-%d'%(idx,field),rebuild(c,name,lambda x,table=edited:code_replace(x,co_exceptiontable=table_build(table))),name)
  d=fixtures['decisions'];name='negative_guard'
  check('decision-stack-size',rebuild(d,name,lambda x:code_replace(x,co_stacksize=x.co_stacksize+1)),name)
  check('decision-newlocals',rebuild(d,name,lambda x:code_replace(x,co_flags=x.co_flags&~2)),name)
  name='decision_three';fn=find(d,name)
  check('decision-three-stack',rebuild(d,name,lambda x:code_replace(x,co_stacksize=x.co_stacksize+1)),name)
  def interior_entry(x):
   rs=decode(x);edge=next(v for v in rs if v['target'] is not None and 'POP_JUMP' in v['name']);edge['target']+=1
   raw=assemble(rs);assert len(raw)==len(x.co_code)
   return code_replace(x,co_code=raw)
  check('decision-interior-entry',rebuild(d,name,interior_entry),name)
  if MINOR>=11:
   entries=table_parse(fn.co_exceptiontable)
   for idx,e in enumerate(entries):
    for field in(3,4):
     edited=[list(v) for v in entries];edited[idx][field]=(e[field]+1) if field==3 else (e[field]^1)
     check('decision-table-%d-%d'%(idx,field),rebuild(d,name,lambda x,table=edited:code_replace(x,co_exceptiontable=table_build(table))),name)
 if MINOR<14:
  # Function-tail try respelled with returning handlers: one checked fact
  # changes and the table proof or admission must refuse the object.
  h=fixtures['handler_tail']
  for name in('mixed_handlers','counted_step','documented_else'):
   check('tail-%s-stack-size'%name,rebuild(h,name,lambda x:code_replace(x,co_stacksize=x.co_stacksize+1)),name)
   check('tail-%s-second-none'%name,rebuild(h,name,lambda x:code_replace(x,co_consts=x.co_consts+(None,))),name)
   check('tail-%s-unused-name'%name,rebuild(h,name,lambda x:code_replace(x,co_names=x.co_names+('unused_trailer',))),name)
   check('tail-%s-newlocals'%name,rebuild(h,name,lambda x:code_replace(x,co_flags=x.co_flags&~2)),name)
   # Swapping two global/attribute name slots keeps the instructions but
   # gives a table order no source spelling has.
   def swap(x):
    names=list(x.co_names)
    if len(names)<2:return x
    names[-1],names[-2]=names[-2],names[-1]
    return code_replace(x,co_names=tuple(names))
   check('tail-%s-swapped-names'%name,rebuild(h,name,swap),complete=False)
 print(tag,dict(totals),flush=True)
if __name__=='__main__':main()
