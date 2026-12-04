# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile/mutate/native/strict-comparison tests. Inputs and outputs are never executed."""
import argparse, importlib.util, json, marshal, opcode, subprocess, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--update-snapshots',action='store_true')
    p.add_argument('--observe',action='store_true')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    tag='py%d%d'%sys.version_info[:2];rows=[]
    def run(name,code,opt=0,refuse=None):
        pyc=a.work/(name+'.pyc');out=a.work/(name+'.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
        proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(out)],capture_output=True,timeout=60,
                            creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
        unit=json.loads(proc.stdout)
        compile(out.read_bytes(),name,'exec',dont_inherit=True,optimize=opt)
        result=oracle.compare_paths(pyc,out,flags=code.co_flags&0x1fe0000,unit=unit,optimize=opt)
        assert result['status'] in ('verified','incomplete'),(name,result)
        assert sum(o['status']=='verified' for o in result['code_objects'])==unit['structured'],(name,result,unit)
        assert not unit['failed'],(name,unit)
        if refuse and not a.observe:
            assert next(o for o in unit['code_objects'] if o['qualified_name']==refuse)['outcome']=='fallback',(name,unit)
        row=dict(name=name,unit=unit,comparison=result);rows.append(row)
        (a.work/(name+'.json')).write_text(json.dumps(row,indent=2)+'\n')
        return out,unit
    controls={}
    for source in sorted((HERE/'protected_loops/src').glob('*.py')):
        controls[source.stem]=compile(source.read_bytes(),source.name,'exec',dont_inherit=True,optimize=0)
        for opt in (0,1,2):
            code=compile(source.read_bytes(),source.name,'exec',dont_inherit=True,optimize=opt)
            out,unit=run(source.stem+'_opt'+str(opt),code,opt)
            if not a.observe:
                required=source.stem=='continuations' or sys.version_info[:2]>=(3,11)
                if required: assert unit['fallback']==0,(source,unit)
                if opt==0:
                    dest=HERE/'protected_loops/expected'/tag/source.name
                    if a.update_snapshots:
                        dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(out.read_bytes())
                    else: assert dest.read_bytes()==out.read_bytes(),(source,'snapshot')
    def edge(body):
        r=next(r for r in bytecode.decode(body) if r['name']=='JUMP_BACKWARD')
        size=r['end']-r['offset'];assert size in (2,4) and r['arg']<256
        raw=bytearray(body.co_code);raw[r['offset']]=opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']
        raw[r['offset']+1]=r['arg']-(size-2)//2
        for at in range(r['offset']+2,r['end'],2):raw[at:at+2]=bytes((opcode.opmap['NOP'],0))
        return body.replace(co_code=bytes(raw))
    if sys.version_info[:2]>=(3,11):
        for family,name in [('terminal_returns','first_result'),('continuations','until_empty')]:
            code=bytecode.rebuild(controls[family],name,edge)
            run(family+'_uninterruptible',code,refuse=name)
        def swap(body):
            r=next(r for r in bytecode.decode(body) if r['name']=='SWAP')
            raw=bytearray(body.co_code);raw[r['offset']+1]=3
            return body.replace(co_code=bytes(raw))
        run('bad_iterator_swap',bytecode.rebuild(controls['terminal_returns'],'first_result',swap),refuse='first_result')
        def table(body,kind):
            entries=bytecode.table_parse(body.co_exceptiontable)
            if kind=='depth':entries[0][3]=0
            elif kind=='lasti':entries[0][4]=1
            elif kind=='suffix':
                latch=next(r for r in bytecode.decode(body) if r['name']=='JUMP_BACKWARD')
                entries[0][1]=latch['offset']
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        for kind in ('depth','lasti'):
            run('bad_iterator_'+kind,bytecode.rebuild(controls['terminal_returns'],'first_result',lambda b:table(b,kind)),refuse='first_result')
        run('covered_normal_suffix',bytecode.rebuild(controls['continuations'],'until_empty',lambda b:table(b,'suffix')),refuse='until_empty')
    (a.work/'summary.json').write_text(json.dumps(dict(release=tag,rows=rows),indent=2)+'\n')
    print(tag,[(r['name'],r['comparison']['status'],r['unit']['structured'],r['unit']['fallback']) for r in rows])
if __name__=='__main__':main()
