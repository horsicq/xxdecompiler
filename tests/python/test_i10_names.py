# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 3.10 function/module name-spelling controls and refusals."""
import argparse
import dis
import importlib.util
import json
import marshal
import opcode
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle

p=argparse.ArgumentParser()
p.add_argument('--driver',required=True,type=Path)
p.add_argument('--work',required=True,type=Path)
a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
root=compile('''def f(report, key):
    value = report(key)
    del key
    return len(value)

class Marker:
    value = 3
''','<i10-names>','exec',dont_inherit=True,optimize=0)
slot=next(i for i,c in enumerate(root.co_consts) if type(c) is types.CodeType and c.co_name=='f')
code=root.co_consts[slot]
cases=[('control',root,False)]
for before,after in [('LOAD_GLOBAL','LOAD_NAME'),('STORE_FAST','STORE_NAME'),('DELETE_FAST','DELETE_NAME')]:
    inst=next(i for i in dis.get_instructions(code) if i.opname==before)
    raw=bytearray(code.co_code);raw[inst.offset]=opcode.opmap[after];raw[inst.offset+1]=0
    consts=list(root.co_consts);consts[slot]=code.replace(co_code=bytes(raw))
    cases.append((after,root.replace(co_consts=tuple(consts)),True))
rows=[]
for name,original,refusal in cases:
    pyc=a.work/(name+'.pyc');out=a.work/(name+'.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(original))
    proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(out)],capture_output=True,timeout=60,
                        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
    unit=json.loads(proc.stdout)
    result=oracle.compare_paths(pyc,out,unit=unit)
    assert result['status'] in ('verified','incomplete'),(name,result)
    body=next(o for o in unit['code_objects'] if o['qualified_name']=='f')
    if refusal:
        assert body['outcome']=='fallback' and body['reason'],(name,body)
    else:
        assert unit['complete'] and result['status']=='verified',(name,unit,result)
    rows.append(dict(case=name,unit=unit,comparison=result))
(a.work/'summary.json').write_text(json.dumps(rows,indent=2)+'\n')
print('3.10 name spelling: one verified module/function/class control, three refusals')
