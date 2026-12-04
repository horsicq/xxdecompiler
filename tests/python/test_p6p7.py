# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only exception/comprehension oracle and exact machinery mutations."""
import argparse
import collections
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import struct
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

def invoke(driver, pyc, source):
    proc = subprocess.run([str(driver), str(pyc), str(source)], capture_output=True, text=True, timeout=30)
    if proc.returncode not in (0, 1, 2): raise AssertionError('native crash: '+str(proc.returncode))
    return proc.returncode, json.loads(proc.stdout)

def write(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER+struct.pack('<III',0,0,0)+marshal.dumps(code))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--explore',action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True,exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []
    for group in ('p6','p7','exceptions','comprehensions','classes'):
        for pyc in sorted((HERE/'fixtures/compiled'/tag/group).glob('*.pyc')):
            out = args.work/(group+'-'+pyc.stem+'.py')
            exitcode,unit = invoke(args.driver,pyc,out)
            comparison = oracle.compare_paths(pyc,out,unit=unit)
            rows.append(dict(path=group+'/'+pyc.name,exit=exitcode,unit=unit,comparison=comparison))
            print(group+'/'+pyc.name,exitcode,comparison['status'],[x['reason'] for x in unit['code_objects'] if x['reason']],flush=True)
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),rows=rows),indent=2)+'\n',encoding='utf-8')
    bad = [r for r in rows if r['exit'] or r['comparison']['status'] != 'verified']
    if bad and not args.explore: raise AssertionError('required P6/P7 fixtures refused or differ: '+str([r['path'] for r in bad]))
    if any(r['comparison']['status'] in ('mismatch','does_not_compile','invalid_input') for r in rows): return 1
    checks = collections.Counter()
    # Mutate our own code objects as data. No mutated code is executed, imported
    # or passed to the oracle's marshal reader.
    base = compile('def guard(value):\n try:\n  return use(value)\n except ValueError as error:\n  return report(error)\n', '<handler-mutation>', 'exec', dont_inherit=True)
    child = next(x for x in base.co_consts if isinstance(x,types.CodeType))
    mutations = []
    delete = next(i for i in dis.get_instructions(child) if i.opname == 'DELETE_FAST')
    data = bytearray(child.co_code); data[delete.offset] = dis.opmap['NOP']; data[delete.offset+1] = 0
    mutations.append(('missing_alias_delete',child.replace(co_code=bytes(data))))
    if sys.version_info >= (3,11):
        mutations.append(('truncated_exception_entry',child.replace(co_exceptiontable=b'\x80')))
        compbase = compile('def build(values):\n return [x for x in values]\n','<restoration-mutation>','exec',dont_inherit=True)
        comp = next(x for x in compbase.co_consts if isinstance(x,types.CodeType))
        if sys.version_info >= (3,12):
            restore = [i for i in dis.get_instructions(comp) if i.opname == 'STORE_FAST'][-1]
            raw = bytearray(comp.co_code); raw[restore.offset+1] = 0
            changed = comp.replace(co_code=bytes(raw))
            parent = compbase.replace(co_consts=tuple(changed if x is comp else x for x in compbase.co_consts))
            pyc=args.work/'bad_restore.pyc'; out=pyc.with_suffix('.py'); write(pyc,parent)
            rc,_ = invoke(args.driver,pyc,out)
            if not rc: raise AssertionError('unproven local restoration labelled structured')
            checks['refused_mutations']+=1
    for name,changed in mutations:
        parent = base.replace(co_consts=tuple(changed if x is child else x for x in base.co_consts))
        pyc=args.work/(name+'.pyc'); out=pyc.with_suffix('.py'); write(pyc,parent)
        rc,_ = invoke(args.driver,pyc,out)
        if not rc: raise AssertionError('unproven handler machinery labelled structured: '+name)
        checks['refused_mutations']+=1
    later = {
        'finally': ('def f():\n try:\n  use()\n finally:\n  cleanup()\n','P8'),
        'with': ('def f(manager):\n with manager:\n  use()\n','P8'),
    }
    for name,(text,reason) in later.items():
        pyc=args.work/(name+'.pyc'); out=pyc.with_suffix('.py')
        write(pyc,compile(text,'<later-'+name+'>','exec',dont_inherit=True))
        rc,unit=invoke(args.driver,pyc,out)
        if rc or oracle.compare_paths(pyc,out)['status'] != 'verified':
            raise AssertionError('cleanup integration did not verify '+name+': '+str(unit))
        checks['verified_cleanup_integration']+=1
    (args.work/'checks.json').write_text(json.dumps(dict(checks),indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'verified_fixtures':len(rows),**checks}),flush=True)
    return 0
if __name__ == '__main__': sys.exit(main())
