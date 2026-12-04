# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only expression/creation/comprehension shape regression gate."""
import argparse, dis, importlib.util, json, marshal, subprocess, sys, types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle

def write(path,code):path.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
def invoke(driver,pyc,out,budget=None):
 command=[str(driver.resolve()),str(pyc),str(out)]
 if budget is not None:command.append(str(budget))
 p=subprocess.run(command,capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
 assert p.returncode in (0,1,2),(p.returncode,p.stderr)
 return json.loads(p.stdout) if p.stdout else None

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',type=Path,required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--update-snapshots',action='store_true');p.add_argument('--explore',action='store_true');a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
 tag='py%d%d'%sys.version_info[:2];rows=[];errors=[]
 for src in sorted((HERE/'shapes/src').glob('*.py')):
  code=compile(src.read_bytes(),'shapes/'+src.name,'exec',dont_inherit=True,optimize=0)
  pyc=a.work/(src.stem+'.pyc');out=a.work/src.name;write(pyc,code);unit=invoke(a.driver,pyc,out)
  assert unit is not None,src.name
  result=oracle.compare_paths(pyc,out,unit=unit)
  if result['status'] not in ('verified','incomplete'):errors.append(dict(name=src.name,result=result))
  # Every fixture describes an admitted source shape, not a refusal snapshot.
  complete_required=src.name != 'rollback_class.py' and not (src.name=='bare_handler.py' and sys.version_info[:2]==(3,10)) and not (src.name=='loop_joins.py' and sys.version_info[:2]>(3,10))
  if src.name=='rollback_class.py':assert unit['code_objects'][1]['outcome']=='fallback' and unit['code_objects'][2]['outcome']=='structured',(src.name,unit)
  if src.name=='loop_joins.py':assert unit['code_objects'][1]['outcome']=='structured',(src.name,unit)
  if not a.explore and complete_required and result['status']!='verified':errors.append(dict(name=src.name,unit=unit,result=result))
  row=dict(name=src.name,unit=unit,comparison=result);rows.append(row)
  (a.work/(src.stem+'.json')).write_text(json.dumps(row,indent=2)+'\n')
  snapshot=HERE/'shapes/expected'/tag/src.name
  if a.update_snapshots:
   assert result['status'] in ('verified','incomplete') and (not complete_required or result['status']=='verified'),(src.name,row)
   snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(out.read_bytes())
  elif not a.explore:assert snapshot.read_bytes()==out.read_bytes(),('snapshot',src.name)
  print(src.name,result['status'],unit['structured'],unit['fallback'],result.get('reason'),flush=True)
 # Low work and output bounds must retain a diagnostic and no unsupported credit.
 code=compile('def budget(value):\n    assert value is not None\n    return value\n','budget','exec',dont_inherit=True);pyc=a.work/'budget.pyc';out=pyc.with_suffix('.py');write(pyc,code);unit=invoke(a.driver,pyc,out,1)
 assert unit is None or not unit['structured'],unit
 # Corrupt only the class prologue's __module__ store in our own bytecode.
 code=compile('import shape_helpers as helper\nclass Broken:\n    def make(self):\n        return helper.create()\n','malformed-class','exec',dont_inherit=True)
 child=next(c for c in code.co_consts if isinstance(c,types.CodeType));names=list(child.co_names);names[names.index('__module__')]='ordinary';child=child.replace(co_names=tuple(names));code=code.replace(co_consts=tuple(child if isinstance(c,types.CodeType) else c for c in code.co_consts));pyc=a.work/'bad-class.pyc';out=pyc.with_suffix('.py');write(pyc,code);unit=invoke(a.driver,pyc,out)
 assert unit and unit['code_objects'][1]['outcome']=='fallback',unit
 comparison=oracle.compare_paths(pyc,out,unit=unit)
 assert comparison['status']=='incomplete' and comparison['code_objects'][-1]['status']=='verified',(unit,comparison)
 # Preserve every anonymous ordinal when the first body cannot print.
 code=compile('pass\npass\nfirst = lambda value: (-0j, value)\nsecond = lambda value: value + 1\nclass Following:\n    value = 16381\n','opaque-lambdas','exec',dont_inherit=True)
 nops=[op.offset for op in dis.get_instructions(code) if op.opname=='NOP']
 assert len(nops)>=2,nops
 raw=bytearray(code.co_code);raw[nops[0]]=dis.opmap['LOAD_ASSERTION_ERROR'];raw[nops[1]]=dis.opmap['POP_TOP']
 code=code.replace(co_code=bytes(raw))
 pyc=a.work/'opaque-lambdas.pyc';out=pyc.with_suffix('.py');write(pyc,code);unit=invoke(a.driver,pyc,out)
 comparison=oracle.compare_paths(pyc,out,unit=unit)
 assert comparison['status']=='incomplete' and unit['code_objects'][0]['outcome']=='fallback',(unit,comparison)
 assert unit['code_objects'][1]['outcome']=='fallback' and unit['code_objects'][2]['outcome']=='structured',(unit,comparison)
 assert comparison['code_objects'][2]['status']=='verified' and comparison['code_objects'][3]['status']=='verified',(unit,comparison)
 snapshot=HERE/'shapes/expected'/tag/'opaque_lambdas.py'
 if a.update_snapshots:snapshot.parent.mkdir(parents=True,exist_ok=True);snapshot.write_bytes(out.read_bytes())
 elif not a.explore:assert snapshot.read_bytes()==out.read_bytes()
 result=dict(interpreter=oracle.fingerprint(),rows=rows,errors=errors,budget_refusals=1,malformed_refusals=1,opaque_lambdas=dict(unit=unit,comparison=comparison))
 (a.work/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
 for err in errors:print('ERROR',json.dumps(err),flush=True)
 return int(bool(errors))
if __name__=='__main__':raise SystemExit(main())
