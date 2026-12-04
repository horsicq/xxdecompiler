# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only table allocation and optimizer-history regression gate."""
import argparse,collections,dis,importlib.util,json,marshal,subprocess,sys,types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle

def write(path,code): path.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
def invoke(driver,pyc,output,budget=None):
 command=[str(driver),str(pyc),str(output)]+([] if budget is None else [str(budget)])
 proc=subprocess.run(command,capture_output=True,timeout=30)
 assert proc.returncode in (0,1,2),(proc.returncode,proc.stderr)
 return proc.returncode,json.loads(proc.stdout) if proc.stdout else None

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',type=Path,required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--explore',action='store_true');p.add_argument('--update-snapshots',action='store_true');a=p.parse_args()
 a.work.mkdir(parents=True,exist_ok=True);tag='py%d%d'%sys.version_info[:2];snapshots=HERE/'table_history/expected'/tag;rows=[];counts=collections.Counter()
 for path in sorted((HERE/'table_history/src').glob('*.py')) + sorted((HERE/'table_history/negative').glob('*.py')):
  negative=path.parent.name=='negative'
  name=('negative-' if negative else '')+path.name
  stem=Path(name).stem
  pyc=a.work/(stem+'.pyc');output=a.work/name;code=compile(path.read_bytes(),'table_history/'+path.name,'exec',dont_inherit=True,optimize=0);write(pyc,code)
  rc,unit=invoke(a.driver,pyc,output);assert unit is not None,path.name
  result=oracle.compare_paths(pyc,output,unit=unit)
  (a.work/(stem+'.unit.json')).write_text(json.dumps(unit,indent=2)+'\n',encoding='utf-8');(a.work/(stem+'.compare.json')).write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
  print(path.name,result['status'],[(o['qualified_name'],o['reason']) for o in unit['code_objects'] if o['reason']],flush=True)
  assert result['status'] in ('verified','incomplete'),(path.name,result)
  if path.name=='folded_statements.py':
   required=('discard_zero','discard_none','discard_string')+(('discard_positive',) if sys.version_info[:2] < (3,12) else ())
   assert all(next(o for o in unit['code_objects'] if o['qualified_name']==name)['outcome']=='structured' for name in required),(path.name,unit)
  if not a.explore and (not negative or (path.name=='containing_scope.py' and sys.version_info[:2] != (3,12))): assert rc==0 and unit['fallback']==0 and result['status']=='verified',(path.name,result)
  if a.update_snapshots:
   assert result['status'] in (('verified','incomplete') if negative else ('verified',))
   snapshots.mkdir(parents=True,exist_ok=True);(snapshots/name).write_bytes(output.read_bytes());(snapshots/(stem+'.json')).write_text(json.dumps([o['outcome'] for o in unit['code_objects']])+'\n',encoding='utf-8')
  elif not a.explore:
   assert (snapshots/name).read_bytes()==output.read_bytes(),('snapshot',path.name)
   assert json.loads((snapshots/(stem+'.json')).read_bytes())==[o['outcome'] for o in unit['code_objects']]
  counts[result['status']]+=1;counts['verified_objects']+=sum(o['status']=='verified' for o in result['code_objects']);rows.append(dict(name=name,negative=negative,unit=unit,comparison=result))
 # The retained-history cap is independently checked with code objects used
 # only as data. Exactly 32 conditions must reproduce all slots; 33 refuses.
 if sys.version_info[:2] < (3,12):
  base=compile('def capsule():\n return 17\n','<history-cap>','exec',dont_inherit=True)
  child=next(c for c in base.co_consts if isinstance(c,types.CodeType))
  load=next(i for i in dis.get_instructions(child) if i.opname=='LOAD_CONST')
  for count in (32,33):
   constants=(None,)+tuple(range(1001,1001+count))+(17,)
   raw=bytearray(child.co_code);raw[load.offset+1]=count+1
   patched=child.replace(co_code=bytes(raw),co_consts=constants)
   seed=base.replace(co_consts=tuple(patched if c is child else c for c in base.co_consts))
   pyc=a.work/('cap-%d.pyc'%count);output=pyc.with_suffix('.py');write(pyc,seed)
   rc,unit=invoke(a.driver,pyc,output)
   if count==32:
    result=oracle.compare_paths(pyc,output,unit=unit)
    assert rc==0 and result['status']=='verified',(count,unit,result)
    counts['history_cap_boundary_verified']+=1
   else:
    assert unit and unit['code_objects'][1]['outcome']=='fallback' and '32' in unit['code_objects'][1]['reason'],unit
    counts['history_cap_refusals']+=1
 if sys.version_info[:2] >= (3,12):
  base=compile('def altered():\n return 17 if True else 19\n','<docslot>','exec',dont_inherit=True)
  child=next(c for c in base.co_consts if isinstance(c,types.CodeType))
  patched=child.replace(co_consts=(99991,)+child.co_consts[1:])
  seed=base.replace(co_consts=tuple(patched if c is child else c for c in base.co_consts))
  pyc=a.work/'docslot.pyc';output=pyc.with_suffix('.py');write(pyc,seed)
  rc,unit=invoke(a.driver,pyc,output)
  assert unit and unit['code_objects'][1]['outcome']=='fallback' and 'docstring slot' in unit['code_objects'][1]['reason'],unit
  counts['docslot_refusals']+=1
 # Annotation slot ambiguity and impossible function placement must decline.
 ann=compile('x: int = 17\nif x:\n y: int = 19\n','<annotation-mutation>','exec',dont_inherit=True)
 duplicated=ann.replace(co_consts=tuple('x' if v=='y' else v for v in ann.co_consts))
 pyc=a.work/'duplicate-annotation.pyc';output=pyc.with_suffix('.py');write(pyc,duplicated)
 rc,unit=invoke(a.driver,pyc,output)
 assert unit and unit['code_objects'][0]['outcome']!='structured',unit
 counts['duplicate_annotation_refusals']+=1
 parent=compile('def misplaced():\n pass\n','<annotation-placement>','exec',dont_inherit=True)
 changes=dict(co_name='misplaced',co_flags=ann.co_flags|3)
 if hasattr(ann,'co_qualname'): changes['co_qualname']='misplaced'
 misplaced=ann.replace(**changes)
 write(pyc,parent.replace(co_consts=tuple(misplaced if isinstance(v,types.CodeType) else v for v in parent.co_consts)))
 rc,unit=invoke(a.driver,pyc,output)
 assert unit and unit['code_objects'][1]['outcome']!='structured',unit
 counts['annotation_scope_refusals']+=1
 seed=compile('def target(value):\n if value: return 17\n return 23\n','<budget>','exec',dont_inherit=True)
 pyc=a.work/'negative.pyc';output=a.work/'negative.py';write(pyc,seed);rc,unit=invoke(a.driver,pyc,output,1)
 assert rc!=0 and (unit is None or not unit['structured']),unit
 counts['budget_refusals']+=1
 child=next(c for c in seed.co_consts if isinstance(c,types.CodeType));extra=child.replace(co_consts=child.co_consts+(99991,));write(pyc,seed.replace(co_consts=tuple(extra if c is child else c for c in seed.co_consts)))
 rc,unit=invoke(a.driver,pyc,output);assert unit and unit['code_objects'][1]['outcome']!='structured',unit
 counts['unexplained_slot_refusals']+=1
 raw=bytearray(child.co_code);load=next(i for i in dis.get_instructions(child) if i.opname in ('LOAD_CONST','RETURN_CONST'));raw[load.offset+1]=255
 bad=child.replace(co_code=bytes(raw));write(pyc,seed.replace(co_consts=tuple(bad if c is child else c for c in seed.co_consts)))
 rc,unit=invoke(a.driver,pyc,output);assert rc!=0 and (unit is None or unit['code_objects'][1]['outcome']!='structured'),unit
 counts['malformed_refusals']+=1
 positive=next(r for r in rows if r['name']=='none_history.py')
 altered=a.work/'altered.py';altered.write_bytes((a.work/'none_history.py').read_bytes().replace(b'17',b'18'))
 result=oracle.compare_paths(a.work/'none_history.pyc',altered,unit=positive['unit'])
 if positive['unit']['fallback']==0: assert result['status']=='mismatch',result;counts['detected_mutations']+=1
 report=dict(interpreter=oracle.fingerprint(),counts=counts,rows=rows);(a.work/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(counts),flush=True)
if __name__=='__main__':main()
