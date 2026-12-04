# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only nested for guards must retain their continue/else boundary."""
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

SOURCE='''def nested_guard(values, candidates, choose, decide):
    for value in values:
        if choose(value):
            if value not in candidates:
                return 11
        elif decide(value):
            return 17
    return 23

def direct_guard(values, candidates):
    for value in values:
        if value not in candidates:
            return 11
    return 23

def safe(value):
    return value + 1
'''

# Shapes first reached when the table-order proof stopped masking them. A
# comparison chain with a terminal true suite needs its else suite, and a
# module handler whose break was inlined as RETURN None is not an empty suite.
# Each must verify strictly or stay a named fallback, never a mismatch.
EXPOSED={
    'chain_else_module':'''if alpha == beta == gamma == 0:
    result = 0.0
else:
    result = 1.5
''',
    'chain_pair_else_module':'''if alpha < beta < 3:
    result = 0.0
else:
    result = 1.5
''',
    'chain_else_function':'''def pick(alpha, beta, gamma):
    if alpha == beta == gamma == 0:
        result = 0.0
    else:
        result = 1.5
    return result
''',
    'chain_terminal_falloff':'''def item(values, index):
    if 0 <= index < len(values):
        return values[index]
''',
    'chain_terminal_raise':'''def shift(value, limit, build):
    if 0 < value <= limit:
        return build(value).normalize(limit)
    raise OverflowError('result out of range')
''',
    'handler_break_module':'''while 1:
    try:
        count = 10
    except KeyError:
        break
    count = size(label)
''',
    'handler_break_asserts':'''assert label != 1, 2
while 1:
    try:
        count = 10
    except KeyError:
        break
    count = size(label)
    assert not count, 3
    assert not count
''',
}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    args=p.parse_args();args.work.mkdir(parents=True,exist_ok=True)
    code=compile(SOURCE,'<integrated-guards>','exec',dont_inherit=True,optimize=0)
    pyc=args.work/'input.pyc';output=args.work/'output.py'
    pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
    proc=subprocess.run([str(args.driver.resolve()),str(pyc),str(output)],capture_output=True,timeout=60,
                        creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    assert proc.returncode in (0,2),(proc.returncode,proc.stderr)
    unit=json.loads(proc.stdout);result=oracle.compare_paths(pyc,output,unit=unit)
    assert result['status'] in ('verified','incomplete'),(unit,result)
    entries={o['qualified_name']:o for o in unit['code_objects']}
    assert len(entries)==4 and entries['safe']['outcome']=='structured',unit
    assert entries['direct_guard']['outcome']=='structured',unit
    assert unit['structured']==sum(o['status']=='verified' for o in result['code_objects']),(unit,result)
    if entries['nested_guard']['outcome']=='fallback':
        assert entries['nested_guard']['reason'],unit
    exposed={}
    for name,text in sorted(EXPOSED.items()):
        other=compile(text,'<'+name+'>','exec',dont_inherit=True,optimize=0)
        other_pyc=args.work/(name+'.pyc');other_output=args.work/(name+'.py')
        other_pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(other))
        proc=subprocess.run([str(args.driver.resolve()),str(other_pyc),str(other_output)],capture_output=True,timeout=60,
                            creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
        other_unit=json.loads(proc.stdout)
        assert other_unit['failed']==0,(name,other_unit)
        if other_unit['structured']:
            check=oracle.compare_paths(other_pyc,other_output,unit=other_unit)
            assert check['status'] in ('verified','incomplete'),(name,other_unit,check)
            assert other_unit['structured']==sum(o['status']=='verified' for o in check['code_objects']),(name,other_unit,check)
        else:
            compile(other_output.read_bytes(),'<'+name+'-output>','exec',dont_inherit=True,optimize=0)
        assert all(o['reason'] for o in other_unit['code_objects'] if o['outcome']=='fallback'),(name,other_unit)
        exposed[name]=[o['outcome'] for o in other_unit['code_objects']]
    report=dict(interpreter=oracle.fingerprint(),unit=unit,comparison=result,exposed=exposed)
    (args.work/'summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(nested_guard=entries['nested_guard']['outcome'],direct_guard='verified',safe='verified')))
    return 0

if __name__=='__main__':raise SystemExit(main())
