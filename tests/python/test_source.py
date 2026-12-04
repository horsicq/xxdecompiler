# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""3.10-3.13 source snapshots, recursive oracle, limits and hostile bytecode.

Inputs and generated text are data. Only compile(), marshal and our tools run.
"""
import argparse
import collections
import dis
import importlib.util
import json
import marshal
import random
from pathlib import Path
import struct
import subprocess
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
from remnants_snapshots import snapshot_path

def required(relative):
    group,name=relative.parts
    return (group in ('assignments','calls','classes','statements','p3','p5','p6','p7','p8','p9','p9b','integration','cleanup','exceptions','comprehensions','generators','branches','loops') or
            group=='async' or
            group=='definitions' and name not in ('type_alias.pyc','type_parameters.pyc') or
            group=='expressions' and name!='arithmetic.pyc')

def invoke(driver,pyc,output,limit=None):
    command=[str(driver),str(pyc),str(output)]
    if limit is not None: command.append(str(limit))
    proc=subprocess.run(command,capture_output=True,text=True,timeout=30)
    if proc.returncode not in (0,1,2): raise AssertionError('driver crash: '+str(proc.returncode))
    return proc,json.loads(proc.stdout) if proc.stdout.startswith('{') else None

def write_pyc(path,code):
    path.write_bytes(importlib.util.MAGIC_NUMBER+struct.pack('<III',0,0,0)+marshal.dumps(code))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--update-snapshots',action='store_true')
    args=p.parse_args()
    if not (3,10)<=sys.version_info[:2]<=(3,13): p.error('requires matching CPython 3.10-3.13')
    args.work.mkdir(parents=True,exist_ok=True)
    release='py%d%d'%sys.version_info[:2]
    compiled=HERE/'fixtures/compiled'/release; snapshots=HERE/'fixtures/expected'/release
    rows=[]; counts=collections.Counter()
    for pyc in sorted(compiled.rglob('*.pyc')):
        rel=pyc.relative_to(compiled); output=args.work/rel.with_suffix('.py'); output.parent.mkdir(parents=True,exist_ok=True)
        proc,unit=invoke(args.driver,pyc,output)
        if unit is None: raise AssertionError(str(rel)+': '+proc.stderr)
        complete=proc.returncode==0
        if required(rel) and not complete: raise AssertionError(str(rel)+': required P3 fallback '+str(unit))
        if complete:
            comparison=oracle.compare_paths(pyc,output)
            if comparison['status']!='verified': raise AssertionError(str(rel)+': '+str(comparison))
            counts['verified']+=1
        else:
            compile(output.read_bytes(),str(rel),'exec',dont_inherit=True)
            if not all(e['reason'] for e in unit['code_objects'] if e['outcome'] != 'structured'): raise AssertionError('unnamed fallback')
            if unit['structured']:
                comparison=oracle.compare_paths(pyc,output,unit=unit)
                if comparison['status']!='incomplete': raise AssertionError(str(rel)+': '+str(comparison))
                counts['partial_verified_objects']+=sum(e['status']=='verified' for e in comparison['code_objects'])
            if unit['failed']: raise AssertionError('valid input failed')
            counts['fallback']+=1
        snapshot=snapshot_path(snapshots/rel.with_suffix('.py'))
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True,exist_ok=True); snapshot.write_bytes(output.read_bytes())
        elif not snapshot.exists() or snapshot.read_bytes()!=output.read_bytes():
            raise AssertionError('snapshot differs: '+str(rel))
        rows.append({'path':rel.as_posix(),'required':required(rel),'complete':complete,'objects':unit['structured']+unit['fallback']})
    # An erased byte-string expression leaves a NOP before the dedicated
    # assertion idiom. It is still straight-line P3 plus assertion recovery.
    history=args.work/'bytes-assert.pyc'; history_output=history.with_suffix('.py')
    write_pyc(history,compile('def probe(value):\n b"ignored bytes"\n assert value\n return value\n',
                              'compiler-history','exec',dont_inherit=True))
    proc,unit=invoke(args.driver,history,history_output)
    if proc.returncode or oracle.compare_paths(history,history_output)['status']!='verified':
        raise AssertionError('byte-string/assert compiler history '+str(unit))
    counts['compiler_history']+=1
    if sys.version_info[:2] == (3,12):
        # Use our own compiler output for mutations. Never load mutated bytecode
        # in an interpreter: only the C reader receives these .pyc files.
        base=compile('value=1\n','hostile','exec',dont_inherit=True)
        hostile={
            'nan':base.replace(co_consts=(float('nan'),None)),
            'frozenset_literal':base.replace(co_consts=(frozenset((1,2)),None)),
            'keyword_name':base.replace(co_names=('class',)),
            'unicode_name':base.replace(co_names=('\u212a',)),
            'unused_name':base.replace(co_names=('value','extra')),
            'unused_constant':base.replace(co_consts=(1,None,42)),
            'underflow':base.replace(co_code=bytes((1,0,121,1))),
            'bad_jump':base.replace(co_code=bytes((110,255,121,1))),
            'bad_exception':base.replace(co_exceptiontable=bytes((128,))),
            'copy_expansion':base.replace(co_code=bytes((100,0))+bytes((120,1))*30+bytes((102,31,83,0)),co_stacksize=31),
            'huge_stack':base.replace(co_stacksize=100000),
        }
        call=compile('value=f(1)\n','hostile-call','exec',dont_inherit=True)
        raw=bytearray(call.co_code)
        if raw[2]!=2: raise AssertionError('3.12 PUSH_NULL probe changed')
        raw[2:4]=bytes((100,0))
        hostile['unproven_implicit_call']=call.replace(co_code=bytes(raw))
        class_code=compile('class Probe:\n pass\n','hostile-class-pool','exec',dont_inherit=True)
        raw=bytearray(class_code.co_code)
        for instruction in dis.get_instructions(class_code):
            if instruction.opname=='LOAD_CONST' and instruction.arg in (0,1):
                raw[instruction.offset+1]=1-instruction.arg
        constants=list(class_code.co_consts)
        constants[0],constants[1]=constants[1],constants[0]
        hostile['class_name_pool_history']=class_code.replace(co_code=bytes(raw),co_consts=tuple(constants))
        for name,code in hostile.items():
            pyc=args.work/(name+'.pyc'); out=args.work/(name+'.py'); write_pyc(pyc,code)
            proc,unit=invoke(args.driver,pyc,out)
            if proc.returncode==0: raise AssertionError('hostile input labelled structured: '+name)
            counts['hostile']+=1
        truncated=args.work/'truncated.pyc'; truncated.write_bytes((compiled/'calls/positional.pyc').read_bytes()[:30])
        proc,_=invoke(args.driver,truncated,args.work/'truncated.py')
        if proc.returncode!=1: raise AssertionError('truncated input accepted')
        counts['hostile']+=1
        # Fixed seed, bounded mutation campaign. Mutated marshal is passed only
        # to the C parser, never to Python's marshal loader or code constructor.
        original=(compiled/'p3/assignments.pyc').read_bytes()
        rng=random.Random(0x4A33)
        for index in range(128):
            data=bytearray(original)
            offset=rng.randrange(16,len(data)); data[offset]^=1<<rng.randrange(8)
            pyc=args.work/('mutation-%03d.pyc'%index); out=pyc.with_suffix('.py')
            pyc.write_bytes(data)
            proc,unit=invoke(args.driver,pyc,out)
            if out.exists() and out.stat().st_size>16*1024*1024: raise AssertionError('mutation output cap')
            counts['mutations']+=1
        # Explicit work caps must terminate without publishing structured source.
        proc,unit=invoke(args.driver,compiled/'calls/positional.pyc',args.work/'limited.py',1)
        if proc.returncode==0: raise AssertionError('work cap ignored')
        counts['limits']+=1
        # An optimization level is not encoded in a pyc header. Check all three
        # levels with explicit oracle settings, without claiming to infer erased asserts.
        source='def check(x):\n "docs"\n assert x, "required"\n return __debug__\n'
        for level in (0,1,2):
            pyc=args.work/('opt%d.pyc'%level); out=pyc.with_suffix('.py')
            write_pyc(pyc,compile(source,'optimization','exec',dont_inherit=True,optimize=level))
            proc,unit=invoke(args.driver,pyc,out)
            if proc.returncode or oracle.compare_paths(pyc,out,optimize=level)['status']!='verified': raise AssertionError('optimization '+str(level))
            counts['optimization']+=1
    report={'interpreter':oracle.fingerprint(),'counts':dict(counts),'fixtures':rows}
    (args.work/'source-report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'counts':dict(counts),'required':sum(r['required'] for r in rows)}))
    return 0

if __name__=='__main__': sys.exit(main())
