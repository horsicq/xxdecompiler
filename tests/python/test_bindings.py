# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only binding provenance, detached histories and strict mutation gate."""
import argparse
import collections
import dis
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_source import write_pyc
from table_history_snapshots import snapshot_path

PREFIX = 'with guard:\n try:\n  action()\n finally:\n  if guard: cleanup()\n'

def tree(code):
    yield code
    for value in code.co_consts:
        if type(value) is types.CodeType:
            yield from tree(value)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    root = HERE/'bindings'
    counts = collections.Counter()
    rows = []

    def check(name, text):
        original = compile(text, name, 'exec', dont_inherit=True, optimize=0)
        pyc = a.work/(name+'.pyc')
        output = a.work/(name+'.py')
        write_pyc(pyc, original)
        proc = subprocess.run([str(a.driver), str(pyc), str(output)], capture_output=True, text=True, timeout=30,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.stdout, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, result)
        assert unit['failed'] == 0, unit
        assert unit['structured'] == sum(x['status']=='verified' for x in result['code_objects']), (name, unit, result)
        if unit['code_objects'][0]['outcome']=='fallback':
            counts['opaque_parents']+=1
        else:
            assert result['code_objects'][0]['status']=='verified',result
            counts['verified_parents']+=1
        counts['verified_objects'] += unit['structured']
        codes = list(tree(original))
        entries = {c.co_name: x for c,x in zip(codes,unit['code_objects'])}
        printed = output.read_text(encoding='utf-8')
        rows.append(dict(name=name, unit=unit, comparison=result))
        return original, pyc, printed, unit, entries

    for source in sorted((root/'src').glob('*.py')):
        original, pyc, printed, unit, entries = check(source.stem, source.read_bytes())
        expected = snapshot_path(root/'expected'/tag/(source.stem+'.py'))
        compiled = root/'compiled'/tag/(source.stem+'.pyc')
        if a.update_snapshots:
            expected.parent.mkdir(parents=True, exist_ok=True)
            compiled.parent.mkdir(parents=True, exist_ok=True)
            expected.write_text(printed, encoding='utf-8', newline='\n')
            compiled.write_bytes(pyc.read_bytes())
        else:
            assert expected.read_text(encoding='utf-8') == printed, ('snapshot', tag, source.stem)
            saved = oracle.load_pyc(compiled)
            assert oracle.compare_objects(original, saved)['status'] == 'verified', ('compiled fixture', source.stem)
        if source.stem == 'legacy_reads':
            for name in ('argument_read','keyword_call','expanded_call','unrelated_read','comprehension_owner'):
                assert entries[name]['outcome'] == 'structured', (name, entries[name])
            assert entries['generator_owner']['outcome'] == 'structured', entries
        if source.stem.startswith('import_'):
            assert entries['imported']['outcome'] == 'structured', entries
        if source.stem == 'super_binding':
            assert entries['send']['outcome'] == 'structured', entries
        if source.stem == 'protected':
            assert entries['protected_return']['outcome'] == 'structured', entries
            if sys.version_info.minor == 10:
                assert entries['protected_loop_marker']['outcome'] == 'fallback', entries
                assert 'leading loop marker' in entries['protected_loop_marker']['reason'], entries
        counts['fixtures'] += 1
        if 'value + 1' in printed:
            wrong = compile(printed.replace('value + 1','value - 1',1), 'mutation', 'exec', dont_inherit=True)
            result = oracle.compare_objects(original, wrong, oracle.comparison_outcomes(original,unit))
            assert result['status'] == 'mismatch', (source.stem,result)
            assert not any(x['status']=='verified' for x in result['code_objects']), result
            counts['mutations_detected'] += 1
        changed = compile(printed+'\nparent_only_fact = 37\n','opaque-parent','exec',dont_inherit=True)
        result = oracle.compare_objects(original,changed,oracle.comparison_outcomes(original,unit))
        assert result['status'] == ('incomplete' if unit['code_objects'][0]['outcome']=='fallback' else 'mismatch'), result
        if unit['code_objects'][0]['outcome']=='fallback':
            assert result['code_objects'][0]['status']=='fallback',result
        counts['parent_noncredit'] += 1

    negatives = {
        'conditional': 'if choose:\n import invented_backend as backend\n',
        'rebound': 'import invented_backend as backend\nbackend = other\n',
        'deleted': 'import invented_backend as backend\ndel backend\n',
        'star': 'import invented_backend as backend\nfrom unknown import *\n',
        'ordinary': 'backend = other\n',
        'protected_import': 'try:\n import invented_backend as backend\nexcept ImportError:\n pass\n',
        'documented': 'import invented_backend as backend\n',
    }
    for name,prefix in negatives.items():
        doc = ' "documented child"\n' if name=='documented' else ''
        _,_,_,_,entries = check(name,prefix+PREFIX+'def imported(value):\n'+doc+' return backend.transform(value)\ndef safe(value): return value + 1\n')
        assert entries['imported']['outcome'] == 'structured', (name,entries)
        counts['generated_binding_cases'] += 1
        counts['binding_refusals'] += entries['imported']['outcome'] == 'fallback'
    # Explicit globals cannot silently turn a function-local or nonlocal import
    # into the missing module binding. The opaque lexical cell stays refused.
    for name, text in {
        'local_shadow': 'import invented_backend as backend\n'+PREFIX+'def outer():\n backend = other\n def inner(value):\n  global backend\n  return backend.transform(value)\n return inner\ndef safe(value): return value+1\n',
        'nonlocal': PREFIX+'def outer():\n import invented_backend as backend\n '+PREFIX.replace('\n','\n ').rstrip()+'\n def inner(value):\n  nonlocal backend\n  return backend.transform(value)\n return inner\ndef safe(value): return value+1\n',
    }.items():
        check(name,text)
        counts['lexical_cases'] += 1
    original, _, _, class_unit, entries = check('class_shadow', 'import invented_backend as backend\n'+PREFIX
        +'class Holder:\n backend = other\n def imported(self, value):\n  return backend.transform(value)\n'
        +'def safe(value): return value + 1\n')
    assert entries['imported']['outcome'] == 'structured', entries
    counts['lexical_cases'] += 1
    # Invalid name operands must fail validation before binding provenance can
    # trust a store. This is serialized code data, never executed.
    raw = bytearray(original.co_code)
    store = next(x for x in dis.get_instructions(original) if x.opname == 'STORE_NAME')
    raw[store.offset+1] = 255
    malformed = a.work/'malformed-store.pyc'
    write_pyc(malformed, original.replace(co_code=bytes(raw)))
    proc = subprocess.run([str(a.driver), str(malformed), str(a.work/'malformed-store.py')],
                          capture_output=True, text=True, timeout=30,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode in (1,2), (proc.stdout,proc.stderr)
    malformed_unit = json.loads(proc.stdout)
    assert malformed_unit['failed'] == 1 and malformed_unit['structured'] == 0, malformed_unit
    assert 'operand index outside its code table' in malformed_unit['code_objects'][0]['reason'], malformed_unit
    counts['malformed_refusals'] += 1
    for budget in (1,50,250,1000):
        pyc = a.work/'import_name.pyc'
        output = a.work/('limited-%d.py' % budget)
        proc = subprocess.run([str(a.driver),str(pyc),str(output),str(budget)],capture_output=True,text=True,timeout=30,
                              creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        # The integrated tree recovers this module completely. The largest
        # budget may therefore succeed, but only with the exact strictly
        # verified unlimited publication; smaller budgets must still refuse.
        if budget == 1000 and proc.returncode == 0:
            assert output.read_bytes() == (a.work/'import_name.py').read_bytes(), budget
            assert json.loads(proc.stdout)['complete'], proc.stdout
            counts['budget_completions'] += 1
            continue
        assert proc.returncode in (1,2), (budget,proc.stdout,proc.stderr)
        if output.exists():
            compile(output.read_bytes(),'<limited>','exec',dont_inherit=True)
        counts['budget_refusals'] += 1
    (a.work/'results.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),counts=counts,results=rows),indent=2)+'\n')
    print(json.dumps(dict(counts),sort_keys=True))
    return 0

if __name__ == '__main__':
    sys.exit(main())
