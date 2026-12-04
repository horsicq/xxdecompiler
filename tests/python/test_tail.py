# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Independent compile-only long-tail fixtures and exact source snapshots."""
import argparse
import json
from pathlib import Path
import sys
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_star import invoke, write

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--update-snapshots',action='store_true')
    p.add_argument('--explore',action='store_true')
    args=p.parse_args(); args.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2]; rows=[]
    for source in sorted((HERE/'tail/src').glob('*.py')):
        pyc=args.work/(source.stem+'.pyc'); output=pyc.with_suffix('.py')
        write(pyc,compile(source.read_bytes(),'<tail-'+source.stem+'>','exec',dont_inherit=True))
        rc,unit=invoke(args.driver,pyc,output)
        checked=oracle.compare_paths(pyc,output,unit=unit)
        print(source.stem,rc,checked['status'],flush=True)
        if args.explore:
            if rc or checked['status']!='verified': print([r['reason'] for r in unit['code_objects'] if r['reason']],checked.get('reason'),flush=True)
            continue
        if rc or checked['status']!='verified': raise AssertionError(str(unit)+' '+str(checked))
        snapshot=HERE/'tail/expected'/tag/source.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True,exist_ok=True); snapshot.write_bytes(output.read_bytes())
        elif not snapshot.exists() or snapshot.read_bytes()!=output.read_bytes(): raise AssertionError('snapshot differs: '+str(snapshot))
        rows.append(dict(path=source.name,objects=unit['structured'],complete=not rc))
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),rows=rows),indent=2)+'\n',encoding='utf-8')
    return 0
if __name__=='__main__': sys.exit(main())
