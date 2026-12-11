# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original legacy compiler probes. Compile only, including malformed variants."""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle


def changed(code, **fields):
    if hasattr(code, 'replace'):
        return code.replace(**fields)
    names = ('co_argcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize',
             'co_flags', 'co_code', 'co_consts', 'co_names', 'co_varnames',
             'co_filename', 'co_name', 'co_firstlineno', 'co_lnotab',
             'co_freevars', 'co_cellvars')
    return types.CodeType(*(fields.get(name, getattr(code, name)) for name in names))


def save_pyc(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER+bytes(8 if sys.version_info[:2] < (3,7) else 12)+marshal.dumps(code))


def malformed(args):
    root = compile('def probe():\n    return (3, 5, 7)\n', '<own-probe>', 'exec', dont_inherit=True, optimize=0)
    slot = next(i for i, c in enumerate(root.co_consts) if type(c) is types.CodeType)
    body = root.co_consts[slot]
    rows = []
    for label, size in (('excess-stack', body.co_stacksize + 1), ('zero-stack', 0)):
        values = list(root.co_consts)
        values[slot] = changed(body, co_stacksize=size)
        pyc, source = args.work/(label+'.pyc'), args.work/(label+'.py')
        save_pyc(pyc, changed(root, co_consts=tuple(values)))
        p = subprocess.run([str(args.driver), str(pyc), str(source)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert p.returncode in (0, 2), (label, p.returncode, p.stderr)
        unit = json.loads(p.stdout)
        assert unit['code_objects'][1]['outcome'] != 'structured', (label, unit)
        assert 'stack' in unit['code_objects'][1]['reason'], (label, unit)
        rows.append(dict(input=label, unit=unit))
    return rows

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    parser.add_argument('--diagnose', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    snapshots = HERE/'legacy_history/expected'/tag
    if args.update_snapshots: snapshots.mkdir(parents=True, exist_ok=True)
    rows = []
    for path in sorted((HERE/'legacy_history/sources').glob('*.py')):
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True, optimize=0)
        pyc = args.work/(path.stem+'.pyc')
        save_pyc(pyc, code)
        source = args.work/path.name
        p = subprocess.run([str(args.driver), str(pyc), str(source)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert p.returncode in (0,2), (path, p.returncode, p.stderr)
        unit = json.loads(p.stdout)
        candidate = compile(source.read_bytes(), '<recovered>', 'exec', dont_inherit=True, optimize=0)
        comparison = oracle.compare_objects(code, candidate, oracle.comparison_outcomes(code, unit))
        row = dict(input=path.name, unit=unit, comparison=comparison)
        rows.append(row)
        print(path.name, comparison['status'], unit['structured'], '/', len(unit['code_objects']), comparison.get('reason'), flush=True)
        if not args.diagnose:
            assert comparison['status'] in ('verified','incomplete'), row
            if path.stem == 'negative':
                assert unit['fallback'] >= 1
                # K89: a statement behind a raise is source on 3.6-3.8 (the compiler keeps it).
                dead = 'structured' if sys.version_info[:2] <= (3, 8) else 'fallback'
                assert any(o['qualified_name']=='dead_store' and o['outcome']==dead for o in unit['code_objects'])
                if sys.version_info[:2] == (3, 6):
                    wide = [o for o in unit['code_objects'] if o['qualified_name']=='wide_folded_table']
                    assert wide and wide[0]['outcome']=='fallback', row
            elif path.stem == 'detached_history':
                # Integrated creation-site proofs retain both bodies.
                assert comparison['status']=='verified' and unit['complete'], row
                assert all(o['outcome']=='structured' for o in unit['code_objects']), row
            elif path.stem == 'scope_loop':
                if sys.version_info[:2] < (3, 8): assert comparison['status']=='verified', row
                elif comparison['status']=='incomplete':
                    assert 'multi-test dead edge' in unit['code_objects'][1]['reason'], row
            else: assert comparison['status']=='verified', row
            snapshot = snapshots/path.name
            if args.update_snapshots: snapshot.write_bytes(source.read_bytes())
            else: assert snapshot.read_bytes()==source.read_bytes(), (tag,path.name,'snapshot')
    if not args.diagnose:
        rows += malformed(args)
    (args.work/'summary.json').write_text(json.dumps(rows,indent=2)+'\n',encoding='utf-8')

if __name__ == '__main__':
    main()
