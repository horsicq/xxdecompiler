# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only exception-group protocol, source and hostile machinery gate."""
import argparse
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

def write(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))

def invoke(driver, pyc, output, limit=None):
    command = [str(driver), str(pyc), str(output)]
    if limit is not None: command.append(str(limit))
    proc = subprocess.run(command, capture_output=True, text=True, timeout=30)
    if proc.returncode not in (0, 1, 2): raise AssertionError('native crash: '+str(proc.returncode))
    return proc.returncode, json.loads(proc.stdout) if proc.stdout.startswith('{') else None

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--explore', action='store_true')
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []
    for source in sorted((HERE/'star/src').glob('*.py')):
        original = compile(source.read_bytes(), '<star-'+source.stem+'>', 'exec', dont_inherit=True)
        pyc = args.work/(source.stem+'.pyc'); output = pyc.with_suffix('.py')
        write(pyc, original)
        rc, unit = invoke(args.driver, pyc, output)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        row = dict(path=source.name, exit=rc, unit=unit, comparison=comparison)
        rows.append(row)
        print(source.stem, rc, comparison['status'], [r['reason'] for r in unit['code_objects'] if r['reason']], flush=True)
        if args.explore: continue
        refused = source.stem in ('loop', 'nested') or source.stem == 'generator' and sys.version_info >= (3,12) \
            or source.stem == 'match' and sys.version_info >= (3,13)
        if refused:
            if rc != 2 or comparison['status'] != 'incomplete' or not any(r['reason'] for r in unit['code_objects'] if r['outcome'] != 'structured'):
                raise AssertionError('unproven composition was not refused: '+str(row))
        elif rc or comparison['status'] != 'verified': raise AssertionError(str(row))
        snapshot = HERE/'star/expected'/tag/source.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        elif not snapshot.exists() or snapshot.read_bytes() != output.read_bytes():
            raise AssertionError('snapshot differs: '+str(snapshot))
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), rows=rows),indent=2)+'\n',encoding='utf-8')
    if args.explore: return 0
    original = compile((HERE/'star/src/alias.py').read_bytes(), '<star-mutations>', 'exec', dont_inherit=True)
    child = next(v for v in original.co_consts if isinstance(v,types.CodeType))
    instructions = list(dis.get_instructions(child))
    changes = [
        ('match_kind', 'CHECK_EG_MATCH', 'CHECK_EXC_MATCH', 0),
        ('collector_seed', 'BUILD_LIST', 'BUILD_LIST', 1),
        ('alias_delete', 'DELETE_FAST', 'NOP', 0),
        ('collector_depth', 'LIST_APPEND', 'LIST_APPEND', 2),
        ('saved_state', 'POP_EXCEPT', 'NOP', 0),
        ('reraise_mode', 'RERAISE', 'RERAISE', 2),
    ]
    if sys.version_info < (3,12): changes.append(('prep', 'PREP_RERAISE_STAR', 'NOP', 0))
    else: changes.append(('prep', 'CALL_INTRINSIC_2', 'CALL_INTRINSIC_2', 2))
    mutations = []
    for name, before, after, arg in changes:
        at = next(i for i in instructions if i.opname == before)
        raw = bytearray(child.co_code); raw[at.offset:at.offset+2] = bytes((dis.opmap[after], arg))
        mutations.append((name, child.replace(co_code=bytes(raw))))
    mutations.append(('truncated_table', child.replace(co_exceptiontable=b'\x80')))
    checks = []
    for name, changed in mutations:
        parent = original.replace(co_consts=tuple(changed if v is child else v for v in original.co_consts))
        pyc = args.work/('bad-'+name+'.pyc'); output = pyc.with_suffix('.py')
        write(pyc, parent)
        rc, unit = invoke(args.driver, pyc, output)
        if not rc: raise AssertionError('malformed group labelled complete: '+name)
        if unit:
            if unit['complete'] or not unit['fallback'] + unit['failed']: raise AssertionError('missing refusal: '+name)
            compile(output.read_bytes(), name, 'exec', dont_inherit=True)
        checks.append(name)
    # The 64-handler bound and ordinary instruction budget are independent.
    source = 'def f(x):\n try:\n  use(x)\n' + ''.join(' except* Error%d:\n  handle(x)\n' % i for i in range(65))
    pyc = args.work/'too-many-handlers.pyc'; write(pyc, compile(source, '<group-cap>', 'exec', dont_inherit=True))
    rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'))
    if not rc: raise AssertionError('65 handlers escaped the protocol/graph bound')
    pyc = args.work/'budget.pyc'; write(pyc, original)
    rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'), 16)
    if not rc: raise AssertionError('group escaped instruction budget')
    counts = dict(verified=sum(r['exit']==0 for r in rows), refused=sum(r['exit']==2 for r in rows),
                  malformed=len(checks), limit_checks=2)
    (args.work/'checks.json').write_text(json.dumps(counts,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(counts), flush=True)
    return 0

if __name__ == '__main__': sys.exit(main())
