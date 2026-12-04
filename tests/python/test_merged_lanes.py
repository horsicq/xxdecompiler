# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only regressions at branch, handler and continuation boundaries."""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_generators import invoke, write_pyc

SOURCES = {
    'assertions': '''def accept(item, probe):
    assert item is None or probe(item)
    assert item is not None or probe(None), 'empty'
    return item
''',
    'handler_marker': '''def consume(iterator, sink):
    while True:
        try:
            item = iterator.take()
        except LookupError:
            continue
        sink(item)
''',
    'shared_continuation': '''def obtain(owner):
    if owner.saved is None:
        owner.count = 0
        try:
            status, records = owner.fetch()
        except (LookupError, ValueError):
            owner.saved = {}
        else:
            owner.saved = records
            if 'count' in records:
                owner.count = len(records['count'])
            if 'label' in records:
                owner.label = records['label']
    return owner.saved
''',
    'unprotected_return': '''def select(flag, left, right):
    try:
        if flag is None:
            result = left()
        else:
            result = right()
    except LookupError:
        return flag
    return result
''',
    'restored_loop_return': '''def update(operation, choices, checker):
    try:
        operation()
    except OSError as error:
        for choice in choices:
            if checker(choice) and error.errno == choice:
                return
        raise
''',
}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    rows = []
    for name, source in SOURCES.items():
        pyc, output = args.work/(name+'.pyc'), args.work/(name+'.py')
        code = compile(source, 'merged-lanes/'+name+'.py', 'exec', dont_inherit=True, optimize=0)
        write_pyc(pyc, code)
        rc, unit = invoke(args.driver, pyc, output)
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        assert comparison['status'] in ('verified', 'incomplete'), (name, unit, comparison)
        assert unit['failed'] == 0 and unit['structured'] == sum(r['status']=='verified' for r in comparison['code_objects'])
        if name in ('shared_continuation', 'assertions') and sys.version_info.minor >= 11:
            assert rc == 0 and comparison['status']=='verified', (name, unit, comparison)
        assert all(r['reason'] for r in unit['code_objects'] if r['outcome']=='fallback')
        rows.append(dict(name=name, unit=unit, comparison=comparison))
        print(name, comparison['status'], flush=True)
    # A nonliteral constant can refuse root printing after a child has already
    # been printed. The detached retry must start with fresh publication state.
    original = compile('def retained(value):\n return value + 1\nmarker = 41\n',
                       '<own-publication-rollback>', 'exec', dont_inherit=True)
    original = original.replace(co_consts=tuple(float('nan') if type(c) is int and c == 41 else c for c in original.co_consts))
    pyc, output = args.work/'publication.pyc', args.work/'publication.py'
    write_pyc(pyc, original)
    rc, unit = invoke(args.driver, pyc, output)
    comparison = oracle.compare_paths(pyc, output, unit=unit)
    assert rc == 2 and comparison['status']=='incomplete' and unit['structured']==1, (unit, comparison)
    assert unit['code_objects'][0]['outcome']=='fallback' and unit['code_objects'][1]['outcome']=='structured'
    rows.append(dict(name='publication', unit=unit, comparison=comparison))
    (args.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), rows=rows), indent=2)+'\n', encoding='utf-8')

if __name__ == '__main__':
    main()
