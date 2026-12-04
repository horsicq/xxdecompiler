# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Regenerate native snapshots and audit all finished-lane verification credits.

Run with the matching interpreter. Specimens and generated sources are data:
they are compiled, never imported or executed. Inline synthetic presentations
remain owned by their existing fixture writers.
"""
import argparse
import concurrent.futures
import hashlib
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent
LANE=next(p for p in HERE.parents if (p/'qt5/_mylibs/xxdecompiler').is_dir())
sys.path.insert(0,str(HERE))
import compare_code as oracle

JOBS=('I1','K12','K13','K14','K15','K16','K17','K19','K21','I2','K18','K20','K22','K23','K24','K25','K26','K28','I3','K27','K29','K30','K31','K32','K33','K34','K35','I4','I4fix','K36','K37','K38','K39','K40','K41','K42','K43','I5','K44','K45','K46','K47','K48','K49','I6','K50','K51','K52','K53','K54','K55')

JOBS += ('I7', 'I7r', 'K56', 'K57', 'K58', 'K59', 'K60', 'K61', 'K62')

def sha(data): return hashlib.sha256(data).hexdigest()

def registries():
    result=[]
    for name in ('remnants','protected'):
        path=HERE/name/'compat.json'
        result.append((path,json.loads(path.read_text(encoding='utf-8')),name))
    for path in sorted((HERE/'table_history').glob('compat-py*.json')):
        result.append((path,json.loads(path.read_text(encoding='utf-8')),'table_history'))
    path=HERE/'legacy_cleanup_k39/protocol_snapshots.json'
    if path.exists():result.append((path,json.loads(path.read_text(encoding='utf-8')),'legacy_cleanup_k39'))
    return result

def aliases():
    result={}
    for _,document,family in registries():
        entries=document.get('entries',document)
        for original,row in entries.items():
            if family=='remnants': target='remnants/compat/'+row['snapshot']
            elif family=='protected': target=row['snapshot']
            elif family=='legacy_cleanup_k39': target=row['replacement']
            else: target='table_history/'+row['replacement']
            result.setdefault(original,[]).append(target)
    return result

def invoke(driver,pyc,output):
    proc=subprocess.run([str(driver.resolve()),str(pyc),str(output)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,
                        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    assert proc.returncode in (0,2),(driver,pyc,proc.returncode,proc.stderr)
    return json.loads(proc.stdout)

def comparison(pyc,source,unit,flags):
    if unit['structured']:
        return oracle.compare_paths(pyc,source,unit=unit,flags=flags)
    compile(source.read_bytes(),'<opaque-snapshot>','exec',dont_inherit=True,optimize=0)
    return dict(status='incomplete',code_objects=[])

def refresh(work):
    proofs={}
    for path in sorted(work.glob('py*/summary.json')):
        document=json.loads(path.read_text(encoding='utf-8'))
        assert not document['errors'],path
        for row in document['rows']:
            for name in row.get('targets',[row['path']]):proofs[name]=row
    assert proofs,'no regeneration proofs'
    for path,document,family in registries():
        for original,row in document.get('entries',document).items():
            if family=='remnants':replacement='remnants/compat/'+row['snapshot']
            elif family=='protected':replacement=row['snapshot']
            elif family=='legacy_cleanup_k39':replacement=row['replacement']
            else:replacement='table_history/'+row['replacement']
            row['original_sha256']=sha((HERE/original).read_bytes())
            row['replacement_sha256']=sha((HERE/replacement).read_bytes())
            proof=proofs.get(original,proofs.get(replacement))
            if proof:
                if family!='legacy_cleanup_k39':row['after_status' if family=='table_history' else 'status']=proof['comparison']['status']
                if 'after_outcomes' in row:row['after_outcomes']=[o['outcome'] for o in proof['unit']['code_objects']]
        path.write_text(json.dumps(document,indent=2)+'\n',encoding='utf-8')
    import make_manifest
    for name,root,own in [('fixtures',HERE/'fixtures',True),('upstream',HERE.parents[1]/'private_tests/python_upstream',False)]:
        document=make_manifest.inventory(root,own=own)
        (HERE/'manifests'/(name+'.json')).write_text(json.dumps(document,indent=2,sort_keys=True,ensure_ascii=True)+'\n',encoding='utf-8')
        print('manifest',name,len(document['files']),flush=True)
    path=HERE/'protocols/manifest.json';document=json.loads(path.read_text(encoding='utf-8'))
    for row in document['files']:
        data=(path.parent/row['path']).read_bytes();row.update(sha256=sha(data),size=len(data))
    path.write_text(json.dumps(document,indent=2)+'\n',encoding='utf-8')
    return 0

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--update-snapshots',action='store_true')
    p.add_argument('--refresh-manifests',action='store_true')
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    if args.refresh_manifests:return refresh(args.work)
    if args.driver is None:p.error('--driver is required for regeneration')
    tag='py%d%d'%sys.version_info[:2]
    links=aliases();cases=[];unmapped=[]
    pinned={key for _,document,family in registries() if family=='legacy_cleanup_k39'
            for key in document.get('entries',document)}
    for family in sorted(p for p in HERE.iterdir() if p.is_dir()):
        for original in sorted((family/'expected'/tag).rglob('*.py')):
            relative=original.relative_to(family/'expected'/tag)
            compiled=family/'compiled'/tag/relative.with_suffix('.pyc')
            source=next((folder/relative for folder in (family/'src',family/'fixtures',family/'sources',family/'inputs') if (folder/relative).exists()),None)
            if family.name=='table_history' and relative.name.startswith('negative-'):
                source=family/'negative'/relative.name[len('negative-'):]
            if not compiled.exists() and (source is None or not source.exists()):
                unmapped.append(original.relative_to(HERE).as_posix());continue
            cases.append((original,compiled if compiled.exists() else None,source))

    def run(pair):
        number,(original,compiled,source)=pair
        rel=original.relative_to(HERE).as_posix()
        folder=args.work/('%04d'%number);folder.mkdir(parents=True,exist_ok=True)
        row=dict(path=rel,changes=[],losses=[],references={})
        try:
            pyc=folder/'input.pyc'
            if compiled:
                data=compiled.read_bytes()
                assert data[:4]==importlib.util.MAGIC_NUMBER,(compiled,'matching magic')
            else:
                fixture_source=source.read_bytes()
                if rel.startswith('k61/expected/') and original.name=='coverage.py':
                    import test_k61
                    fixture_source=test_k61.fixture_source()
                code=compile(fixture_source,rel,'exec',dont_inherit=True,optimize=0)
                data=importlib.util.MAGIC_NUMBER+bytes(8 if sys.version_info[:2] < (3,7) else 12)+marshal.dumps(code)
            pyc.write_bytes(data);code=oracle.load_pyc(pyc);flags=code.co_flags & 0x1fe0000
            output=folder/'integrated.py';unit=invoke(args.driver,pyc,output)
            result=comparison(pyc,output,unit,flags)
            assert result['status'] in ('verified','incomplete'),result
            index={path:i for i,path in enumerate(oracle.comparison_outcomes(code,unit))}
            verified={index[o['path']] for o in result['code_objects'] if o['status']=='verified'}
            assert len(verified)==unit['structured'],(unit,result)
            targets=[rel];visited=set()
            for name in targets:
                if name in visited: continue
                visited.add(name)
                targets.extend(x for x in links.get(name,[]) if x not in visited and x not in targets)
            if rel in pinned:visited.discard(rel)  # K39 keeps its historical diagnostic snapshots.
            changed=[name for name in visited if (HERE/name).read_bytes()!=output.read_bytes()]
            row['targets']=sorted(visited)
            for job in JOBS:
                prior=LANE.parents[1]/'lanes'/job
                snapshot=prior/'qt5/_mylibs/xxdecompiler/tests/python'/rel
                driver=prior/'build/lib/xxdecompiler_python_source_driver.exe'
                if not snapshot.exists() or not driver.exists():continue
                # Identical presentations have the same compile proof. Changes
                # are audited against the lane's native publication outcomes.
                if snapshot.read_bytes()==output.read_bytes():continue
                old_output=folder/(job+'.py');old_unit=invoke(driver,pyc,old_output)
                old_result=comparison(pyc,old_output,old_unit,flags)
                old_index={path:i for i,path in enumerate(oracle.comparison_outcomes(code,old_unit))}
                old_verified={old_index[o['path']] for o in old_result['code_objects'] if o['status']=='verified'}
                assert len(unit['code_objects'])==len(old_unit['code_objects'])
                assert [o['qualified_name'] for o in unit['code_objects']]==[o['qualified_name'] for o in old_unit['code_objects']]
                lost=sorted(old_verified-verified)
                row['losses'].extend(dict(lane=job,index=i,reason=unit['code_objects'][i]['reason']) for i in lost)
                if old_result['status']=='verified' and result['status']!='verified':row['losses'].append(dict(lane=job,index='module'))
                row['references'][job]=dict(verified=len(old_verified),gains=sorted(verified-old_verified),losses=lost,
                                             driver_sha256=sha(driver.read_bytes()))
            assert not row['losses'],row['losses']
            row.update(unit=unit,comparison=result,input_sha256=sha(data),source_sha256=sha(output.read_bytes()),verified_indices=sorted(verified))
            for name in sorted(visited):
                target=HERE/name
                assert HERE.resolve() in target.resolve().parents,name
                if name in changed:
                    row['changes'].append(dict(path=name,before_sha256=sha(target.read_bytes()),after_sha256=sha(output.read_bytes())))
                if args.update_snapshots:
                    target.write_bytes(output.read_bytes())
                    outcomes=target.with_suffix('.json')
                    if outcomes.exists():
                        value=json.loads(outcomes.read_text(encoding='utf-8'))
                        if isinstance(value,list) and all(x in ('structured','fallback','failed') for x in value):
                            outcomes.write_text(json.dumps([o['outcome'] for o in unit['code_objects']])+'\n',encoding='utf-8')
        except Exception as exc:
            row['error']=repr(exc)
        (folder/'proof.json').write_text(json.dumps(row,indent=2)+'\n',encoding='utf-8')
        return row

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows=list(pool.map(run,enumerate(cases)))
    errors=[r for r in rows if 'error' in r]
    summary=dict(interpreter=oracle.fingerprint(),checked=len(rows),unmapped=unmapped,
                 changed=sum(len(r['changes']) for r in rows),errors=errors,rows=rows)
    (args.work/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
    print(tag,'checked',len(rows),'changed',summary['changed'],'errors',len(errors),'inline-owned',len(unmapped),flush=True)
    for row in errors:print(row['path'],row['error'],flush=True)
    return int(bool(errors))

if __name__=='__main__':raise SystemExit(main())
