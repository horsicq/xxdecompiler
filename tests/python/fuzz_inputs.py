# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Fixed-seed, time-bounded parser/source mutations. Mutations are data only."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import random
import subprocess
import sys
import time
sys.path.insert(0,str(Path(__file__).resolve().parent))
import test_archives


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--console',required=True,type=Path)
    p.add_argument('--archive-driver',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--seconds',type=float,default=60)
    p.add_argument('--cases',type=int,default=4096)
    args=p.parse_args()
    if not 0<args.seconds<=600 or not 1<=args.cases<=65536:p.error('positive bounded seconds/cases required')
    args.console=args.console.resolve();args.archive_driver=args.archive_driver.resolve();args.work=args.work.resolve()
    args.work.mkdir(parents=True,exist_ok=True)
    values=test_archives.fixtures(args.work/'seeds')
    seeds=[(name,data) for name,data in values.items() if name not in ('bare.bin','empty.zip','legacy.pkg')]
    fixture_root=Path(__file__).resolve().parent/'fixtures/compiled'
    for release in ('py310','py311','py312','py313'):
        for relative in ('expressions/literals.pyc','definitions/closure.pyc','loops/for.pyc','exceptions/except.pyc','p3/large_dict.pyc'):
            path=fixture_root/release/relative
            if path.exists():seeds.append((release+'-'+path.name,path.read_bytes()))
    rng=random.Random(0x4a3946555a5a)
    started=time.monotonic();deadline=started+args.seconds;rows=[];counts=collections.Counter();failures=[]
    for i in range(args.cases):
        remaining=deadline-time.monotonic()
        if remaining<3:break
        name,original=seeds[i%len(seeds)]
        data=bytearray(original)
        mode=('identity','bit_flip','truncate','count_inflation')[(i//len(seeds))%4]
        if mode=='bit_flip':
            for _ in range(1+i%3):data[rng.randrange(len(data))]^=1<<rng.randrange(8)
        elif mode=='truncate':data=data[:rng.randrange(len(data))]
        elif mode=='count_inflation':
            if len(data)>=4:
                at=rng.randrange(len(data)-3);data[at:at+4]=rng.choice((b'\xff'*4,b'\xff\xff\xff\x7f',b'\0\0\0\x40'))
        archive=Path(name).suffix in ('.zip','.whl','.egg','.pkg','.pyz')
        path=args.work/('mutation'+(Path(name).suffix if archive else '.pyc'))
        path.write_bytes(data)
        command=[str(args.archive_driver),str(path),str(args.work/'mutation.py')] if archive else [str(args.console),str(path),'--report']
        case_start=time.monotonic()
        try:
            proc=subprocess.run(command,capture_output=True,timeout=min(3,remaining),creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
            rc=proc.returncode
            if rc not in (0,1,2):failures.append({'case':i,'kind':'crash','returncode':rc})
            counts[str(rc)]+=1
        except subprocess.TimeoutExpired:
            rc='timeout';counts[rc]+=1;failures.append({'case':i,'kind':'timeout'})
        rows.append({'case':i,'seed':name,'mutation':mode,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),
                     'returncode':rc,'seconds':round(time.monotonic()-case_start,6)})
        if failures:
            (args.work/('failure-'+str(i)+path.suffix)).write_bytes(data)
            break
    result={'seed':'0x4a3946555a5a','time_limit_seconds':args.seconds,'elapsed_seconds':round(time.monotonic()-started,6),
            'cases':len(rows),'seed_files':len(seeds),'crashes':sum(r['kind']=='crash' for r in failures),
            'timeouts':sum(r['kind']=='timeout' for r in failures),'returns':dict(counts),'failures':failures,'results':rows}
    (args.work/'fuzz.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='results'}))
    return int(bool(failures))


if __name__=='__main__':raise SystemExit(main())
