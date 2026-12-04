# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only compiler-history regressions with strict unit verification."""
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
if sys.platform == 'win32':
    import ctypes
    ctypes.windll.kernel32.SetErrorMode(0x8003)

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

def write(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))

def invoke(driver, pyc, output, budget=None):
    args = [str(driver), str(pyc), str(output)]
    if budget is not None: args.append(str(budget))
    proc = subprocess.run(args, capture_output=True, timeout=30)
    assert proc.returncode in (0, 1, 2), (pyc.name, proc.returncode, proc.stderr)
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
    snapshots = HERE/'remnants/expected'/tag
    rows, counts = [], collections.Counter()
    for path in sorted((HERE/'remnants/src').glob('*.py')):
        code = compile(path.read_bytes(), 'remnants/'+path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work/(path.stem+'.pyc'), args.work/path.name
        write(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        assert unit is not None, path.name
        cmp = oracle.compare_paths(pyc, output, unit=unit)
        assert rc == 0 and unit['fallback'] == 0 and cmp['status'] == 'verified', (path.name, cmp)
        (args.work/(path.stem+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n', encoding='utf-8')
        (args.work/(path.stem+'.compare.json')).write_text(json.dumps(cmp, indent=2)+'\n', encoding='utf-8')
        expectation = [x['outcome'] for x in unit['code_objects']]
        if args.update_snapshots:
            snapshots.mkdir(parents=True, exist_ok=True)
            (snapshots/path.name).write_bytes(output.read_bytes())
            (snapshots/(path.stem+'.json')).write_text(json.dumps(expectation)+'\n', encoding='utf-8')
        elif not args.explore:
            assert (snapshots/path.name).read_bytes() == output.read_bytes(), ('snapshot', path.name)
            assert json.loads((snapshots/(path.stem+'.json')).read_text()) == expectation, ('outcomes', path.name)
        counts[cmp['status']] += 1
        counts['verified_objects'] += sum(x['status']=='verified' for x in cmp['code_objects'])
        counts['fallback_objects'] += unit['fallback']
        rows.append(dict(name=path.name, unit=unit, comparison=cmp))
        print(path.name, cmp['status'], [x['reason'] for x in unit['code_objects'] if x['reason']], flush=True)
    # Mutation checks operate on our compiled fixture as data. No input runs.
    seed = compile((HERE/'remnants/src/mixed_predicates.py').read_bytes(), '<mutation>', 'exec', dont_inherit=True)
    pyc, output = args.work/'budget.pyc', args.work/'budget.py'
    write(pyc, seed)
    rc, unit = invoke(args.driver, pyc, output, 1)
    assert rc != 0 and (unit is None or not unit['structured']), unit
    counts['budget_refusals'] += 1
    seed = compile('try:\n    call()\nexcept LookupError:\n    pass\n', '<malformed>', 'exec', dont_inherit=True)
    raw = bytearray(seed.co_code)
    pop = next(x for x in dis.get_instructions(seed) if x.opname == 'POP_EXCEPT')
    raw[pop.offset] = dis.opmap['NOP']; raw[pop.offset+1] = 0
    write(pyc, seed.replace(co_code=bytes(raw)))
    rc, unit = invoke(args.driver, pyc, output)
    assert rc != 0 and (unit is None or unit['code_objects'][0]['outcome'] != 'structured'), unit
    counts['malformed_refusals'] += 1
    # A nested handler can hide the entry of a branching finally. A claimed
    # cleanup copy is not enough: its source region must also be recovered.
    source = '''def guarded(items, alternate, direct, active, resource, sink):
    if direct:
        yield direct
    elif alternate:
        yield alternate
    else:
        if active:
            previous = resource.state
            resource.state = sink
        try:
            for item in items:
                yield item
        except RuntimeError:
            for item in alternate:
                yield item
        finally:
            if active:
                resource.state = previous
'''
    pyc, output = args.work/'cleanup-ownership.pyc', args.work/'cleanup-ownership.py'
    write(pyc, compile(source, '<cleanup-ownership>', 'exec', dont_inherit=True))
    rc, unit = invoke(args.driver, pyc, output)
    cmp = oracle.compare_paths(pyc, output, unit=unit)
    assert cmp['status'] in ('verified', 'incomplete'), cmp
    counts['cleanup_ownership_checks'] += 1
    (args.work/'cleanup-ownership.compare.json').write_text(json.dumps(cmp, indent=2)+'\n', encoding='utf-8')
    positive = next(r for r in rows if r['name']=='mixed_predicates.py')
    output = args.work/'mixed_predicates.py'
    altered = args.work/'altered.py'
    altered.write_bytes(output.read_bytes().replace(b'17', b'18'))
    cmp = oracle.compare_paths(args.work/'mixed_predicates.pyc', altered, unit=positive['unit'])
    assert cmp['status']=='mismatch', cmp
    counts['detected_mutations'] += 1
    result = dict(interpreter=oracle.fingerprint(), counts=counts, rows=rows)
    (args.work/'report.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(counts, sort_keys=True), flush=True)

if __name__ == '__main__': main()
