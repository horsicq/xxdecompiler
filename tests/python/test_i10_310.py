# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only replay of every accepted mismatch in I10's 3.10 R6 bank."""
import argparse
import collections
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE/'r6'))
import edits as E
import blockedit as B
import compare_code as oracle

p=argparse.ArgumentParser()
p.add_argument('--driver',required=True,type=Path)
p.add_argument('--work',required=True,type=Path)
a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
seeds={p.stem:p for k in (63,64,65) for p in (HERE/('k%d/sources'%k)).glob('*.py')}
seeds['wave8']=HERE/'r6/src/wave8.py'
cases=json.loads((HERE/'r6/i10_310_cases.json').read_text())
assert len(cases)==291
rows=[];bad=[]
for index,case in enumerate(cases):
    work=a.work/('%04d'%index);work.mkdir(exist_ok=True)
    record=dict(case=case)
    try:
        seed=seeds[case['seed']]
        if case['mode']=='fn':
            text=dict(B.functions(seed))[case['function']]
            control,status=E.run_batch(a.driver.resolve(),work,'control',case['function'],text,[('none',)])
            assert status=='compiled' and len(control)==1,(status,control)
            assert control[0]['status'] in ('verified','partial','fallback'),control[0]
            result,status=E.run_batch(a.driver.resolve(),work,'witness',case['function'],text,[case['mutation']])
            assert len(result)==1,result
            record.update(control=control[0],result=result[0],status=result[0]['status'])
            assert result[0]['status'] in ('fallback','partial','unit_refused'),result[0]
            if result[0]['status']=='unit_refused':
                assert result[0]['rc']==1,result[0]  # E verifies the named unit diagnostic.
            else:
                assert status=='compiled' and result[0].get('reason'),(status,result[0])
        else:
            original=B.module(seed.read_text(encoding='utf-8'),seed.name)
            for name,code in [('control',original),('edited',E.apply(original,case['mutation']))]:
                assert code is not None,case
                pyc=work/(name+'.pyc');out=work/(name+'.py')
                pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
                proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(out)],capture_output=True,timeout=60,
                                    creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                if proc.returncode==1:
                    assert name=='edited' and proc.stderr.startswith(b'unit:'),(name,proc.stderr)
                    result=dict(status='unit_refused',reason=proc.stderr.decode('utf-8','replace'))
                else:
                    assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
                    unit=json.loads(proc.stdout)
                    result=oracle.compare_paths(pyc,out,unit=unit)
                    assert result['status'] in ('verified','incomplete'),(name,result)
                    if name=='edited':
                        assert not unit['complete'] and any(o['outcome']=='fallback' and o['reason'] for o in unit['code_objects']),unit
                record[name]=result
            record['status']='refused'
    except Exception as exc:
        record['error']=repr(exc);bad.append(record)
    rows.append(record)
summary=dict(cases=len(rows),failures=len(bad),counts=dict(collections.Counter(r.get('status','error') for r in rows)),rows=rows)
(a.work/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print('I10 3.10 witnesses',len(rows),'failures',len(bad),'counts',summary['counts'])
for r in bad[:5]:print('BAD',r['case'],r['error'])
assert not bad, '%d retained 3.10 witnesses were not refused; see summary.json'%len(bad)
