# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only publication after a parent declines a recovered implicit child."""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle

SOURCE='''def outer_list(items, flag):
    result = [value + 1 for value in items]
    try:
        action()
    finally:
        if flag: return result
    return result

def outer_set(items, flag):
    result = {value + 1 for value in items}
    try:
        action()
    finally:
        if flag: return result
    return result

def outer_dict(items, flag):
    result = {value: value + 1 for value in items}
    try:
        action()
    finally:
        if flag: return result
    return result
'''

# A module root that recovers and then declines while printing (today the
# nested format specification) must still publish its implicit child.
PRINT_DECLINE='''table = {key: value for key, value in pairs}
text = f'{value:{f"{width}"}}'
'''

def print_decline(args):
    root=compile(PRINT_DECLINE,'<integrated-print-decline>','exec',dont_inherit=True,optimize=0)
    pyc=args.work/'print-decline.pyc';output=args.work/'print-decline.py'
    pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(root))
    proc=subprocess.run([str(args.driver.resolve()),str(pyc),str(output)],capture_output=True,timeout=60,
                        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
    unit=json.loads(proc.stdout)
    assert not unit['failed'] and len(unit['code_objects'])==2,unit
    result=oracle.compare_paths(pyc,output,unit=unit)
    assert result['status'] in ('verified','incomplete'),(unit,result)
    assert unit['structured']==sum(o['status']=='verified' for o in result['code_objects']),(unit,result)
    child=unit['code_objects'][1]
    assert child['qualified_name'].endswith('<dictcomp>') and child['outcome']=='structured',unit
    if unit['code_objects'][0]['outcome']=='fallback':
        assert unit['code_objects'][0]['reason'],unit
        assert 'outer iterable is unknown' in output.read_text(encoding='utf-8'),unit
    return dict(unit=unit,comparison=result)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    assert sys.version_info[:2] in ((3,10),(3,11))
    root=compile(SOURCE,'<integrated-recovery>','exec',dont_inherit=True,optimize=0)
    pyc=args.work/'input.pyc';output=args.work/'output.py'
    pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(root))
    def invoke(path,budget=None):
        command=[str(args.driver.resolve()),str(pyc),str(path)]+([] if budget is None else [str(budget)])
        proc=subprocess.run(command,capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,1,2),(proc.returncode,proc.stderr)
        return json.loads(proc.stdout) if proc.stdout else None
    unit=invoke(output)
    assert unit and not unit['complete'] and not unit['failed'],unit
    result=oracle.compare_paths(pyc,output,unit=unit)
    assert result['status']=='incomplete',(unit,result)
    implicit=[i for i,o in enumerate(unit['code_objects']) if o['qualified_name'].endswith(('<listcomp>','<setcomp>','<dictcomp>'))]
    assert len(implicit)==3,unit
    assert all(unit['code_objects'][i]['outcome']=='structured' for i in implicit),unit
    assert all(o['outcome']=='fallback' for o in unit['code_objects'] if o['qualified_name'] in ('outer_list','outer_set','outer_dict')),unit
    paths={path:i for i,path in enumerate(oracle.comparison_outcomes(root,unit))}
    verified={paths[o['path']] for o in result['code_objects'] if o['status']=='verified'}
    assert set(implicit)<=verified,(unit,result)
    text=output.read_text(encoding='utf-8')
    assert text.count('outer iterable is unknown')==3,text
    assert ' + 1' in text,text
    altered=compile(text.replace(' + 1',' - 1',1),'<altered-child>','exec',dont_inherit=True)
    mutation=oracle.compare_objects(root,altered,oracle.comparison_outcomes(root,unit))
    assert mutation['status']=='mismatch',mutation
    limited=args.work/'limited.py';bounded=invoke(limited,1)
    assert bounded is None or not bounded['structured'],bounded
    if limited.exists():compile(limited.read_bytes(),'<limited>','exec',dont_inherit=True)
    report=dict(interpreter=oracle.fingerprint(),unit=unit,comparison=result,mutation=mutation,budget_refusals=1,
                print_decline=print_decline(args))
    (args.work/'summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(verified_implicit_children=len(implicit),opaque_parents=3,mutation_detected=1,budget_refusals=1)))
    return 0

if __name__=='__main__':raise SystemExit(main())
