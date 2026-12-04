# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only plain decision graphs, terminal joins, and loop edge proofs."""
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
REFUSALS = {
    'infinite_guards': {'nested_guard'},
    'loop_join_boundary': {'nested_exit'},
    'for_else_boundary': {'outer_break'},
}
# K48: nested terminal guards inside infinite loops are proven on 3.10-3.13
# (py_k48_terminal_arm); 3.10's nested exit loop then verifies as well.
if (3, 10) <= sys.version_info[:2] <= (3, 13):
    REFUSALS['infinite_guards'] = set()
if sys.version_info[:2] == (3, 10):
    REFUSALS['loop_join_boundary'] = set()

def write(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))

def invoke(driver, pyc, output, budget=None):
    command = [str(driver), str(pyc), str(output)]
    if budget is not None:
        command.append(str(budget))
    proc = subprocess.run(command, capture_output=True, timeout=30)
    assert proc.returncode in (0, 1, 2), ('native crash', proc.returncode)
    return proc.returncode, json.loads(proc.stdout) if proc.stdout else None

def compare(pyc, output, unit, work, name):
    report = work / (name + '.unit.json')
    report.write_text(json.dumps(unit), encoding='utf-8')
    proc = subprocess.run([sys.executable, '-I', '-B', str(HERE/'compare_code.py'),
                           '--original', str(pyc), '--source', str(output),
                           '--unit-report', str(report), '--json'], capture_output=True, timeout=30)
    result = json.loads(proc.stdout)
    (work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    assert result['status'] in ('verified', 'incomplete'), (name, result)
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows, counts = [], collections.Counter()
    for path in sorted((HERE/'branches/src').glob('*.py')):
        name = path.stem
        code = compile(path.read_bytes(), 'branches/'+path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work/(name+'.pyc'), args.work/path.name
        write(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        assert unit is not None and not unit['failed'], (name, rc, unit)
        comparison = compare(pyc, output, unit, args.work, name)
        expected = set(REFUSALS.get(name, set()))
        actual = {r['qualified_name'] for r in unit['code_objects'] if r['outcome'] != 'structured'}
        assert actual == expected, (name, tag, actual, expected, unit)
        assert all(r['reason'] for r in unit['code_objects'] if r['outcome'] != 'structured'), unit
        assert rc == (2 if expected else 0), (name, rc)
        snapshot = HERE/'branches/expected'/tag/path.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        else:
            assert snapshot.read_bytes() == output.read_bytes(), ('snapshot differs', name)
        rows.append(dict(name=name, unit=unit, comparison=comparison))
        counts[comparison['status']] += 1
        counts['verified_objects'] += sum(r['status']=='verified' for r in comparison['code_objects'])
        counts['fallback_objects'] += len(expected)
    names = list('abcdefgh')
    patterns = []
    for n in range(3, 9):
        atoms = ['probe('+v+')' for v in names[:n]]
        patterns += [' or '.join(atoms), ' and '.join(atoms),
                     '('+' or '.join(atoms[:2])+') and ('+' or '.join(atoms[2:])+')',
                     '('+' and '.join(atoms[:2])+') or ('+' and '.join(atoms[2:])+')']
    for i, pattern in enumerate(patterns):
        name = 'property_%02d' % i
        source = 'def f(probe,'+','.join(names)+'):\n if '+pattern+':\n  return a\n return b\n'
        code = compile(source, 'branches/'+name+'.py', 'exec', dont_inherit=True)
        pyc, output = args.work/(name+'.pyc'), args.work/(name+'.py')
        write(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        assert rc == 0, (name, unit)
        assert compare(pyc, output, unit, args.work, name)['status'] == 'verified'
        counts['decision_properties'] += 1
    for n in range(3, 9):
        atoms = ['probe('+v+')' for v in names[:n]]
        variants = ('and', 'or', 'guard') if sys.version_info[:2] >= (3, 12) else ('and', 'or')
        for variant in variants:
            name = 'loop_property_%d_%s' % (n, variant)
            pattern = (' or ' if variant == 'or' else ' and ').join(atoms)
            suite = ('  if not ('+pattern+'):\n   continue\n  probe(value)\n' if variant == 'guard'
                     else '  if '+pattern+':\n   probe(value)\n')
            source = 'def f(values,probe,'+','.join(names)+'):\n for value in values:\n'+suite+' return a\n'
            code = compile(source, 'branches/'+name+'.py', 'exec', dont_inherit=True)
            pyc, output = args.work/(name+'.pyc'), args.work/(name+'.py')
            write(pyc, code)
            rc, unit = invoke(args.driver, pyc, output)
            assert rc == 0, (name, unit)
            assert compare(pyc, output, unit, args.work, name)['status'] == 'verified'
            counts['loop_properties'] += 1
    for n in (32, 63, 64, 65):
        name = 'bound_%d' % n
        source = 'def f(probe):\n if '+' or '.join('probe(%d)'%i for i in range(n))+':\n  return probe\n return None\n'
        code = compile(source, 'branches/'+name+'.py', 'exec', dont_inherit=True)
        pyc, output = args.work/(name+'.pyc'), args.work/(name+'.py')
        write(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        assert unit is not None and not unit['failed'], (name, unit)
        result = compare(pyc, output, unit, args.work, name)
        if n == 32:
            assert rc == 0 and result['status'] == 'verified', (name, result, unit)
        if n == 65:
            assert rc == 2 and result['status'] == 'incomplete', (name, result, unit)
        counts['bounds_'+result['status']] += 1
    seed = compile('def f(a,b,c):\n if a or b or c:\n  return a\n return b\n', '<branch-mutation>', 'exec', dont_inherit=True)
    child = seed.co_consts[0]
    raw = bytearray(child.co_code)
    branch = next(i for i in dis.get_instructions(child) if 'JUMP' in i.opname)
    raw[branch.offset+1] = 255
    changed = seed.replace(co_consts=(child.replace(co_code=bytes(raw)),)+seed.co_consts[1:])
    pyc, output = args.work/'bad_target.pyc', args.work/'bad_target.py'
    write(pyc, changed)
    rc, unit = invoke(args.driver, pyc, output)
    assert rc != 0 and (unit is None or unit['code_objects'][1]['outcome'] != 'structured'), unit
    counts['malformed_refusals'] += 1
    pyc = args.work/'budget.pyc'; write(pyc, seed)
    rc, unit = invoke(args.driver, pyc, pyc.with_suffix('.py'), 1)
    assert rc != 0 and (unit is None or not unit['structured']), unit
    counts['budget_refusals'] += 1
    (args.work/'report.json').write_text(json.dumps(dict(release=tag, counts=counts, rows=rows), indent=2)+'\n', encoding='utf-8')
    print(tag, json.dumps(counts, sort_keys=True), flush=True)

if __name__ == '__main__':
    main()
