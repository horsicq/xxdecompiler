# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only branch/loop/exception composition and strict unit comparison."""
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

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from remnants_snapshots import snapshot_path, recovered

# These authored boundary cases retain explicit refusals until their cloned
# continuations or implicit terminal histories can be proved. They still pass
# the strict partial comparator, with no credit for the refused body.
REFUSALS = {
    'py310': {'function_module_exit_try', 'handler_while', 'loop_handler_break',
              'nested_handler', 'terminal_if_finally', 'try_while', 'context_continue',
              'nested_else_marker', 'sequential_else_nested'},
    'py311': {'nested_handler', 'terminal_history', 'context_continue', 'erased_terminal_loop',
              'nested_else_marker', 'sequential_else_nested'},
    'py312': {'function_module_exit_try', 'loop_handler_break', 'nested_handler',
              'terminal_history', 'try_while', 'context_continue', 'erased_terminal_loop',
              'nested_else_marker', 'sequential_else_nested', 'try_continue_following'},
    'py313': {'function_module_exit_try', 'loop_handler_break', 'nested_handler',
              'terminal_history', 'try_while', 'context_continue', 'erased_terminal_loop',
              'nested_else_marker', 'sequential_else_nested', 'try_continue_following'},
}

def write(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))

def invoke(driver, pyc, output, budget=None):
    command = [str(driver), str(pyc), str(output)]
    if budget is not None: command.append(str(budget))
    proc = subprocess.run(command, capture_output=True, timeout=30)
    assert proc.returncode in (0, 1, 2), ('native crash', proc.returncode)
    return proc.returncode, json.loads(proc.stdout) if proc.stdout else None

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--explore', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows, counts = [], collections.Counter()
    for path in sorted((HERE/'compose/src').glob('*.py')):
        code = compile(path.read_bytes(), 'compose/'+path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work/(path.stem+'.pyc'), args.work/path.name
        write(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        assert unit is not None, (path.name, rc)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        rows.append(dict(name=path.name, unit=unit, comparison=comparison))
        assert comparison['status'] in ('verified', 'incomplete'), (path.name, comparison)
        if not args.explore:
            if path.stem in REFUSALS[tag] and not recovered(HERE/'compose/expected'/tag/path.name):
                assert rc == 2 and comparison['status'] == 'incomplete', (path.name, unit)
                assert unit['fallback'] == 1 and any(r['reason'] for r in unit['code_objects'] if r['outcome']=='fallback'), unit
            else:
                assert rc == 0 and comparison['status'] == 'verified', (path.name, unit)
        counts[comparison['status']] += 1
        counts['structured_objects'] += unit['structured']
        counts['fallback_objects'] += unit['fallback']
        snapshot = snapshot_path(HERE/'compose/expected'/tag/path.name)
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        elif not args.explore:
            assert snapshot.read_bytes() == output.read_bytes(), ('snapshot differs', path.name)
        print(path.name, comparison['status'], [r['reason'] for r in unit['code_objects'] if r['reason']], flush=True)
    # These are code objects authored above, transformed as data only.
    seed = compile((HERE/'compose/src/module_if.py').read_bytes(), '<composition-mutation>', 'exec', dont_inherit=True)
    instructions = list(dis.get_instructions(seed))
    changes = []
    pop = next(x for x in instructions if x.opname == 'POP_EXCEPT')
    raw = bytearray(seed.co_code); raw[pop.offset] = dis.opmap['NOP']; raw[pop.offset+1] = 0
    changes.append(('missing_exception_restore', seed.replace(co_code=bytes(raw))))
    branch = next(x for x in instructions if 'JUMP' in x.opname)
    raw = bytearray(seed.co_code); raw[branch.offset+1] = 1
    changes.append(('branch_into_protected_setup', seed.replace(co_code=bytes(raw))))
    if sys.version_info >= (3, 11):
        changes.append(('truncated_table', seed.replace(co_exceptiontable=b'\x80')))
    else:
        setup = next(x for x in instructions if x.opname == 'SETUP_FINALLY')
        raw = bytearray(seed.co_code); raw[setup.offset+1] = 0
        changes.append(('invalid_setup_target', seed.replace(co_code=bytes(raw))))
    for name, changed in changes:
        pyc = args.work/(name+'.pyc'); output = pyc.with_suffix('.py'); write(pyc, changed)
        rc, unit = invoke(args.driver, pyc, output)
        assert rc != 0 and (unit is None or unit['code_objects'][0]['outcome'] != 'structured'), (name, unit)
        counts['malformed_refusals'] += 1
    pyc = args.work/'budget.pyc'; write(pyc, seed)
    rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'), 1)
    assert rc != 0 and (unit is None or not unit['structured']), unit
    counts['budget_refusals'] += 1
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),counts=counts,rows=rows),indent=2)+'\n',encoding='utf-8')
    print(json.dumps(counts,sort_keys=True),flush=True)

if __name__ == '__main__':
    main()
